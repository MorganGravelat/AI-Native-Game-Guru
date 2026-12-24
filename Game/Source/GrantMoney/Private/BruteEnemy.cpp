// Fill out your copyright notice in the Description page of Project Settings.

#include "BruteEnemy.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "ContactDamageComponent.h"
#include "EnemyEmergenceComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyAudio.h"
#include "GroundTelegraphAttack.h"
#include "HealthComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "StatsComponent.h"
#include "SteppedAnimInstance.h"

namespace
{
	constexpr float BruteCapsuleRadius = 60.0f;
	constexpr float BruteCapsuleHalfHeight = 70.0f;
	constexpr float BruteMaxHealth = 150.0f;
	constexpr float BruteContactDamage = 15.0f;
	constexpr float BruteAttackInterval = 1.2f;

	template <typename AssetType>
	AssetType* FindOgreAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<AssetType> Finder(Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}
}

ABruteEnemy::ABruteEnemy()
{
	MoveSpeed = 130.0f;
	StopDistance = 110.0f;
	SlowdownDistance = 60.0f;
	bDropsXpOrb = true;
	XpOrbValue = 25.0f;

	// Heavy: player attacks shove it less than half as far as a slime (and not at all mid-leap, see ApplyKnockback).
	KnockbackScale = 0.4f;

	// It can be killed at the top of its leap; the orb should not stay up there.
	bDropPickupsOnGround = true;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, BruteMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, BruteContactDamage);
	Stats->SetBaseStat(EGrantMoneyStat::AttackInterval, BruteAttackInterval);
	ContactDamage->Reach = 50.0f;

	GetCapsuleComponent()->InitCapsuleSize(BruteCapsuleRadius, BruteCapsuleHalfHeight);
	Emergence->Duration = 1.0f;

	VisualRoot = EnemyPlaceholder::AddVisualRoot(this, RootComponent, BruteCapsuleHalfHeight);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetupAttachment(VisualRoot);
	// The model faces +Y, like the Mannequin. It is 200 cm tall; the capsule is the Brute's as before.
	Body->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0.0, -90.0, 0.0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->SetSkeletalMesh(FindOgreAsset<USkeletalMesh>(TEXT("/Game/Characters/Ogre/SK_Ogre.SK_Ogre")));

	IdleAnimation = FindOgreAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Ogre/Animations/A_Ogre_Idle.A_Ogre_Idle"));
	WalkAnimation = FindOgreAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Ogre/Animations/A_Ogre_Walk.A_Ogre_Walk"));
	RunAnimation = FindOgreAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Ogre/Animations/A_Ogre_Run.A_Ogre_Run"));
	SlamAnimation = FindOgreAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Ogre/Animations/A_Ogre_BodySlam.A_Ogre_BodySlam"));
	SlamEffect = FindOgreAsset<UNiagaraSystem>(TEXT("/Game/Effects/NS_OgreSlam.NS_OgreSlam"));

	TelegraphClass = AGroundTelegraphAttack::StaticClass();
}

void ABruteEnemy::BeginPlay()
{
	Super::BeginPlay();

	BodyMaterial = GetMesh()->GetSkeletalMeshAsset() ? GetMesh()->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TEXT("GlowColor"), WindupGlowColor);
	}

	LeapState.Reset(FirstLeapDelaySeconds);
	Play(IdleAnimation, true, 1.0f, false);
}

FBruteLeapSettings ABruteEnemy::GetLeapSettings() const
{
	FBruteLeapSettings Settings;
	Settings.WindupSeconds = LeapWindupSeconds;
	Settings.RecoverSeconds = LeapRecoverSeconds;
	Settings.CooldownSeconds = LeapCooldownSeconds;
	return Settings;
}

void ABruteEnemy::Tick(float DeltaTime)
{
	if (IsEmerging())
	{
		bWasEmerging = true;
	}
	else if (!GetHealth()->IsDead())
	{
		if (bWasEmerging)
		{
			bWasEmerging = false;
			LeapState.Reset(FirstLeapDelaySeconds);
		}

		AdvanceLeap(DeltaTime);
	}

	Super::Tick(DeltaTime);

	if (!GetHealth()->IsDead() && !IsActorBeingDestroyed() && LeapState.IsIdle())
	{
		UpdateWalkAnimation();
	}
}

void ABruteEnemy::Play(UAnimSequenceBase* Animation, bool bLoop, float PlayRate, bool bAttack)
{
	if (Animation != PlayingAnimation || bAttack)
	{
		PlayingAnimation = Animation;
		USteppedAnimInstance::Play(GetMesh(), Animation, bLoop, PlayRate, bAttack);
	}
	else
	{
		GetMesh()->SetPlayRate(PlayRate);
	}
}

