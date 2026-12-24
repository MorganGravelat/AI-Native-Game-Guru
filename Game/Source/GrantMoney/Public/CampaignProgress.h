// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

/**
 * Where a run is in the campaign, as pure rules (SCRUM-X5). No world, no subsystems: just the ordered
 * list of levels, which one is being played, and the totals carried from the levels already cleared.
 * UGrantMoneyCampaign owns one and adds the parts that need the game (selecting the level to build,
 * carrying the player's progress, loading the map).
 *
 * Two modes:
 *  - Campaign: the levels in LevelOrder are played in order. Every level but the last ends at its portal;
 *    the last ends the run with Victory when its boss dies.
 *  - Single level: one level on its own (the Highlands map, level select, or re-recording Module 3).
 *    It is always "the final level": the boss's death is Victory and no portal appears.
 */
struct GRANTMONEY_API FCampaignProgress
{
	// The campaign's levels, first to last.
	TArray<FName> LevelOrder;

	// A new campaign run from the first level. Totals are cleared.
	void StartCampaign();

	// A new single-level run on Id. Totals are cleared. False (and no change) for NAME_None.
	bool StartSingleLevel(FName Id);

	// A new campaign run that begins on Id instead of the first level (a developer jump). Totals are
	// cleared. False (and no change) if Id is not in LevelOrder.
	bool StartCampaignAt(FName Id);

	// Starts the same kind of run again from its beginning: the campaign from its first level, or the
	// same single level. Totals are cleared.
	void Reset();

	// Leaves the current level through its portal: counts it as cleared, adds LevelSurvivalSeconds to the
	// carried time and moves to the next level. False (and no change at all) on the final level or in
	// single-level mode.
	bool Advance(float LevelSurvivalSeconds);

	// Counts the current level as cleared without moving on (the final boss died). Does nothing the
	// second time for the same level.
	void RecordLevelCleared(float LevelSurvivalSeconds);

	bool IsCampaign() const { return !bSingleLevel; }
	bool IsSingleLevel() const { return bSingleLevel; }

	// True when nothing follows the current level: single-level mode, or the campaign's last level.
	bool IsFinalLevel() const;

	// True when the boss's death on the current level should open a portal instead of winning the run.
	bool BossDefeatOpensPortal() const { return !IsFinalLevel(); }

	// The level being played. NAME_None for a campaign with no levels.
	FName GetCurrentLevelId() const;

	// The level after this one, or NAME_None on the final level.
	FName GetNextLevelId() const;

	// 1-based position of the current level in the run. Always 1 in single-level mode.
	int32 GetLevelNumber() const { return bSingleLevel ? 1 : CurrentIndex + 1; }

	// How many levels the run has. 1 in single-level mode.
	int32 GetLevelCount() const { return bSingleLevel ? 1 : LevelOrder.Num(); }

	int32 GetLevelsCleared() const { return LevelsCleared; }

	// Survival time of the levels already cleared this run.
	float GetCarriedSurvivalSeconds() const { return CarriedSurvivalSeconds; }

	// Carried time plus the time survived so far on the current level.
	float GetTotalSurvivalSeconds(float CurrentLevelSeconds) const { return CarriedSurvivalSeconds + FMath::Max(0.0f, CurrentLevelSeconds); }

private:
	void ClearTotals();

	int32 CurrentIndex = 0;
	bool bSingleLevel = false;
	FName SingleLevelId;

	int32 LevelsCleared = 0;
	float CarriedSurvivalSeconds = 0.0f;

	// True once the current level has been counted in LevelsCleared, so it is never counted twice.
	bool bCurrentLevelCleared = false;
};
