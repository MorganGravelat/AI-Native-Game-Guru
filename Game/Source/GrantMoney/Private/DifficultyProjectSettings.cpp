// Fill out your copyright notice in the Description page of Project Settings.

#include "DifficultyProjectSettings.h"

#include "GrantMoneyLevelDefinition.h"
#include "GrantMoneyLevelSelection.h"

UDifficultyProjectSettings::UDifficultyProjectSettings()
{
	Difficulty = FDifficultySettings::MakeDefaults();
}

FDifficultySettings FDifficultySettings::MakeDefaults()
{
	FDifficultySettings Result;

	for (const FGrantMoneyLevelDefinition& Definition : UGrantMoneyLevelSelection::MakeDefaultDefinitions())
	{
		if (FLevelDifficulty* Level = const_cast<FLevelDifficulty*>(Result.FindLevel(Definition.Id)))
		{
			Level->RoundSeconds = Definition.RunDurationSeconds;
			Level->EnemyAmount = Definition.EnemyCapMultiplier;
			Level->EnemyHealth = Definition.EnemyHealthMultiplier;
			Level->HealthGrowth = Definition.EnemyHealthGrowth;
			Level->EnemyDamage = Definition.EnemyDamageMultiplier;
			Level->BossHealth = Definition.BossHealthMultiplier;
		}
	}

	return Result;
}

const FLevelDifficulty* FDifficultySettings::FindLevel(FName LevelId) const
{
	if (LevelId == UGrantMoneyLevelSelection::PlainsId)
	{
		return &GrassyPlains;
	}
	if (LevelId == UGrantMoneyLevelSelection::DesertId)
	{
		return &Desert;
	}
	if (LevelId == UGrantMoneyLevelSelection::HellId)
	{
		return &Hell;
	}
	return LevelId == UGrantMoneyLevelSelection::HighlandsId ? &Highlands : nullptr;
}

void FDifficultySettings::ApplyTo(FGrantMoneyLevelDefinition& Definition) const
{
	if (const FLevelDifficulty* Level = FindLevel(Definition.Id))
	{
		// The enemy types arrive at the same points of the round, however long it is. Otherwise a short round
		// would end before the last ones came.
		if (Definition.RunDurationSeconds > 0.0f && Level->RoundSeconds > 0.0f)
		{
			const float Stretch = Level->RoundSeconds / Definition.RunDurationSeconds;
			for (FEnemyRosterEntry& Entry : Definition.Roster)
			{
				Entry.StartSeconds *= Stretch;
			}
		}

		Definition.RunDurationSeconds = Level->RoundSeconds;
		Definition.EnemyCapMultiplier = Level->EnemyAmount;
		Definition.EnemyHealthMultiplier = Level->EnemyHealth;
		Definition.EnemyHealthGrowth = Level->HealthGrowth;
		Definition.EnemyDamageMultiplier = Level->EnemyDamage;
		Definition.BossHealthMultiplier = Level->BossHealth;
	}

	Definition.EnemyCapMultiplier *= EnemyAmount;
	Definition.SpawnSpeedMultiplier *= SpawnSpeed;
	Definition.EnemyHealthMultiplier *= EnemyHealth;
	Definition.EnemyDamageMultiplier *= EnemyDamage;
	Definition.BossHealthMultiplier *= BossHealth;
}
