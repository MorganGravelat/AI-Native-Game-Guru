// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GrantMoneyStatTypes.h"
#include "PlayerRunSnapshot.generated.h"

class AActor;
class UTemporaryEffect;

/** One upgrade the player had, and how many times they had picked it. */
USTRUCT()
struct GRANTMONEY_API FSavedUpgrade
{
	GENERATED_BODY()

	UPROPERTY()
	FName Id;

	UPROPERTY()
	int32 Stacks = 0;
};

/** One permanent stat boost from a pickup. */
USTRUCT()
struct GRANTMONEY_API FSavedStatBoost
{
	GENERATED_BODY()

	UPROPERTY()
	EGrantMoneyStat Stat = EGrantMoneyStat::MaxHealth;

	UPROPERTY()
	EGrantMoneyStatModifierOp Op = EGrantMoneyStatModifierOp::Additive;

	UPROPERTY()
	float Value = 0.0f;
};

/**
 * Everything about the player that is carried from one level of a run to the next (SCRUM-X5). Each
 * level is a fresh load of the map with a brand new player, so the old player's progress is copied
 * into this plain struct before the load and put back on the new player after it.
 *
 * What is carried:
 *  - the character level, the XP into it and the running XP total (ULevelComponent, Experience stat);
 *  - every upgrade picked and its stack count (UUpgradeComponent). They are put back by granting the
 *    upgrades again, which re-adds their stat modifiers, so raw upgrade modifiers are never copied;
 *  - permanent stat boosts from pickups (UStatsComponent::GetPermanentModifiers);
 *  - permanent totem buffs (UTemporaryEffectComponent effects with bPermanent), as copies of the effects;
 *  - health as a fraction of max health;
 *  - upgrade choices that were still waiting to be made;
 *  - how many totem refreshes were used (the powerups themselves are permanent totem buffs).
 * What is not: timed buffs (they end with the level), cooldowns and the dash (both start fresh).
 */
USTRUCT()
struct GRANTMONEY_API FPlayerRunSnapshot
{
	GENERATED_BODY()

	// False = nothing was captured; applying it does nothing.
	UPROPERTY()
	bool bValid = false;

	UPROPERTY()
	int32 Level = 1;

	UPROPERTY()
	float XpIntoLevel = 0.0f;

	// The running Experience total (the score and the result screen read it).
	UPROPERTY()
	float Experience = 0.0f;

	UPROPERTY()
	TArray<FSavedUpgrade> Upgrades;

	UPROPERTY()
	TArray<FSavedStatBoost> StatBoosts;

	// Copies of the permanent effects, owned by whatever object was given to Capture.
	UPROPERTY()
	TArray<TObjectPtr<UTemporaryEffect>> PermanentEffects;

	// Health when the level was left, 0..1 of max health.
	UPROPERTY()
	float HealthFraction = 1.0f;

	// Level-up choices earned but not yet answered.
	UPROPERTY()
	int32 PendingUpgradeChoices = 0;

	// Totem menu refreshes used so far; the limit is per run (SCRUM-X10).
	UPROPERTY()
	int32 TotemRefreshesUsed = 0;

	void Reset() { *this = FPlayerRunSnapshot(); }
};

/** Copies a player's run progress into an FPlayerRunSnapshot and puts it back on another actor. */
struct GRANTMONEY_API FPlayerRunSnapshotter
{
	// Reads Player's components into OutSnapshot. Works on any actor: a missing component simply leaves
	// its part at the default. EffectOuter owns the copies of the permanent effects (it must outlive the
	// map load: the game instance subsystem). False (and an invalid snapshot) if Player is not valid.
	static bool Capture(const AActor* Player, UObject* EffectOuter, FPlayerRunSnapshot& OutSnapshot);

	// Puts Snapshot onto Player, which must be a fresh actor that has begun play: level and XP (without
	// level-up events), upgrades (granted again), stat boosts, permanent effects, then health at the saved
	// fraction plus ArrivalHealFraction of max health, a reset dash, and any waiting upgrade choices.
	// Returns false and changes nothing for an invalid snapshot or actor. Call it once per new player.
	static bool Apply(const FPlayerRunSnapshot& Snapshot, AActor* Player, float ArrivalHealFraction);

	// The health fraction the player arrives with: the saved fraction plus the arrival heal, at most 1.
	static float ComputeArrivalHealthFraction(float SavedFraction, float ArrivalHealFraction);
};
