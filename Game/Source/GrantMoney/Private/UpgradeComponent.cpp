// Fill out your copyright notice in the Description page of Project Settings.

#include "UpgradeComponent.h"

#include "RunHudFormat.h"
#include "StatsComponent.h"

namespace
{
	// Starter orb upgrades required by SCRUM-36. Magnitudes are placeholders, tuned to be clearly
	// visible rather than balanced; every value is editable per instance in the Details panel.
	FGrantMoneyUpgradeDefinition MakeDamageUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("Damage");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "Damage", "Damage");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "DamageDesc", "+3 damage per magic orb.");
		Def.Stat = EGrantMoneyStat::Damage;
		Def.Op = EGrantMoneyStatModifierOp::Additive;
		Def.Magnitude = 3.0f;
		Def.MaxStacks = 5;
		return Def;
	}

	FGrantMoneyUpgradeDefinition MakeAttackSpeedUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("AttackSpeed");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "AttackSpeed", "Attack Speed");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "AttackSpeedDesc", "Fires 8% more often.");
		Def.Stat = EGrantMoneyStat::AttackInterval;
		Def.Op = EGrantMoneyStatModifierOp::Multiplicative;
		Def.Magnitude = -0.08f;
		Def.MaxStacks = 5;
		return Def;
	}

	FGrantMoneyUpgradeDefinition MakePenetrationUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("Penetration");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "Penetration", "Penetration");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "PenetrationDesc", "Each orb hits one more enemy.");
		Def.Stat = EGrantMoneyStat::Penetration;
		Def.Op = EGrantMoneyStatModifierOp::Additive;
		Def.Magnitude = 1.0f;
		Def.MaxStacks = 3;
		return Def;
	}

	FGrantMoneyUpgradeDefinition MakeProjectileCountUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("ProjectileCount");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "ProjectileCount", "Projectile Count");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "ProjectileCountDesc", "Fires one more orb per cycle.");
		Def.Stat = EGrantMoneyStat::ProjectileCount;
		Def.Op = EGrantMoneyStatModifierOp::Additive;
		Def.Magnitude = 1.0f;
		Def.MaxStacks = 3;
		return Def;
	}

	FGrantMoneyUpgradeDefinition MakeExplosionUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("ExplosionRadius");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "Explosion", "AOE Explosion");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "ExplosionDesc", "Orbs burst, widening to hit more enemies.");
		Def.Stat = EGrantMoneyStat::ExplosionRadius;
		Def.Op = EGrantMoneyStatModifierOp::Additive;
		Def.Magnitude = 60.0f;
		Def.MaxStacks = 4;
		return Def;
	}

	FGrantMoneyUpgradeDefinition MakeMoveSpeedUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("MoveSpeed");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "MoveSpeed", "Move Speed");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "MoveSpeedDesc", "+5% move speed.");
		Def.Stat = EGrantMoneyStat::MoveSpeed;
		Def.Op = EGrantMoneyStatModifierOp::Multiplicative;
		Def.Magnitude = 0.05f;
		Def.MaxStacks = 5;
		return Def;
	}

	// SCRUM-X1. The dash's base cooldown lives on UDashComponent; this only adds a DashCooldown modifier,
	// which that component reads through UStatsComponent::GetStatFromBase.
	FGrantMoneyUpgradeDefinition MakeQuickStepUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("QuickStep");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "QuickStep", "Quick Step");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "QuickStepDesc", "Dash recharges 15% sooner.");
		Def.Stat = EGrantMoneyStat::DashCooldown;
		Def.Op = EGrantMoneyStatModifierOp::Multiplicative;
		Def.Magnitude = -0.15f;
		Def.MaxStacks = 4;
		return Def;
	}

	// SCRUM-X4. An attack upgrade adds one level to that attack's level stat. The attack component on the
	// same actor (UOrbitBladesComponent and friends) reads the stat, so the first pick unlocks it and each
	// later pick strengthens it; what a level is worth is tuned on that component, not here.
	FGrantMoneyUpgradeDefinition MakeAttackUpgrade(const TCHAR* Id, EGrantMoneyStat LevelStat, int32 MaxLevel, const FText& DisplayName, const FText& UnlockDescription, const FText& LevelDescription)
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = Id;
		Def.DisplayName = DisplayName;
		Def.Description = UnlockDescription;
		Def.StackDescription = LevelDescription;
		Def.Stat = LevelStat;
		Def.Op = EGrantMoneyStatModifierOp::Additive;
		Def.Magnitude = 1.0f;
		Def.MaxStacks = MaxLevel;
		Def.bIsAttack = true;
		return Def;
	}

	FGrantMoneyUpgradeDefinition MakeOrbitBladesUpgrade()
	{
		return MakeAttackUpgrade(TEXT("OrbitBlades"), EGrantMoneyStat::OrbitBladesLevel, 5,
			NSLOCTEXT("GrantMoneyUpgrades", "OrbitBlades", "Orbiting Blades"),
			NSLOCTEXT("GrantMoneyUpgrades", "OrbitBladesDesc", "Blades circle you and cut every enemy they touch."),
			NSLOCTEXT("GrantMoneyUpgrades", "OrbitBladesLevelDesc", "One more blade. They spin faster and cut deeper."));
	}

	FGrantMoneyUpgradeDefinition MakeShockwaveUpgrade()
	{
		return MakeAttackUpgrade(TEXT("Shockwave"), EGrantMoneyStat::ShockwaveLevel, 5,
			NSLOCTEXT("GrantMoneyUpgrades", "Shockwave", "Shockwave"),
			NSLOCTEXT("GrantMoneyUpgrades", "ShockwaveDesc", "Every few seconds a ring bursts out from you, hurting enemies and shoving them back."),
			NSLOCTEXT("GrantMoneyUpgrades", "ShockwaveLevelDesc", "A wider ring that hits harder and comes sooner."));
	}

	FGrantMoneyUpgradeDefinition MakeChainLightningUpgrade()
	{
		return MakeAttackUpgrade(TEXT("ChainLightning"), EGrantMoneyStat::ChainLightningLevel, 5,
			NSLOCTEXT("GrantMoneyUpgrades", "ChainLightning", "Chain Lightning"),
			NSLOCTEXT("GrantMoneyUpgrades", "ChainLightningDesc", "Lightning strikes the nearest enemy, then jumps to others close by."),
			NSLOCTEXT("GrantMoneyUpgrades", "ChainLightningLevelDesc", "One more jump, more damage, and it strikes sooner."));
	}

	FGrantMoneyUpgradeDefinition MakeDashStrikeUpgrade()
	{
		return MakeAttackUpgrade(TEXT("DashStrike"), EGrantMoneyStat::DashStrikeLevel, 3,
			NSLOCTEXT("GrantMoneyUpgrades", "DashStrike", "Dash Strike"),
			NSLOCTEXT("GrantMoneyUpgrades", "DashStrikeDesc", "Your dash hurts enemies you pass and knocks them aside."),
			NSLOCTEXT("GrantMoneyUpgrades", "DashStrikeLevelDesc", "Your dash hits harder."));
	}

	// SCRUM-X4. Crit chance is rolled for every hit of every player attack in
	// UCombatDamageSubsystem::DealDamage; a critical hit does CritMultiplier (2 by default) times the damage.
	FGrantMoneyUpgradeDefinition MakeCritChanceUpgrade()
	{
		FGrantMoneyUpgradeDefinition Def;
		Def.Id = TEXT("CritChance");
		Def.DisplayName = NSLOCTEXT("GrantMoneyUpgrades", "CritChance", "Keen Edge");
		Def.Description = NSLOCTEXT("GrantMoneyUpgrades", "CritChanceDesc", "+10% chance for any hit to be critical (double damage).");
		Def.Stat = EGrantMoneyStat::CritChance;
		Def.Op = EGrantMoneyStatModifierOp::Additive;
		Def.Magnitude = 0.1f;
		Def.MaxStacks = 5;
		return Def;
	}
}

