// Fill out your copyright notice in the Description page of Project Settings.

#include "ChainLightningComponent.h"

#include "Components/StaticMeshComponent.h"
#include "EnemyBase.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GrantMoneyAudio.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

UChainLightningComponent::UChainLightningComponent()
{
	LevelStat = EGrantMoneyStat::ChainLightningLevel;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		BeamMesh = CubeFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	if (GlowFinder.Succeeded())
	{
		BeamMaterial = GlowFinder.Object;
	}
}

int32 UChainLightningComponent::GetJumpCount() const
{
	return FAttackLevelMath::ScaleCount(BaseJumps, JumpsPerLevel, GetLevel(), MaxJumps);
}

float UChainLightningComponent::GetStrikeDamage() const
{
	return FAttackLevelMath::Scale(Damage, DamagePerLevel, GetLevel());
}

float UChainLightningComponent::GetStrikeInterval() const
{
	return ComputeInterval(FAttackLevelMath::Scale(IntervalSeconds, IntervalPerLevel, GetLevel()), MinIntervalSeconds);
}

int32 UChainLightningComponent::GetVisibleBeamCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Visual : BeamVisuals)
	{
		Count += Visual && Visual->IsVisible() ? 1 : 0;
	}

	return Count;
}

void UChainLightningComponent::OnAttackActivated()
{
	Timer.Restart(FirstStrikeDelaySeconds);
}

void UChainLightningComponent::OnAttackDeactivated()
{
	HideBeams();
}

void UChainLightningComponent::TickAttack(float DeltaSeconds)
{
	UpdateBeams(DeltaSeconds);

	// A ready bolt with nothing in range is held: FireBolt leaves the timer alone when it strikes nothing.
	if (Timer.Advance(DeltaSeconds))
	{
		FireBolt();
	}
}

int32 UChainLightningComponent::FireBolt()
{
	const AActor* Owner = GetOwner();
	if (!Owner || !IsAttackActive())
	{
		return 0;
	}

	TArray<AEnemyBase*> Targets;
	GatherTargets(Targets);

	// Positions are copied before any damage is dealt: a struck enemy can die and be removed, and the
	// beams still have to be drawn to where it stood.
	TArray<FVector> Positions;
	Positions.Reserve(Targets.Num());
	for (const AEnemyBase* Target : Targets)
	{
		Positions.Add(Target->GetActorLocation());
	}

	const FVector Origin = Owner->GetActorLocation();
	const TArray<int32> Chain = FChainLightningMath::SelectChain(Origin, Positions, TargetRange, JumpRange, GetJumpCount());
	if (Chain.IsEmpty())
	{
		return 0;
	}

	Timer.Restart(GetStrikeInterval());
	GrantMoneyAudio::Play2D(this, StrikeSound);

	HideBeams();
	LastChain.Reset();

	const float StrikeDamage = GetStrikeDamage();
	FVector From = Origin;
	for (int32 HitIndex = 0; HitIndex < Chain.Num(); ++HitIndex)
	{
		AEnemyBase* Target = Targets[Chain[HitIndex]];
		const FVector To = Positions[Chain[HitIndex]];

		ShowBeam(HitIndex, From, To);
		if (StrikeEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, StrikeEffect, To);
		}

		LastChain.Add(Target);

		// An earlier strike of this same bolt cannot have killed this target (no enemy is in the chain
		// twice), but something its death set off could have: the shared damage path refuses a dead or
		// removed target by itself.
		DealDamageTo(Target, FChainLightningMath::GetJumpDamage(StrikeDamage, HitIndex, DamageFalloffPerJump));
		From = To;
	}

	return Chain.Num();
}

void UChainLightningComponent::ShowBeam(int32 Index, const FVector& From, const FVector& To)
{
	if (!Beams.IsValidIndex(Index))
	{
		Beams.SetNum(Index + 1);
	}

	Beams[Index].From = From;
	Beams[Index].To = To;
	Beams[Index].Remaining = BeamSeconds;

	while (BeamVisuals.Num() <= Index)
	{
		// May be null (no mesh assigned): the slot is kept so beams and visuals stay in step.
		BeamVisuals.Add(CreateVisualMesh(BeamMesh, BeamMaterial, BeamColor));
	}

	if (UStaticMeshComponent* Visual = BeamVisuals[Index])
	{
		Visual->SetWorldTransform(FAttackGeometry::MakeBeamTransform(From, To, BeamThickness, BeamThickness));
		Visual->SetVisibility(true);
	}
}

void UChainLightningComponent::UpdateBeams(float DeltaSeconds)
{
	for (int32 Index = 0; Index < Beams.Num(); ++Index)
	{
		FBeam& Beam = Beams[Index];
		if (Beam.Remaining <= 0.0f)
		{
			continue;
		}

		Beam.Remaining -= DeltaSeconds;
		UStaticMeshComponent* Visual = BeamVisuals.IsValidIndex(Index) ? BeamVisuals[Index].Get() : nullptr;
		if (!Visual)
		{
			continue;
		}

		if (Beam.Remaining <= 0.0f)
		{
			Visual->SetVisibility(false);
			continue;
		}

		// Thins to nothing over its life, which reads as a flash rather than a rod that blinks off.
		const float Thickness = BeamThickness * FMath::Clamp(Beam.Remaining / FMath::Max(BeamSeconds, UE_KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		Visual->SetWorldTransform(FAttackGeometry::MakeBeamTransform(Beam.From, Beam.To, Thickness, Thickness));
	}
}

void UChainLightningComponent::HideBeams()
{
	for (FBeam& Beam : Beams)
	{
		Beam.Remaining = 0.0f;
	}

	for (UStaticMeshComponent* Visual : BeamVisuals)
	{
		if (Visual)
		{
			Visual->SetVisibility(false);
		}
	}
}
