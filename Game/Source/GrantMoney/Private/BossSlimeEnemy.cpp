// Fill out your copyright notice in the Description page of Project Settings.

#include "BossSlimeEnemy.h"

#include "BossSlimeFragment.h"
#include "BossSummons.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ContactDamageComponent.h"
#include "DrawDebugHelpers.h"
#include "EnemyEmergenceComponent.h"
#include "EnemySpawner.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GrantMoneyAudio.h"
#include "GroundTelegraphAttack.h"
#include "HealthComponent.h"
#include "MapCameraPawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SkyLightingActor.h"
#include "Sound/SoundBase.h"
#include "StatsComponent.h"
#include "TileMapRenderer.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float BossCapsuleRadius = 90.0f;

	// The engine sphere is 100 cm across, so 1.8 gives a 180 cm boss, three times the size of a slime.
	constexpr double BossPlaceholderScale = 1.8;

	constexpr float BossContactDamage = 20.0f;
	constexpr float BossAttackInterval = 1.5f;

	// Gap left between the landed boss and where the target stood, on top of both bodies' radii (cm).
	constexpr float SlamStandOff = 20.0f;

	// A piece counts as back when its feet are this close to the rally point, along the ground and in height (cm).
	constexpr float FragmentMergeDistance = 130.0f;
	constexpr float FragmentMergeHeight = 90.0f;

	// The shape the re-forming boss starts from, as a part of its full size: about the pile of pieces.
	const FVector ReformStartScale(0.6, 0.6, 0.35);

	const FName SkyFallInvulnerabilityName(TEXT("SkyFall"));

	// A whistle longer than this (or a looping one) does not set the length of the fall.
	constexpr float MaxWhistleSeconds = 12.0f;

	// 0 = use the class default. Set by SetDebugMaxHealthOverride.
	float GDebugMaxHealthOverride = 0.0f;
}

ABossSlimeEnemy::ABossSlimeEnemy()
{
	// Heavier and slower than a slime; the lunge is its threat.
	MoveSpeed = 170.0f;
	StopDistance = 150.0f;
	SlowdownDistance = 80.0f;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, BossMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, BossContactDamage);
	Stats->SetBaseStat(EGrantMoneyStat::AttackInterval, BossAttackInterval);

	// Same damage path as every enemy; the larger body just needs a longer reach to count as touching.
	// Hits are logged so the cadence can be read in the Output Log while testing.
	ContactDamage->Reach = 60.0f;
	ContactDamage->bLogHits = true;

	// Player attacks (the shockwave, the dash strike) hurt the boss but never shove it around.
	KnockbackScale = 0.0f;

	// It can be killed at the top of a slam; the orb should not stay up there.
	bDropPickupsOnGround = true;

	TelegraphClass = AGroundTelegraphAttack::StaticClass();
	FragmentClass = ABossSlimeFragment::StaticClass();
	MiniClass = ABossMiniSlime::StaticClass();

	// No rare stat boosts from the boss; it still leaves the guaranteed XP orb.
	BonusPickupDrops.Reset();

	DeathSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Enemy/SlimeBossDying.SlimeBossDying"));
	LungeWindupSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Enemy/SlimeBossDashWindup.SlimeBossDashWindup"));
	SkyFallWhistleSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Enemy/SlimeBossFallingWhistle.SlimeBossFallingWhistle"));
	SkyFallImpactSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Enemy/SlimeBossFallingImpact.SlimeBossFallingImpact"));
	LungeSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Enemy/SlimeBossDashSound.SlimeBossDashSound"));

	GetCapsuleComponent()->InitCapsuleSize(BossCapsuleRadius, BossCapsuleRadius);
	PlaceholderMesh->SetRelativeScale3D(FVector(BossPlaceholderScale));

	Emergence->Duration = 1.5f;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BodyMaterialFinder(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	if (BodyMaterialFinder.Succeeded())
	{
		BodyMaterialBase = BodyMaterialFinder.Object;
	}
}

void ABossSlimeEnemy::BeginPlay()
{
	Super::BeginPlay();

	// The editable BossMaxHealth, unless the debug override is on. Raising max health also heals by the gain
	// (UHealthComponent::bHealOnMaxHealthGain) and the explicit Heal covers a lowered value, so it starts full.
	const float StartingMaxHealth = GDebugMaxHealthOverride > 0.0f && !bSummoned ? GDebugMaxHealthOverride : BossMaxHealth;
	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, StartingMaxHealth);
	Health->Heal(StartingMaxHealth);

	SlamState.Reset(FirstSlamDelaySeconds);

	if (BodyMaterialBase)
	{
		BodyMaterial = UMaterialInstanceDynamic::Create(BodyMaterialBase, this);
		PlaceholderMesh->SetMaterial(0, BodyMaterial);
	}
	else
	{
		BodyMaterial = PlaceholderMesh->CreateAndSetMaterialInstanceDynamic(0);
	}

	FLinearColor ExistingColor;
	if (!BodyMaterial || !BodyMaterial->GetVectorParameterValue(FHashedMaterialParameterInfo(ColorParameterName), ExistingColor))
	{
		UE_LOG(LogTemp, Warning, TEXT("BossSlimeEnemy: %s has no material with a '%s' colour parameter, so the boss tint and telegraph colour will not show."), *GetName(), *ColorParameterName.ToString());
	}

	ApplyTelegraph(0.0f);
}

FBossLungeSettings ABossSlimeEnemy::GetLungeSettings() const
{
	FBossLungeSettings Settings;
	Settings.WindupSeconds = LungeWindupSeconds;
	Settings.Speed = LungeSpeed;
	Settings.DurationSeconds = LungeDurationSeconds;
	Settings.CooldownSeconds = LungeCooldownSeconds;
	Settings.TriggerRange = LungeTriggerRange;
	Settings.ComboCount = LungeComboCount;
	Settings.ComboWindupSeconds = LungeComboWindupSeconds;
	return Settings;
}

void ABossSlimeEnemy::SetDebugMaxHealthOverride(float MaxHealth)
{
	GDebugMaxHealthOverride = MaxHealth > 0.0f ? MaxHealth : 0.0f;
}

float ABossSlimeEnemy::GetDebugMaxHealthOverride()
{
	return GDebugMaxHealthOverride;
}

void ABossSlimeEnemy::Tick(float DeltaTime)
{
	if (bMelting)
	{
		AdvanceMelt(DeltaTime);
		return;
	}

	UpdateFormingGlow();
	UpdateDetour(DeltaTime);
	UpdateCatchUp(DeltaTime);

	if (!IsEmerging() && !GetHealth()->IsDead())
	{
		if (ShouldStartSkyFall())
		{
			BeginSkyFall();
		}

		// One attack at a time.
		if (bSwarmPhase)
		{
			AdvanceSwarm(DeltaTime);
		}

		if (SkyFallState.IsActive())
		{
			AdvanceSkyFall(DeltaTime);
		}
		else if (!bSwarmPhase)
		{
			AdvanceSlam(DeltaTime);
			if (!IsSlamming())
			{
				AdvanceLunge(DeltaTime);
			}
		}
	}

	Super::Tick(DeltaTime);
}

