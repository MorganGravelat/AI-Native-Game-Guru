// Fill out your copyright notice in the Description page of Project Settings.

#include "PlayerRunSnapshot.h"

#include "DashComponent.h"
#include "GameFramework/Actor.h"
#include "HealthComponent.h"
#include "LevelComponent.h"
#include "StatsComponent.h"
#include "TemporaryEffect.h"
#include "TemporaryEffectComponent.h"
#include "TotemOfferComponent.h"
#include "UpgradeComponent.h"

float FPlayerRunSnapshotter::ComputeArrivalHealthFraction(float SavedFraction, float ArrivalHealFraction)
{
	return FMath::Clamp(FMath::Clamp(SavedFraction, 0.0f, 1.0f) + FMath::Max(0.0f, ArrivalHealFraction), 0.0f, 1.0f);
}

bool FPlayerRunSnapshotter::Capture(const AActor* Player, UObject* EffectOuter, FPlayerRunSnapshot& OutSnapshot)
{
	OutSnapshot.Reset();
	if (!IsValid(Player))
	{
		return false;
	}

	OutSnapshot.bValid = true;

	if (const ULevelComponent* Level = Player->FindComponentByClass<ULevelComponent>())
	{
		OutSnapshot.Level = Level->GetLevel();
		OutSnapshot.XpIntoLevel = Level->GetXpIntoLevel();
	}

	if (const UStatsComponent* Stats = Player->FindComponentByClass<UStatsComponent>())
	{
		OutSnapshot.Experience = Stats->GetBaseStat(EGrantMoneyStat::Experience);

		for (const FGrantMoneyStatModifier& Modifier : Stats->GetPermanentModifiers())
		{
			FSavedStatBoost& Boost = OutSnapshot.StatBoosts.AddDefaulted_GetRef();
			Boost.Stat = Modifier.Stat;
			Boost.Op = Modifier.Op;
			Boost.Value = Modifier.Value;
		}
	}

	if (const UUpgradeComponent* Upgrades = Player->FindComponentByClass<UUpgradeComponent>())
	{
		for (const FGrantMoneyPickedUpgrade& Picked : Upgrades->GetPickedUpgrades())
		{
			FSavedUpgrade& Saved = OutSnapshot.Upgrades.AddDefaulted_GetRef();
			Saved.Id = Picked.Id;
			Saved.Stacks = Picked.Stacks;
		}

		OutSnapshot.PendingUpgradeChoices = Upgrades->GetPendingChoiceCount();
	}

	if (const UTemporaryEffectComponent* Effects = Player->FindComponentByClass<UTemporaryEffectComponent>())
	{
		for (const FActiveTemporaryEffect& Active : Effects->GetActiveEffects())
		{
			// Only what the player keeps for good. A timed buff ends with the level.
			if (Active.Effect && Active.Effect->bPermanent)
			{
				// A copy that is not "applied": the object's properties are duplicated, its applied state is not.
				if (UTemporaryEffect* Copy = DuplicateObject<UTemporaryEffect>(Active.Effect, EffectOuter ? EffectOuter : GetTransientPackage()))
				{
					OutSnapshot.PermanentEffects.Add(Copy);
				}
			}
		}
	}

	if (const UTotemOfferComponent* Totems = Player->FindComponentByClass<UTotemOfferComponent>())
	{
		OutSnapshot.TotemRefreshesUsed = Totems->GetRefreshesUsed();
	}

	if (const UHealthComponent* Health = Player->FindComponentByClass<UHealthComponent>())
	{
		OutSnapshot.HealthFraction = Health->GetHealthFraction();
	}

	return true;
}

bool FPlayerRunSnapshotter::Apply(const FPlayerRunSnapshot& Snapshot, AActor* Player, float ArrivalHealFraction)
{
	if (!Snapshot.bValid || !IsValid(Player))
	{
		return false;
	}

	// 1. Level and XP, silently: the upgrades for those levels were already chosen and are granted below.
	if (ULevelComponent* Level = Player->FindComponentByClass<ULevelComponent>())
	{
		Level->RestoreProgress(Snapshot.Level, Snapshot.XpIntoLevel, Snapshot.Experience);
	}
	else if (UStatsComponent* Stats = Player->FindComponentByClass<UStatsComponent>())
	{
		Stats->SetBaseStat(EGrantMoneyStat::Experience, Snapshot.Experience);
	}

	// 2. Upgrades. Granting re-adds each upgrade's stat modifiers, which is why those modifiers are not
	// part of the snapshot: copying them as well would apply every upgrade twice.
	UUpgradeComponent* Upgrades = Player->FindComponentByClass<UUpgradeComponent>();
	if (Upgrades)
	{
		for (const FSavedUpgrade& Saved : Snapshot.Upgrades)
		{
			Upgrades->GrantUpgrade(Saved.Id, Saved.Stacks);
		}
	}

	// 3. Permanent stat boosts from pickups, recorded as permanent again so they carry to the level after.
	if (UStatsComponent* Stats = Player->FindComponentByClass<UStatsComponent>())
	{
		for (const FSavedStatBoost& Boost : Snapshot.StatBoosts)
		{
			Stats->AddPermanentModifier(Boost.Stat, Boost.Op, Boost.Value);
		}
	}

	// 4. Permanent totem buffs. The component applies its own copy of each, so the snapshot stays reusable.
	if (!Snapshot.PermanentEffects.IsEmpty())
	{
		if (UTemporaryEffectComponent* Effects = UTemporaryEffectComponent::FindOrAdd(Player))
		{
			for (const UTemporaryEffect* Effect : Snapshot.PermanentEffects)
			{
				Effects->ApplyEffect(Effect);
			}
		}
	}

	if (UTotemOfferComponent* Totems = Player->FindComponentByClass<UTotemOfferComponent>())
	{
		Totems->SetRefreshesUsed(Snapshot.TotemRefreshesUsed);
	}

	// 5. Health last, once max health has its final value.
	if (UHealthComponent* Health = Player->FindComponentByClass<UHealthComponent>())
	{
		Health->RestoreHealthFraction(ComputeArrivalHealthFraction(Snapshot.HealthFraction, ArrivalHealFraction));
	}

	// 6. Movement abilities start fresh.
	if (UDashComponent* Dash = Player->FindComponentByClass<UDashComponent>())
	{
		Dash->ResetDash();
	}

	// 7. Choices the player had earned but not made yet are offered again.
	if (Upgrades)
	{
		for (int32 Choice = 0; Choice < Snapshot.PendingUpgradeChoices; ++Choice)
		{
			Upgrades->NotifyLevelGained();
		}
	}

	return true;
}
