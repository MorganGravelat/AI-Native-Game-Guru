// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "EnemyRoster.generated.h"

class AEnemyBase;

/**
 * One line of a spawner's roster (SCRUM-X3): an enemy type, how often it is picked, when in the run it
 * starts showing up, and how many may be alive at once.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FEnemyRosterEntry
{
	GENERATED_BODY()

	// The enemy to spawn. Leave empty to use the spawner's own EnemyClass (the slime Blueprint on
	// BP_EnemySpawner), so the Module 3 setting keeps deciding what the basic enemy is.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roster")
	TSubclassOf<AEnemyBase> EnemyClass;

	// How likely this entry is to be picked, relative to the other entries that are available right now.
	// 10 next to a 1 means ten times as often. 0 turns the entry off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roster", meta = (ClampMin = "0.0"))
	float Weight = 1.0f;

	// Survival time (seconds into the run) from which this enemy may appear. 0 = from the start.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roster", meta = (ClampMin = "0.0", Units = "s"))
	float StartSeconds = 0.0f;

	// Most of this type alive at once (from this spawner). 0 = no limit beyond the spawner's own cap.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roster", meta = (ClampMin = "0"))
	int32 MaxAlive = 0;

	// How many arrive together when this entry is picked. They spawn close to each other and each one
	// still counts toward MaxAlive and the spawner's cap.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roster", meta = (ClampMin = "1"))
	int32 PackSize = 1;

	FEnemyRosterEntry() = default;

	FEnemyRosterEntry(TSubclassOf<AEnemyBase> InEnemyClass, float InWeight, float InStartSeconds, int32 InMaxAlive = 0, int32 InPackSize = 1)
		: EnemyClass(InEnemyClass), Weight(InWeight), StartSeconds(InStartSeconds), MaxAlive(InMaxAlive), PackSize(InPackSize)
	{
	}
};

/** Pure roster rules: which entries are available and which one a random roll picks. No world access. */
class GRANTMONEY_API FEnemyRoster
{
public:
	// True if the entry may be picked: it has weight, the run has reached StartSeconds, and fewer than
	// MaxAlive of its type are alive (when MaxAlive is set).
	static bool IsEligible(const FEnemyRosterEntry& Entry, float ElapsedSeconds, int32 AliveOfType);

	// Picks an entry by weight among the eligible ones. Roll01 is a random number in 0..1. AliveCounts[i] is
	// how many of entry i's type are alive (a missing count is treated as 0). Returns INDEX_NONE if nothing
	// is eligible.
	static int32 SelectIndex(TConstArrayView<FEnemyRosterEntry> Entries, float ElapsedSeconds, TConstArrayView<int32> AliveCounts, float Roll01);

	// Deals the StartSeconds of the entries that are not there from the start out again at random, so a level
	// brings the same enemy types at the same times but in a different order each run.
	static void ShuffleOrder(TArray<FEnemyRosterEntry>& Entries, const FRandomStream& Stream);

	// How many enemies to spawn for a picked entry: its PackSize, cut down so that neither its MaxAlive nor
	// the spawner's free slots are exceeded. 0 when there is no room at all.
	static int32 ComputePackCount(const FEnemyRosterEntry& Entry, int32 AliveOfType, int32 FreeSlots);
};
