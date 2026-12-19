// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemyBase.h"

#include "CombatEventsSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "ContactDamageComponent.h"
#include "EnemyEmergenceComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GrantMoneyAudio.h"
#include "HAL/IConsoleManager.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "RunController.h"
#include "RunUiPolicy.h"
#include "StatsComponent.h"
#include "TileMapRenderer.h"
#include "XpOrbPickup.h"

namespace
{
	// Designers can override these per enemy on the Stats component.
	constexpr float DefaultEnemyMaxHealth = 30.0f;
	constexpr float DefaultEnemyContactDamage = 10.0f;
	constexpr float DefaultEnemyAttackInterval = 1.0f; // seconds between hits

	// Climbing (SCRUM-29). How far ahead of the capsule an obstacle counts as blocking the way, in cm.
	constexpr float ClimbProbeDistance = 10.0f;
	// The probe capsule is this much smaller than the real one (cm), so the floor under the enemy and a
	// wall it is already pressed against are not reported as starting inside the probe.
	constexpr float ClimbProbeShrink = 2.0f;
	// The obstacle must face the movement at least this squarely (cosine; 0.5 = within 60 degrees).
	constexpr float ClimbMinFacingDot = 0.5f;
	// Normals pointing further down than this are overhangs/ceilings, which are not climbed.
	constexpr float ClimbMinNormalZ = -0.1f;
	// While climbing, this much of the input pushes into the obstacle to stay against it; the rest is up.
	constexpr float ClimbPushIntoWall = 0.25f;

	// How far above and below a point the floor is looked for when there is no map to ask (cm).
	constexpr double GroundTraceUp = 100.0;
	constexpr double GroundTraceDown = 5000.0;

	// The floor under Location, by a downward trace against static level geometry. False if nothing is there.
	bool TraceGroundZ(const UWorld* World, const AActor* Ignored, const FVector& Location, double& OutGroundZ)
	{
		if (!World)
		{
			return false;
		}

		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(EnemyGroundTrace), false, Ignored);
		FHitResult Hit;
		if (!World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0, 0.0, GroundTraceUp), Location - FVector(0.0, 0.0, GroundTraceDown),
			FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams))
		{
			return false;
		}

		OutGroundZ = Hit.ImpactPoint.Z;
		return true;
	}

#if !UE_BUILD_SHIPPING
	// Dev-only way to hurt enemies before weapons exist: "GrantMoney.DamageEnemies 10" in the PIE console.
	// Goes through UGameplayStatics::ApplyDamage, the same path weapons will use.
	FAutoConsoleCommandWithWorldAndArgs GDamageEnemiesCommand(
		TEXT("GrantMoney.DamageEnemies"),
		TEXT("Dev only. Damages every enemy in the world. Usage: GrantMoney.DamageEnemies [Amount=10]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World)
			{
				return;
			}

			const float Amount = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 10.0f;

			// Collect first: an enemy killed here may be destroyed while iterating.
			TArray<AEnemyBase*> Enemies;
			for (TActorIterator<AEnemyBase> It(World); It; ++It)
			{
				Enemies.Add(*It);
			}

			for (AEnemyBase* Enemy : Enemies)
			{
				UGameplayStatics::ApplyDamage(Enemy, Amount, nullptr, nullptr, UDamageType::StaticClass());
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.DamageEnemies: applied %.1f damage to %d enemies."), Amount, Enemies.Num());
		}));
#endif
}

const FName AEnemyBase::NoClimbTag(TEXT("GrantMoney.NoEnemyClimb"));

AEnemyBase::AEnemyBase()
{
	PrimaryActorTick.bCanEverTick = true;

	// Placed enemies would otherwise get an AAIController automatically and spawned ones would not.
	// Enemies are driven directly, so both are controller-less and behave the same.
	AutoPossessAI = EAutoPossessAI::Disabled;

	// Face the direction of travel; no controller exists to supply a rotation.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;

	// With no controller, character movement would otherwise not run at all.
	Movement->bRunPhysicsWithNoController = true;

	// ACharacter's own constructor sets this to No (so players cannot casually stand on each other's
	// heads), which would otherwise stop an enemy that has climbed onto another from standing on top of
	// it (SCRUM-29). Enemies specifically want to pile up, so it is turned back on here.
	GetCapsuleComponent()->CanCharacterStepUpOn = ECB_Yes;

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, DefaultEnemyMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, DefaultEnemyContactDamage);
	Stats->SetBaseStat(EGrantMoneyStat::AttackInterval, DefaultEnemyAttackInterval);
	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));
	ContactDamage = CreateDefaultSubobject<UContactDamageComponent>(TEXT("ContactDamage"));
	Emergence = CreateDefaultSubobject<UEnemyEmergenceComponent>(TEXT("Emergence"));

	XpOrbClass = AXpOrbPickup::StaticClass();
}

