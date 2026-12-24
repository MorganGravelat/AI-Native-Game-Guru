// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyRoster.h"
#include "EnemySpawnPlacement.h"
#include "GameFramework/Actor.h"
#include "EnemySpawner.generated.h"

class AEnemyBase;
class ARunController;

// What one SpawnBatch call did. Requested = Spawned + SkippedNoPosition + SkippedByCap.
struct FEnemySpawnBatchResult
{
	int32 Requested = 0;
	int32 Spawned = 0;

	// Enemies skipped because every placement attempt failed (map edge, wall, prop, other enemy).
	int32 SkippedNoPosition = 0;

	// Enemies skipped because the current cap (GetCurrentMaxActiveEnemies) was reached.
	int32 SkippedByCap = 0;
};

/**
 * Spawns enemies around the player, for as long as the run is Active. Reusable: put one in a level (or
 * a Blueprint child) and change the properties, or use several with different enemy classes. If the
 * level has none, the game mode spawns a default one for slimes.
 *
 * Spawning is not a fixed rate: it ramps up as the run goes on, from slow and small to fast and large.
 * Difficulty follows the ARunController's survival time (GetElapsedSeconds), going from 0 at the start of
 * the run to 1 when the round timer runs out (GetRampSeconds) and staying at 1 after that (through BossPhase, though
 * spawning itself stops there — see IsSpawningAllowed). Since GetElapsedSeconds is itself frozen outside
 * the Active state, difficulty cannot progress while paused or during BossPhase either. At difficulty 0
 * the spawner uses the "AtStart" values below; at 1, the "AtEnd" values; in between it interpolates,
 * eased by DifficultyCurveExponent (or reshaped by DifficultyCurve if one is set) so the default feel
 * already begins gently and saves the busiest pressure for the end (SCRUM-37). Every
 * GetCurrentSpawnInterval() seconds of game time it tries to spawn GetCurrentBatchSize() enemies of
 * EnemyClass:
 *  - Position: a random point in the ring MinSpawnDistance..MaxSpawnDistance around the player (ground
 *    plane). A point is accepted only if the whole capsule footprint is on playable map cells
 *    (FSpawnArena), a downward trace finds the ground within GroundHeightTolerance of the map's tile
 *    height, and the enemy's capsule, with ClearancePadding added, overlaps nothing that blocks pawns.
 *  - Each enemy gets at most MaxPlacementAttempts tries. If none works it is skipped, not forced.
 *  - The cap: enemies that are alive and not yet removed count toward GetCurrentMaxActiveEnemies(),
 *    including ones still emerging. A dead or removed enemy frees its slot immediately, and the next
 *    batch replaces it.
 *  - The enemy's collision capsule is placed on the ground and it starts emerging (AEnemyBase::BeginEmergence).
 *
 * What it spawns (SCRUM-X3): each slot of a batch picks one entry of Roster at random by weight, among the
 * entries whose StartSeconds the run has reached and whose MaxAlive is not used up (FEnemyRoster). An
 * entry with a PackSize above 1 brings that many at once, close together. The default roster is slimes
 * from the start, then flyers, archers, spitters and brutes phasing in (MakeDefaultRoster); an entry with
 * no class means "EnemyClass", so the slime Blueprint set on BP_EnemySpawner is still the basic enemy.
 * An empty Roster is the Module 3 behaviour: only EnemyClass. SetRoster swaps the roster at runtime (per
 * level), SetSwarmMode forces full pressure regardless of the run state (the portal charge), and
 * SetSpawningEnabled(false) stops the timer without touching anything else.
 *
 * Enemies the player has outrun do not stay behind (AdvanceLeftBehind): beyond LeftBehindDistance they sink
 * into the ground and a few seconds later rise again in the normal spawn ring. Only a player who keeps going fast
 * meets some of them ahead. So do enemies stuck on a long climb. After a lot of kills in a short time nothing
 * spawns or comes back for BreatherSeconds.
 *
 * It spawns only while the ARunController in the level is Active, so it stops in BossPhase, and it
 * does nothing while the game is paused. Without a run controller it stays idle unless
 * bRequireActiveRun is turned off (difficulty then stays at the "AtStart" values unless
 * SetElapsedSecondsOverride is used).
 */
UCLASS()
class GRANTMONEY_API AEnemySpawner : public AActor
{
	GENERATED_BODY()

public:
	AEnemySpawner();

	virtual void Tick(float DeltaSeconds) override;

	// The enemy to spawn. Defaults to ASlimeEnemy.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning")
	TSubclassOf<AEnemyBase> EnemyClass;