void ABruteEnemy::UpdateWalkAnimation()
{
	const float Speed = static_cast<float>(GetVelocity().Size2D());
	if (Speed <= 15.0f)
	{
		Play(IdleAnimation, true, 1.0f, false);
	}
	else if (Speed > RunAboveSpeed)
	{
		Play(RunAnimation, true, FMath::Clamp(Speed / RunAnimationSpeed, 0.5f, 2.0f), false);
	}
	else
	{
		Play(WalkAnimation, true, FMath::Clamp(Speed / WalkAnimationSpeed, 0.5f, 2.0f), false);
	}
}

void ABruteEnemy::PlaySlamPart(float StartSeconds, float PartSeconds, float PhaseSeconds)
{
	if (!SlamAnimation)
	{
		return;
	}

	// The part of the animation is stretched or squeezed to last exactly as long as the phase does.
	const float Rate = PhaseSeconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(PartSeconds / PhaseSeconds, 0.1f, 10.0f) : 10.0f;
	if (PlayingAnimation != SlamAnimation)
	{
		Play(SlamAnimation, false, Rate, true);
	}
	else
	{
		GetMesh()->SetPlayRate(Rate);
	}

	if (USteppedAnimInstance* Instance = Cast<USteppedAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		Instance->ShowPoseAt(StartSeconds);
	}
}

bool ABruteEnemy::CanSink() const
{
	return LeapState.IsIdle() && Super::CanSink();
}

bool ABruteEnemy::ApplyKnockback(FVector LaunchVelocity)
{
	return LeapState.IsIdle() && Super::ApplyKnockback(LaunchVelocity);
}

void ABruteEnemy::BeginWindup(const FVector& LandingGroundPoint)
{
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	LeapStart = GetActorLocation();
	LandingPoint = LandingGroundPoint;
	LeapEnd = LandingGroundPoint + FVector(0.0, 0.0, HalfHeight);
	LeapState.AirSeconds = FLeapMath::ComputeAirSeconds(static_cast<float>(FVector::Dist2D(LeapStart, LeapEnd)), LeapHorizontalSpeed, LeapMinAirSeconds, LeapMaxAirSeconds);

	// Plant its feet and face the landing spot.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector(0.0, 0.0, Movement->Velocity.Z);
	const FVector Facing = LeapEnd - LeapStart;
	if (!Facing.IsNearlyZero(1.0))
	{
		SetActorRotation(FRotator(0.0, Facing.Rotation().Yaw, 0.0));
	}

	// The landing circle fills over the windup plus the flight, so it is full exactly as the brute arrives.
	// It does not go off by itself: Land() sets it off, so the slam can never happen without the brute.
	UWorld* World = GetWorld();
	if (World && TelegraphClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AGroundTelegraphAttack* Telegraph = World->SpawnActor<AGroundTelegraphAttack>(TelegraphClass, FTransform(LandingGroundPoint), SpawnParams))
		{
			Telegraph->Radius = SlamRadius;
			Telegraph->FuseSeconds = LeapWindupSeconds + LeapState.AirSeconds;
			Telegraph->Damage = SlamDamage * GetAttackDamageScale();
			Telegraph->KnockbackSpeed = SlamKnockbackSpeed;
			Telegraph->KnockbackUpSpeed = SlamKnockbackUpSpeed;
			Telegraph->bKnockbackIgnoresDash = !bSlamDodgeableByDash;
			Telegraph->bKnockbackEnemies = bSlamKnocksBackEnemies;
			Telegraph->bDetonateWhenFull = false;
			Telegraph->ImpactSound = SlamSound;
			Telegraph->Begin(LandingGroundPoint);
			ActiveTelegraph = Telegraph;
		}
	}

	PlayingAnimation = nullptr;
	PlaySlamPart(0.0f, SlamTakeoffSeconds, LeapWindupSeconds);

	GrantMoneyAudio::PlayAtLocation(this, LeapWindupSound, GetActorLocation());
	UE_LOG(LogTemp, Log, TEXT("BruteEnemy: %s winds up a leap of %.0f cm (%.2f s in the air)."), *GetName(), FVector::Dist2D(LeapStart, LeapEnd), LeapState.AirSeconds);
}

void ABruteEnemy::ChaseTarget(float DeltaSeconds)
{
	LandingPoint = ChaseLanding(LandingPoint, SlamChaseSpeed, GetBodyGap(LeapStandOff), GetCapsuleComponent()->GetScaledCapsuleRadius(), DeltaSeconds);
	LeapEnd = FollowLanding(LeapEnd, LandingPoint, GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), DeltaSeconds);
	if (AGroundTelegraphAttack* Telegraph = ActiveTelegraph.Get())
	{
		Telegraph->MoveTo(LandingPoint);
	}

	const FVector Facing = LeapEnd - GetActorLocation();
	if (LeapState.Phase == EBruteLeapPhase::Windup && !Facing.IsNearlyZero(1.0))
	{
		SetActorRotation(FRotator(0.0, Facing.Rotation().Yaw, 0.0));
	}
}

