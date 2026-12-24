#pragma once

#include "CoreMinimal.h"
#include "EnemyRoster.h"
#include "TerrainTypes.h"
#include "GrantMoneyLevelDefinition.generated.h"

class AEnemyBase;
class USoundBase;

// The one extra thing a level does to the player on top of its enemies (SCRUM-X5).
UENUM(BlueprintType)
enum class EGrantMoneyLevelTwist : uint8
{
	// Nothing extra.
	None,
	// Every so often a pack of Flyers arrives from all sides at once (Desert).
	FlyerSwarm,
	// Every so often red circles appear around the player and erupt (Hell).
	FireEruptions,
};

/** A level's encounter twist: what it is and how often it happens. Run by ALevelTwistDirector. */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FLevelTwistSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist")
	EGrantMoneyLevelTwist Type = EGrantMoneyLevelTwist::None;

	// Survival time before the first one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist", meta = (ClampMin = "0.0", Units = "s"))
	float FirstDelaySeconds = 25.0f;

	// Time between one and the next.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist", meta = (ClampMin = "1.0", Units = "s"))
	float IntervalSeconds = 30.0f;

	// Flyers per swarm, or circles per eruption.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist", meta = (ClampMin = "1", ClampMax = "24"))
	int32 Count = 4;

	// FireEruptions: radius of each circle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist|Eruption", meta = (ClampMin = "10.0", Units = "cm"))
	float Radius = 220.0f;

	// FireEruptions: the circles land within this distance of the player. The first is aimed where the
	// player is heading.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist|Eruption", meta = (ClampMin = "0.0", Units = "cm"))
	float ScatterRadius = 600.0f;

	// FireEruptions: seconds from a circle appearing to it erupting.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist|Eruption", meta = (ClampMin = "0.1", Units = "s"))
	float FuseSeconds = 1.6f;

	// FireEruptions: damage to the player if caught, before the level's enemy damage multiplier.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist|Eruption", meta = (ClampMin = "0.0"))
	float Damage = 12.0f;

	// Shown on the HUD each time it happens. Empty for no message.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twist")
	FText Announcement;
};

/** A cheap tint for the default sky (ASkyLightingActor): the sun's and the ambient light's colour and strength. */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FLevelSkyTint
{
	GENERATED_BODY()

	// Off = the sky stays as the level (or the default sky actor) has it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (EditCondition = "bEnabled"))
	FLinearColor SunColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (EditCondition = "bEnabled", ClampMin = "0.0"))
	float SunIntensity = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (EditCondition = "bEnabled"))
	FLinearColor SkyLightColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (EditCondition = "bEnabled", ClampMin = "0.0"))
	float SkyLightIntensity = 1.0f;

	// On: the picture keeps one brightness instead of adapting to what is on screen. Automatic exposure
	// brightens a view full of dark ground, so a dark level needs this to stay dark.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (EditCondition = "bEnabled"))
	bool bFixedExposure = false;

	// That brightness, in stops (EV100). Higher = darker: each 1 halves the light.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (EditCondition = "bEnabled && bFixedExposure", UIMin = "-4.0", UIMax = "4.0"))
	float FixedExposure = 0.0f;
};

