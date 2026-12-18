// Fill out your copyright notice in the Description page of Project Settings.

#include "SpitterEnemy.h"

#include "Components/CapsuleComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/World.h"
#include "GroundTelegraphAttack.h"
#include "StatsComponent.h"

namespace
{
	constexpr float SpitterCapsuleRadius = 40.0f;
	constexpr float SpitterCapsuleHalfHeight = 45.0f;
	constexpr float SpitterMaxHealth = 25.0f;
	constexpr float SpitterContactDamage = 5.0f;

	// The mouth sits this far forward of and above the capsule centre; shots leave from here.
	const FVector MouthOffset(45.0, 0.0, 15.0);
}

ASpitterEnemy::ASpitterEnemy()
{
	MoveSpeed = 180.0f;
	PreferredRangeMin = 550.0f;
	PreferredRangeMax = 950.0f;
	AttackRange = 1200.0f;
	AimSeconds = 0.4f;
	ShotCooldownSeconds = 3.5f;
	FirstShotDelaySeconds = 1.0f;
	BodyColor = FLinearColor(0.6f, 0.9f, 0.05f);
	XpOrbValue = 10.0f;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, SpitterMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, SpitterContactDamage);

	GetCapsuleComponent()->InitCapsuleSize(SpitterCapsuleRadius, SpitterCapsuleHalfHeight);

	VisualRoot = EnemyPlaceholder::AddVisualRoot(this, RootComponent, SpitterCapsuleHalfHeight);
	BodyMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("BodyMesh"), EnemyPlaceholder::SpherePath, FVector(0.85, 0.85, 0.9), FVector(0.0, 0.0, 45.0));

	// The cone's point is its +Z end; pitched forward so the wide end is the open mouth facing the target.
	MouthMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("MouthMesh"), EnemyPlaceholder::ConePath, FVector(0.45, 0.45, 0.5),
		FVector(MouthOffset.X, 0.0, SpitterCapsuleHalfHeight + MouthOffset.Z), FRotator(90.0, 0.0, 0.0));

	TelegraphClass = AGroundTelegraphAttack::StaticClass();
}

TArray<UStaticMeshComponent*> ASpitterEnemy::GetTintedMeshes() const
{
	return { BodyMesh.Get(), MouthMesh.Get() };
}

FVector ASpitterEnemy::ComputeSpitTarget(const AActor* TargetActor)
{
	if (!IsValid(TargetActor))
	{
		return GetActorLocation();
	}

	// Aim at the ground under the target, not its centre.
	float TargetRadius = 0.0f;
	float TargetHalfHeight = 0.0f;
	TargetActor->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
	const FVector TargetFeet = TargetActor->GetActorLocation() - FVector(0.0, 0.0, TargetHalfHeight);

	const FVector Predicted = FLeadAimMath::PredictPosition(TargetFeet, GetTargetVelocity(), SpitFuseSeconds, SpitLeadStrength, SpitMaxLeadDistance);

	if (ResolveArena())
	{
		// Never off the map; and on a hill the circle sits on the hill.
		return FLeadAimMath::ClampToArena(GetArena(), TargetFeet, Predicted, SpitRadius * 0.5f);
	}

	FVector Result = Predicted;
	Result.Z = FindGroundZ(Predicted, TargetFeet.Z);
	return Result;
}

void ASpitterEnemy::FireShot(AActor* TargetActor)
{
	UWorld* World = GetWorld();
	if (!World || !TelegraphClass)
	{
		return;
	}

	const FVector GroundPoint = ComputeSpitTarget(TargetActor);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGroundTelegraphAttack* Telegraph = World->SpawnActor<AGroundTelegraphAttack>(TelegraphClass, FTransform(GroundPoint), SpawnParams);
	if (!Telegraph)
	{
		return;
	}

	Telegraph->Radius = SpitRadius;
	Telegraph->FuseSeconds = SpitFuseSeconds;
	Telegraph->Damage = SpitDamage * GetAttackDamageScale();
	Telegraph->Begin(GroundPoint, true, GetActorLocation() + GetActorRotation().RotateVector(MouthOffset));
	LastTelegraph = Telegraph;

	UE_LOG(LogTemp, Log, TEXT("SpitterEnemy: %s spits at %s (lands in %.1f s)."), *GetName(), *GroundPoint.ToCompactString(), SpitFuseSeconds);
}