bool ABossSlimeEnemy::CanSink() const
{
	return !IsInSpecialMove() && LungeState.Phase == EBossLungePhase::Idle && !bMelting && Super::CanSink();
}

void ABossSlimeEnemy::UpdateCatchUp(float DeltaTime)
{
	// Back up and done rising: its own arrival speed again.
	if (bCatchingUp && !IsEmerging())
	{
		bCatchingUp = false;
		Emergence->Duration = NormalEmergenceSeconds;
	}

	// Checked a few times a second: finding a place to come up is a real search.
	constexpr float CheckSeconds = 0.2f;
	CatchUpCheckRemaining -= DeltaTime;
	if (CatchUpDistance <= 0.0f || CatchUpCheckRemaining > 0.0f || GetHealth()->IsDead())
	{
		return;
	}
	CatchUpCheckRemaining = CheckSeconds;

	const AActor* Player = GetTarget();
	if (!IsValid(Player))
	{
		return;
	}

	if (bCatchingUp)
	{
		if (!IsReadyToRise())
		{
			return;
		}

		// No place to come up this time (the player is in a tight spot): it stays under and tries again.
		AEnemySpawner* Spawner = nullptr;
		for (TActorIterator<AEnemySpawner> It(GetWorld()); It && !Spawner; ++It)
		{
			Spawner = *It;
		}

		FVector Spot;
		if (Spawner && Spawner->FindSpawnLocationForClass(GetClass(), CatchUpMinDistance, FMath::Max(CatchUpMinDistance, CatchUpMaxDistance), Spot))
		{
			++CatchUps;
			RiseAt(Spot, FRotator(0.0, (Player->GetActorLocation() - Spot).Rotation().Yaw, 0.0));
			UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s catches up with the player."), *GetName());
		}
		return;
	}

	if (!IsEmerging() && FVector::DistSquared2D(GetActorLocation(), Player->GetActorLocation()) > FMath::Square(static_cast<double>(CatchUpDistance)) && CanSink())
	{
		bCatchingUp = true;
		NormalEmergenceSeconds = Emergence->Duration;
		Emergence->Duration = CatchUpSinkSeconds;
		BeginSinking(0.0f);
	}
}

FBossSkyFallSettings ABossSlimeEnemy::GetSkyFallSettings() const
{
	FBossSkyFallSettings Settings;
	Settings.RiseSeconds = SkyRiseSeconds;
	Settings.FallSeconds = SkyFallSeconds;
	Settings.BlackoutSeconds = SkyBlackoutSeconds;
	Settings.FadeInSeconds = SkyFadeInSeconds;
	return Settings;
}

bool ABossSlimeEnemy::ShouldStartSkyFall() const
{
	// Once per boss, when it is in one piece. A slam or split in progress finishes first; a dash is cut short.
	if (bSummoned || bSwarmPhase || SkyFallState.IsActive() || IsSlamming())
	{
		return false;
	}

	return bSkyFallRequested || (!bSkyFallDone && SkyFallHealthFraction > 0.0f && GetHealth()->GetHealthFraction() <= SkyFallHealthFraction);
}

void ABossSlimeEnemy::BeginSkyFall()
{
	bSkyFallDone = true;
	bSkyFallRequested = false;

	LungeState.Reset();
	SetLungeGravity(false);
	ApplyTelegraph(0.0f);
	RestoreRestPose();
	if (IsClimbing())
	{
		StopClimbing(FVector::ZeroVector);
	}

	// The fall lasts as long as the whistle.
	if (const USoundBase* Whistle = GrantMoneyAudio::Resolve(SkyFallWhistleSound))
	{
		const float Duration = Whistle->GetDuration();
		if (Duration > 0.5f && Duration < MaxWhistleSeconds)
		{
			SkyFallSeconds = Duration;
		}
	}

	SkyFallState.Begin();
	SkyStart = GetActorLocation();
	ScaleBeforeSkyFall = GetActorScale3D();

	// Out of reach until the impact.
	GetHealth()->AddInvulnerability(SkyFallInvulnerabilityName);
	SetActorEnableCollision(false);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	GetCharacterMovement()->DisableMovement();

	for (TActorIterator<ASkyLightingActor> It(GetWorld()); It; ++It)
	{
		SkyLighting = *It;
		break;
	}

	UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s takes to the sky (the fall will last %.1f s)."), *GetName(), SkyFallSeconds);
}

void ABossSlimeEnemy::BeginSkyPlunge()
{
	// Starts on the target, pulled back until the boss fits on the map. AdvanceSkyFall has it follow them.
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * ScaleBeforeSkyFall.Z;
	const FVector StartFeet = SkyStart - FVector(0.0, 0.0, HalfHeight);
	FVector Aim = StartFeet;
	if (const AActor* Victim = GetTarget())
	{
		Aim = FVector(Victim->GetActorLocation().X, Victim->GetActorLocation().Y, StartFeet.Z);
	}

	if (ResolveArena())
	{
		Aim = FLeadAimMath::ClampToArena(GetArena(), StartFeet, Aim, HalfHeight + LungeBoundsPadding);
	}
	else
	{
		Aim.Z = FindGroundZ(Aim, StartFeet.Z);
	}
	SkyLandingPoint = Aim;

	// From however it stands now to face down, leaning over toward the player. AdvanceSkyFall turns it.
	const FVector Toward(SkyLandingPoint.X - SkyStart.X, SkyLandingPoint.Y - SkyStart.Y, 0.0);
	const double Yaw = Toward.IsNearlyZero(1.0) ? GetActorRotation().Yaw : Toward.Rotation().Yaw;
	SkyUprightRotation = GetActorQuat();
	SkyFaceDownRotation = FRotator(-90.0, Yaw, 0.0).Quaternion();
	SpawnTelegraph(SkyLandingPoint, SkyImpactRadius, SkyFallSeconds + SkyBlackoutSeconds, SkyImpactDamage, SkyImpactKnockbackSpeed, SkyImpactKnockbackUpSpeed, nullptr);
	if (AGroundTelegraphAttack* Circle = ActiveTelegraph.Get())
	{
		// Something this big cannot be jumped over.
		Circle->MaxHeightAbove = SkyImpactRadius;
	}

	GrantMoneyAudio::Play2D(this, SkyFallWhistleSound);
}

