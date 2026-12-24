// Fill out your copyright notice in the Description page of Project Settings.

#include "LevelComponent.h"

#include "StatsComponent.h"

ULevelComponent::ULevelComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void ULevelComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AActor* Owner = GetOwner())
	{
		Stats = Owner->FindComponentByClass<UStatsComponent>();
	}

	if (Stats)
	{
		Stats->OnStatChanged.AddUniqueDynamic(this, &ULevelComponent::HandleStatChanged);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("LevelComponent: %s has no StatsComponent, so it can never level up."), *GetNameSafe(GetOwner()));
	}
}

float ULevelComponent::GetThreshold(int32 ForLevel) const
{
	if (LevelThresholds.IsEmpty())
	{
		// Degenerate configuration: never level. Still safe (no divide-by-zero, no infinite loop).
		return TNumericLimits<float>::Max();
	}

	const int32 Index = FMath::Clamp(ForLevel - 1, 0, LevelThresholds.Num() - 1);
	const float FromTable = FMath::Max(UE_KINDA_SMALL_NUMBER, LevelThresholds[Index]);

	const int32 LevelsPastTable = ForLevel - LevelThresholds.Num();
	if (LevelsPastTable <= 0 || CostGrowthPastTable <= 1.0f)
	{
		return FromTable;
	}

	// Rounded to a tidy number for the XP bar, but never cheaper than the last table entry.
	constexpr double RoundTo = 5.0;
	const double Grown = FromTable * FMath::Pow(static_cast<double>(CostGrowthPastTable), static_cast<double>(LevelsPastTable));
	const double Capped = FMath::Min(Grown, static_cast<double>(TNumericLimits<float>::Max()) * 0.5);
	return FMath::Max(FromTable, static_cast<float>(FMath::RoundToDouble(Capped / RoundTo) * RoundTo));
}

void ULevelComponent::RestoreProgress(int32 InLevel, float InXpIntoLevel, float TotalExperience)
{
	// The level first, so anything that reacts to the Experience stat changing already reads the right level.
	Level = FMath::Max(1, InLevel);
	XpIntoLevel = FMath::Clamp(InXpIntoLevel, 0.0f, FMath::Max(0.0f, GetThreshold(Level) - UE_KINDA_SMALL_NUMBER));

	if (!Stats && GetOwner())
	{
		Stats = GetOwner()->FindComponentByClass<UStatsComponent>();
	}

	if (Stats)
	{
		bRestoringProgress = true;
		Stats->SetBaseStat(EGrantMoneyStat::Experience, FMath::Max(0.0f, TotalExperience));
		bRestoringProgress = false;
	}

	UE_LOG(LogTemp, Log, TEXT("LevelComponent: %s restored to level %d (%.1f XP into it, %.0f XP in total)."), *GetNameSafe(GetOwner()), Level, XpIntoLevel, TotalExperience);
}

float ULevelComponent::GetProgressFraction() const
{
	const float ToNext = GetXpToNextLevel();
	return ToNext > 0.0f ? FMath::Clamp(XpIntoLevel / ToNext, 0.0f, 1.0f) : 0.0f;
}

void ULevelComponent::HandleStatChanged(EGrantMoneyStat Stat, float OldValue, float NewValue)
{
	if (Stat != EGrantMoneyStat::Experience || NewValue <= OldValue || bRestoringProgress)
	{
		return;
	}

	XpIntoLevel += (NewValue - OldValue);

	// A loop, not a single check: one big pickup can cross more than one threshold, and each level
	// gained fires its own event, in order, with no level skipped.
	while (XpIntoLevel >= GetThreshold(Level))
	{
		XpIntoLevel -= GetThreshold(Level);
		const int32 PreviousLevel = Level;
		++Level;

		UE_LOG(LogTemp, Log, TEXT("LevelComponent: %s reached level %d (%.1f XP into it)."), *GetNameSafe(GetOwner()), Level, XpIntoLevel);
		OnLevelUp.Broadcast(Level, PreviousLevel);
	}
}