void AEnemyBase::BeginEmergence()
{
	if (bIsEmerging || Health->IsDead() || IsActorBeingDestroyed())
	{
		return;
	}

	bIsEmerging = true;
	Emergence->OnFinished.AddUniqueDynamic(this, &AEnemyBase::HandleEmergenceFinished);
	Emergence->Begin(GetEmergenceVisual());
}

void AEnemyBase::HandleEmergenceFinished(UEnemyEmergenceComponent* FinishedEmergence)
{
	bIsEmerging = false;
}

bool AEnemyBase::CanBeTargeted() const
{
	return !bIsEmerging && !IsActorBeingDestroyed() && !Health->IsDead();
}

bool AEnemyBase::ApplyKnockback(FVector LaunchVelocity)
{
	const FVector Scaled = LaunchVelocity * static_cast<double>(FMath::Clamp(KnockbackScale, 0.0f, 1.0f));
	if (!CanBeTargeted() || Scaled.IsNearlyZero())
	{
		return false;
	}

	if (bIsClimbing)
	{
		// The launch takes the enemy off the wall (and out of the Flying mode climbing uses). Forget the
		// climb here so the next blocked step starts a fresh one instead of walking into the wall forever.
		bIsClimbing = false;
		GetCharacterMovement()->bOrientRotationToMovement = bOrientedToMovementBeforeClimb;
	}

	LaunchCharacter(Scaled, true, true);
	return true;
}

void AEnemyBase::BeginPlay()
{
	Super::BeginPlay();

	Health->OnDeath.AddDynamic(this, &AEnemyBase::HandleHealthDepleted);
	Health->OnHealthChanged.AddDynamic(this, &AEnemyBase::HandleHealthChanged);
}

void AEnemyBase::HandleHealthChanged(UHealthComponent* ChangedHealth, float NewHealth, float Delta)
{
	// The killing blow is covered by the death sound instead.
	if (Delta < 0.0f && NewHealth > 0.0f)
	{
		GrantMoneyAudio::PlayAtLocation(this, HitSound, GetActorLocation());
	}
}

void AEnemyBase::HandleHealthDepleted(UHealthComponent* DepletedHealth, AActor* DamageCauser)
{
	HandleDeath(DamageCauser);
}

void AEnemyBase::HandleDeath(AActor* Killer)
{
	// Record where the enemy died first, before it stops and is removed, so a drop system can use it.
	DeathTransform = GetActorTransform();

	// Stop chasing and hitting, and stop blocking the player or other enemies.
	SetActorTickEnabled(false);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();

	// A death mid-emergence leaves the body in its normal shape, not frozen flat.
	bIsEmerging = false;
	Emergence->Cancel();

	// Drop before the enemy is removed, at the spot it died.
	SpawnPickupDrops();

	GrantMoneyAudio::PlayAtLocation(this, DeathSound, DeathTransform.GetLocation());

	// Report before destroying, so listeners can still read the enemy (location, stats, type).
	if (UWorld* World = GetWorld())
	{
		if (UCombatEventsSubsystem* CombatEvents = World->GetSubsystem<UCombatEventsSubsystem>())
		{
			CombatEvents->NotifyEnemyKilled(this, Killer);
		}
	}

	if (DeathCleanupDelay > 0.0f)
	{
		SetLifeSpan(DeathCleanupDelay);
	}
	else
	{
		Destroy();
	}
}

