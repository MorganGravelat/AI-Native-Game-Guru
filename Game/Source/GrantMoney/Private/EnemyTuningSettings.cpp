// Fill out your copyright notice in the Description page of Project Settings.

#include "EnemyTuningSettings.h"

#include "ArcherEnemy.h"
#include "BruteEnemy.h"
#include "FlyerEnemy.h"
#include "SpitterEnemy.h"

namespace
{
	template <typename EnemyType>
	bool TryResolve(TSubclassOf<AEnemyBase> Requested, const TSoftClassPtr<EnemyType>& Configured, TSubclassOf<AEnemyBase>& OutClass)
	{
		if (Requested.Get() != EnemyType::StaticClass())
		{
			return false;
		}

		UClass* Loaded = Configured.IsNull() ? nullptr : Configured.LoadSynchronous();
		OutClass = Loaded && Loaded->IsChildOf(EnemyType::StaticClass()) ? TSubclassOf<AEnemyBase>(Loaded) : Requested;
		return true;
	}
}

UEnemyTuningSettings::UEnemyTuningSettings()
{
	BruteClass = TSoftClassPtr<ABruteEnemy>(FSoftObjectPath(TEXT("/Game/Characters/Ogre/BP_Brute.BP_Brute_C")));
	FlyerClass = TSoftClassPtr<AFlyerEnemy>(FSoftObjectPath(TEXT("/Game/Characters/Bat/BP_Flyer.BP_Flyer_C")));
	SpitterClass = TSoftClassPtr<ASpitterEnemy>(FSoftObjectPath(TEXT("/Game/Characters/Mole/BP_Mole.BP_Mole_C")));
	ArcherClass = TSoftClassPtr<AArcherEnemy>(FSoftObjectPath(TEXT("/Game/Characters/DarkWizard/BP_Wizard.BP_Wizard_C")));
}

TSubclassOf<AEnemyBase> UEnemyTuningSettings::Resolve(TSubclassOf<AEnemyBase> Requested)
{
	return GetDefault<UEnemyTuningSettings>()->ResolveWith(Requested);
}

TSubclassOf<AEnemyBase> UEnemyTuningSettings::ResolveWith(TSubclassOf<AEnemyBase> Requested) const
{
	TSubclassOf<AEnemyBase> Result = Requested;
	if (!Requested)
	{
		return Result;
	}

	TryResolve(Requested, BruteClass, Result)
		|| TryResolve(Requested, FlyerClass, Result)
		|| TryResolve(Requested, SpitterClass, Result)
		|| TryResolve(Requested, ArcherClass, Result);
	return Result;
}