/**
 * What gets built when a level starts: which registered map, whether it has hills, how they are
 * generated and what colour they are (SCRUM-X2), and how the level plays: how long it lasts, which
 * enemies it sends, how tough they are, which boss ends it and what its twist is (SCRUM-X5). Every
 * level loads the same map file; the definition chosen in UGrantMoneyLevelSelection decides what the
 * TileMapRenderer builds in it, and the GameMode applies the rest to the run, the spawner and the boss.
 *
 * Every gameplay value has a "leave it alone" default (0, 1, empty), so a definition that only sets
 * the map behaves exactly like Module 3.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FGrantMoneyLevelDefinition
{
	GENERATED_BODY()

	// Stable name used to select the level in code and from the console.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FName Id;

	// Name shown to the player.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FText DisplayName;

	// The registered map (see MapArrays.cpp) this level is played on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level", meta = (ClampMin = "1"))
	int32 MapLevel = 1;

	// How much wider each map cell is than the usual 1 m. 2 = the whole level is twice as wide and twice as
	// long, with every area and slope twice as wide, for the same number of blocks. Heights stay the same.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level", meta = (ClampMin = "0.5", ClampMax = "4.0"))
	float CellScale = 1.0f;

	// Off = the flat map exactly as in Module 3.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	bool bGenerateTerrain = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level", meta = (EditCondition = "bGenerateTerrain"))
	FTerrainSettings Terrain;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FTerrainTheme Theme;

	// Outline of the playable area. Only used by generated maps (Highlands, Desert, Hell).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FFootprintSettings Footprint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FLevelSkyTint Sky;

	// Length of the survival phase before the boss. 0 = whatever the level's ARunController has (3 minutes).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Run", meta = (ClampMin = "0.0", Units = "s"))
	float RunDurationSeconds = 0.0f;

	// Survival time until spawning is at its hardest. 0 = the length of the round, so the level gets harder
	// until the boss arrives (AEnemySpawner::bMatchRoundTimer). Set it only to peak earlier or later than that.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Run", meta = (ClampMin = "0.0", Units = "s"))
	float DifficultyRampSeconds = 0.0f;

	// How many reward totems the level scatters. 0 = whatever the level's ARewardTotemSpawner has (3).
	// A large map needs more, or they are too far apart to find.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Run", meta = (ClampMin = "0"))
	int32 RewardTotemCount = 0;

	// The enemy mix. Empty = the spawner's own roster (the Module 3/SCRUM-X3 default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies")
	TArray<FEnemyRosterEntry> Roster;

	// Multiplies every spawned enemy's max health. 1 = unchanged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies", meta = (ClampMin = "0.1"))
	float EnemyHealthMultiplier = 1.0f;

	// How much tougher enemies get over the run: their max health is also multiplied by 1 at the start, rising
	// with the difficulty ramp to this at its end. 1 = the same all the way.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies", meta = (ClampMin = "0.1"))
	float EnemyHealthGrowth = 1.0f;

	// Multiplies the damage of every enemy attack (touch, arrow, spit, slam) and of the level's twist. 1 = unchanged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies", meta = (ClampMin = "0.1"))
	float EnemyDamageMultiplier = 1.0f;

	// Multiplies how many enemies may be alive at once, at the start and the end of the ramp. 1 = unchanged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies", meta = (ClampMin = "0.1"))
	float EnemyCapMultiplier = 1.0f;

	// Multiplies how quickly new waves of enemies follow each other. 2 = twice as fast. 1 = unchanged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies", meta = (ClampMin = "0.1"))
	float SpawnSpeedMultiplier = 1.0f;

	// On: enemies only spawn where a straight line to the player stays on the map, so they are not left
	// pushing against a wall on a level with gaps in it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies")
	bool bSpawnWithClearPath = false;

	// How far from the player enemies spawn on this level. 0 = the spawner's own distance. A level of
	// small arenas (Hell) brings the minimum in, so there is still room to spawn inside the arena the
	// player is standing in.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies", meta = (ClampMin = "0.0", Units = "cm"))
	float EnemySpawnMinDistance = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Enemies", meta = (ClampMin = "0.0", Units = "cm"))
	float EnemySpawnMaxDistance = 0.0f;

	// The boss. Empty = the level's ABossEncounter decides (the slime boss).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Boss")
	TSubclassOf<AEnemyBase> BossClass;

	// Shown above the boss health bar. Empty = the encounter's own name.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Boss")
	FText BossDisplayName;

	// Multiplies the boss's max health. 1 = unchanged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Boss", meta = (ClampMin = "0.1"))
	float BossHealthMultiplier = 1.0f;

	// On: the boss's body takes BossColor (only bosses that have a body colour, like the slime boss).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Boss")
	bool bTintBoss = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Boss", meta = (EditCondition = "bTintBoss"))
	FLinearColor BossColor = FLinearColor(0.7f, 0.1f, 1.6f);

	// Looping music for this level. Empty = the GameMode's Main Music.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Audio")
	TSoftObjectPtr<USoundBase> Music;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level|Twist")
	FLevelTwistSettings Twist;
};
