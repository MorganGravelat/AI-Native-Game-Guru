// Fill out your copyright notice in the Description page of Project Settings.

// NO-TEST: dev-only console command glue for recording and tuning the SCRUM-X4 attacks. It parses
// arguments and forwards to calls that have their own tests: UUpgradeComponent::GrantUpgrade,
// UDamageNumberComponent::SetShowDamageNumbers and UStatsComponent::SetBaseStat, and sets one property
// (the starter weapon's target range, whose effect the starter weapon tests cover). Compiled out of
// shipping builds.

#if !UE_BUILD_SHIPPING

#include "AutoAttackComponent.h"
#include "CombatDamageSubsystem.h"
#include "DamageNumberComponent.h"
#include "Engine/World.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "StarterWeaponComponent.h"
#include "StatsComponent.h"
#include "UpgradeComponent.h"

namespace
{
	AGrantMoneyPlayerCharacter* FindPlayer(UWorld* World, const TCHAR* CommandName)
	{
		AGrantMoneyPlayerCharacter* Player = World ? Cast<AGrantMoneyPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
		if (!Player)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: no player character."), CommandName);
		}

		return Player;
	}

	// "GrantMoney.GiveUpgrade OrbitBlades 3": three picks of Orbiting Blades, with no level-up screen.
	// With no arguments it lists every upgrade id and how many the player has.
	FAutoConsoleCommandWithWorldAndArgs GGiveUpgradeCommand(
		TEXT("GrantMoney.GiveUpgrade"),
		TEXT("Dev only. Gives the player an upgrade directly, without a level-up. No arguments lists the ids. Usage: GrantMoney.GiveUpgrade <Id> [Count=1]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyPlayerCharacter* Player = FindPlayer(World, TEXT("GrantMoney.GiveUpgrade"));
			UUpgradeComponent* Upgrades = Player ? Player->GetUpgradeComponent() : nullptr;
			if (!Upgrades)
			{
				return;
			}

			if (Args.Num() == 0)
			{
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.GiveUpgrade: upgrade ids (have / max):"));
				for (const FGrantMoneyUpgradeDefinition& Def : Upgrades->AvailableUpgrades)
				{
					UE_LOG(LogTemp, Log, TEXT("  %-16s %d / %d   %s%s"), *Def.Id.ToString(), Upgrades->GetStackCount(Def.Id), Def.MaxStacks,
						*Def.DisplayName.ToString(), Def.bIsAttack ? TEXT(" (attack)") : TEXT(""));
				}
				return;
			}

			const FName Id(*Args[0]);
			if (!Upgrades->FindUpgrade(Id))
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.GiveUpgrade: no upgrade called '%s'. Run the command with no arguments to list the ids."), *Args[0]);
				return;
			}

			const int32 Count = FMath::Clamp(Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1, 1, 100);
			const int32 Applied = Upgrades->GrantUpgrade(Id, Count);
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.GiveUpgrade: gave %d x %s (now %d)."), Applied, *Args[0], Upgrades->GetStackCount(Id));
		}));

	// "GrantMoney.DamageNumbers 0": no floating damage numbers, for a clean shot.
	FAutoConsoleCommandWithWorldAndArgs GDamageNumbersCommand(
		TEXT("GrantMoney.DamageNumbers"),
		TEXT("Dev only. Turns the floating damage numbers off (0) or on (1). Usage: GrantMoney.DamageNumbers <0|1>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyPlayerCharacter* Player = FindPlayer(World, TEXT("GrantMoney.DamageNumbers"));
			UDamageNumberComponent* Numbers = Player ? Player->GetDamageNumbers() : nullptr;
			if (!Numbers)
			{
				return;
			}

			if (Args.Num() > 0)
			{
				Numbers->SetShowDamageNumbers(FCString::Atoi(*Args[0]) != 0);
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.DamageNumbers: %s."), Numbers->bShowDamageNumbers ? TEXT("on") : TEXT("off"));
		}));

	// "GrantMoney.StarterWeapon 0": only the orb stops, so one of the other attacks can be filmed alone.
	// (GrantMoney.PlayerWeapon switches every attack, this one included.)
	FAutoConsoleCommandWithWorldAndArgs GStarterWeaponCommand(
		TEXT("GrantMoney.StarterWeapon"),
		TEXT("Dev only. Turns only the player's magic orb off (0) or back on (1), leaving the other attacks alone. Usage: GrantMoney.StarterWeapon <0|1>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyPlayerCharacter* Player = FindPlayer(World, TEXT("GrantMoney.StarterWeapon"));
			UStarterWeaponComponent* Weapon = Player ? Player->GetStarterWeapon() : nullptr;
			if (!Weapon)
			{
				return;
			}

			// The orb is timer driven and has no switch of its own: with no range it finds no target.
			const bool bEnabled = Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0;
			Weapon->TargetRange = bEnabled ? GetDefault<UStarterWeaponComponent>()->TargetRange : 0.0f;
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.StarterWeapon: the orb is %s (target range %.0f cm)."), bEnabled ? TEXT("on") : TEXT("off"), Weapon->TargetRange);
		}));

	// "GrantMoney.CritChance 1": every hit is critical, to film the yellow numbers. Sets the base value;
	// Keen Edge upgrades still add on top.
	FAutoConsoleCommandWithWorldAndArgs GCritChanceCommand(
		TEXT("GrantMoney.CritChance"),
		TEXT("Dev only. Sets the player's base crit chance (0..1) and optionally the crit multiplier. Usage: GrantMoney.CritChance <Chance> [Multiplier]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyPlayerCharacter* Player = FindPlayer(World, TEXT("GrantMoney.CritChance"));
			UStatsComponent* Stats = Player ? Player->GetStats() : nullptr;
			if (!Stats)
			{
				return;
			}

			if (Args.Num() > 0)
			{
				Stats->SetBaseStat(EGrantMoneyStat::CritChance, FMath::Clamp(FCString::Atof(*Args[0]), 0.0f, 1.0f));
			}

			if (Args.Num() > 1)
			{
				Stats->SetBaseStat(EGrantMoneyStat::CritMultiplier, FMath::Max(1.0f, FCString::Atof(*Args[1])));
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.CritChance: %.0f%% chance, x%.2f damage."),
				UCombatDamageSubsystem::GetCritChance(Player) * 100.0f, UCombatDamageSubsystem::GetCritMultiplier(Player));
		}));
}

#endif