void ABossSlimeEnemy::SetVictimShielded(bool bShielded)
{
	UHealthComponent* VictimHealth = ShieldedVictim.IsValid() ? ShieldedVictim->FindComponentByClass<UHealthComponent>() : nullptr;
	if (bShielded)
	{
		ShieldedVictim = GetTarget();
		VictimHealth = ShieldedVictim.IsValid() ? ShieldedVictim->FindComponentByClass<UHealthComponent>() : nullptr;
		if (VictimHealth)
		{
			VictimHealth->AddInvulnerability(SkyFallInvulnerabilityName);
		}
		return;
	}

	if (VictimHealth)
	{
		VictimHealth->RemoveInvulnerability(SkyFallInvulnerabilityName);
	}
	ShieldedVictim = nullptr;
}

void ABossSlimeEnemy::SkyImpact()
{
	// The circle goes off with the bang. The player was shielded while the screen was black, but not from this.
	SetVictimShielded(false);
	if (AGroundTelegraphAttack* Circle = ActiveTelegraph.Get())
	{
		Circle->Detonate();
	}
	ActiveTelegraph = nullptr;
	SetVictimShielded(true);

	GrantMoneyAudio::Play2D(this, SkyFallImpactSound);
	GetHealth()->RemoveInvulnerability(SkyFallInvulnerabilityName);
	UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s hits the ground."), *GetName());

	// The boss is gone: only its swarm is left. Without one it fights on itself.
	if (bSwarmPhase)
	{
		return;
	}

	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);


}

void ABossSlimeEnemy::SetSkyView(float ScreenDarkness, float LightScale, float LookUp)
{
	if (ASkyLightingActor* Sky = SkyLighting.Get())
	{
		Sky->SetBrightness(LightScale);
	}

	// Darkening the screen as well: the camera's automatic exposure would otherwise undo much of the dimmed light.
	const APawn* VictimPawn = Cast<APawn>(GetTarget());
	const APlayerController* Viewer = VictimPawn ? Cast<APlayerController>(VictimPawn->GetController()) : nullptr;
	if (AMapCameraPawn* MapCamera = Viewer ? Cast<AMapCameraPawn>(Viewer->GetViewTarget()) : nullptr)
	{
		// The normal view cannot look above the horizon, so without this the giant would never be on screen.
		MapCamera->SetSkyLook(LookUp);
	}

	if (Viewer && Viewer->PlayerCameraManager)
	{
		if (ScreenDarkness > 0.0f)
		{
			Viewer->PlayerCameraManager->SetManualCameraFade(ScreenDarkness, FLinearColor::Black, false);
			bScreenDarkened = true;
		}
		else if (bScreenDarkened)
		{
			Viewer->PlayerCameraManager->StopCameraFade();
			bScreenDarkened = false;
		}
	}
}

void ABossSlimeEnemy::EndSkyFall()
{
	if (!SkyFallState.IsActive() && !bScreenDarkened && !ShieldedVictim.IsValid() && !SkyLighting.IsValid())
	{
		return;
	}

	SkyFallState.Reset();
	SetSkyView(0.0f, 1.0f, 0.0f);
	SetVictimShielded(false);
	GetHealth()->RemoveInvulnerability(SkyFallInvulnerabilityName);
	SkyLighting = nullptr;
}

void ABossSlimeEnemy::AdvanceSkyFall(float DeltaSeconds)
{
	const FBossSkyFallSettings Settings = GetSkyFallSettings();
	switch (SkyFallState.Advance(Settings, DeltaSeconds))
	{
	case EBossSkyFallEvent::FallStarted:
		BeginSkyPlunge();
		break;

	case EBossSkyFallEvent::BlackoutStarted:
		// Unseen, it goes back to its own size and stands where it came down.
		SetVictimShielded(true);
		SetActorHiddenInGame(true);
		SetActorScale3D(ScaleBeforeSkyFall);
		SetActorLocationAndRotation(SkyLandingPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
			FRotator(0.0, GetActorRotation().Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);

		// Made now, while nobody can see: spawning this many takes a moment.
		if (MiniClass && MiniCount > 0)
		{
			BeginSwarm();
		}
		break;

	case EBossSkyFallEvent::Impact:
		SkyImpact();
		break;

	case EBossSkyFallEvent::Finished:
		EndSkyFall();
		return;

	default:
		break;
	}

	const float Alpha = SkyFallState.GetAlpha(Settings);
	if (SkyFallState.Phase == EBossSkyFallPhase::Rising)
	{
		SetActorScale3D(ScaleBeforeSkyFall * FBossSkyFallMath::ComputeRiseScale(Alpha, GiantScale));
		SetActorLocation(SkyStart + FVector(0.0, 0.0, FBossSkyFallMath::ComputeRiseHeight(Alpha, SkyHeight)), false, nullptr, ETeleportType::TeleportPhysics);

		// Keeps its eyes on the player on the way up.
		constexpr float SkyTurnSpeed = 4.0f;
		const FVector ToVictim = GetFlatOffsetToTarget();
		if (!ToVictim.IsNearlyZero(1.0))
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.0, ToVictim.Rotation().Yaw, 0.0), DeltaSeconds, SkyTurnSpeed));
		}
	}
	else if (SkyFallState.Phase == EBossSkyFallPhase::Falling)
	{
		// Speeds up all the way down, until the giant body touches the ground.
		SetActorScale3D(ScaleBeforeSkyFall * GiantScale);

		// The circle stays on the player's heels, and the giant above it, until the screen goes black.
		const float BodyRadius = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * static_cast<float>(ScaleBeforeSkyFall.Z);
		SkyLandingPoint = ChaseLanding(SkyLandingPoint, SkyChaseSpeed, 0.0f, BodyRadius, DeltaSeconds);
		if (AGroundTelegraphAttack* Circle = ActiveTelegraph.Get())
		{
			Circle->MoveTo(SkyLandingPoint);
		}
		const FVector Touching = SkyLandingPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

		// While it tilts over it also drifts from where it went up to right above the player, so neither jumps.
		const float TiltSeconds = FMath::Min(SkyTiltSeconds, SkyFallSeconds * 0.5f);
		const double Tilt = TiltSeconds > UE_KINDA_SMALL_NUMBER ? FMath::SmoothStep(0.0, 1.0, static_cast<double>(SkyFallState.PhaseElapsed / TiltSeconds)) : 1.0;
		const FVector Top = FMath::Lerp(SkyStart, SkyLandingPoint, Tilt) + FVector(0.0, 0.0, SkyHeight);
		SetActorLocationAndRotation(FMath::Lerp(Top, Touching, FMath::Square(static_cast<double>(Alpha))), FQuat::Slerp(SkyUprightRotation, SkyFaceDownRotation, Tilt),
			false, nullptr, ETeleportType::TeleportPhysics);
	}
	else if (SkyFallState.Phase == EBossSkyFallPhase::FadeIn && Alpha >= 0.5f)
	{
		// The player can see again.
		SetVictimShielded(false);
	}

	SetSkyView(FBossSkyFallMath::ComputeScreenDarkness(SkyFallState.Phase, Alpha), FBossSkyFallMath::ComputeLightScale(SkyFallState.Phase, Alpha), FBossSkyFallMath::ComputeLookUp(SkyFallState.Phase, Alpha));
}

