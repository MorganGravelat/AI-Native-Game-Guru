// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DifficultyProjectSettings.generated.h"

struct FGrantMoneyLevelDefinition;

/** One level's difficulty. The defaults are the level definition's own numbers (UGrantMoneyLevelSelection). */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FLevelDifficulty
{
	GENERATED_BODY()

	// Survival time until the boss. The difficulty climbs over this whole time, and the new enemy types are
	// spread over it.
	UPROPERTY(EditAnywhere, Category = "Difficulty", meta = (ClampMin = "30.0", Units = "s"))
	float RoundSeconds = 600.0f;

	// How many enemies may be alive at once. 1 = 16 at the start and 110 at the end of the round.
	UPROPERTY(EditAnywhere, Category = "Difficulty", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float EnemyAmount = 1.0f;

	// Enemy health at the start of the round. 1 = as made.
	UPROPERTY(EditAnywhere, Category = "Difficulty", meta = (ClampMin = "0.1", UIMax = "5.0"))
	float EnemyHealth = 1.0f;

	// By the end of the round enemies have this many times the health they started with. 1 = no change.
	UPROPERTY(EditAnywhere, Category = "Difficulty", meta = (ClampMin = "0.1", UIMax = "5.0"))
	float HealthGrowth = 1.0f;

	// All damage to the player on this level, the boss's included.
	UPROPERTY(EditAnywhere, Category = "Difficulty", meta = (ClampMin = "0.1", UIMax = "5.0"))
	float EnemyDamage = 1.0f;

	// 1 = the boss's own Boss Max Health.
	UPROPERTY(EditAnywhere, Category = "Difficulty", meta = (ClampMin = "0.1", UIMax = "5.0"))
	float BossHealth = 1.0f;
};

/** Every difficulty number on the settings page, and how they change a level. */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FDifficultySettings
{
	GENERATED_BODY()

	// Dials for the whole game, on top of the levels' own numbers. 1 = unchanged, 0.5 = half, 2 = double.

	// How many enemies may be alive at once.
	UPROPERTY(EditAnywhere, Category = "All Levels", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float EnemyAmount = 1.0f;

	// How quickly new enemies replace the dead ones. Lower = more time to breathe.
	UPROPERTY(EditAnywhere, Category = "All Levels", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float SpawnSpeed = 1.0f;

	UPROPERTY(EditAnywhere, Category = "All Levels", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float EnemyHealth = 1.0f;

	UPROPERTY(EditAnywhere, Category = "All Levels", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float EnemyDamage = 1.0f;

	UPROPERTY(EditAnywhere, Category = "All Levels", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float BossHealth = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Each Level")
	FLevelDifficulty GrassyPlains;

	UPROPERTY(EditAnywhere, Category = "Each Level")
	FLevelDifficulty Desert;

	UPROPERTY(EditAnywhere, Category = "Each Level")
	FLevelDifficulty Hell;

	UPROPERTY(EditAnywhere, Category = "Each Level")
	FLevelDifficulty Highlands;

	// The built-in levels' own numbers, with every dial at 1.
	static FDifficultySettings MakeDefaults();

	// Null for a level that is not on the page.
	const FLevelDifficulty* FindLevel(FName LevelId) const;

	// Puts these numbers into a level definition. A level that is not on the page only gets the dials.
	void ApplyTo(FGrantMoneyLevelDefinition& Definition) const;
};

/**
 * Difficulty, in the Editor under Edit > Project Settings > Game > Difficulty. Changes are saved to
 * DefaultGame.ini and count from the next time a level starts.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Difficulty"))
class GRANTMONEY_API UDifficultyProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDifficultyProjectSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Difficulty", meta = (ShowOnlyInnerProperties))
	FDifficultySettings Difficulty;
};
