// Fill out your copyright notice in the Description page of Project Settings.

#include "ShockwaveComponent.h"

#include "Components/StaticMeshComponent.h"
#include "EnemyAttackMath.h"
#include "EnemyBase.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GrantMoneyAudio.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

UShockwaveComponent::UShockwaveComponent()
{
	LevelStat = EGrantMoneyStat::ShockwaveLevel;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		RingMesh = CubeFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	if (GlowFinder.Succeeded())
	{
		RingMaterial = GlowFinder.Object;
	}
}

float UShockwaveComponent::GetPulseRadius() const
{
	return FMath::Max(0.0f, FAttackLevelMath::Scale(MaxRadius, RadiusPerLevel, GetLevel()));
}

float UShockwaveComponent::GetPulseDamage() const
{
	return FAttackLevelMath::Scale(Damage, DamagePerLevel, GetLevel());
}

float UShockwaveComponent::GetPulseInterval() const
{
	// Never shorter than the ring takes to expand either: one shockwave at a time.
	const float LevelInterval = FAttackLevelMath::Scale(IntervalSeconds, IntervalPerLevel, GetLevel());
	return ComputeInterval(LevelInterval, FMath::Max(MinIntervalSeconds, ExpandSeconds));
}

float UShockwaveComponent::GetCurrentRadius() const
{
	return bPulsing ? FShockwaveMath::GetRadiusAt(PulseElapsed, ExpandSeconds, PulseRadius) : 0.0f;
}

void UShockwaveComponent::OnAttackActivated()
{
	Timer.Restart(FirstPulseDelaySeconds);
}

void UShockwaveComponent::OnAttackDeactivated()
{
	// A shockwave cut short (the run ended, the attack was switched off) simply stops.
	FinishPulse();
}

bool UShockwaveComponent::TriggerPulse()
{
	if (!IsAttackActive() || bPulsing)
	{
		return false;
	}

	StartPulse();
	return true;
}

void UShockwaveComponent::TickAttack(float DeltaSeconds)
{
	Timer.Advance(DeltaSeconds);

	if (bPulsing)
	{
		PulseElapsed += DeltaSeconds;
		const float Radius = FShockwaveMath::GetRadiusAt(PulseElapsed, ExpandSeconds, PulseRadius);
		HitEnemiesInside(Radius);
		UpdateRingVisual(Radius);

		if (PulseElapsed >= ExpandSeconds)
		{
			FinishPulse();
		}
		return;
	}

	if (!Timer.IsReady())
	{
		return;
	}

	if (bWaitForTarget)
	{
		const AActor* Owner = GetOwner();
		const FVector Origin = Owner->GetActorLocation();
		const float Radius = GetPulseRadius();

		TArray<AEnemyBase*> Targets;
		GatherTargets(Targets);
		const bool bAnyInReach = Targets.ContainsByPredicate([&Origin, Radius](const AEnemyBase* Enemy)
		{
			return FShockwaveMath::HasReached(Origin, Radius, Enemy->GetActorLocation(), GetTargetRadius(Enemy));
		});

		if (!bAnyInReach)
		{
			return;
		}
	}

	StartPulse();
}

void UShockwaveComponent::StartPulse()
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// The radius and damage are fixed when the shockwave starts, so a level-up mid-ring cannot change it.
	bPulsing = true;
	PulseElapsed = 0.0f;
	PulseOrigin = Owner->GetActorLocation();
	PulseRadius = GetPulseRadius();
	PulseDamage = GetPulseDamage();
	HitThisPulse.Reset();
	++PulseCount;

	Timer.Restart(GetPulseInterval());

	GrantMoneyAudio::Play2D(this, PulseSound);
	if (PulseEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, PulseEffect, PulseOrigin);
	}

	// An enemy standing on the owner is hit on the very first frame; a ring that expands in no time at
	// all (ExpandSeconds 0) hits everything in reach right here.
	const float Radius = FShockwaveMath::GetRadiusAt(0.0f, ExpandSeconds, PulseRadius);
	HitEnemiesInside(Radius);
	UpdateRingVisual(Radius);

	if (ExpandSeconds <= 0.0f)
	{
		FinishPulse();
	}
}

void UShockwaveComponent::HitEnemiesInside(float Radius)
{
	TArray<AEnemyBase*> Targets;
	GatherTargets(Targets);

	const AActor* Owner = GetOwner();
	const FVector Fallback = Owner ? Owner->GetActorForwardVector() : FVector::ForwardVector;

	for (AEnemyBase* Target : Targets)
	{
		const TWeakObjectPtr<const AActor> Key(Target);
		const FVector TargetLocation = Target->GetActorLocation();
		if (HitThisPulse.Contains(Key) || !FShockwaveMath::HasReached(PulseOrigin, Radius, TargetLocation, GetTargetRadius(Target)))
		{
			continue;
		}

		// Recorded first: the hit can kill and destroy the target.
		HitThisPulse.Add(Key);

		// Shove first, then hurt: a hit that kills must not then try to throw a dead enemy.
		if (KnockbackSpeed > 0.0f || KnockbackUpSpeed > 0.0f)
		{
			Target->ApplyKnockback(FLeapMath::ComputeKnockbackVelocity(PulseOrigin, TargetLocation, KnockbackSpeed, KnockbackUpSpeed, Fallback));
		}

		DealDamageTo(Target, PulseDamage);
	}
}

void UShockwaveComponent::FinishPulse()
{
	bPulsing = false;
	PulseElapsed = 0.0f;
	HitThisPulse.Reset();

	HideRingVisual();
}

int32 UShockwaveComponent::GetVisibleRingSegmentCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Segment : RingVisuals)
	{
		Count += Segment && Segment->IsVisible() ? 1 : 0;
	}

	return Count;
}

void UShockwaveComponent::HideRingVisual()
{
	for (UStaticMeshComponent* Segment : RingVisuals)
	{
		if (Segment)
		{
			Segment->SetVisibility(false);
		}
	}
}

void UShockwaveComponent::UpdateRingVisual(float Radius)
{
	const int32 SegmentCount = FMath::Clamp(RingSegments, 6, 64);
	while (RingVisuals.Num() < SegmentCount)
	{
		// Every segment after the first reuses the first one's tinted material instance, so the ring is
		// one material however many boxes it is built from.
		UMaterialInterface* Material = RingVisuals.Num() > 0 ? RingVisuals[0]->GetMaterial(0) : RingMaterial.Get();
		UStaticMeshComponent* Segment = CreateVisualMesh(RingMesh, Material, RingColor);
		if (!Segment)
		{
			// No mesh assigned: the shockwave still works, it just has nothing to show.
			return;
		}

		RingVisuals.Add(Segment);
	}

	// The ring stays where the shockwave started; it does not follow the owner.
	const FTransform Centre(PulseOrigin - FVector(0.0, 0.0, static_cast<double>(RingDropBelowOwner)));
	for (int32 Index = 0; Index < RingVisuals.Num(); ++Index)
	{
		UStaticMeshComponent* Segment = RingVisuals[Index];
		const bool bUsed = Index < SegmentCount;
		Segment->SetVisibility(bUsed);
		if (bUsed)
		{
			Segment->SetWorldTransform(FShockwaveMath::GetRingSegmentTransform(Index, SegmentCount, Radius, RingThickness, RingHeight) * Centre);
		}
	}
}
