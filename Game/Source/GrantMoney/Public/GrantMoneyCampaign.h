// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CampaignProgress.h"
#include "GrantMoneyLevelDefinition.h"
#include "MainMenuLogic.h"
#include "PlayerRunSnapshot.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GrantMoneyCampaign.generated.h"

class UGrantMoneyLevelSelection;
class UWorld;

/**
 * The run across levels (SCRUM-X5). A run is three levels in order (Grassy Plains, Desert, Hell) joined
 * by portals, or one level on its own. Every level is a fresh load of the same map file, so what must
 * outlive the load lives here, on the game instance: which level the run is on (FCampaignProgress),
 * the totals of the levels already cleared, and the player's carried progress (FPlayerRunSnapshot).
 *
 * It works together with UGrantMoneyLevelSelection, which stays the one place that says what the next
 * map load builds. This class tells it which level to select and follows it when something else
 * changes the selection (the SCRUM-X2 console commands).
 *
 * What happens with nothing chosen (Play pressed in the Editor, no menu yet): the run is the campaign,
 * on its first level, and that level is the map exactly as it is set up in the Editor (nothing is
 * selected, so nothing is applied). The boss's death there opens the portal to the Desert.
 * StartSingleLevel(PlainsId) gives the Module 3 flow instead: the boss's death is Victory.
 *
 * The GameMode drives it: PrepareWorld from InitGame, RestorePlayer once the new player has begun play,
 * CapturePlayer and AdvanceToNextLevel when the portal is entered, RecordLevelCleared on Victory.
 */