UUpgradeComponent::UUpgradeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// AOE Explosion (MakeExplosionUpgrade) is deliberately left out of the offered pool for now — the
	// underlying AMagicOrbProjectile/UAttackHitComponent functionality is fully implemented and tested;
	// add it back to this list whenever it is ready to be offered again. Move Speed stands in its place.
	AvailableUpgrades = {
		MakeDamageUpgrade(),
		MakeAttackSpeedUpgrade(),
		MakePenetrationUpgrade(),
		MakeProjectileCountUpgrade(),
		MakeMoveSpeedUpgrade(),
		MakeQuickStepUpgrade(),
		MakeOrbitBladesUpgrade(),
		MakeShockwaveUpgrade(),
		MakeChainLightningUpgrade(),
		MakeDashStrikeUpgrade(),
		MakeCritChanceUpgrade(),
	};
}

void UUpgradeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AActor* Owner = GetOwner())
	{
		Stats = Owner->FindComponentByClass<UStatsComponent>();
	}

	if (!Stats)
	{
		UE_LOG(LogTemp, Warning, TEXT("UpgradeComponent: %s has no StatsComponent, so upgrades cannot be applied."), *GetNameSafe(GetOwner()));
	}

	RandomStream.GenerateNewSeed();
}

void UUpgradeComponent::SetRandomSeed(int32 Seed)
{
	RandomStream.Initialize(Seed);
}

