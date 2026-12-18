// Fill out your copyright notice in the Description page of Project Settings.

#include "ArcherEnemy.h"

#include "Components/CapsuleComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "EnemyProjectile.h"
#include "Engine/World.h"
#include "StatsComponent.h"

namespace
{
	constexpr float ArcherCapsuleRadius = 28.0f;
	constexpr float ArcherCapsuleHalfHeight = 75.0f;
	constexpr float ArcherMaxHealth = 20.0f;
	constexpr float ArcherContactDamage = 5.0f;

	// Arrows leave from just in front of the body so they do not start inside it.
	constexpr double ArrowSpawnForward = 40.0;
}

AArcherEnemy::AArcherEnemy()
{
	MoveSpeed = 200.0f;
	PreferredRangeMin = 650.0f;
	PreferredRangeMax = 1050.0f;
	AttackRange = 1250.0f;
	AimSeconds = 0.6f;
	ShotCooldownSeconds = 2.2f;
	FirstShotDelaySeconds = 0.8f;
	BodyColor = FLinearColor(0.1f, 0.3f, 1.0f);
	XpOrbValue = 8.0f;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, ArcherMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, ArcherContactDamage);

	GetCapsuleComponent()->InitCapsuleSize(ArcherCapsuleRadius, ArcherCapsuleHalfHeight);

	VisualRoot = EnemyPlaceholder::AddVisualRoot(this, RootComponent, ArcherCapsuleHalfHeight);
	BodyMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("BodyMesh"), EnemyPlaceholder::CylinderPath, FVector(0.45, 0.45, 1.15), FVector(0.0, 0.0, 57.5));
	HeadMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("HeadMesh"), EnemyPlaceholder::SpherePath, FVector(0.38), FVector(0.0, 0.0, 132.0));

	// An upright bar held out in front: reads as a bow from the top-down camera.
	BowMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("BowMesh"), EnemyPlaceholder::CubePath, FVector(0.06, 0.9, 0.06), FVector(34.0, 0.0, 85.0));

	ProjectileClass = AEnemyProjectile::StaticClass();
}

TArray<UStaticMeshComponent*> AArcherEnemy::GetTintedMeshes() const
{
	return { BodyMesh.Get(), HeadMesh.Get(), BowMesh.Get() };
}

FVector AArcherEnemy::ComputeAimPoint(const AActor* TargetActor) const
{
	if (!IsValid(TargetActor))
	{
		return GetActorLocation() + GetActorForwardVector() * 100.0;
	}

	const FVector TargetLocation = TargetActor->GetActorLocation();
	if (ArrowLeadStrength <= 0.0f || ArrowSpeed <= UE_KINDA_SMALL_NUMBER)
	{
		return TargetLocation;
	}

	// Time for the arrow to cover the current distance: good enough for a lead that is meant to be dodged.
	const float FlightSeconds = static_cast<float>(FVector::Dist(GetActorLocation(), TargetLocation)) / ArrowSpeed;
	return FLeadAimMath::PredictPosition(TargetLocation, GetTargetVelocity(), FlightSeconds, ArrowLeadStrength, 0.0f);
}

void AArcherEnemy::FireShot(AActor* TargetActor)
{
	UWorld* World = GetWorld();
	if (!World || !ProjectileClass)
	{
		return;
	}

	const FVector Direction = (ComputeAimPoint(TargetActor) - GetActorLocation()).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FVector Start = GetActorLocation() + Direction * ArrowSpawnForward;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyProjectile* Arrow = World->SpawnActor<AEnemyProjectile>(ProjectileClass, FTransform(Direction.Rotation(), Start), SpawnParams);
	if (!Arrow)
	{
		return;
	}

	Arrow->Launch(Direction, ArrowSpeed, ArrowDamage * GetAttackDamageScale(), ArrowLifetimeSeconds);
	LastProjectile = Arrow;

	UE_LOG(LogTemp, Log, TEXT("ArcherEnemy: %s fires an arrow."), *GetName());
}
