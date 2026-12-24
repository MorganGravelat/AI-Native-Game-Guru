// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EnemyTuningSettings.generated.h"

class AArcherEnemy;
class ABruteEnemy;
class AEnemyBase;
class AFlyerEnemy;
class ASpitterEnemy;

/**
 * Which Blueprint is spawned for each enemy type, in the Editor under Edit > Project Settings > Game >
 * Enemy Tuning. The spawners, level enemy mixes and debug commands name the C++ enemies; wherever one is
 * spawned, the Blueprint set here is spawned instead. Open that Blueprint to tweak the enemy: every number
 * (attack range, speeds, health in Stats > Base Stats, ...) is in its Class Defaults.
 *
 * Empty, or a class that is not a child of that enemy, spawns the C++ enemy as before. The slime and the boss
 * are not here: they are already set on BP_EnemySpawner (Enemy Class) and BP_BossEncounter (Boss Class).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Enemy Tuning"))
class GRANTMONEY_API UEnemyTuningSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UEnemyTuningSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// The ogre.
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Blueprints")
	TSoftClassPtr<ABruteEnemy> BruteClass;

	// The bat.
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Blueprints")
	TSoftClassPtr<AFlyerEnemy> FlyerClass;

	// The mole artillery (ASpitterEnemy in code).
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Blueprints", meta = (DisplayName = "Mole Class"))
	TSoftClassPtr<ASpitterEnemy> SpitterClass;

	// The dark wizard (AArcherEnemy in code).
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Blueprints", meta = (DisplayName = "Wizard Class"))
	TSoftClassPtr<AArcherEnemy> ArcherClass;

	// The class to spawn for Requested: the Blueprint set for it here, or Requested itself. Only the C++
	// enemies themselves are swapped; a Blueprint or any other class is returned as it is.
	static TSubclassOf<AEnemyBase> Resolve(TSubclassOf<AEnemyBase> Requested);

	// As Resolve, with these settings instead of the project's (tests).
	TSubclassOf<AEnemyBase> ResolveWith(TSubclassOf<AEnemyBase> Requested) const;
};