void ABossSlimeEnemy::CopyLookFrom(ABossSlimeEnemy& Source)
{
	Source.RestoreRestPose();
	const float Ratio = BodySize / Source.BodySize;

	GetCapsuleComponent()->SetCapsuleSize(Source.GetCapsuleComponent()->GetUnscaledCapsuleRadius() * Ratio, Source.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * Ratio);
	PlaceholderMesh->SetStaticMesh(Source.PlaceholderMesh->GetStaticMesh());
	PlaceholderMesh->SetRelativeTransform(FTransform(Source.PlaceholderMesh->GetRelativeRotation(), Source.PlaceholderMesh->GetRelativeLocation() * Ratio, Source.PlaceholderMesh->GetRelativeScale3D() * Ratio));
	for (int32 Index = 0; Index < Source.PlaceholderMesh->GetNumMaterials(); ++Index)
	{
		PlaceholderMesh->SetMaterial(Index, Source.PlaceholderMesh->GetMaterial(Index));
	}

	BodyMaterialBase = Source.BodyMaterialBase;
	ColorParameterName = Source.ColorParameterName;
	BodyColor = Source.BodyColor;
	TelegraphColor = Source.TelegraphColor;
}

ABossSlimeEnemy* ABossSlimeEnemy::SpawnCopy(TSubclassOf<ABossSlimeEnemy> CopyClass, const FVector& GroundPoint)
{
	UWorld* World = GetWorld();
	if (!World || !CopyClass)
	{
		return nullptr;
	}

	const FRotator Facing(0.0, GetActorRotation().Yaw, 0.0);
	ABossSlimeEnemy* Copy = World->SpawnActorDeferred<ABossSlimeEnemy>(CopyClass, FTransform(Facing, GroundPoint), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Copy)
	{
		return nullptr;
	}

	// The look before its BeginPlay, which reads the resting shape and tints the body.
	Copy->CopyLookFrom(*this);
	Copy->FinishSpawning(FTransform(Facing, GroundPoint + FVector(0.0, 0.0, Copy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())));
	Copy->SetTargetOverride(GetTarget());
	if (ResolveArena())
	{
		Copy->SetArenaOverride(GetArena());
	}

	// Part of the same swarm as the one it came from.
	if (ABossSlimeEnemy* WholeBoss = bSwarmPhase ? this : SwarmOwner.Get())
	{
		WholeBoss->AdoptSummon(Copy);
	}

	// As tough for this level as the one it came from.
	const float BaseHealth = Stats->GetBaseStat(EGrantMoneyStat::MaxHealth);
	Copy->ApplyDifficultyScaling(BaseHealth > 0.0f ? Stats->GetStat(EGrantMoneyStat::MaxHealth) / BaseHealth : 1.0f, GetAttackDamageScale());
	return Copy;
}

void ABossSlimeEnemy::SpawnTelegraph(const FVector& GroundPoint, float Radius, float FuseSeconds, float Damage, float ThrowSpeed, float ThrowUpSpeed, const TSoftObjectPtr<USoundBase>& ImpactSound)
{
	ActiveTelegraph = nullptr;
	UWorld* World = GetWorld();
	if (!World || !TelegraphClass)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGroundTelegraphAttack* Telegraph = World->SpawnActor<AGroundTelegraphAttack>(TelegraphClass, FTransform(GroundPoint), SpawnParams);
	if (!Telegraph)
	{
		return;
	}

	// It goes off when the boss arrives, not by itself.
	Telegraph->Radius = Radius;
	Telegraph->FuseSeconds = FuseSeconds;
	Telegraph->Damage = Damage * GetAttackDamageScale();
	Telegraph->KnockbackSpeed = ThrowSpeed;
	Telegraph->KnockbackUpSpeed = ThrowUpSpeed;
	Telegraph->bKnockbackEnemies = true;
	Telegraph->bDetonateWhenFull = false;
	Telegraph->ImpactSound = ImpactSound;
	Telegraph->Begin(GroundPoint);
	ActiveTelegraph = Telegraph;
}

// ---------------------------------------------------------------------------------------------------------------
// The swarm: the second half of the fight
// ---------------------------------------------------------------------------------------------------------------

void ABossSlimeEnemy::BeginSwarm()
{
	bSwarmPhase = true;
	SpawnMinis();

	SwarmSlicesTotal = GetSwarmSlicesLeft();
	if (SwarmSlicesTotal <= 0)
	{
		// Nothing could be spawned: without a swarm the boss has to come back, or the fight could not end.
		bSwarmPhase = false;
		return;
	}

	SwarmStartHealth = GetHealth()->GetHealth();

	// The bar goes down with each kill, and the one that died already makes the sound.
	HitSound = nullptr;
	UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s is gone; its last %.0f health is now %d mini slimes."), *GetName(), SwarmStartHealth, SwarmSlicesTotal);
}

void ABossSlimeEnemy::SpawnMinis()
{
	if (!MiniClass)
	{
		return;
	}

	// All around the player, wherever they are by now.
	const AActor* Victim = GetTarget();
	const FVector Centre(Victim ? Victim->GetActorLocation().X : SkyLandingPoint.X, Victim ? Victim->GetActorLocation().Y : SkyLandingPoint.Y, SkyLandingPoint.Z);
	const float MiniRadius = GetCapsuleComponent()->GetScaledCapsuleRadius() * GetDefault<ABossSlimeEnemy>(MiniClass)->BodySize / BodySize;
	const bool bHasArena = ResolveArena();
	FRandomStream Random(FMath::Rand());

	for (const FVector& Point : FBossSkyFallMath::PickRainPoints(bHasArena ? GetArena() : FSpawnArena(), Centre, MiniCount, MiniRainRadius, MiniRadius, MiniSpacing, MiniKeepClear, Random))
	{
		const FVector Ground(Point.X, Point.Y, bHasArena ? Point.Z : FindGroundZ(Point, Point.Z));
		if (ABossMiniSlime* Mini = Cast<ABossMiniSlime>(SpawnCopy(MiniClass, Ground)))
		{
			// Some are already part of the way down when the picture comes back, the rest follow.
			Mini->BeginRain(Ground, MiniRainHeight, MiniRainSpreadSeconds * Random.FRandRange(-0.25f, 0.75f), MiniRainFallSeconds);
		}
	}
}