int32 UUpgradeComponent::GetStackCount(FName Id) const
{
	const int32* Found = StackCounts.Find(Id);
	return Found ? *Found : 0;
}

TArray<FGrantMoneyPickedUpgrade> UUpgradeComponent::GetPickedUpgrades() const
{
	TArray<FGrantMoneyPickedUpgrade> Picked;
	for (const FName Id : PickOrder)
	{
		FGrantMoneyPickedUpgrade Entry;
		Entry.Id = Id;
		Entry.Stacks = GetStackCount(Id);
		Entry.DisplayName = FText::FromName(Id);

		// The definition list is editable, so an Id that is no longer listed still shows by its Id.
		if (const FGrantMoneyUpgradeDefinition* Def = FindUpgrade(Id))
		{
			Entry.MaxStacks = Def->MaxStacks;
			Entry.bIsAttack = Def->bIsAttack;
			if (!Def->DisplayName.IsEmpty())
			{
				Entry.DisplayName = Def->DisplayName;
			}
		}

		Picked.Add(Entry);
	}

	return Picked;
}

const FGrantMoneyUpgradeDefinition* UUpgradeComponent::FindUpgrade(FName Id) const
{
	// FName comparison already ignores case, so "orbitblades" typed in the console finds "OrbitBlades".
	return AvailableUpgrades.FindByPredicate([Id](const FGrantMoneyUpgradeDefinition& Def) { return Def.Id == Id; });
}

int32 UUpgradeComponent::GrantUpgrade(FName Id, int32 Count)
{
	const FGrantMoneyUpgradeDefinition* Found = FindUpgrade(Id);
	if (!Found || Count <= 0)
	{
		return 0;
	}

	// A copy: a listener of OnUpgradeChosen may edit AvailableUpgrades while the picks are applied.
	const FGrantMoneyUpgradeDefinition Upgrade = *Found;

	int32 Applied = 0;
	while (Applied < Count && (Upgrade.MaxStacks <= 0 || GetStackCount(Upgrade.Id) < Upgrade.MaxStacks))
	{
		ApplyUpgrade(Upgrade);
		++Applied;
	}

	if (Applied > 0)
	{
		OnUpgradeChosen.Broadcast();
	}

	return Applied;
}

