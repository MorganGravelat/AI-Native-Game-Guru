// Fill out your copyright notice in the Description page of Project Settings.

#include "FlyerEnemy.h"

#include "Components/CapsuleComponent.h"
#include "EnemyAttackMath.h"
#include "EnemyEmergenceComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HealthComponent.h"
#include "StatsComponent.h"

namespace
{
	constexpr float FlyerCapsuleRadius = 28.0f;

	// Below the starter weapon's 10 damage, so one orb is always enough.
	constexpr float FlyerMaxHealth = 8.0f;
	constexpr float FlyerContactDamage = 6.0f;
}

AFlyerEnemy::AFlyerEnemy()
{
	MoveSpeed = 520.0f;
	StopDistance = 50.0f;
	SlowdownDistance = 40.0f;

	// It never climbs: it is already above whatever is in the way.
	ClimbSpeed = 0.0f;

	bDropsXpOrb = true;
	XpOrbValue = 3.0f;
	bDropPickupsOnGround = true;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, FlyerMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, FlyerContactDamage);

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(FlyerCapsuleRadius, FlyerCapsuleRadius);

	// Flyers pass through other pawns (a swarm should not jam on itself or on the ground crowd). The
	// capsule still overlaps them, so the player's orbs, which look for overlaps with pawns, still hit.
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Capsule->CanCharacterStepUpOn = ECB_No;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->BrakingDecelerationFlying = 1500.0f;
	Movement->MaxAcceleration = 3000.0f;

	Emergence->Duration = 0.5f;

	VisualRoot = EnemyPlaceholder::AddVisualRoot(this, RootComponent, FlyerCapsuleRadius);

	// -90 pitch turns the cone's point (its +Z end) to face forward.
	BodyMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("BodyMesh"), EnemyPlaceholder::ConePath, FVector(0.45, 0.45, 0.7), FVector(0.0, 0.0, FlyerCapsuleRadius), FRotator(-90.0, 0.0, 0.0));
	WingMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("WingMesh"), EnemyPlaceholder::CubePath, FVector(0.25, 1.1, 0.05), FVector(-5.0, 0.0, FlyerCapsuleRadius + 5.0));
}

void AFlyerEnemy::BeginPlay()
{
	Super::BeginPlay();

	EnemyPlaceholder::Tint(BodyMesh, BodyColor);
	EnemyPlaceholder::Tint(WingMesh, BodyColor * 0.6f);
	RestBodyLocation = BodyMesh->GetRelativeLocation();

	// A random start so a pack does not bob in step.
	BobPhase = FMath::FRand() * UE_TWO_PI;
}

double AFlyerEnemy::ComputeDesiredZ()
{
	const FVector Location = GetActorLocation();
	const AActor* TargetActor = GetTarget();

	// With nothing to ask, assume it is already at cruising height.
	const double FallbackGroundZ = Location.Z - HoverHeight;
	double GroundZ = FindGroundZ(Location, FallbackGroundZ);

	if (!IsValid(TargetActor))
	{
		return GroundZ + HoverHeight;
	}

	const FVector ToTarget = GetFlatOffsetToTarget();
	const float Distance = static_cast<float>(ToTarget.Size());

	// Rise before a hill rather than into it: the higher of the ground here and a little way ahead.
	if (TerrainLookAhead > 0.0f && Distance > UE_KINDA_SMALL_NUMBER)
	{
		const FVector Ahead = Location + ToTarget / Distance * FMath::Min(TerrainLookAhead, Distance);
		GroundZ = FMath::Max(GroundZ, FindGroundZ(Ahead, GroundZ));
	}

	return FHoverMath::ComputeDesiredZ(GroundZ, HoverHeight, TargetActor->GetActorLocation().Z, Distance, SwoopRange, MinGroundClearance);
}

void AFlyerEnemy::Tick(float DeltaTime)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bActive = !IsEmerging() && !GetHealth()->IsDead();

	if (bActive)
	{
		// Always flying. The base class walks toward the target with AddMovementInput, which in Flying mode
		// is limited by MaxFlySpeed rather than MaxWalkSpeed.
		if (Movement->MovementMode != MOVE_Flying)
		{
			Movement->SetMovementMode(MOVE_Flying);
		}
		Movement->MaxFlySpeed = GetDesiredMoveSpeed();
	}

	Super::Tick(DeltaTime);

	if (!bActive)
	{
		return;
	}

	// Height is steered separately from the chase, straight toward the height it wants.
	Movement->Velocity.Z = FHoverMath::ComputeVerticalSpeed(GetActorLocation().Z, ComputeDesiredZ(), VerticalSpeed, VerticalGain);

	if (BobAmplitude > 0.0f)
	{
		BobPhase = FMath::Fmod(BobPhase + UE_TWO_PI * BobFrequency * DeltaTime, static_cast<float>(UE_TWO_PI));
		BodyMesh->SetRelativeLocation(RestBodyLocation + FVector(0.0, 0.0, FMath::Sin(BobPhase) * BobAmplitude));
	}
}

bool AFlyerEnemy::CanDealContactDamage() const
{
	const AActor* TargetActor = GetTarget();
	return IsValid(TargetActor) && FMath::Abs(TargetActor->GetActorLocation().Z - GetActorLocation().Z) <= ContactVerticalReach;
}
