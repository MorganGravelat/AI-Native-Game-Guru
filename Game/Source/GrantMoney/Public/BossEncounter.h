// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "RunController.h"
#include "BossEncounter.generated.h"

class AEnemyBase;
class AEnemySpawner;
class UHealthComponent;
class USoundBase;

UENUM(BlueprintType)
enum class EBossEncounterState : uint8
{
	// The run has not reached BossPhase yet.
	Waiting,
	// BossPhase started but the boss is not in the world yet: placing it, or waiting to retry after a failed placement.
	Spawning,
	// The boss is alive.
	Fighting,
	// The boss died and the run accepted it: it was won, or (SCRUM-X5) the portal phase began.
	Defeated,
	// Every placement attempt failed. The run is stuck in BossPhase and the HUD says why (GetSpawnDiagnostic).
	Failed,
	// The run ended (for example the player died) before the boss was defeated.
	Cancelled
};

/**
 * Runs the one boss fight of a run. When the ARunController enters BossPhase it spawns exactly one
 * BossClass at a location validated by the level's AEnemySpawner (FindSpawnLocationForClass: playable cells,
 * ground, clearance), starts its emergence, and watches it. The boss's death tells the run once
 * (ARunController::RequestBossDefeated): the run then wins, or opens the portal phase on a campaign level
 * that has another level after it (SCRUM-X5).
 *
 * A level definition can change the boss without a new class: BossHealthMultiplier and
 * BossDamageMultiplier scale it (AEnemyBase::ApplyDifficultyScaling), and bTintBoss recolours a slime boss.
 *
 *  - Normal slimes that are alive stay alive. Whether new ones spawn is the run's policy
 *    (ARunController::bAllowNormalSpawnsInBossPhase, off by default).
 *  - A failed placement is retried every SpawnRetryIntervalSeconds, at most MaxSpawnAttempts times in total.
 *    Each failure is logged and shown by the HUD (GetSpawnDiagnostic); after the last one the encounter is
 *    Failed and the message stays, so the run can never sit in an empty boss phase without saying so.
 *  - Once the run is Won or Lost the encounter cancels its retries and ignores the boss's death, so a late
 *    callback cannot change a finished run. The state machine only ever moves forward.
 *
 * The game mode creates one (or uses a level's own, to change BossClass, name or retry numbers) and binds it
 * to the run controller. The HUD reads GetBoss, IsArrivalMessageVisible and GetSpawnDiagnostic.
 */
UCLASS()
class GRANTMONEY_API ABossEncounter : public AActor
{
	GENERATED_BODY()

public:
	ABossEncounter();

	// The boss to spawn. Defaults to ABossSlimeEnemy.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss")
	TSubclassOf<AEnemyBase> BossClass;

	// Shown above the boss health bar.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss")
	FString BossDisplayName = TEXT("Slime Boss");

	// Multiplies the boss's max health and damage when it spawns (SCRUM-X5; set per level). 1 = unchanged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss", meta = (ClampMin = "0.1"))
	float BossHealthMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss", meta = (ClampMin = "0.1"))
	float BossDamageMultiplier = 1.0f;

	// On: a boss that has a body colour (ABossSlimeEnemy) takes BossColor instead of its own.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss")
	bool bTintBoss = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss", meta = (EditCondition = "bTintBoss"))
	FLinearColor BossColor = FLinearColor(0.7f, 0.1f, 1.6f);

	// Ground-plane distance from the player at which the boss may appear.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Spawn", meta = (ClampMin = "0.0", Units = "cm"))
	float MinSpawnDistance = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Spawn", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxSpawnDistance = 1200.0f;

	// Total placement attempts (each one is a full bounded search by the spawner) before giving up.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Spawn", meta = (ClampMin = "1"))
	int32 MaxSpawnAttempts = 5;

	// Game seconds between a failed attempt and the next.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Spawn", meta = (ClampMin = "0.05", Units = "s"))
	float SpawnRetryIntervalSeconds = 1.0f;

	// How long the "Boss Arrived" message stays on screen after the boss appears.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|UI", meta = (ClampMin = "0.0", Units = "s"))
	float ArrivalMessageSeconds = 4.0f;

	// Played (not positioned) when the boss appears, after the level music is stopped. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio")
	TSoftObjectPtr<USoundBase> ArrivalSound;

	// How loud the arrival sound is. Above 1 makes it stand out over the other sounds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float ArrivalSoundVolume = 1.3f;

	// Starts once the arrival sound has finished, and plays until the run ends. Turn on Looping in the Sound
	// Wave so it repeats. Empty means there is no music during the fight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio")
	TSoftObjectPtr<USoundBase> BossMusic;

	// Seconds the level music takes to fade out when the boss appears.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio", meta = (ClampMin = "0.0", Units = "s"))
	float LevelMusicFadeOutSeconds = 0.4f;

	// Seconds the boss music takes to fade in.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio", meta = (ClampMin = "0.0", Units = "s"))
	float BossMusicFadeInSeconds = 1.0f;

	// Listens to the run for BossPhase and for the end of the run. Safe to call again with the same run.
	// If the run is already in BossPhase, the fight starts now.
	void BindToRunController(ARunController* InRunController);

	// Uses this spawner for placement instead of the first one in the level. For tests and custom setups.
	void SetSpawner(AEnemySpawner* InSpawner);

	// Finds the one encounter in World, or null.
	static ABossEncounter* Find(const UWorld* World);

	// One placement attempt: counts it, spawns the boss on success, otherwise schedules the retry or fails.
	// Does nothing unless the encounter is Spawning and the run is still in BossPhase. Public so tests can
	// step the retries without waiting for the timer.
	void AttemptSpawn();

	UFUNCTION(BlueprintPure, Category = "Boss")
	EBossEncounterState GetState() const { return State; }

	// The boss while Fighting (and after it died until it is destroyed), else null.
	UFUNCTION(BlueprintPure, Category = "Boss")
	AEnemyBase* GetBoss() const;

	int32 GetSpawnAttempts() const { return SpawnAttempts; }

	// Times a boss has been spawned this run. Never above 1.
	int32 GetBossSpawnCount() const { return BossSpawnCount; }

	// True for ArrivalMessageSeconds of game time after the boss appears.
	UFUNCTION(BlueprintPure, Category = "Boss")
	bool IsArrivalMessageVisible() const;

	// Why the boss is not here, while Spawning (after a failed attempt) or Failed; empty otherwise.
	UFUNCTION(BlueprintPure, Category = "Boss")
	FString GetSpawnDiagnostic() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleBossPhaseStarted();

	UFUNCTION()
	void HandleRunStateChanged(EGrantMoneyRunState OldState, EGrantMoneyRunState NewState);

	UFUNCTION()
	void HandleBossDeath(UHealthComponent* DepletedHealth, AActor* DamageCauser);

	void BeginEncounter();
	void CancelPendingWork();

	// Stops the level music, plays the arrival sound, then (once it has finished) starts the boss music.
	void StartBossAudio();
	void StartBossMusic();
	AEnemySpawner* ResolveSpawner();

	EBossEncounterState State = EBossEncounterState::Waiting;

	UPROPERTY(Transient)
	TWeakObjectPtr<ARunController> RunController;

	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemySpawner> SpawnerOverride;

	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemyBase> Boss;

	FTimerHandle RetryTimer;
	FTimerHandle BossMusicTimer;
	int32 SpawnAttempts = 0;
	int32 BossSpawnCount = 0;
	double ArrivalTime = -1.0;
	FString LastFailureReason;
};