FVector AEnemyBase::GetPickupDropLocation() const
{
	FVector Location = DeathTransform.GetLocation();

	// On terrain (SCRUM-X2) an enemy can die part-way up a cliff or in the air. Its drops then go to the
	// ground under it, at the height above the ground the enemy's centre normally has, so a pickup never
	// hangs in mid-air. Flat levels keep the death location exactly, unless the enemy type asks for the
	// ground everywhere (bDropPickupsOnGround, SCRUM-X3: the Flyer dies in the air on flat levels too).
	const ATileMapRenderer* Renderer = ATileMapRenderer::Find(GetWorld());
	if (Renderer && (Renderer->HasTerrain() || bDropPickupsOnGround))
	{
		const double GroundZ = Renderer->GetGroundHeightAt(FVector2D(Location.X, Location.Y));
		Location.Z = GroundZ + GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	else if (bDropPickupsOnGround)
	{
		// No map renderer (a test level, a hand-built level): look for the floor instead.
		double GroundZ = 0.0;
		if (TraceGroundZ(GetWorld(), this, Location, GroundZ))
		{
			Location.Z = GroundZ + GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
	}

	return Location;
}

void AEnemyBase::SetTargetOverride(AActor* InTarget)
{
	TargetOverride = InTarget;
	Target = nullptr;
}

void AEnemyBase::SetArenaOverride(const FSpawnArena& InArena)
{
	Arena = InArena;
	bArenaOverridden = true;
	bArenaResolved = false;
}

bool AEnemyBase::ResolveArena()
{
	if (bArenaOverridden)
	{
		return Arena.IsValid();
	}

	if (bArenaResolved)
	{
		return true;
	}

	const ATileMapRenderer* Renderer = ATileMapRenderer::Find(GetWorld());
	if (!Renderer || !Renderer->IsMapReady() || !FSpawnArena::FromRenderer(Renderer, Arena))
	{
		if (!bLoggedNoArena)
		{
			UE_LOG(LogTemp, Warning, TEXT("EnemyBase: %s has no built map to keep its attacks inside."), *GetName());
			bLoggedNoArena = true;
		}

		return false;
	}

	bArenaResolved = true;
	return true;
}

double AEnemyBase::FindGroundZ(const FVector& Location, double FallbackZ)
{
	if (ResolveArena())
	{
		return Arena.GetGroundZAt(Location);
	}

	double GroundZ = FallbackZ;
	return TraceGroundZ(GetWorld(), this, Location, GroundZ) ? GroundZ : FallbackZ;
}

bool AEnemyBase::CanEnemyAttackHurt(const AActor* Actor)
{
	if (!IsValid(Actor) || Actor->IsA<AEnemyBase>())
	{
		return false;
	}

	const UHealthComponent* TargetHealth = Actor->FindComponentByClass<UHealthComponent>();
	return TargetHealth && !TargetHealth->IsDead();
}

void AEnemyBase::ApplyDifficultyScaling(float HealthMultiplier, float DamageMultiplier)
{
	if (bDifficultyScalingApplied)
	{
		return;
	}

	bDifficultyScalingApplied = true;

	const float HealthScale = FMath::Max(0.01f, HealthMultiplier);
	const float DamageScale = FMath::Max(0.0f, DamageMultiplier);
	AttackDamageScale = DamageScale;

	if (Stats)
	{
		// Modifiers, not new base values: a debug override or a Blueprint's own base stat keeps its meaning.
		if (!FMath::IsNearlyEqual(HealthScale, 1.0f))
		{
			Stats->AddModifier(EGrantMoneyStat::MaxHealth, EGrantMoneyStatModifierOp::Multiplicative, HealthScale - 1.0f);
		}

		if (!FMath::IsNearlyEqual(DamageScale, 1.0f))
		{
			Stats->AddModifier(EGrantMoneyStat::ContactDamage, EGrantMoneyStatModifierOp::Multiplicative, DamageScale - 1.0f);
		}
	}

	// A freshly spawned enemy starts at its new full health whether or not the health component heals on a gain.
	if (Health && !Health->IsDead())
	{
		Health->Heal(Health->GetMaxHealth());
	}
}

bool AEnemyBase::IsRunOver(const UWorld* World)
{
	const ARunController* Run = ARunController::Find(World);
	return Run && FRunUiPolicy::IsTerminal(Run->GetState());
}

FVector AEnemyBase::GetTargetVelocity() const
{
	if (!IsValid(Target))
	{
		return FVector::ZeroVector;
	}

	FVector Velocity = Target->GetVelocity();
	Velocity.Z = 0.0;
	return Velocity;
}

void AEnemyBase::SpawnPickupDrops()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform SpawnTransform(FRotator::ZeroRotator, GetPickupDropLocation());

	if (bDropsXpOrb && XpOrbClass)
	{
		AXpOrbPickup* Orb = World->SpawnActor<AXpOrbPickup>(XpOrbClass, SpawnTransform, SpawnParams);
		if (Orb && XpOrbValue > 0.0f)
		{
			Orb->XpValue = XpOrbValue;
		}
	}

	// Each entry rolls on its own, so no bonus drop can take the place of the XP orb.
	for (const FEnemyPickupDrop& Drop : BonusPickupDrops)
	{
		if (Drop.ShouldDrop(FMath::FRand()))
		{
			World->SpawnActor<APickupBase>(Drop.PickupClass, SpawnTransform, SpawnParams);
		}
	}
}

void AEnemyBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Rising out of the ground: no chasing and no hitting until the animation is done.
	if (bIsEmerging)
	{
		return;
	}

	// The player may not exist yet, or may have been replaced, so look again whenever the target is gone.
	if (!IsValid(Target) && !AcquireTarget())
	{
		// Don't leave the enemy hanging on a wall with no gravity while there is nothing to chase.
		if (bIsClimbing)
		{
			StopClimbing(FVector::ZeroVector);
		}
		return;
	}

	MoveTowardTarget();

	// The component checks reach and its own hit interval; most ticks it does nothing.
	if (CanDealContactDamage())
	{
		ContactDamage->TryApplyContactDamage(Target);
	}
}