void ABossSlimeEnemy::AdvanceSwarm(float DeltaSeconds)
{
	SwarmClock += DeltaSeconds;

	// The bar is simply what is left of the swarm. Counted rather than added up from kills, so one that leaves the
	// world any other way can never keep the fight from ending.
	const int32 SlicesLeft = GetSwarmSlicesLeft();
	const float Current = GetHealth()->GetHealth();
	if (SlicesLeft <= 0)
	{
		GetHealth()->ApplyDamage(Current + 1.0f);
		return;
	}

	const float Wanted = SwarmStartHealth * SlicesLeft / SwarmSlicesTotal;
	if (Wanted < Current)
	{
		GetHealth()->ApplyDamage(Current - Wanted);
	}
}

int32 ABossSlimeEnemy::GetSwarmSlicesLeft() const
{
	int32 Slices = 0;
	for (const ABossSlimeEnemy* Summon : GetSwarm())
	{
		Slices += Summon->SwarmSlices;
	}
	return Slices;
}

TArray<ABossSlimeEnemy*> ABossSlimeEnemy::GetSwarm() const
{
	TArray<ABossSlimeEnemy*> Living;
	for (const TWeakObjectPtr<ABossSlimeEnemy>& Summon : Swarm)
	{
		if (Summon.IsValid() && !Summon->IsActorBeingDestroyed() && !Summon->IsMelting() && !Summon->GetHealth()->IsDead())
		{
			Living.Add(Summon.Get());
		}
	}
	return Living;
}

void ABossSlimeEnemy::AdoptSummon(ABossSlimeEnemy* Summon)
{
	// Forget the ones that are gone, so the list does not grow for the whole fight.
	Swarm.RemoveAll([](const TWeakObjectPtr<ABossSlimeEnemy>& Entry) { return !Entry.IsValid(); });
	Swarm.Add(Summon);
	Summon->SwarmOwner = this;
}

bool ABossSlimeEnemy::CanSwarmMerge() const
{
	if (SwarmClock < NextMergeTime)
	{
		return false;
	}

	int32 HalfBosses = 0;
	for (const ABossSlimeEnemy* Summon : GetSwarm())
	{
		HalfBosses += Summon->IsA<ABossMiniSlime>() ? 0 : 1;
	}
	return HalfBosses < MaxHalfBosses;
}

void ABossSlimeEnemy::NotifySwarmMerged()
{
	NextMergeTime = SwarmClock + SwarmMergeGapSeconds;
}

bool ABossSlimeEnemy::AllowDashSound()
{
	ABossSlimeEnemy* WholeBoss = SwarmOwner.Get();
	if (!WholeBoss)
	{
		return true;
	}

	// Dozens dash at the same time: only so many of them may be heard.
	constexpr float DashSoundGapSeconds = 0.3f;
	if (WholeBoss->SwarmClock < WholeBoss->NextDashSoundTime)
	{
		return false;
	}
	WholeBoss->NextDashSoundTime = WholeBoss->SwarmClock + DashSoundGapSeconds;
	return true;
}

void ABossSlimeEnemy::MeltSwarm()
{
	constexpr float SwarmMeltSeconds = 0.8f;
	for (ABossSlimeEnemy* Summon : GetSwarm())
	{
		Summon->BeginMelt(Summon->GetActorLocation() - FVector(0.0, 0.0, Summon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), SwarmMeltSeconds);
	}
	Swarm.Reset();
}

void ABossSlimeEnemy::BeginMelt(const FVector& GroundPoint, float Seconds)
{
	if (bMelting)
	{
		return;
	}

	bMelting = true;
	MeltElapsed = 0.0f;
	MeltSeconds = Seconds;
	MeltStart = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	MeltEnd = GroundPoint;
	CancelTelegraph();
	SetLungeGravity(false);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
}

void ABossSlimeEnemy::AdvanceMelt(float DeltaSeconds)
{
	MeltElapsed += DeltaSeconds;
	const float Alpha = MeltSeconds > UE_KINDA_SMALL_NUMBER ? MeltElapsed / MeltSeconds : 1.0f;
	if (Alpha >= 1.0f)
	{
		Destroy();
		return;
	}

	// Comes together first and shrinks mostly at the end, with its feet on the ground all the way.
	const double Together = FMath::SmoothStep(0.0, 1.0, FMath::Min(1.0, Alpha * 1.5));
	SetActorScale3D(FVector(FMath::Max(0.05, 1.0 - FMath::Square(static_cast<double>(Alpha)))));
	SetActorLocation(FMath::Lerp(MeltStart, MeltEnd, Together) + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics);
}

void ABossSlimeEnemy::UpdateFormingGlow()
{
	// A half boss growing out of three mini slimes pulses in the warning colour, so it stands out in the crowd.
	if (bSummoned && IsEmerging())
	{
		constexpr float PulsesPerSecond = 2.5f;
		ApplyTelegraph(0.5f - 0.5f * FMath::Cos(UE_TWO_PI * PulsesPerSecond * GetGameTimeSinceCreation()));
		bFormingGlow = true;
	}
	else if (bFormingGlow)
	{
		ApplyTelegraph(0.0f);
		bFormingGlow = false;
	}
}

void ABossSlimeEnemy::UpdateDetour(float DeltaSeconds)
{
	DetourAge -= DeltaSeconds;
	if (!bSummoned || DetourAge > 0.0f)
	{
		return;
	}

	// Not all in the same frame.
	DetourAge = FMath::FRandRange(0.4f, 0.6f);
	bDetour = false;
	const AActor* Victim = GetTarget();
	FVector Waypoint;
	if (Victim && ResolveArena() && FBossSplitMath::FindWaypoint(GetArena(), GetActorLocation(), Victim->GetActorLocation(), GetCapsuleComponent()->GetScaledCapsuleRadius(), Waypoint))
	{
		bDetour = !Waypoint.Equals(Victim->GetActorLocation(), 1.0);
		DetourPoint = Waypoint;
	}
}

bool ABossSlimeEnemy::CanBeTargeted() const
{
	return !SplitState.IsActive() && !SkyFallState.IsAway() && !bSwarmPhase && !bMelting && Super::CanBeTargeted();
}

bool ABossSlimeEnemy::CanDealContactDamage() const
{
	// Not while recovering from a slam either: the slam has just hurt, and a touch in the same instant would double it.
	return !IsInSpecialMove();
}

FBruteLeapSettings ABossSlimeEnemy::GetSlamSettings() const
{
	FBruteLeapSettings Settings;
	Settings.WindupSeconds = SlamWindupSeconds;
	Settings.RecoverSeconds = SlamRecoverSeconds;
	Settings.CooldownSeconds = SlamCooldownSeconds;
	return Settings;
}

