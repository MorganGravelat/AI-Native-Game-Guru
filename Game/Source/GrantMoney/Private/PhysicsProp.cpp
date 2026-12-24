// Fill out your copyright notice in the Description page of Project Settings.

#include "PhysicsProp.h"

#include "Components/StaticMeshComponent.h"
#include "EnemyBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyPlayerCharacter.h"

namespace
{
	// A falling pillar is solid for characters again once it moves slower than this, or after the longest time.
	constexpr double LandedSpeed = 40.0;
	constexpr float MinFallSeconds = 0.75f;
	constexpr float MaxFallSeconds = 5.0f;
}

float FPropPushMath::MissingSpeed(const FVector& PropVelocity, const FVector& Direction, float WantedSpeed)
{
	return FMath::Max(0.0f, WantedSpeed - static_cast<float>(PropVelocity | Direction));
}

FVector FPropPushMath::ToppleSpin(const FVector& Direction, float DegreesPerSecond)
{
	return (FVector::UpVector ^ Direction) * FMath::DegreesToRadians(DegreesPerSecond);
}

APhysicsProp::APhysicsProp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->ComponentTags.Add(AEnemyBase::NoClimbTag);

	// Asleep until pushed. CCD: a boulder can be sent off fast enough to pass through a thin wall in one step.
	Mesh->BodyInstance.bStartAwake = false;
	Mesh->BodyInstance.bUseCCD = true;
	Mesh->SetLinearDamping(0.1f);
	Mesh->SetAngularDamping(0.3f);
}

void APhysicsProp::Setup(UStaticMesh* InMesh, EEnvironmentMovement InMovement)
{
	Movement = InMovement;
	Mesh->SetStaticMesh(InMesh);
	Mesh->SetSimulatePhysics(true);
}

void APhysicsProp::Push(const FVector& Direction, float Speed)
{
	const FVector Level = Direction.GetSafeNormal2D();
	if (Level.IsZero() || Speed <= 0.0f || !Mesh->IsSimulatingPhysics())
	{
		return;
	}

	if (Movement == EEnvironmentMovement::KnockOver && !bKnockedOver)
	{
		if (Speed < KnockOverSpeed)
		{
			return;
		}

		bKnockedOver = true;
		bFalling = true;
		FallSeconds = 0.0f;
		Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

		// Turning about its foot, not its middle: the middle moves along with the spin.
		const FVector Spin = FPropPushMath::ToppleSpin(Level, KnockOverSpin);
		Mesh->SetPhysicsAngularVelocityInRadians(Spin);
		Mesh->SetPhysicsLinearVelocity(Level * (Spin.Size() * Mesh->Bounds.BoxExtent.Z));
		SetActorTickEnabled(true);
		return;
	}

	if (bFalling)
	{
		return;
	}

	const float Wanted = Movement == EEnvironmentMovement::KnockOver ? Speed * DragSpeedFactor : FMath::Min(Speed * RollSpeedFactor, MaxRollSpeed);
	const float Missing = FPropPushMath::MissingSpeed(Mesh->GetPhysicsLinearVelocity(), Level, Wanted);
	if (Missing > 0.0f)
	{
		Mesh->SetPhysicsLinearVelocity(Level * Missing, true);

		// Rolling, not skidding: the spin that goes with that speed.
		if (Movement == EEnvironmentMovement::Push)
		{
			Mesh->SetPhysicsAngularVelocityInRadians((FVector::UpVector ^ Level) * (Missing / FMath::Max(1.0, Mesh->Bounds.BoxExtent.Z)), true);
		}
	}
}

void APhysicsProp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FallSeconds += DeltaSeconds;
	if (FallSeconds >= MaxFallSeconds || (FallSeconds >= MinFallSeconds && Mesh->GetPhysicsLinearVelocity().Size() < LandedSpeed))
	{
		StopFalling();
	}
}

void APhysicsProp::StopFalling()
{
	bFalling = false;
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	SetActorTickEnabled(false);
}

void APhysicsProp::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
	FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	const AGrantMoneyPlayerCharacter* Player = Cast<AGrantMoneyPlayerCharacter>(Other);
	const UCharacterMovementComponent* Walk = Player ? Player->GetCharacterMovement() : nullptr;

	// Landing on top is not a push.
	if (!Walk || Player->GetActorLocation().Z - Player->GetSimpleCollisionHalfHeight() > Mesh->Bounds.GetBox().Max.Z - 10.0)
	{
		return;
	}

	// The hit has already slowed the player down, so ask how fast they were, and how fast they are trying to go.
	const FVector Direction = (Mesh->Bounds.Origin - Player->GetActorLocation()).GetSafeNormal2D();
	const double Moving = FMath::Max(Player->GetVelocity() | Direction, Walk->GetLastUpdateVelocity() | Direction);
	const double Trying = (Walk->GetCurrentAcceleration().GetSafeNormal2D() | Direction) * Walk->GetMaxSpeed();
	Push(Direction, static_cast<float>(FMath::Max(Moving, Trying)));
}