UCLASS()
class GRANTMONEY_API UGrantMoneyCampaign : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// The game instance's campaign, or null (for example in a test world with no game instance).
	static UGrantMoneyCampaign* Get(const UObject* WorldContextObject);

	// The campaign's levels in order: Plains, Desert, Hell.
	static TArray<FName> MakeDefaultLevelOrder();

	// ---- Starting and moving a run. None of these load the map: call Travel afterwards. ----

	// A new campaign run from the first level, with nothing carried.
	UFUNCTION(BlueprintCallable, Category = "Campaign")
	void StartCampaign();

	// A new run of one level on its own (no portal; its boss's death is Victory), with nothing carried.
	// False (and no change) if Id is not a known level.
	UFUNCTION(BlueprintCallable, Category = "Campaign")
	bool StartSingleLevel(FName Id);

	// A new campaign run that begins on a later level, with nothing carried (a developer jump).
	// False (and no change) if Id is not one of the campaign's levels.
	UFUNCTION(BlueprintCallable, Category = "Campaign")
	bool StartCampaignAt(FName Id);

	// Moves the campaign to its next level, counting the current one as cleared with
	// LevelSurvivalSeconds of survival time. The carried player snapshot is kept. False (and no change)
	// on the final level or in single-level mode.
	UFUNCTION(BlueprintCallable, Category = "Campaign")
	bool AdvanceToNextLevel(float LevelSurvivalSeconds = 0.0f);

	// Starts the same kind of run again from its beginning with nothing carried: the campaign from its
	// first level, or the same single level. What Restart does.
	UFUNCTION(BlueprintCallable, Category = "Campaign")
	void ResetRun();

	// Loads the map again, which builds the current level.
	static void Travel(const UObject* WorldContextObject);

	// ---- Reading the run. ----

	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool IsCampaign() const { return Progress.IsCampaign(); }

	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool IsSingleLevel() const { return Progress.IsSingleLevel(); }

	// True when the current level's boss ends the run (single level, or the campaign's last level).
	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool IsFinalLevel() const { return Progress.IsFinalLevel(); }

	// True from the moment a level's run starts until a new run is started or reset. A menu can use it
	// to tell "a run is being played" from "nothing has started yet".
	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool HasRunInProgress() const { return bRunInProgress; }

	UFUNCTION(BlueprintPure, Category = "Campaign")
	FName GetCurrentLevelId() const { return Progress.GetCurrentLevelId(); }

	// The current level's definition, with the selection's seed/hills overrides when it is the selected
	// level. False if the level has no definition.
	bool GetCurrentDefinition(FGrantMoneyLevelDefinition& OutDefinition) const;

	// "Desert". The Id as text if the level has no definition.
	UFUNCTION(BlueprintPure, Category = "Campaign")
	FText GetCurrentLevelDisplayName() const;

	// 1-based position of the current level in the run, and how many levels the run has (1 and 1 for a single level).
	UFUNCTION(BlueprintPure, Category = "Campaign")
	int32 GetLevelNumber() const { return Progress.GetLevelNumber(); }

	UFUNCTION(BlueprintPure, Category = "Campaign")
	int32 GetLevelCount() const { return Progress.GetLevelCount(); }

	UFUNCTION(BlueprintPure, Category = "Campaign")
	int32 GetLevelsCleared() const { return Progress.GetLevelsCleared(); }

	// Survival time of the levels already cleared this run.
	UFUNCTION(BlueprintPure, Category = "Campaign")
	float GetCarriedSurvivalSeconds() const { return Progress.GetCarriedSurvivalSeconds(); }

	const FCampaignProgress& GetProgress() const { return Progress; }
	const TArray<FName>& GetLevelOrder() const { return Progress.LevelOrder; }

	// ---- What the GameMode calls. ----

	// Makes the campaign agree with what is selected, then applies the selection to the level's map
	// actors. Call from InitGame, before any actor begins play. Returns how many actors were changed.
	int32 PrepareWorld(UWorld* World);

	// Follows the level selection if something outside the campaign changed it: nothing selected = the
	// campaign's first level; a campaign level = the campaign on that level; any other level = that
	// level on its own. Does nothing when they already agree. PrepareWorld calls it.
	void SyncWithSelection();

	// The level's run has started.
	void NotifyLevelStarted() { bRunInProgress = true; }

	// Saves Player's progress for the next level.
	void CapturePlayer(const AActor* Player);

	// Puts the saved progress on the level's new player. The snapshot is what the player arrived on this
	// level with, so it is applied again if the same level is loaded again (a developer reloading it),
	// but never twice to the same player. False if there was nothing to restore (the first level of a
	// run) or this player already has it.
	bool RestorePlayer(AActor* Player);

	// Counts the current level as cleared without moving on (the final boss died).
	void RecordLevelCleared(float LevelSurvivalSeconds) { Progress.RecordLevelCleared(LevelSurvivalSeconds); }

	bool HasCarriedPlayer() const { return Snapshot.bValid; }
	const FPlayerRunSnapshot& GetSnapshot() const { return Snapshot; }

	// How much of max health the player gets back on arriving at the next level, on top of what they
	// left with (0.25 = a quarter).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Campaign", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ArrivalHealFraction = 0.25f;

	// Uses this selection instead of the game instance's. For tests.
	void SetLevelSelection(UGrantMoneyLevelSelection* InSelection);

	// ---- The main menu (SCRUM-X6). ----

	// Whether the main menu has been left this session. It lives here because, like the run itself, it
	// has to outlive the map reloads of Restart and portal travel: the menu is shown once per session.
	FMainMenuSession& GetMenuSession() { return MenuSession; }
	const FMainMenuSession& GetMenuSession() const { return MenuSession; }

private:
	UGrantMoneyLevelSelection* ResolveSelection() const;
	void EnsureLevelOrder();

	// Makes the selection build the current level. The campaign's first level is "nothing selected", so
	// it plays as set up in the Editor.
	void SelectCurrentLevel();

	// Forgets the carried player and marks the run as not started: every new run begins with this.
	void ClearCarriedState();

	FCampaignProgress Progress;

	UPROPERTY(Transient)
	FPlayerRunSnapshot Snapshot;

	UPROPERTY(Transient)
	TObjectPtr<UGrantMoneyLevelSelection> SelectionOverride;

	// The player Snapshot was last put on, so it is never applied to the same player twice.
	TWeakObjectPtr<AActor> RestoredPlayer;

	bool bRunInProgress = false;

	FMainMenuSession MenuSession;
};