	// The enemy mix. Each batch slot picks one entry by weight among those available at the current
	// survival time. An entry with no class uses EnemyClass above. Empty = only EnemyClass, as in Module 3.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Roster")
	TArray<FEnemyRosterEntry> Roster;

	// On: RandomizeEnemyOrder mixes up which enemy type arrives when. The game mode calls it once per level.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Roster")
	bool bRandomEnemyOrder = true;

	// An enemy further than this from the player (ground plane) sinks into the ground and comes up again
	// between MinSpawnDistance and MaxSpawnDistance. Never less than a little beyond MaxSpawnDistance, or fresh
	// enemies would sink at once. 0 = enemies stay behind.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "cm"))
	float LeftBehindDistance = 2800.0f;

	// How long such an enemy is gone, counted from when it starts to sink: somewhere between these two, so a crowd
	// does not return together.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "s"))
	float ReturnSecondsMin = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "s"))
	float ReturnSecondsMax = 9.0f;

	// An enemy that has climbed this long and is still well below the player counts as left behind too. High cliffs
	// would otherwise collect a crowd hanging on the wall. 0 = it climbs on, however long it takes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "s"))
	float MaxClimbSeconds = 3.0f;

	// How often (0 to 1) such an enemy comes up ahead of a player at AheadFullSpeed or faster, instead of anywhere
	// around them. Less at lower speeds, and never below AheadMinSpeed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReappearAheadChance = 0.35f;

	// The player's speed, averaged over a second or two, so a single dash does not count. They start at 600.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "cm/s"))
	float AheadMinSpeed = 850.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "cm/s"))
	float AheadFullSpeed = 1500.0f;

	// They come up beyond the normal ring: from MaxSpawnDistance to this much further.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "cm"))
	float AheadExtraDistance = 700.0f;

	// At least this long between two of them.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", Units = "s"))
	float AheadGapSeconds = 1.5f;

	// "Ahead" is within this angle to either side of the player's direction.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Left Behind", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float ReappearAheadAngle = 35.0f;

	// Breathing room: once this part of the enemies allowed right now has been killed within a few seconds
	// (BreatherWindowSeconds), nothing spawns or comes back for BreatherSeconds. 0 seconds = never.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Breather", meta = (ClampMin = "0.0", Units = "s"))
	float BreatherSeconds = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Breather", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float BreatherKillFraction = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Breather", meta = (ClampMin = "0.1", Units = "s"))
	float BreatherWindowSeconds = 5.0f;

	// Never for fewer kills than this, or the first minute would be all breathers.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Breather", meta = (ClampMin = "1"))
	int32 BreatherMinKills = 10;

	// Members of a pack spawn within this distance of the first one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning|Roster", meta = (ClampMin = "0.0", Units = "cm"))
	float PackSpreadRadius = 250.0f;

	// Off = the spawn timer does nothing (GrantMoney.SpawnerEnabled 0). SpawnBatch and SpawnEnemyOfClass
	// still work when called directly.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning")
	bool bSpawningEnabled = true;

	// In swarm mode the spawn interval is multiplied by this (below 1 = even faster than the end of the run).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.05", ClampMax = "4.0"))
	float SwarmIntervalScale = 0.7f;

	// Level difficulty (SCRUM-X5): every enemy this spawner makes has its max health and its damage
	// multiplied by these (AEnemyBase::ApplyDifficultyScaling). 1 = unchanged. The GameMode sets them from
	// the level definition.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.1"))
	float EnemyHealthMultiplier = 1.0f;

	// Enemies also get tougher as the run goes on: EnemyHealthMultiplier is multiplied by a further 1 at difficulty
	// 0, rising to this at difficulty 1. Set when an enemy spawns; those already alive do not change.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.1"))
	float EnemyHealthGrowth = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.1"))
	float EnemyDamageMultiplier = 1.0f;

	// On: a spot is only accepted if the straight line from it to the player stays on the map
	// (FSpawnArena::IsSegmentPlayable). For levels with gaps in them (Hell), where an enemy spawned across
	// a gap would walk into the wall. Off = the Module 3 behaviour.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	bool bRequireClearPathToPlayer = false;

	// Closest an enemy may spawn to the player, measured on the ground plane.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning", meta = (ClampMin = "0.0", Units = "cm"))
	float MinSpawnDistance = 900.0f;

	// Farthest an enemy may spawn from the player. Values below the minimum are treated as the minimum.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxSpawnDistance = 1500.0f;

	// How spawning ramps up over the run: interval shrinks and batch size and the cap grow from the
	// "AtStart" values to the "AtEnd" values as the run's survival time goes from 0 to the end of the
	// round timer (GetRampSeconds), then holds at the "AtEnd" values. Several spawners ramp together because
	// they all follow the same ARunController. By default (no DifficultyCurve asset) the ramp eases in
	// via DifficultyCurveExponent rather than rising in a straight line, so the run begins gently, picks
	// up through the middle, and is noticeably busier by the end (SCRUM-37). See GetDifficultyAlpha.

	// Seconds of game time between batches at the start of the run.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.05", Units = "s"))
	float SpawnIntervalAtStart = 2.0f;

	// Seconds of game time between batches once the ramp is complete.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.05", Units = "s"))
	float SpawnIntervalAtEnd = 1.0f;

	// Enemies tried per batch at the start of the run.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "1"))
	int32 BatchSizeAtStart = 2;

	// Enemies tried per batch once the ramp is complete.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "1"))
	int32 BatchSizeAtEnd = 6;

	// Most enemies from this spawner that may be alive at once (emerging ones included) at the start of the run.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0"))
	int32 MaxActiveEnemiesAtStart = 16;

	// Most enemies from this spawner that may be alive at once once the ramp is complete.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0"))
	int32 MaxActiveEnemiesAtEnd = 110;

	// On: the ramp is exactly as long as the round timer (ARunController::RunDurationSeconds), so a level is
	// at its hardest just as the boss arrives, however long its round is. Off: DifficultyRampSeconds is used.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty")
	bool bMatchRoundTimer = true;

	// Seconds of survival time to go from the "AtStart" values to the "AtEnd" values. Only used when
	// bMatchRoundTimer is off, or there is no run to match.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.01", Units = "s"))
	float DifficultyRampSeconds = 150.0f;

	// Optional. Reshapes the ramp: the straight-line fraction of the ramp elapsed (0..1) is
	// looked up on this curve and the result (also expected 0..1) is used as the difficulty instead, so a
	// designer can make it start slower, end in a rush, or stair-step. Leave empty to use
	// DifficultyCurveExponent instead (a plain float, no curve asset needed).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty")
	TObjectPtr<class UCurveFloat> DifficultyCurve;

	// Used only when DifficultyCurve is not set. Shapes the straight-line ramp fraction (0..1) by raising
	// it to this power before using it as the difficulty: above 1 eases in (slow at first, accelerating
	// toward the end — the default, so a run begins gently and is noticeably busier by the end without
	// needing a curve asset); 1 is a straight line; below 1 front-loads the difficulty instead.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (ClampMin = "0.01"))
	float DifficultyCurveExponent = 1.25f;

	// Random positions tried for each enemy before it is skipped.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "1"))
	int32 MaxPlacementAttempts = 12;

	// Gap between the bottom of the capsule and the ground at spawn.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundClearance = 2.0f;

	// Extra radius added to the enemy's capsule for the footprint and overlap checks.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "0.0", Units = "cm"))
	float ClearancePadding = 5.0f;

	// How far above and below the tile height the ground trace reaches.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "1.0", Units = "cm"))
	float GroundTraceHalfHeight = 400.0f;

	// The ground found by the trace must be within this of the map's tile height, which rejects the tops of props and walls.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundHeightTolerance = 30.0f;

	// The trace channel the ground slabs block. The default tile ground blocks everything.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	TEnumAsByte<ECollisionChannel> GroundTraceChannel = ECC_Visibility;

	// When true (the default) enemies spawn only while an ARunController in the level is Active.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawning")
	bool bRequireActiveRun = true;

	// Tries to spawn GetCurrentBatchSize() enemies now, ignoring the timer and the run state. Respects the cap.
	FEnemySpawnBatchResult SpawnBatch();

	// Tries once to spawn one enemy (placement retries included). Returns null if the cap is reached,
	// there is no player or map, or no valid position was found.
	AEnemyBase* TrySpawnEnemy();

	// Finds a valid spot for one enemy: the capsule centre to spawn at. False if every attempt failed.
	bool FindSpawnLocation(FVector& OutCapsuleCentre);

	// The same validated search for any enemy class and distance ring around the player (used to place the
	// boss, whose capsule is larger than EnemyClass's). Uses this spawner's arena, clearance and ground
	// settings and its bounded MaxPlacementAttempts. Does not check the run state or the enemy cap.
	bool FindSpawnLocationForClass(TSubclassOf<AEnemyBase> InEnemyClass, float MinDistance, float MaxDistance, FVector& OutCapsuleCentre);

	// The roster this class starts with: slimes (EnemyClass) from the start, flyer packs from 0:30, archers
	// from 1:10, spitters from 1:40 and brutes from 2:10, each with a small MaxAlive.
	static TArray<FEnemyRosterEntry> MakeDefaultRoster();

	// Replaces the roster (per-level enemy mixes). An empty array goes back to spawning only EnemyClass.
	void SetRoster(const TArray<FEnemyRosterEntry>& InRoster);

	// Mixes up the order in which the roster's later enemy types arrive (FEnemyRoster::ShuffleOrder), if
	// bRandomEnemyOrder is on.
	void RandomizeEnemyOrder();

	// Sinks enemies that are too far from the player and brings sunk ones back near them. Tick calls it unless
	// the game is paused. Works through the boss and portal phases too, until the run is over.
	void AdvanceLeftBehind(float DeltaSeconds);

	// True while the player is being left alone after a lot of kills.
	bool IsBreather() const { return BreatherRemaining > 0.0f; }

	// The distance actually used (see LeftBehindDistance).
	float GetLeftBehindDistance() const;

	// The class an entry spawns: its own, or EnemyClass when it has none.
	TSubclassOf<AEnemyBase> ResolveEntryClass(const FEnemyRosterEntry& Entry) const;

	// Swarm mode (for the portal charge in SCRUM-X5): while on, the spawner behaves as if the difficulty
	// ramp were complete (fastest interval x SwarmIntervalScale, largest batches, highest cap), every roster
	// entry counts as unlocked, and it spawns whatever the run state is (still not while paused, and still
	// not if SetSpawningEnabled(false)).
	void SetSwarmMode(bool bEnabled);
	bool IsSwarmMode() const { return bSwarmMode; }

	// Turns the spawn timer on or off without changing the run.
	void SetSpawningEnabled(bool bEnabled) { bSpawningEnabled = bEnabled; }

	// Spawns one enemy of a given class in a ring around the player with the usual placement checks, and
	// starts its emergence. Ignores the run state, the roster and the cap, and the enemy does not count
	// toward the cap. For debug commands and scripted encounters. Null if no valid position was found.
	AEnemyBase* SpawnEnemyOfClass(TSubclassOf<AEnemyBase> InEnemyClass, float MinDistance, float MaxDistance);

	// The built-in enemy type with this name (Slime, Brute, Flyer, Spitter, Archer or Wizard; case does not matter),
	// or null. "Slime" gives SlimeClass when one is passed (a spawner passes its EnemyClass).
	static TSubclassOf<AEnemyBase> FindEnemyClassByName(const FString& Name, TSubclassOf<AEnemyBase> SlimeClass = nullptr);

	// Alive enemies from this spawner that are exactly of this class.
	int32 GetActiveEnemyCountOfClass(TSubclassOf<AEnemyBase> InEnemyClass) const;

	// Enemies from this spawner that are alive and not being removed. Dead or removed ones are not counted.
	UFUNCTION(BlueprintPure, Category = "Spawning")
	int32 GetActiveEnemyCount() const;

	// How long the difficulty ramp is: the round timer's length, or DifficultyRampSeconds (see bMatchRoundTimer).
	UFUNCTION(BlueprintPure, Category = "Difficulty")
	float GetRampSeconds() const;

	// 0 at the start of the ramp (survival time 0), 1 once GetRampSeconds of survival time have
	// passed, shaped by DifficultyCurve if one is set, else by DifficultyCurveExponent. Survival time
	// comes from the resolved ARunController, or from SetElapsedSecondsOverride if that was used. Frozen
	// whenever survival time is (paused, or outside the Active state — see ARunController::GetElapsedSeconds).
	UFUNCTION(BlueprintPure, Category = "Difficulty")
	float GetDifficultyAlpha() const;

	// EnemyHealthMultiplier x (1..EnemyHealthGrowth) at the current difficulty.
	UFUNCTION(BlueprintPure, Category = "Difficulty")
	float GetCurrentHealthMultiplier() const;

	// SpawnIntervalAtStart..AtEnd at the current difficulty.
	UFUNCTION(BlueprintPure, Category = "Difficulty")
	float GetCurrentSpawnInterval() const;

	// BatchSizeAtStart..AtEnd at the current difficulty, rounded, never below 1.
	UFUNCTION(BlueprintPure, Category = "Difficulty")
	int32 GetCurrentBatchSize() const;

	// MaxActiveEnemiesAtStart..AtEnd at the current difficulty, rounded, never below 0.
	UFUNCTION(BlueprintPure, Category = "Difficulty")
	int32 GetCurrentMaxActiveEnemies() const;

	// How many random positions have been tried so far, across all enemies. Shows that retries are bounded.
	int32 GetPlacementAttemptCount() const { return PlacementAttemptCount; }

	// True if the run (or bRequireActiveRun) currently lets this spawner spawn. Looks up the run controller if needed.
	bool IsSpawningAllowed() const;

	// Moves the spawn timer forward by game time and spawns a batch when it is due. Tick calls this
	// unless the game is paused; tests and tools can call it directly.
	void AdvanceSpawning(float DeltaSeconds);

	// Uses this run controller instead of looking one up in the level.
	void SetRunController(ARunController* InRunController);

	// Uses this arena instead of the level's TileMapRenderer. For tests and custom setups.
	void SetArenaOverride(const FSpawnArena& InArena);

	// Measures distance from, and faces enemies toward, this actor instead of the first player's pawn.
	void SetCentreActor(AActor* InCentreActor);

	// Makes placement repeatable.
	void SetRandomSeed(int32 Seed);

	// Test/tool hook: uses this many seconds of survival time for the difficulty ramp instead of asking
	// the run controller. A negative value goes back to asking the run controller.
	void SetElapsedSecondsOverride(float Seconds);