FVector ABossSlimeEnemy::GetRallyPoint() const
{
	return SlamEnd - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

TArray<ABossSlimeFragment*> ABossSlimeEnemy::GetFragments() const
{
	TArray<ABossSlimeFragment*> Living;
	for (const TWeakObjectPtr<ABossSlimeFragment>& Fragment : Fragments)
	{
		if (Fragment.IsValid() && !Fragment->IsActorBeingDestroyed())
		{
			Living.Add(Fragment.Get());
		}
	}
	return Living;
}

void ABossSlimeEnemy::ReadySlam()
{
	if (SlamState.IsIdle())
	{
		SlamState.Reset();
	}
}

void ABossSlimeEnemy::AdvanceSlam(float DeltaSeconds)
{
	if (SplitState.IsActive())
	{
		AdvanceSplit(DeltaSeconds);
		return;
	}

	if (!IsValid(GetTarget()) && !AcquireTarget() && SlamState.IsIdle())
	{
		return;
	}

	if (SlamState.Phase == EBruteLeapPhase::Windup || SlamState.IsAirborne())
	{
		SlamLandingPoint = ChaseLanding(SlamLandingPoint, SlamChaseSpeed, GetBodyGap(SlamStandOff), GetCapsuleComponent()->GetScaledCapsuleRadius(), DeltaSeconds);
		SlamEnd = FollowLanding(SlamEnd, SlamLandingPoint, GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), DeltaSeconds);
		if (AGroundTelegraphAttack* Circle = ActiveTelegraph.Get())
		{
			Circle->MoveTo(SlamLandingPoint);
		}
	}

	// Only from the ground and between lunge combos, and only looked up when a slam could start this frame.
	const FBruteLeapSettings Settings = GetSlamSettings();
	const bool bBetweenLunges = LungeState.Phase == EBossLungePhase::Idle || LungeState.Phase == EBossLungePhase::Cooldown;
	bool bWantsSlam = false;
	FVector LandingGroundPoint = FVector::ZeroVector;
	if (bCanSlam && SlamState.IsIdle() && SlamState.CooldownRemaining <= DeltaSeconds && bBetweenLunges && !IsClimbing() && !GetCharacterMovement()->IsFalling())
	{
		bWantsSlam = PlanLeapLanding(SlamMinRange, SlamMaxRange, SlamStandOff, LandingGroundPoint);
	}

	switch (SlamState.Advance(Settings, DeltaSeconds, bWantsSlam))
	{
	case EBruteLeapEvent::WindupStarted:
		BeginSlamWindup(LandingGroundPoint);
		break;

	case EBruteLeapEvent::Launched:
		// Flying mode: no gravity and no walking while the arc is set by hand below.
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		GrantMoneyAudio::PlayAtLocation(this, LungeSound, GetActorLocation());
		break;

	case EBruteLeapEvent::Landed:
		LandSlam();
		return;

	default:
		break;
	}

	if (SlamState.Phase == EBruteLeapPhase::Windup)
	{
		ApplyTelegraph(SlamState.GetWindupAlpha(Settings));
	}
	else if (SlamState.IsAirborne())
	{
		// No sweep: the arc goes over the crowd and any props between the two points.
		SetActorLocation(FLeapMath::ComputeArcPosition(SlamStart, SlamEnd, SlamApexHeight, SlamState.GetAirAlpha()), false, nullptr, ETeleportType::TeleportPhysics);
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
	}
}

void ABossSlimeEnemy::BeginSlamWindup(const FVector& LandingGroundPoint)
{
	SlamStart = GetActorLocation();
	SlamLandingPoint = LandingGroundPoint;
	SlamEnd = LandingGroundPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	SlamState.AirSeconds = FLeapMath::ComputeAirSeconds(static_cast<float>(FVector::Dist2D(SlamStart, SlamEnd)), SlamLeapSpeed, SlamMinAirSeconds, SlamMaxAirSeconds);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector(0.0, 0.0, Movement->Velocity.Z);
	const FVector Facing = SlamEnd - SlamStart;
	if (!Facing.IsNearlyZero(1.0))
	{
		SetActorRotation(FRotator(0.0, Facing.Rotation().Yaw, 0.0));
	}

	// Full exactly as the boss arrives; LandSlam sets it off.
	SpawnTelegraph(LandingGroundPoint, SlamRadius, SlamWindupSeconds + SlamState.AirSeconds, SlamDamage, SlamKnockbackSpeed, SlamKnockbackUpSpeed, SlamSound);

	GrantMoneyAudio::PlayAtLocation(this, LungeWindupSound, GetActorLocation());
	UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s winds up a slam %.0f cm away (%.2f s in the air)."), *GetName(), FVector::Dist2D(SlamStart, SlamEnd), SlamState.AirSeconds);
}

