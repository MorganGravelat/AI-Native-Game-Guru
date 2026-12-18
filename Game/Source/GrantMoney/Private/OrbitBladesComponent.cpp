// Fill out your copyright notice in the Description page of Project Settings.

#include "OrbitBladesComponent.h"

#include "Components/StaticMeshComponent.h"
#include "EnemyBase.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GrantMoneyAudio.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UOrbitBladesComponent::UOrbitBladesComponent()
{
	LevelStat = EGrantMoneyStat::OrbitBladesLevel;

	// A blade cuts far more often than an orb lands, so it takes only half of the flat Damage bonus.
	DamageBonusShare = 0.5f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		BladeMesh = CubeFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	if (GlowFinder.Succeeded())
	{
		BladeMaterial = GlowFinder.Object;
	}
}

int32 UOrbitBladesComponent::GetBladeCount() const
{
	return IsUnlocked() ? FAttackLevelMath::ScaleCount(BaseBladeCount, BladesPerLevel, GetLevel(), MaxBlades) : 0;
}

float UOrbitBladesComponent::GetRotationSpeed() const
{
	return FAttackLevelMath::Scale(RotationSpeed, RotationSpeedPerLevel, GetLevel());
}

float UOrbitBladesComponent::GetBladeDamage() const
{
	return FAttackLevelMath::Scale(BladeDamage, DamagePerLevel, GetLevel());
}

FVector UOrbitBladesComponent::GetBladeLocation(int32 Index) const
{
	const AActor* Owner = GetOwner();
	const FVector Centre = Owner ? Owner->GetActorLocation() : FVector::ZeroVector;
	return Centre + FOrbitBladeMath::GetBladeOffset(Index, GetBladeCount(), PhaseDegrees, OrbitRadius);
}

int32 UOrbitBladesComponent::GetVisibleBladeCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Visual : BladeVisuals)
	{
		Count += Visual && Visual->IsVisible() ? 1 : 0;
	}

	return Count;
}

void UOrbitBladesComponent::OnAttackActivated()
{
	// The blades may have been off for a while: start the swept check from where they are now.
	PreviousBladeLocations.Reset();
}

void UOrbitBladesComponent::OnAttackDeactivated()
{
	SyncBladeVisuals(0);
	PreviousBladeLocations.Reset();
	HitCooldowns.Reset();
}

void UOrbitBladesComponent::TickAttack(float DeltaSeconds)
{
	AttackTime += DeltaSeconds;
	PhaseDegrees = FOrbitBladeMath::AdvancePhase(PhaseDegrees, GetRotationSpeed(), DeltaSeconds);

	const int32 BladeCount = GetBladeCount();
	SyncBladeVisuals(BladeCount);

	// A level-up adds a blade and re-spaces the ring, so last tick's positions no longer belong to the
	// same blades: this tick checks each blade where it stands instead of along a move it never made.
	if (PreviousBladeLocations.Num() != BladeCount)
	{
		PreviousBladeLocations.Reset();
	}

	TArray<FVector> BladeLocations;
	BladeLocations.Reserve(BladeCount);
	for (int32 Index = 0; Index < BladeCount; ++Index)
	{
		const FVector Location = GetBladeLocation(Index);
		BladeLocations.Add(Location);
		PlaceBladeVisual(Index, Location, FOrbitBladeMath::GetBladeAngle(Index, BladeCount, PhaseDegrees));
	}

	HitCooldowns.Prune(AttackTime);

	TArray<AEnemyBase*> Targets;
	GatherTargets(Targets);

	const float Damage = GetBladeDamage();
	for (AEnemyBase* Target : Targets)
	{
		const TWeakObjectPtr<const AActor> Key(Target);
		if (!HitCooldowns.CanHit(Key, AttackTime))
		{
			continue;
		}

		const FVector TargetLocation = Target->GetActorLocation();
		const float TargetRadius = GetTargetRadius(Target);

		for (int32 Index = 0; Index < BladeCount; ++Index)
		{
			const FVector& Previous = PreviousBladeLocations.IsValidIndex(Index) ? PreviousBladeLocations[Index] : BladeLocations[Index];
			if (!FOrbitBladeMath::SweepTouches(Previous, BladeLocations[Index], BladeHitRadius, TargetLocation, TargetRadius))
			{
				continue;
			}

			// Recorded before the damage: the hit can kill and destroy the target.
			HitCooldowns.RecordHit(Key, AttackTime, HitCooldownSeconds);
			DealDamageTo(Target, Damage);
			GrantMoneyAudio::PlayAtLocation(this, HitSound, TargetLocation);
			break;
		}
	}

	PreviousBladeLocations = MoveTemp(BladeLocations);
}

void UOrbitBladesComponent::SyncBladeVisuals(int32 Count)
{
	while (BladeVisuals.Num() < Count)
	{
		UStaticMeshComponent* Visual = CreateVisualMesh(BladeMesh, BladeMaterial, BladeColor);
		if (!Visual)
		{
			// No mesh assigned: the attack still works, it just has nothing to show.
			break;
		}

		BladeVisuals.Add(Visual);
	}

	for (int32 Index = 0; Index < BladeVisuals.Num(); ++Index)
	{
		if (UStaticMeshComponent* Visual = BladeVisuals[Index])
		{
			Visual->SetVisibility(Index < Count);
		}
	}
}

void UOrbitBladesComponent::PlaceBladeVisual(int32 Index, const FVector& Location, float AngleDegrees)
{
	UStaticMeshComponent* Visual = BladeVisuals.IsValidIndex(Index) ? BladeVisuals[Index].Get() : nullptr;
	if (!Visual)
	{
		return;
	}

	// The blade's long (X) axis points along its direction of travel: a quarter turn on from the line out
	// of the centre.
	const FVector VisualLocation = Location + FVector(0.0, 0.0, static_cast<double>(BladeHeightOffset));
	Visual->SetWorldTransform(FTransform(FRotator(0.0, AngleDegrees + 90.0, 0.0), VisualLocation, BladeScale));
}