FText UUpgradeComponent::GetOfferTitle(const FGrantMoneyUpgradeDefinition& Upgrade) const
{
	return FText::FromString(FRunHudFormat::FormatUpgradeOfferTitle(Upgrade.DisplayName, GetStackCount(Upgrade.Id), Upgrade.bIsAttack));
}

FText UUpgradeComponent::GetOfferDescription(const FGrantMoneyUpgradeDefinition& Upgrade) const
{
	return Upgrade.GetDescriptionForStacks(GetStackCount(Upgrade.Id));
}

void UUpgradeComponent::NotifyLevelGained()
{
	++PendingChoices;

	if (!bChoiceActive)
	{
		PresentNextChoice();
	}
}

TArray<FGrantMoneyUpgradeDefinition> UUpgradeComponent::RollOptions() const
{
	TArray<FGrantMoneyUpgradeDefinition> Eligible;
	for (const FGrantMoneyUpgradeDefinition& Def : AvailableUpgrades)
	{
		if (Def.MaxStacks <= 0 || GetStackCount(Def.Id) < Def.MaxStacks)
		{
			Eligible.Add(Def);
		}
	}

	// Partial Fisher-Yates: shuffles just the first Count slots, which is all a "pick N distinct of M" needs.
	const int32 Count = FMath::Min(FMath::Max(1, OptionsPerChoice), Eligible.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 SwapIndex = Index + RandomStream.RandRange(0, Eligible.Num() - 1 - Index);
		Eligible.Swap(Index, SwapIndex);
	}

	if (Eligible.Num() > Count)
	{
		Eligible.RemoveAt(Count, Eligible.Num() - Count);
	}

	return Eligible;
}

void UUpgradeComponent::PresentNextChoice()
{
	while (PendingChoices > 0)
	{
		TArray<FGrantMoneyUpgradeDefinition> Options = RollOptions();
		if (Options.IsEmpty())
		{
			// Every upgrade is already at its stack limit: nothing to offer. Consume this pending
			// choice silently and try the next one, rather than getting stuck waiting on it forever.
			--PendingChoices;
			continue;
		}

		CurrentOptions = MoveTemp(Options);
		bChoiceActive = true;
		UE_LOG(LogTemp, Log, TEXT("UpgradeComponent: %s presenting a choice of %d (pending: %d)."), *GetNameSafe(GetOwner()), CurrentOptions.Num(), PendingChoices);
		OnChoiceReady.Broadcast();
		return;
	}

	bChoiceActive = false;
	CurrentOptions.Reset();
	OnChoicesResolved.Broadcast();
}

bool UUpgradeComponent::ChooseUpgrade(int32 Index)
{
	if (!bChoiceActive || !CurrentOptions.IsValidIndex(Index))
	{
		return false;
	}

	ApplyUpgrade(CurrentOptions[Index]);

	--PendingChoices;
	bChoiceActive = false;
	CurrentOptions.Reset();
	OnUpgradeChosen.Broadcast();

	// Still paused (or about to be): PresentNextChoice either rolls the next queued choice (OnChoiceReady
	// fires again, same pause) or, if the queue is now empty, resolves (OnChoicesResolved fires once).
	PresentNextChoice();
	return true;
}

void UUpgradeComponent::ApplyUpgrade(const FGrantMoneyUpgradeDefinition& Upgrade)
{
	StackCounts.FindOrAdd(Upgrade.Id)++;
	PickOrder.AddUnique(Upgrade.Id);

	if (Stats)
	{
		Stats->AddModifier(Upgrade.Stat, Upgrade.Op, Upgrade.Magnitude);
	}

	UE_LOG(LogTemp, Log, TEXT("UpgradeComponent: %s picked %s (stack %d/%d)."),
		*GetNameSafe(GetOwner()), *Upgrade.Id.ToString(), GetStackCount(Upgrade.Id), Upgrade.MaxStacks);
}