AActor* AEnemyBase::FindTarget() const
{
	if (AActor* Override = TargetOverride.Get())
	{
		return Override;
	}

	return UGameplayStatics::GetPlayerPawn(this, 0);
}

bool AEnemyBase::AcquireTarget()
{
	Target = FindTarget();

	if (!IsValid(Target))
	{
		Target = nullptr;

		if (!bLoggedMissingTarget)
		{
			UE_LOG(LogTemp, Warning, TEXT("EnemyBase: %s has no target yet; it will keep looking."), *GetName());
			bLoggedMissingTarget = true;
		}

		return false;
	}

	bLoggedMissingTarget = false;
	UE_LOG(LogTemp, Log, TEXT("EnemyBase: %s is chasing %s."), *GetName(), *Target->GetName());
	return true;
}

FVector AEnemyBase::GetFlatOffsetToTarget() const
{
	if (!IsValid(Target))
	{
		return FVector::ZeroVector;
	}

	// Ground plane only: capsules of different heights put the two actor origins at different Z.
	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.0;
	return ToTarget;
}

FVector AEnemyBase::GetMoveDirection() const
{
	const FVector ToTarget = GetFlatOffsetToTarget();

	if (ToTarget.Size() <= StopDistance)
	{
		return FVector::ZeroVector;
	}

	return ToTarget.GetSafeNormal();
}

float AEnemyBase::GetDesiredMoveSpeed() const
{
	// Slow in proportion to the distance left, so the enemy settles at StopDistance. Starting and
	// stopping at full speed on the boundary makes it stutter when the target moves away slowly.
	float Speed = MoveSpeed;
	if (SlowdownDistance > 0.0f)
	{
		const float Remaining = static_cast<float>(GetFlatOffsetToTarget().Size()) - StopDistance;
		Speed *= FMath::Clamp(Remaining / SlowdownDistance, 0.0f, 1.0f);
	}

	return Speed;
}

void AEnemyBase::MoveTowardTarget()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = GetDesiredMoveSpeed();

	// Applied every frame too, so traversal can be tuned while playing (SCRUM-29).
	Movement->MaxStepHeight = MaxStepHeight;
	Movement->SetWalkableFloorAngle(MaxWalkableFloorAngle);

	const FVector Direction = GetMoveDirection();
	UpdateClimbing(Direction);

	if (bIsClimbing)
	{
		// Flying mode has no gravity. The input is mostly straight up with a little push into the obstacle,
		// and the movement component's own sliding along the face turns that into a steady climb. Fly speed
		// is scaled so the upward part of the input comes out at exactly ClimbSpeed.
		const FVector ClimbInput = FVector::UpVector + Direction * ClimbPushIntoWall;
		Movement->MaxFlySpeed = ClimbSpeed * ClimbInput.Size();
		AddMovementInput(ClimbInput.GetSafeNormal(), 1.0f);
		return;
	}

	if (!Direction.IsNearlyZero())
	{
		AddMovementInput(Direction, 1.0f);
	}
}