void ABruteEnemy::Land()
{
	LeapEnd = LandingPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	SetActorLocation(LeapEnd, false, nullptr, ETeleportType::TeleportPhysics);

	// Back to ordinary movement; falling first so it settles onto whatever is really under it.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector::ZeroVector;
	Movement->SetMovementMode(MOVE_Falling);

	if (AGroundTelegraphAttack* Telegraph = ActiveTelegraph.Get())
	{
		const int32 Affected = Telegraph->Detonate();
		UE_LOG(LogTemp, Log, TEXT("BruteEnemy: %s slams down and throws %d target(s)."), *GetName(), Affected);
	}

	ActiveTelegraph = nullptr;

	// Dust and stones where he hit, on the ground.
	if (SlamEffect)
	{
		++SlamEffectsPlayed;
		LastSlamEffectLocation = LandingPoint;
		LastSlamEffect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SlamEffect, LandingPoint, FRotator::ZeroRotator, FVector(SlamEffectScale));
	}
}

void ABruteEnemy::AdvanceLeap(float DeltaSeconds)
{
	if (!IsValid(GetTarget()) && !AcquireTarget() && LeapState.IsIdle())
	{
		return;
	}

	const FBruteLeapSettings Settings = GetLeapSettings();
	if (LeapState.Phase == EBruteLeapPhase::Windup || LeapState.IsAirborne())
	{
		ChaseTarget(DeltaSeconds);
	}

	// Only look for a landing spot when a leap could actually start this frame.
	bool bWantsLeap = false;
	FVector LandingGroundPoint = FVector::ZeroVector;
	if (LeapState.IsIdle() && LeapState.CooldownRemaining <= DeltaSeconds && !IsClimbing())
	{
		bWantsLeap = PlanLeapLanding(LeapMinRange, LeapMaxRange, LeapStandOff, LandingGroundPoint);
	}

	switch (LeapState.Advance(Settings, DeltaSeconds, bWantsLeap))
	{
	case EBruteLeapEvent::WindupStarted:
		BeginWindup(LandingGroundPoint);
		break;

	case EBruteLeapEvent::Launched:
		// Flying mode: no gravity and no walking while the arc is set by hand below.
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		GrantMoneyAudio::PlayAtLocation(this, LeapSound, GetActorLocation());
		PlaySlamPart(SlamTakeoffSeconds, SlamImpactSeconds - SlamTakeoffSeconds, LeapState.AirSeconds);
		break;

	case EBruteLeapEvent::Landed:
		Land();
		PlaySlamPart(SlamImpactSeconds, SlamAnimation ? SlamAnimation->GetPlayLength() - SlamImpactSeconds : 0.0f, LeapRecoverSeconds);
		break;

	default:
		break;
	}

	ApplyGlow(LeapState.Phase == EBruteLeapPhase::Windup ? LeapState.GetWindupAlpha(Settings) : 0.0f);

	if (LeapState.IsAirborne())
	{
		// No sweep: the arc goes over the crowd and any props between the two points.
		SetActorLocation(FLeapMath::ComputeArcPosition(LeapStart, LeapEnd, LeapApexHeight, LeapState.GetAirAlpha()), false, nullptr, ETeleportType::TeleportPhysics);
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
	}
}

FVector ABruteEnemy::GetMoveDirection() const
{
	return LeapState.IsIdle() ? Super::GetMoveDirection() : FVector::ZeroVector;
}

float ABruteEnemy::GetDesiredMoveSpeed() const
{
	return LeapState.IsIdle() ? Super::GetDesiredMoveSpeed() : 0.0f;
}

bool ABruteEnemy::CanDealContactDamage() const
{
	return LeapState.Phase == EBruteLeapPhase::Idle || LeapState.Phase == EBruteLeapPhase::Recover;
}

void ABruteEnemy::HandleDeath(AActor* Killer)
{
	LeapState.Reset();
	ApplyGlow(0.0f);

	// A brute killed in the windup or in the air never lands, so its circle goes with it.
	if (AGroundTelegraphAttack* Telegraph = ActiveTelegraph.Get())
	{
		Telegraph->Cancel();
	}
	ActiveTelegraph = nullptr;

	Super::HandleDeath(Killer);
}

void ABruteEnemy::ApplyGlow(float Alpha)
{
	if (BodyMaterial)
	{
		BodyMaterial->SetScalarParameterValue(TEXT("Glow"), WindupGlow * FMath::Clamp(Alpha, 0.0f, 1.0f));
	}
}
