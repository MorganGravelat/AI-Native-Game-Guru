// Fill out your copyright notice in the Description page of Project Settings.

// NO-TEST: dev-only console command glue for recording and tuning the enemy roster (SCRUM-X3). It parses
// arguments and forwards to calls that have their own tests: AEnemySpawner::FindEnemyClassByName,
// SpawnEnemyOfClass, SetSpawningEnabled, SetSwarmMode and SetElapsedSecondsOverride. Compiled out of
// shipping builds.

#if !UE_BUILD_SHIPPING

#include "BossEncounter.h"
#include "EnemyBase.h"
#include "EnemySpawner.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "StarterWeaponComponent.h"

namespace
{
	AEnemySpawner* FindSpawner(UWorld* World)
	{
		for (TActorIterator<AEnemySpawner> It(World); It; ++It)
		{
			return *It;
		}

		return nullptr;
	}

	// "GrantMoney.SpawnEnemy Brute 2 800": two brutes about 8 m from the player.
	FAutoConsoleCommandWithWorldAndArgs GSpawnEnemyCommand(
		TEXT("GrantMoney.SpawnEnemy"),
		TEXT("Dev only. Spawns enemies near the player with the spawner's placement rules. Usage: GrantMoney.SpawnEnemy <Slime|Brute|Flyer|Mole|Wizard> [Count=1] [Distance=700]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AEnemySpawner* Spawner = World ? FindSpawner(World) : nullptr;
			if (!Spawner)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.SpawnEnemy: the level has no EnemySpawner."));
				return;
			}

			const TSubclassOf<AEnemyBase> EnemyClass = Args.Num() > 0 ? AEnemySpawner::FindEnemyClassByName(Args[0], Spawner->EnemyClass) : nullptr;
			if (!EnemyClass)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.SpawnEnemy: unknown enemy. Use Slime, Brute, Flyer, Mole or Wizard (Spitter and Archer also work)."));
				return;
			}

			const int32 Count = FMath::Clamp(Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1, 1, 50);
			const float Distance = FMath::Max(150.0f, Args.Num() > 2 ? FCString::Atof(*Args[2]) : 700.0f);

			int32 Spawned = 0;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				// A ring a little wider than the distance asked for, so several enemies do not need the same spot.
				Spawned += Spawner->SpawnEnemyOfClass(EnemyClass, Distance * 0.85f, Distance * 1.15f) ? 1 : 0;
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.SpawnEnemy: spawned %d of %d %s about %.0f cm from the player."), Spawned, Count, *EnemyClass->GetName(), Distance);
		}));

	// "GrantMoney.SpawnerEnabled 0": no more automatic spawns, for a clean arena.
	FAutoConsoleCommandWithWorldAndArgs GSpawnerEnabledCommand(
		TEXT("GrantMoney.SpawnerEnabled"),
		TEXT("Dev only. Stops (0) or resumes (1) the normal enemy spawning. Usage: GrantMoney.SpawnerEnabled <0|1>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bEnabled = Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0;
			int32 Count = 0;
			for (TActorIterator<AEnemySpawner> It(World); It; ++It)
			{
				It->SetSpawningEnabled(bEnabled);
				++Count;
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.SpawnerEnabled: %d spawner(s) now %s."), Count, bEnabled ? TEXT("spawning") : TEXT("stopped"));
		}));

	// "GrantMoney.ClearEnemies": removes every enemy except the boss, with no drops and no kill credit.
	FAutoConsoleCommandWithWorldAndArgs GClearEnemiesCommand(
		TEXT("GrantMoney.ClearEnemies"),
		TEXT("Dev only. Removes every enemy except the boss, leaving no drops. Use with GrantMoney.SpawnerEnabled 0 for an empty arena."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const ABossEncounter* Encounter = ABossEncounter::Find(World);
			const AEnemyBase* Boss = Encounter ? Encounter->GetBoss() : nullptr;

			// Collect first: destroying while iterating is not safe.
			TArray<AEnemyBase*> Enemies;
			for (TActorIterator<AEnemyBase> It(World); It; ++It)
			{
				if (*It != Boss)
				{
					Enemies.Add(*It);
				}
			}

			for (AEnemyBase* Enemy : Enemies)
			{
				Enemy->Destroy();
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.ClearEnemies: removed %d enemies."), Enemies.Num());
		}));

	// "GrantMoney.SpawnerTime 140": the spawner behaves as if the run were 140 s in (roster and difficulty).
	FAutoConsoleCommandWithWorldAndArgs GSpawnerTimeCommand(
		TEXT("GrantMoney.SpawnerTime"),
		TEXT("Dev only. Makes the spawner use this survival time for its roster and difficulty instead of the run's. Usage: GrantMoney.SpawnerTime <Seconds>  (-1 = follow the run again)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const float Seconds = Args.Num() > 0 ? FCString::Atof(*Args[0]) : -1.0f;
			for (TActorIterator<AEnemySpawner> It(World); It; ++It)
			{
				It->SetElapsedSecondsOverride(Seconds);
			}

			if (Seconds < 0.0f)
			{
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.SpawnerTime: spawners follow the run's survival time again."));
			}
			else
			{
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.SpawnerTime: spawners now act as if the run were %.0f s in."), Seconds);
			}
		}));

	// "GrantMoney.Swarm 1": full-pressure spawning whatever the run state (what the portal charge will use).
	FAutoConsoleCommandWithWorldAndArgs GSwarmCommand(
		TEXT("GrantMoney.Swarm"),
		TEXT("Dev only. Turns the spawner's swarm mode on (1) or off (0): fastest spawning, whole roster, any run state. Usage: GrantMoney.Swarm <0|1>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bEnabled = Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0;
			for (TActorIterator<AEnemySpawner> It(World); It; ++It)
			{
				It->SetSwarmMode(bEnabled);
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.Swarm: swarm mode %s."), bEnabled ? TEXT("on") : TEXT("off"));
		}));

	// "GrantMoney.PlayerWeapon 0": every automatic attack stops (the orb finds no targets, the SCRUM-X4
	// attacks are disabled), so an enemy's attack can be filmed.
	FAutoConsoleCommandWithWorldAndArgs GPlayerWeaponCommand(
		TEXT("GrantMoney.PlayerWeapon"),
		TEXT("Dev only. Turns all of the player's automatic attacks off (0) or back on (1). Upgrades and attack levels are kept. Usage: GrantMoney.PlayerWeapon <0|1>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bEnabled = Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0;
			AGrantMoneyPlayerCharacter* Player = Cast<AGrantMoneyPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
			UStarterWeaponComponent* Weapon = Player ? Player->GetStarterWeapon() : nullptr;
			if (!Weapon)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.PlayerWeapon: needs a player pawn with a starter weapon."));
				return;
			}

			Player->SetAutoAttacksEnabled(bEnabled);
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.PlayerWeapon: automatic attacks %s (orb target range is now %.0f cm)."), bEnabled ? TEXT("on") : TEXT("off"), Weapon->TargetRange);
		}));
}

#endif
