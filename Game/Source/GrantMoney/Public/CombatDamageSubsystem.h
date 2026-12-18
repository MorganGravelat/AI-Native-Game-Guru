// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatDamageSubsystem.generated.h"

class AActor;

/**
 * Pure damage rules shared by every player attack (SCRUM-X4): the critical hit roll and how an attack's
 * own damage combines with the attacker's Damage stat. No world and no actors; the random stream is
 * passed in, so tests can seed it and get the same rolls every time.
 */
struct GRANTMONEY_API FCombatDamageMath
{
	// What a critical hit multiplies damage by when the attacker has no CritMultiplier stat.
	static constexpr float DefaultCritMultiplier = 2.0f;

	// Crit chance as a probability: clamped to 0..1.
	static float ClampCritChance(float CritChance);

	// A critical hit never does less than a normal one: clamped to 1 or more.
	static float ClampCritMultiplier(float CritMultiplier);

	// True if this hit is critical. A chance of 0 (or less) is never critical and a chance of 1 (or more)
	// always is; neither of those uses up a number from Stream, so an attacker with no crit chance leaves
	// the stream untouched.
	static bool RollCritical(float CritChance, FRandomStream& Stream);

	// The damage one hit does: BaseDamage, or BaseDamage x CritMultiplier on a critical hit. Never negative.
	static float Roll(float BaseDamage, float CritChance, float CritMultiplier, FRandomStream& Stream, bool& bOutCritical);

	// The average damage per hit over many rolls: BaseDamage x (1 + CritChance x (CritMultiplier - 1)).
	static float GetExpectedDamage(float BaseDamage, float CritChance, float CritMultiplier);

	// An attack's damage per hit before the crit roll:
	//   (AttackDamage + FlatBonus x FlatBonusShare) x (1 + PercentBonus), never below 0.
	// FlatBonus is the sum of the attacker's additive Damage modifiers (the +3 per Damage upgrade) and
	// PercentBonus the sum of the multiplicative ones (Might's +10%). FlatBonusShare (0..1) lets an attack
	// that hits very often take only part of the flat bonus; percentage bonuses always apply in full.
	static float ComputeAttackDamage(float AttackDamage, float FlatBonus, float FlatBonusShare, float PercentBonus);
};

/** What UCombatDamageSubsystem::DealDamage did. */
struct GRANTMONEY_API FCombatDamageResult
{
	// The damage sent to the target, after the crit roll.
	float Damage = 0.0f;

	bool bCritical = false;

	// True if the target actually lost health (or died). False for a target with no health, one that is
	// already dead, or one that refused the damage (for example while invulnerable).
	bool bApplied = false;
};

// Attacker, Target, Damage, bCritical, Location (the top of the target, where a damage number can start).
DECLARE_MULTICAST_DELEGATE_FiveParams(FOnGrantMoneyDamageDealt, AActor* /*Attacker*/, AActor* /*Target*/, float /*Damage*/, bool /*bCritical*/, const FVector& /*Location*/);

/**
 * The one path player attack damage takes (SCRUM-X4). The magic orb (through UAttackHitComponent), the
 * orbiting blades, the shockwave, chain lightning and the dash strike all call DealDamage, which:
 *   1. rolls a critical hit from the attacker's CritChance and CritMultiplier stats (UStatsComponent);
 *   2. sends the result through UGameplayStatics::ApplyDamage, the same engine damage path enemies
 *      already take damage from, so the target only needs a UHealthComponent;
 *   3. tells listeners (OnDamageDealt) what happened, which is how UDamageNumberComponent shows numbers.
 *
 * An attacker with no stats, or with no crit chance, deals exactly BaseDamage, so anything that used
 * UGameplayStatics::ApplyDamage directly before behaves the same when routed through here.
 *
 * The crit rolls come from one random stream per world. SetRandomSeed makes them repeatable for tests.
 */
UCLASS()
class GRANTMONEY_API UCombatDamageSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// The world's damage subsystem, or null if WorldContext has no world.
	static UCombatDamageSubsystem* Get(const UObject* WorldContext);

	// Rolls, applies and reports one hit. Attacker is whose stats supply the crit chance (the player);
	// it may be null (no crit). DamageCauser is what the target sees as the cause (an orb, say) and
	// defaults to Attacker. Does nothing, and returns bApplied = false, for an invalid Target.
	static FCombatDamageResult DealDamage(AActor* Attacker, AActor* Target, float BaseDamage, AActor* DamageCauser = nullptr);

	// The attacker's CritChance stat as a probability (0..1). 0 without a UStatsComponent.
	static float GetCritChance(const AActor* Attacker);

	// The attacker's CritMultiplier stat, or FCombatDamageMath::DefaultCritMultiplier (with the
	// attacker's CritMultiplier modifiers on top) when it has no base value. Never below 1.
	static float GetCritMultiplier(const AActor* Attacker);

	// Sums the attacker's Damage stat modifiers: OutFlatBonus is every additive one added up,
	// OutPercentBonus every multiplicative one (0.1 = +10%). Both 0 without a UStatsComponent.
	static void GetDamageBonuses(const AActor* Attacker, float& OutFlatBonus, float& OutPercentBonus);

	// Makes the crit rolls repeatable; for tests.
	void SetRandomSeed(int32 Seed);

	FRandomStream& GetRandomStream() { return RandomStream; }

	// Fires after every hit that actually took health off its target.
	FOnGrantMoneyDamageDealt OnDamageDealt;

private:
	FRandomStream RandomStream;
};
