// Fill out your copyright notice in the Description page of Project Settings.

#include "CombatDamageSubsystem.h"

#include "EnemyBase.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "StatsComponent.h"

float FCombatDamageMath::ClampCritChance(float CritChance)
{
	return FMath::Clamp(CritChance, 0.0f, 1.0f);
}

float FCombatDamageMath::ClampCritMultiplier(float CritMultiplier)
{
	return FMath::Max(1.0f, CritMultiplier);
}

bool FCombatDamageMath::RollCritical(float CritChance, FRandomStream& Stream)
{
	const float Chance = ClampCritChance(CritChance);
	if (Chance <= 0.0f)
	{
		return false;
	}

	if (Chance >= 1.0f)
	{
		return true;
	}

	return Stream.FRand() < Chance;
}

float FCombatDamageMath::Roll(float BaseDamage, float CritChance, float CritMultiplier, FRandomStream& Stream, bool& bOutCritical)
{
	const float Damage = FMath::Max(0.0f, BaseDamage);
	bOutCritical = RollCritical(CritChance, Stream);
	return bOutCritical ? Damage * ClampCritMultiplier(CritMultiplier) : Damage;
}

float FCombatDamageMath::GetExpectedDamage(float BaseDamage, float CritChance, float CritMultiplier)
{
	return FMath::Max(0.0f, BaseDamage) * (1.0f + ClampCritChance(CritChance) * (ClampCritMultiplier(CritMultiplier) - 1.0f));
}

float FCombatDamageMath::ComputeAttackDamage(float AttackDamage, float FlatBonus, float FlatBonusShare, float PercentBonus)
{
	const float Share = FMath::Clamp(FlatBonusShare, 0.0f, 1.0f);
	return FMath::Max(0.0f, (AttackDamage + FlatBonus * Share) * (1.0f + PercentBonus));
}

void UCombatDamageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	RandomStream.GenerateNewSeed();
}

UCombatDamageSubsystem* UCombatDamageSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UCombatDamageSubsystem>() : nullptr;
}

void UCombatDamageSubsystem::SetRandomSeed(int32 Seed)
{
	RandomStream.Initialize(Seed);
}

float UCombatDamageSubsystem::GetCritChance(const AActor* Attacker)
{
	const UStatsComponent* Stats = Attacker ? Attacker->FindComponentByClass<UStatsComponent>() : nullptr;
	return Stats ? FCombatDamageMath::ClampCritChance(Stats->GetStat(EGrantMoneyStat::CritChance)) : 0.0f;
}

float UCombatDamageSubsystem::GetCritMultiplier(const AActor* Attacker)
{
	const UStatsComponent* Stats = Attacker ? Attacker->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!Stats)
	{
		return FCombatDamageMath::DefaultCritMultiplier;
	}

	const float Multiplier = Stats->HasStat(EGrantMoneyStat::CritMultiplier)
		? Stats->GetStat(EGrantMoneyStat::CritMultiplier)
		: Stats->GetStatFromBase(EGrantMoneyStat::CritMultiplier, FCombatDamageMath::DefaultCritMultiplier);
	return FCombatDamageMath::ClampCritMultiplier(Multiplier);
}

void UCombatDamageSubsystem::GetDamageBonuses(const AActor* Attacker, float& OutFlatBonus, float& OutPercentBonus)
{
	OutFlatBonus = 0.0f;
	OutPercentBonus = 0.0f;

	const UStatsComponent* Stats = Attacker ? Attacker->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!Stats)
	{
		return;
	}

	for (const FGrantMoneyStatModifier& Modifier : Stats->GetModifiers())
	{
		if (Modifier.Stat != EGrantMoneyStat::Damage)
		{
			continue;
		}

		if (Modifier.Op == EGrantMoneyStatModifierOp::Additive)
		{
			OutFlatBonus += Modifier.Value;
		}
		else
		{
			OutPercentBonus += Modifier.Value;
		}
	}
}

FCombatDamageResult UCombatDamageSubsystem::DealDamage(AActor* Attacker, AActor* Target, float BaseDamage, AActor* DamageCauser)
{
	FCombatDamageResult Result;
	if (!IsValid(Target) || Target->IsActorBeingDestroyed())
	{
		return Result;
	}

	AActor* Causer = DamageCauser ? DamageCauser : Attacker;
	UCombatDamageSubsystem* Subsystem = Get(Target);

	// Without a subsystem (no world) there is nothing to roll with: a plain, non-critical hit.
	if (Subsystem && Attacker)
	{
		Result.Damage = FCombatDamageMath::Roll(BaseDamage, GetCritChance(Attacker), GetCritMultiplier(Attacker), Subsystem->RandomStream, Result.bCritical);
	}
	else
	{
		Result.Damage = FMath::Max(0.0f, BaseDamage);
	}

	// Read before the hit: damage can kill the target, and a killed enemy is destroyed.
	// A piece of the split boss has no health of its own to lose: GetHitHealth gives the boss's.
	const AEnemyBase* TargetEnemy = Cast<AEnemyBase>(Target);
	const UHealthComponent* TargetHealth = TargetEnemy ? TargetEnemy->GetHitHealth() : Target->FindComponentByClass<UHealthComponent>();
	const float HealthBefore = TargetHealth ? TargetHealth->GetHealth() : 0.0f;

	FVector BoundsOrigin;
	FVector BoundsExtent;
	Target->GetActorBounds(true, BoundsOrigin, BoundsExtent);
	const FVector NumberLocation = BoundsOrigin + FVector(0.0, 0.0, BoundsExtent.Z);

	// The same controller the orb has always reported: the causer's instigator (the shooter), else the attacker's own.
	AController* InstigatorController = Causer ? Causer->GetInstigatorController() : nullptr;
	if (!InstigatorController && Attacker)
	{
		InstigatorController = Attacker->GetInstigatorController();
	}

	UGameplayStatics::ApplyDamage(Target, Result.Damage, InstigatorController, Causer, UDamageType::StaticClass());

	// The component outlives this call even if the hit destroyed its actor (objects are only freed later).
	Result.bApplied = TargetHealth && HealthBefore > 0.0f && TargetHealth->GetHealth() < HealthBefore;

	if (Result.bApplied && Subsystem)
	{
		Subsystem->OnDamageDealt.Broadcast(Attacker, Target, Result.Damage, Result.bCritical, NumberLocation);
	}

	return Result;
}
