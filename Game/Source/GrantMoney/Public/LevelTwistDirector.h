// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemySpawnPlacement.h"
#include "GameFramework/Actor.h"
#include "GrantMoneyLevelDefinition.h"
#include "LevelTwistDirector.generated.h"

class AEnemySpawner;
class AGroundTelegraphAttack;
class ARunController;

/** When a level's twist happens, as pure timing: once after FirstDelaySeconds, then every IntervalSeconds. */
struct GRANTMONEY_API FLevelTwistTimer
{
	float FirstDelaySeconds = 25.0f;
	float IntervalSeconds = 30.0f;

	// Moves the timer by DeltaSeconds of game time. Returns true when a twist is due. At most one is
	// reported per call, so a long frame never causes a burst.
	bool Advance(float DeltaSeconds);

	// Seconds until the next twist.
	float GetSecondsToNext() const { return FMath::Max(0.0f, NextAtSeconds() - ElapsedSeconds); }

	int32 GetFiredCount() const { return FiredCount; }

	void Reset();

private:
	float NextAtSeconds() const;

	float ElapsedSeconds = 0.0f;
	int32 FiredCount = 0;
};

/**
 * Runs one level's encounter twist (SCRUM-X5): the small extra thing that makes a level play
 * differently from the others, on top of its enemy mix. It is data: FLevelTwistSettings in the level
 * definition says which twist and how often, and a level whose twist is None gets no director at all.
 *
 *  - FlyerSwarm (Desert): every so often Count Flyers arrive at once from all around the player. They
 *    are extra: they ignore the spawner's roster and its cap.
 *  - FireEruptions (Hell): every so often Count red circles appear around the player and erupt after
 *    FuseSeconds (AGroundTelegraphAttack, the same telegraph the Spitter uses). The first is aimed
 *    where the player is heading.
 *
 * The timer runs only while the run is being played: Active, BossPhase or PortalPhase, not paused.
 * GrantMoney.LevelTwist 0 turns every director off; GrantMoney.TwistNow fires one immediately.
 */
UCLASS()
class GRANTMONEY_API ALevelTwistDirector : public AActor
{
	GENERATED_BODY()

public:
	ALevelTwistDirector();

	virtual void Tick(float DeltaSeconds) override;

	// What this director does. Set before the run starts (the GameMode copies it from the level definition).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist")
	FLevelTwistSettings Settings;

	// Multiplies the eruption damage (the level's enemy damage multiplier).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.0f;

	// Off = the timer does nothing. TriggerNow still works.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist")
	bool bTwistEnabled = true;

	// When true (the default) the timer only runs while an ARunController is Active, in BossPhase or in PortalPhase.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist")
	bool bRequireRun = true;

	// The telegraph an eruption uses. Defaults to AGroundTelegraphAttack.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist")
	TSubclassOf<AGroundTelegraphAttack> EruptionClass;

	// Applies new settings and restarts the timer.
	void Configure(const FLevelTwistSettings& InSettings, float InDamageMultiplier);

	// Moves the timer forward and fires the twist when it is due. Tick calls it unless the game is paused.
	void AdvanceTwist(float DeltaSeconds);

	// Fires the twist now. Returns how many things it made (Flyers spawned or circles started).
	int32 TriggerNow();

	// True if the run (or bRequireRun being off) currently lets the timer run.
	bool IsTwistAllowed() const;

	int32 GetTriggerCount() const { return TriggerCount; }
	const FLevelTwistTimer& GetTimer() const { return Timer; }

	// The eruptions started by the last TriggerNow, for tests.
	const TArray<TWeakObjectPtr<AGroundTelegraphAttack>>& GetLastEruptions() const { return LastEruptions; }

	// Test and custom-setup hooks: use these instead of looking them up in the level.
	void SetSpawner(AEnemySpawner* InSpawner);
	void SetRunController(ARunController* InRunController);
	void SetTargetOverride(AActor* InTarget);
	void SetArenaOverride(const FSpawnArena& InArena);
	void SetRandomSeed(int32 Seed);

	// Turns every director's timer on or off (GrantMoney.LevelTwist).
	static void SetTwistsGloballyEnabled(bool bEnabled);
	static bool AreTwistsGloballyEnabled();

	// The first director in a world, or null.
	static ALevelTwistDirector* Find(const UWorld* World);

	// Where the circles of one eruption land around a target: the first at the target's position moved
	// along its velocity for LeadSeconds, the rest spread evenly around it (starting at StartAngleRadians)
	// alternately at the full and at half the ScatterRadius. Pure, so it is tested without a world.
	static void ComputeEruptionPoints(const FVector& TargetLocation, const FVector& TargetVelocity, float LeadSeconds, int32 Count, float ScatterRadius, float StartAngleRadians, TArray<FVector>& OutPoints);

private:
	int32 TriggerFlyerSwarm();
	int32 TriggerFireEruptions();
	AActor* ResolveTarget() const;
	AEnemySpawner* ResolveSpawner() const;
	bool ResolveArena(FSpawnArena& OutArena) const;

	FLevelTwistTimer Timer;
	int32 TriggerCount = 0;
	FRandomStream RandomStream;

	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemySpawner> SpawnerOverride;

	UPROPERTY(Transient)
	mutable TWeakObjectPtr<ARunController> RunController;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> TargetOverride;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AGroundTelegraphAttack>> LastEruptions;

	FSpawnArena ArenaOverride;
	bool bArenaOverridden = false;
};
