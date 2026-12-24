// Fill out your copyright notice in the Description page of Project Settings.

#include "AttackHitComponent.h"

#include "CombatDamageSubsystem.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "HealthComponent.h"
#include "StatsComponent.h"

UAttackHitComponent::UAttackHitComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UAttackHitComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AActor* Owner = GetOwner())
	{
		Stats = Owner->FindComponentByClass<UStatsComponent>();
	}
}

float UAttackHitComponent::GetDamage() const
{
	return Stats && Stats->HasStat(EGrantMoneyStat::Damage) ? Stats->GetStat(EGrantMoneyStat::Damage) : FallbackDamage;
}

int32 UAttackHitComponent::GetPenetration() const
{
	const int32 Penetration = Stats && Stats->HasStat(EGrantMoneyStat::Penetration)
		? FMath::FloorToInt32(Stats->GetStat(EGrantMoneyStat::Penetration))
		: FallbackPenetration;
	return FMath::Max(0, Penetration);
}

int32 UAttackHitComponent::GetRemainingHits() const
{
	return FMath::Max(0, 1 + GetPenetration() - DirectHitCount);
}

bool UAttackHitComponent::HasHit(const AActor* Target) const
{
	return Target && HitActors.Contains(TWeakObjectPtr<const AActor>(Target));
}

bool UAttackHitComponent::IsValidTarget(const AActor* Target) const
{
	const AActor* Owner = GetOwner();
	if (!IsValid(Target) || Target->IsActorBeingDestroyed() || !Owner)
	{
		return false;
	}

	// Never the attack itself, the weapon that made it, or the player who fired it.
	if (Target == Owner || Target == Owner->GetOwner() || Target == Owner->GetInstigator())
	{
		return false;
	}

	// Only things that can be hurt and are still alive. Walls, props and dying enemies do not use up penetration.
	const UHealthComponent* TargetHealth = Target->FindComponentByClass<UHealthComponent>();
	return TargetHealth && !TargetHealth->IsDead();
}

bool UAttackHitComponent::CanHit(const AActor* Target) const
{
	return IsValidTarget(Target) && !HasHit(Target) && !IsExhausted();
}

EGrantMoneyHitResult UAttackHitComponent::TryHit(AActor* Target)
{
	if (!IsValidTarget(Target))
	{
		return EGrantMoneyHitResult::NotATarget;
	}

	if (HasHit(Target))
	{
		return EGrantMoneyHitResult::AlreadyHit;
	}

	if (IsExhausted())
	{
		return EGrantMoneyHitResult::Exhausted;
	}

	// Record before applying damage: damage can kill and destroy the target, and a listener could call TryHit again.
	HitActors.Add(Target);
	++DirectHitCount;

	const float Damage = ApplyDamageTo(Target);

	OnTargetHit.Broadcast(Target, Damage);

	if (IsExhausted())
	{
		OnHitsExhausted.Broadcast(this);
	}

	return EGrantMoneyHitResult::Hit;
}

void UAttackHitComponent::ResetHits()
{
	HitActors.Reset();
	DirectHitCount = 0;
}

bool UAttackHitComponent::TryAreaHit(AActor* Target)
{
	if (!IsValidTarget(Target) || HasHit(Target))
	{
		return false;
	}

	// Recorded first for the same reason TryHit does: damage can destroy the target before this returns.
	HitActors.Add(Target);

	const float Damage = ApplyDamageTo(Target);

	OnTargetHit.Broadcast(Target, Damage);
	return true;
}

float UAttackHitComponent::ApplyDamageTo(AActor* Target)
{
	// The shared player damage path (SCRUM-X4): the shooter's crit stats are rolled per hit, the damage
	// goes through UGameplayStatics::ApplyDamage with the attack (the orb) as the damage causer, exactly
	// as before, and the hit is reported for damage numbers. A shooter with no crit chance, or an attack
	// with no instigator at all, deals exactly GetDamage().
	AActor* Owner = GetOwner();
	return UCombatDamageSubsystem::DealDamage(Owner->GetInstigator(), Target, GetDamage(), Owner).Damage;
}