bool AEnemyBase::IsClimbableSurface(const FVector& SurfaceNormal, const FVector& MoveDirection, float WalkableFloorZ)
{
	// Ground the enemy can just walk on, or an overhang it would have to hang from.
	if (SurfaceNormal.Z >= WalkableFloorZ || SurfaceNormal.Z < ClimbMinNormalZ)
	{
		return false;
	}

	const FVector FlatNormal = FVector(SurfaceNormal.X, SurfaceNormal.Y, 0.0).GetSafeNormal();
	const FVector FlatDirection = FVector(MoveDirection.X, MoveDirection.Y, 0.0).GetSafeNormal();
	if (FlatNormal.IsNearlyZero() || FlatDirection.IsNearlyZero())
	{
		return false;
	}

	// The surface faces back against the movement, i.e. it is in the way rather than off to the side.
	return FVector::DotProduct(-FlatNormal, FlatDirection) >= ClimbMinFacingDot;
}

bool AEnemyBase::FindClimbableObstacle(const FVector& Direction, FHitResult& OutHit) const
{
	UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule || Direction.IsNearlyZero())
	{
		return false;
	}

	const float Radius = Capsule->GetScaledCapsuleRadius() - ClimbProbeShrink;
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight() - ClimbProbeShrink;
	if (Radius <= 0.0f || HalfHeight <= 0.0f)
	{
		return false;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(EnemyClimbProbe), false, this);
	FCollisionResponseParams ResponseParams;
	GetCharacterMovement()->InitCollisionParams(QueryParams, ResponseParams);

	const FVector Start = GetActorLocation();
	const FVector End = Start + Direction.GetSafeNormal() * (ClimbProbeDistance + ClimbProbeShrink);
	if (!World->SweepSingleByChannel(OutHit, Start, End, FQuat::Identity, Capsule->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(Radius, HalfHeight), QueryParams, ResponseParams))
	{
		return false;
	}

	if (OutHit.bStartPenetrating || !OutHit.bBlockingHit)
	{
		return false;
	}

	// Never climb the target itself, or anything marked as off limits (the map boundary wall).
	const AActor* HitActor = OutHit.GetActor();
	const UPrimitiveComponent* HitComponent = OutHit.GetComponent();
	if (HitActor == Target || (HitActor && HitActor->ActorHasTag(NoClimbTag)) || (HitComponent && HitComponent->ComponentHasTag(NoClimbTag)))
	{
		return false;
	}

	return IsClimbableSurface(OutHit.ImpactNormal, Direction, GetCharacterMovement()->GetWalkableFloorZ());
}

void AEnemyBase::UpdateClimbing(const FVector& Direction)
{
	FHitResult Hit;
	const bool bBlocked = ClimbSpeed > 0.0f && CanClimbNow() && FindClimbableObstacle(Direction, Hit);

	if (bBlocked && !bIsClimbing)
	{
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		bIsClimbing = true;
		bOrientedToMovementBeforeClimb = Movement->bOrientRotationToMovement;
		Movement->bOrientRotationToMovement = false;
		Movement->SetMovementMode(MOVE_Flying);
	}
	else if (!bBlocked && bIsClimbing)
	{
		StopClimbing(Direction);
	}

	if (bIsClimbing)
	{
		// Keep facing the obstacle, upright.
		SetActorRotation(Direction.Rotation());
	}
}

void AEnemyBase::StopClimbing(const FVector& Direction)
{
	bIsClimbing = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = bOrientedToMovementBeforeClimb;
	if (Movement->MovementMode != MOVE_Flying)
	{
		return;
	}

	// Leave the wall already moving toward the target, keeping any upward speed, so the enemy carries on
	// over the top. Gravity takes over again from here; if it drops back against the face, it climbs again.
	const FVector Flat = Direction.GetSafeNormal() * GetDesiredMoveSpeed();
	Movement->Velocity = FVector(Flat.X, Flat.Y, FMath::Max(Movement->Velocity.Z, 0.0));
	Movement->SetMovementMode(MOVE_Falling);
}