void ABossSlimeEnemy::LandSlam()
{
	SlamEnd = SlamLandingPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	SetActorLocation(SlamEnd, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	ApplyTelegraph(0.0f);

	// Before the pieces exist, so the slam does not throw them.
	if (AGroundTelegraphAttack* Telegraph = ActiveTelegraph.Get())
	{
		const int32 Affected = Telegraph->Detonate();
		UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s slams down and throws %d target(s)."), *GetName(), Affected);
	}
	ActiveTelegraph = nullptr;

	BeginSplit();
}

void ABossSlimeEnemy::BeginSplit()
{
	UWorld* World = GetWorld();
	if (!World || !FragmentClass || FragmentCount <= 0)
	{
		return;
	}

	// The pieces copy the mesh, so it must not be caught in the middle of a squish.
	RestoreRestPose();

	const bool bHasArena = ResolveArena();
	const float BossRadius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float PieceRadius = BossRadius * FragmentScale;
	const TArray<FVector> Points = FBossSplitMath::ComputeScatterPoints(bHasArena ? GetArena() : FSpawnArena(), GetRallyPoint(),
		static_cast<float>(GetActorRotation().Yaw) + 45.0f, FragmentCount, ScatterDistance, PieceRadius + LungeBoundsPadding);

	Fragments.Reset();
	for (const FVector& Point : Points)
	{
		const FTransform SpawnTransform(FRotator(0.0, (Point - GetRallyPoint()).Rotation().Yaw, 0.0), SlamEnd);
		ABossSlimeFragment* Piece = World->SpawnActorDeferred<ABossSlimeFragment>(FragmentClass, SpawnTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Piece)
		{
			continue;
		}

		Piece->InitFromBoss(this, PlaceholderMesh, BossRadius, FragmentScale, FragmentDamage * GetAttackDamageScale());
		Piece->FinishSpawning(SpawnTransform);
		Piece->SetTargetOverride(GetTarget());
		if (bHasArena)
		{
			Piece->SetArenaOverride(GetArena());
		}

		// Without a map to ask, the ground is looked up under each spot.
		const double GroundZ = bHasArena ? Point.Z : FindGroundZ(Point, Point.Z);
		Piece->BeginScatter(SlamEnd, FVector(Point.X, Point.Y, GroundZ + PieceRadius), ScatterApexHeight, ScatterSeconds);
		Fragments.Add(Piece);
	}

	if (Fragments.IsEmpty())
	{
		return;
	}

	// The boss waits at the landing spot, out of sight and out of the way, and keeps the health bar.
	SplitState.Begin();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
	UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s splits into %d pieces."), *GetName(), Fragments.Num());
}

void ABossSlimeEnemy::AdvanceSplit(float DeltaSeconds)
{
	FBossSplitSettings Settings;
	Settings.ScatterSeconds = ScatterSeconds;
	Settings.LandedPauseSeconds = FragmentPauseSeconds;
	Settings.MaxCrawlSeconds = MaxCrawlSeconds;

	// Checked afresh every time: a piece that was back can be knocked away again.
	bool bAllGathered = true;
	const TArray<ABossSlimeFragment*> Pieces = GetFragments();
	for (const ABossSlimeFragment* Piece : Pieces)
	{
		bAllGathered &= FBossSplitMath::IsGathered(GetRallyPoint(), Piece->GetFeetLocation(), FragmentMergeDistance, FragmentMergeHeight);
	}

	switch (SplitState.Advance(Settings, DeltaSeconds, bAllGathered))
	{
	case EBossSplitEvent::CrawlStarted:
		for (ABossSlimeFragment* Piece : Pieces)
		{
			Piece->BeginCrawl(GetRallyPoint());
		}
		break;

	case EBossSplitEvent::Regrouped:
		UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s re-forms (%s)."), *GetName(), bAllGathered ? TEXT("all pieces are back") : TEXT("out of time"));
		Reform();
		break;

	default:
		break;
	}
}

void ABossSlimeEnemy::Reform()
{
	for (ABossSlimeFragment* Piece : GetFragments())
	{
		Piece->BeginAbsorb(GetRallyPoint(), ReformSeconds);
	}

	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);

	// The same rise out of the ground as when it spawned, from about the size of the pile of pieces. The boss
	// does nothing until it is done; then the slam's recovery runs.
	Emergence->Duration = ReformSeconds;
	Emergence->FlattenedScale = ReformStartScale;
	BeginEmergence();
}

void ABossSlimeEnemy::DestroyFragments()
{
	for (ABossSlimeFragment* Piece : GetFragments())
	{
		Piece->Destroy();
	}
	Fragments.Reset();
}

void ABossSlimeEnemy::CancelTelegraph()
{
	if (AGroundTelegraphAttack* Telegraph = ActiveTelegraph.Get())
	{
		Telegraph->Cancel();
	}
	ActiveTelegraph = nullptr;
}

void ABossSlimeEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// However the boss leaves the world, nothing of it stays behind, and the lights come back on.
	EndSkyFall();
	DestroyFragments();
	CancelTelegraph();
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		MeltSwarm();
	}
	Super::EndPlay(EndPlayReason);
}

bool ABossSlimeEnemy::PlanLunge(const FBossLungeSettings& Settings, FVector& OutDirection, float& OutSafeDistance)
{
	if (!ResolveArena())
	{
		return false;
	}

	const FVector Offset = GetFlatOffsetToTarget();
	FVector Direction = Offset;
	if (!Direction.Normalize())
	{
		return false;
	}

	// ComboIndex is 0 for the first dash (planned from Idle) and already counted up for the dashes after it.
	const float LeadStrength = LungeState.ComboIndex == 0 ? FirstDashLeadStrength : LungeLeadStrength;

	if (LeadStrength > UE_KINDA_SMALL_NUMBER)
	{
		const FVector TargetVelocity = GetTargetVelocity();
		if (!TargetVelocity.IsNearlyZero())
		{
			// Lead by how long the target keeps moving before this dash actually launches: the windup (or the
			// shorter combo windup for dash 2+) that is just about to start.
			const float DelaySeconds = LungeState.GetWindupSeconds(Settings);
			FVector LeadDirection;
			if (FBossLungeMath::ComputeInterceptDirection(Offset, TargetVelocity, LungeSpeed, DelaySeconds, LeadDirection))
			{
				// Blend rather than use the full lead outright, so a lower LungeLeadStrength still leaves a
				// window to juke during the telegraph instead of making the dash unavoidable.
				const FVector Blended = FMath::Lerp(Direction, LeadDirection, FMath::Clamp(LeadStrength, 0.0f, 1.0f));
				FVector Normalized = Blended;
				if (Normalized.Normalize())
				{
					Direction = Normalized;
				}
			}
		}
	}

	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius() + LungeBoundsPadding;
	OutDirection = Direction;
	OutSafeDistance = FBossLungeMath::ComputeSafeDistance(GetArena(), GetActorLocation(), Direction, LungeSpeed * LungeDurationSeconds, Radius);
	return true;
}

void ABossSlimeEnemy::BeginDashWindup(const FVector& Direction, float SafeDistance, const FBossLungeSettings& Settings)
{
	LungeDirection = Direction;
	LungeState.DurationLimit = FBossLungeMath::ComputeSafeDuration(SafeDistance, Settings.Speed, Settings.DurationSeconds);
	SetActorRotation(FRotator(0.0, LungeDirection.Rotation().Yaw, 0.0));

	// Plant its feet so the telegraph is a real pause, not a slide carried over from the previous dash.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector(0.0, 0.0, Movement->Velocity.Z);
}

