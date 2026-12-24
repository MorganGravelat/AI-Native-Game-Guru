// Fill out your copyright notice in the Description page of Project Settings.

#include "DashStrikeComponent.h"

#include "Components/StaticMeshComponent.h"
#include "DashComponent.h"
#include "EnemyBase.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GrantMoneyAudio.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// The streak is a flat strip on the ground, this tall.
	constexpr float StreakHeight = 4.0f;
}

UDashStrikeComponent::UDashStrikeComponent()
{
	LevelStat = EGrantMoneyStat::DashStrikeLevel;
	MaxLevel = 3;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		StreakMesh = CubeFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	if (GlowFinder.Succeeded())
	{
		StreakMaterial = GlowFinder.Object;
	}
}

void UDashStrikeComponent::BeginPlay()
{
	Super::BeginPlay();

	Dash = GetOwner() ? GetOwner()->FindComponentByClass<UDashComponent>() : nullptr;
	if (Dash)
	{
		Dash->OnDashStarted.AddUniqueDynamic(this, &UDashStrikeComponent::HandleDashStarted);
		Dash->OnDashEnded.AddUniqueDynamic(this, &UDashStrikeComponent::HandleDashEnded);
	}
}

void UDashStrikeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Dash)
	{
		Dash->OnDashStarted.RemoveDynamic(this, &UDashStrikeComponent::HandleDashStarted);
		Dash->OnDashEnded.RemoveDynamic(this, &UDashStrikeComponent::HandleDashEnded);
	}

	Super::EndPlay(EndPlayReason);
}

float UDashStrikeComponent::GetStrikeDamage() const
{
	return FAttackLevelMath::Scale(Damage, DamagePerLevel, GetLevel());
}

bool UDashStrikeComponent::IsStreakVisible() const
{
	return StreakVisual && StreakVisual->IsVisible();
}

void UDashStrikeComponent::HandleDashStarted(FVector Direction)
{
	BeginStrike(Direction);
}

void UDashStrikeComponent::HandleDashEnded()
{
	EndStrike();
}

void UDashStrikeComponent::BeginStrike(FVector Direction)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !IsAttackActive())
	{
		return;
	}

	bStriking = true;
	StrikeDirection = Direction;
	StrikeStart = Owner->GetActorLocation();
	LastSweepLocation = StrikeStart;
	StreakFadeRemaining = 0.0f;
	HitThisDash.Reset();

	// Anything already touching the owner is hit as the dash starts.
	SweepToCurrentLocation();
}

void UDashStrikeComponent::EndStrike()
{
	if (!bStriking)
	{
		return;
	}

	// The dash can end between two of this component's ticks: catch the stretch since the last one.
	SweepToCurrentLocation();
	bStriking = false;
	StreakFadeRemaining = StreakFadeSeconds;

	if (StreakFadeSeconds <= 0.0f && StreakVisual)
	{
		StreakVisual->SetVisibility(false);
	}
}

void UDashStrikeComponent::OnAttackDeactivated()
{
	bStriking = false;
	StreakFadeRemaining = 0.0f;
	HitThisDash.Reset();

	if (StreakVisual)
	{
		StreakVisual->SetVisibility(false);
	}
}

void UDashStrikeComponent::TickAttack(float DeltaSeconds)
{
	if (bStriking)
	{
		SweepToCurrentLocation();
		UpdateStreak(StreakWidth);
		return;
	}

	if (StreakFadeRemaining > 0.0f)
	{
		StreakFadeRemaining -= DeltaSeconds;
		if (StreakFadeRemaining <= 0.0f)
		{
			if (StreakVisual)
			{
				StreakVisual->SetVisibility(false);
			}
		}
		else
		{
			UpdateStreak(StreakWidth * FMath::Clamp(StreakFadeRemaining / FMath::Max(StreakFadeSeconds, UE_KINDA_SMALL_NUMBER), 0.0f, 1.0f));
		}
	}
}

void UDashStrikeComponent::SweepToCurrentLocation()
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector Current = Owner->GetActorLocation();

	TArray<AEnemyBase*> Targets;
	GatherTargets(Targets);

	const float StrikeDamage = GetStrikeDamage();
	for (AEnemyBase* Target : Targets)
	{
		const TWeakObjectPtr<const AActor> Key(Target);
		const FVector TargetLocation = Target->GetActorLocation();
		if (HitThisDash.Contains(Key) || !FDashStrikeMath::IsInSweep(LastSweepLocation, Current, StrikeHalfWidth, TargetLocation, GetTargetRadius(Target)))
		{
			continue;
		}

		// Recorded first: the hit can kill and destroy the target.
		HitThisDash.Add(Key);

		// Shove first, then hurt: a hit that kills must not then try to throw a dead enemy.
		if (KnockSideSpeed > 0.0f || KnockUpSpeed > 0.0f)
		{
			Target->ApplyKnockback(FDashStrikeMath::ComputeSideKnock(StrikeDirection, Current, TargetLocation, KnockSideSpeed, KnockUpSpeed));
		}

		GrantMoneyAudio::PlayAtLocation(this, StrikeSound, TargetLocation);
		if (StrikeEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, StrikeEffect, TargetLocation);
		}

		DealDamageTo(Target, StrikeDamage);
	}

	LastSweepLocation = Current;
}

void UDashStrikeComponent::UpdateStreak(float Thickness)
{
	if (!StreakVisual)
	{
		StreakVisual = CreateVisualMesh(StreakMesh, StreakMaterial, StreakColor);
		if (!StreakVisual)
		{
			return;
		}
	}

	const FVector Drop(0.0, 0.0, static_cast<double>(StreakDropBelowOwner));
	StreakVisual->SetWorldTransform(FAttackGeometry::MakeBeamTransform(StrikeStart - Drop, LastSweepLocation - Drop, Thickness, StreakHeight));
	StreakVisual->SetVisibility(true);
}