protected:
	virtual void BeginPlay() override;

	// The actor enemies spawn around. Defaults to the first player's pawn.
	virtual AActor* FindCentreActor() const;

private:
	// Fills Arena from the override or the level's TileMapRenderer. False (with a logged reason) if the
	// map is not there or not built yet.
	bool ResolveArena();

	// The validated search of FindSpawnLocationForClass around any point instead of around the player.
	bool FindSpawnLocationAround(TSubclassOf<AEnemyBase> InEnemyClass, const FVector& CentreLocation, float MinDistance, float MaxDistance, FVector& OutCapsuleCentre);

	// A validated spot in the spawn ring, or beyond it ahead of a fast player.
	bool FindReappearLocation(TSubclassOf<AEnemyBase> InEnemyClass, FVector& OutCapsuleCentre);

	// Spawns InEnemyClass at a validated spot (around the player, or around PackCentre when given), facing
	// the player, and starts its emergence. bTrack adds it to the enemies counted toward the cap.
	AEnemyBase* SpawnEnemyInternal(TSubclassOf<AEnemyBase> InEnemyClass, float MinDistance, float MaxDistance, const FVector* PackCentre, bool bTrack);

	// Rolls the roster. Returns the class to spawn (null if nothing is available) and how many of it.
	TSubclassOf<AEnemyBase> PickSpawn(int32 FreeSlots, int32& OutPackCount);

	// One placement try at a ground-plane position. On success fills the capsule centre.
	bool TryPlaceAt(const FVector2D& GroundPlanePosition, float CapsuleRadius, float CapsuleHalfHeight, const AActor* Centre, FVector& OutCapsuleCentre) const;

	void ResolveRunController() const;

	// Survival seconds used for the difficulty ramp: the override if set, else the run controller's
	// elapsed time, else 0 (no run, no override: difficulty stays at the "AtStart" values).
	double GetEffectiveElapsedSeconds() const;

	// Forgets enemies that are gone or dead.
	void PurgeInactiveEnemies();

	static bool IsActiveEnemy(const AEnemyBase* Enemy);

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AEnemyBase>> SpawnedEnemies;

	UPROPERTY(Transient)
	mutable TWeakObjectPtr<ARunController> RunController;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> CentreOverride;

	FSpawnArena Arena;
	bool bArenaOverridden = false;

	FRandomStream RandomStream;
	float SpawnTimer = 0.0f;
	float LeftBehindTimer = 0.0f;

	// The player's speed, averaged; and how long until another may come up ahead.
	double AverageSpeed = 0.0;
	float AheadGapRemaining = 0.0f;

	// Kills not yet forgotten (they drain away over BreatherWindowSeconds), and what is left of a breather.
	float RecentKills = 0.0f;
	float BreatherRemaining = 0.0f;
	int32 PlacementAttemptCount = 0;
	TOptional<float> ElapsedSecondsOverride;
	bool bSwarmMode = false;
	mutable double NextRunLookupTime = 0.0;
	mutable bool bLoggedNoRunController = false;
	bool bLoggedMapNotReady = false;
};