void ABossSlimeEnemy::AdvanceLunge(float DeltaSeconds)
{
	if (!IsValid(GetTarget()) && !AcquireTarget())
	{
		LungeState.Reset();
		ApplyTelegraph(0.0f);
		SetLungeGravity(false);
		return;
	}

	const FBossLungeSettings Settings = GetLungeSettings();

	bool bReadyToLunge = false;
	FVector PlannedDirection = FVector::ForwardVector;
	float PlannedSafeDistance = 0.0f;
	// A combo starts from the ground: not while the boss is on a wall or in the air, where the windup
	// would hang it in place and the dash would start from the wrong height.
	const bool bGrounded = !IsClimbing() && !GetCharacterMovement()->IsFalling();
	if (bGrounded && LungeState.Phase == EBossLungePhase::Idle && GetFlatOffsetToTarget().Size() <= Settings.TriggerRange)
	{
		// A lunge that could not go anywhere useful (map edge in the way) is never started, so there is no empty windup.
		bReadyToLunge = PlanLunge(Settings, PlannedDirection, PlannedSafeDistance) && PlannedSafeDistance >= MinLungeDistance;
	}

	switch (LungeState.Advance(Settings, DeltaSeconds, bReadyToLunge))
	{
	case EBossLungeEvent::WindupStarted:
		BeginDashWindup(PlannedDirection, PlannedSafeDistance, Settings);
		GrantMoneyAudio::PlayAtLocation(this, LungeWindupSound, GetActorLocation());
		UE_CLOG(!bSummoned, LogTemp, Log, TEXT("BossSlimeEnemy: %s winds up a lunge combo of %d (%.1f s, safe distance %.0f cm)."), *GetName(), Settings.ComboCount, Settings.WindupSeconds, PlannedSafeDistance);
		break;

	case EBossLungeEvent::ComboWindupStarted:
	{
		// Re-aim at where the target is now. No room (or no direction) ends the combo.
		if (PlanLunge(Settings, PlannedDirection, PlannedSafeDistance) && PlannedSafeDistance >= MinLungeDistance)
		{
			BeginDashWindup(PlannedDirection, PlannedSafeDistance, Settings);
			GrantMoneyAudio::PlayAtLocation(this, LungeWindupSound, GetActorLocation());
			UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s re-aims for dash %d of %d."), *GetName(), LungeState.ComboIndex + 1, Settings.ComboCount);
		}
		else
		{
			LungeState.AbortCombo();
			ApplyTelegraph(0.0f);
			UE_LOG(LogTemp, Log, TEXT("BossSlimeEnemy: %s ends its combo early: no room for the next dash."), *GetName());
		}
		break;
	}

	case EBossLungeEvent::LungeStarted:
		if (AllowDashSound())
		{
			GrantMoneyAudio::PlayAtLocation(this, LungeSound, GetActorLocation());
		}
		UE_CLOG(!bSummoned, LogTemp, Log, TEXT("BossSlimeEnemy: %s lunges for %.2f s at %.0f cm/s."), *GetName(), LungeState.ActiveLungeDuration, Settings.Speed);
		break;

	case EBossLungeEvent::LungeEnded:
		ApplyTelegraph(0.0f);
		break;

	default:
		break;
	}

	if (LungeState.IsWindingUp())
	{
		ApplyTelegraph(LungeState.GetWindupAlpha(Settings));

#if ENABLE_DRAW_DEBUG
		const float PathLength = Settings.Speed * FMath::Min(Settings.DurationSeconds, LungeState.DurationLimit >= 0.0f ? LungeState.DurationLimit : Settings.DurationSeconds);
		const FVector PathStart = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.0);
		DrawDebugLine(GetWorld(), PathStart, PathStart + LungeDirection * PathLength, FColor::Red, false, -1.0f, 0, 14.0f);
#endif
	}
	else if (LungeState.IsLunging())
	{
		ApplyTelegraph(1.0f);

		// Set directly rather than ramped through acceleration, so the charge starts at full speed. Flat
		// and never upward: a dash that leaves the ground is driven straight back down (SCRUM-X2 terrain
		// and the climbing from SCRUM-29 used to send it up an obstacle's face and into the air).
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		Movement->Velocity = FBossLungeMath::ComputeLungeVelocity(LungeDirection, Settings.Speed, Movement->Velocity.Z, Movement->IsFalling(), LungeFallSpeed);
	}

	SetLungeGravity(LungeState.IsLunging());
}

bool ABossSlimeEnemy::CanClimbNow() const
{
	return !IsInSpecialMove() && LungeState.Phase != EBossLungePhase::Windup && LungeState.Phase != EBossLungePhase::Lunging;
}

void ABossSlimeEnemy::SetLungeGravity(bool bHeavy)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bHeavy && !bLungeGravityApplied)
	{
		GravityScaleBeforeLunge = Movement->GravityScale;
		Movement->GravityScale = GravityScaleBeforeLunge * FMath::Max(1.0f, LungeGravityScale);
		bLungeGravityApplied = true;
	}
	else if (!bHeavy && bLungeGravityApplied)
	{
		Movement->GravityScale = GravityScaleBeforeLunge;
		bLungeGravityApplied = false;
	}
}

FVector ABossSlimeEnemy::GetMoveDirection() const
{
	if (IsInSpecialMove())
	{
		return FVector::ZeroVector;
	}

	switch (LungeState.Phase)
	{
	case EBossLungePhase::Windup:
		return FVector::ZeroVector;
	case EBossLungePhase::Lunging:
		return LungeDirection;
	default:
		if (bDetour)
		{
			return FVector(DetourPoint.X - GetActorLocation().X, DetourPoint.Y - GetActorLocation().Y, 0.0).GetSafeNormal();
		}
		return Super::GetMoveDirection();
	}
}

float ABossSlimeEnemy::GetDesiredMoveSpeed() const
{
	if (IsInSpecialMove())
	{
		return 0.0f;
	}

	switch (LungeState.Phase)
	{
	case EBossLungePhase::Windup:
		return 0.0f;
	case EBossLungePhase::Lunging:
		return LungeSpeed;
	default:
		return Super::GetDesiredMoveSpeed();
	}
}

void ABossSlimeEnemy::HandleDeath(AActor* Killer)
{
	LungeState.Reset();
	SlamState.Reset();
	SplitState.Reset();
	EndSkyFall();
	DestroyFragments();
	MeltSwarm();
	CancelTelegraph();
	ApplyTelegraph(0.0f);
	SetLungeGravity(false);
	Super::HandleDeath(Killer);
}

bool ABossSlimeEnemy::GetSquishOverride(float& OutSwing) const
{
	if (SlamState.Phase == EBruteLeapPhase::Windup)
	{
		OutSwing = -WindupSquash * SlamState.GetWindupAlpha(GetSlamSettings());
		return true;
	}

	if (SlamState.IsAirborne())
	{
		OutSwing = LungeStretch;
		return true;
	}

	switch (LungeState.Phase)
	{
	case EBossLungePhase::Windup:
		// Sinks lower the closer the dash gets.
		OutSwing = -WindupSquash * LungeState.GetWindupAlpha(GetLungeSettings());
		return true;
	case EBossLungePhase::Lunging:
		OutSwing = LungeStretch;
		return true;
	default:
		return false;
	}
}

void ABossSlimeEnemy::ApplyTelegraph(float WindupAlpha)
{
	const float Alpha = FMath::Clamp(WindupAlpha, 0.0f, 1.0f);

	// The body shape during the windup and the charge comes from GetSquishOverride, so only the colour is set here.
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(ColorParameterName, FMath::Lerp(BodyColor, TelegraphColor, Alpha));
	}
}
