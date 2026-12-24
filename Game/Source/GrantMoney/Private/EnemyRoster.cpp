// Fill out your copyright notice in the Description page of Project Settings.

#include "EnemyRoster.h"

#include "EnemyBase.h"

bool FEnemyRoster::IsEligible(const FEnemyRosterEntry& Entry, float ElapsedSeconds, int32 AliveOfType)
{
	if (Entry.Weight <= 0.0f || ElapsedSeconds < Entry.StartSeconds)
	{
		return false;
	}

	return Entry.MaxAlive <= 0 || AliveOfType < Entry.MaxAlive;
}

int32 FEnemyRoster::SelectIndex(TConstArrayView<FEnemyRosterEntry> Entries, float ElapsedSeconds, TConstArrayView<int32> AliveCounts, float Roll01)
{
	const auto AliveAt = [&AliveCounts](int32 Index)
	{
		return AliveCounts.IsValidIndex(Index) ? AliveCounts[Index] : 0;
	};

	float TotalWeight = 0.0f;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		if (IsEligible(Entries[Index], ElapsedSeconds, AliveAt(Index)))
		{
			TotalWeight += Entries[Index].Weight;
		}
	}

	if (TotalWeight <= 0.0f)
	{
		return INDEX_NONE;
	}

	// Walk the eligible entries until the roll falls inside one's share. The last eligible entry is the
	// fallback, so a roll of exactly 1 (or rounding) still picks something.
	float Remaining = FMath::Clamp(Roll01, 0.0f, 1.0f) * TotalWeight;
	int32 LastEligible = INDEX_NONE;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		if (!IsEligible(Entries[Index], ElapsedSeconds, AliveAt(Index)))
		{
			continue;
		}

		LastEligible = Index;
		if (Remaining < Entries[Index].Weight)
		{
			return Index;
		}

		Remaining -= Entries[Index].Weight;
	}

	return LastEligible;
}

void FEnemyRoster::ShuffleOrder(TArray<FEnemyRosterEntry>& Entries, const FRandomStream& Stream)
{
	TArray<int32> Later;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		if (Entries[Index].StartSeconds > 0.0f)
		{
			Later.Add(Index);
		}
	}

	for (int32 Index = Later.Num() - 1; Index > 0; --Index)
	{
		Swap(Entries[Later[Index]].StartSeconds, Entries[Later[Stream.RandRange(0, Index)]].StartSeconds);
	}
}

int32 FEnemyRoster::ComputePackCount(const FEnemyRosterEntry& Entry, int32 AliveOfType, int32 FreeSlots)
{
	int32 Count = FMath::Max(1, Entry.PackSize);
	if (Entry.MaxAlive > 0)
	{
		Count = FMath::Min(Count, Entry.MaxAlive - AliveOfType);
	}

	return FMath::Max(0, FMath::Min(Count, FreeSlots));
}
