// Fill out your copyright notice in the Description page of Project Settings.

#include "FlyerEnemy.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnemyAttackMath.h"
#include "EnemyEmergenceComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HealthComponent.h"
#include "StatsComponent.h"
#include "SteppedAnimInstance.h"

namespace
{
	constexpr float FlyerCapsuleRadius = 28.0f;

	// Below the starter weapon's 10 damage, so one orb is always enough.
	constexpr float FlyerMaxHealth = 8.0f;
	constexpr float FlyerContactDamage = 6.0f;

	template <typename AssetType>
	AssetType* FindBatAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<AssetType> Finder(Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}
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

	// The bat: 60 cm tall, 138 cm across the wings, feet at its origin, so its body is round the capsule.
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetupAttachment(VisualRoot);
	// The model faces +Y, like the Mannequin.
	Body->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0.0, -90.0, 0.0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->SetSkeletalMesh(FindBatAsset<USkeletalMesh>(TEXT("/Game/Characters/Bat/SK_Bat.SK_Bat")));
	FlyAnimation = FindBatAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Bat/Animations/A_Bat_Fly.A_Bat_Fly"));
}

void AFlyerEnemy::BeginPlay()
{
	Super::BeginPlay();

	RestBodyLocation = GetMesh()->GetRelativeLocation();
	USteppedAnimInstance::Play(GetMesh(), FlyAnimation, true, FlapRate);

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
		GetMesh()->SetRelativeLocation(RestBodyLocation + FVector(0.0, 0.0, FMath::Sin(BobPhase) * BobAmplitude));
	}
}

bool AFlyerEnemy::CanDealContactDamage() const
{
	const AActor* TargetActor = GetTarget();
	return IsValid(TargetActor) && FMath::Abs(TargetActor->GetActorLocation().Z - GetActorLocation().Z) <= ContactVerticalReach;
}
