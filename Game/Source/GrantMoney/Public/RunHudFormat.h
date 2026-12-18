// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GrantMoneyStatTypes.h"
#include "RunController.h"

/**
 * Pure helpers behind the gameplay HUD: the score formula and the text the HUD shows. No widgets and no
 * world, so every rule here is covered by headless tests while the layout itself is checked in the Editor.
 */
struct GRANTMONEY_API FRunHudFormat
{
	// Score is a mix of XP earned and time survived.
	static constexpr float ScorePerXp = 10.0f;
	static constexpr float ScorePerSurvivalSecond = 5.0f;

	// Never negative; fractions are dropped.
	static int32 ComputeScore(float Experience, float SurvivalSeconds);

	// With thousands separators: 12345 -> "12,345".
	static FString FormatScore(int32 Score);

	// "80 / 100". Current health rounds up so a living player never reads 0.
	static FString FormatHealth(float Current, float Max);

	// "12 / 25 XP".
	static FString FormatXp(float IntoLevel, float ToNextLevel);

	// "Level 3".
	static FString FormatLevel(int32 Level);

	// "12s" from 10 s up (rounded up, so it reads 1s until it really is over), "4.3s" below that.
	static FString FormatBuffRemaining(float Seconds);

	// "Speed Surge  12s" for a timed buff; just "Swiftness" (no time at all) when bPermanent is set, since
	// a permanent totem buff never counts down.
	static FString FormatBuffLine(const FText& DisplayName, float RemainingSeconds, bool bPermanent = false);

	// "Damage" for a first pick, "Damage x3" for more, and "(max)" appended once a stack limit above 1 is
	// reached (MaxStacks 0 = unlimited; a one-pick upgrade is not marked, it is trivially at its limit).
	// An attack (bIsAttack, SCRUM-X4) is listed by level instead of by count: "Orbiting Blades",
	// "Orbiting Blades II", ... "Orbiting Blades V (max)".
	static FString FormatUpgradeLine(const FText& DisplayName, int32 Stacks, int32 MaxStacks, bool bIsAttack = false);

	// What a level-up choice calls an upgrade the player already has CurrentStacks of. An ordinary upgrade
	// is just its name. An attack reads "New: Orbiting Blades" while the player does not have it yet, and
	// "Orbiting Blades II", "Orbiting Blades III", ... (the level the pick would take it to) once they do.
	static FString FormatUpgradeOfferTitle(const FText& DisplayName, int32 CurrentStacks, bool bIsAttack);

	// 1 -> "I", 4 -> "IV", 9 -> "IX". Outside 1..39 the plain number is returned instead.
	static FString FormatRoman(int32 Value);

	// The headline for the phase line: the state label, plus "(paused)" while the game is paused. The
	// portal phase tells the player what to do instead of naming the state: "Portal: charge it!".
	static FString FormatPhase(EGrantMoneyRunState State, bool bPaused);

	// The HUD's level line (SCRUM-X5): "Level 2/3: Desert" in a run of several levels, just "Highlands"
	// for a level on its own.
	static FString FormatLevelLine(int32 LevelNumber, int32 LevelCount, const FText& LevelName);

	// The toast shown when a level starts: "Level 2 of 3  -  Desert", or just the name for a level on its own.
	static FString FormatLevelIntro(int32 LevelNumber, int32 LevelCount, const FText& LevelName);

	// The result screen's time line. A single level reads as it always did: "Survived 3:00". A run of
	// several levels adds how far it got: "Survived 9:12  -  3/3 levels" after a win, or
	// "Survived 4:10  -  fell on level 2/3" after a loss. TotalSeconds covers every level of the run.
	static FString FormatResultTimeLine(float TotalSeconds, int32 LevelNumber, int32 LevelCount, int32 LevelsCleared, bool bWon);

	// The result screen's XP line: "XP: 420" for a single level, "XP: 420  -  Score 6,960" for a run of
	// several levels (the score from the run's total XP and total time).
	static FString FormatResultXpLine(float Experience, float TotalSeconds, int32 LevelCount);

	// The dash readout. One stored dash: "DASH  READY", or "DASH  0.8s" while it recharges. Several:
	// "DASH  x2" with the time to the next charge appended while one is missing ("DASH  x1  0.8s").
	static FString FormatDash(int32 Charges, int32 MaxCharges, float CooldownRemainingSeconds);

	// Percent as 0..1, safe against a zero or negative maximum.
	static float SafeFraction(float Value, float Max);

	// The player-facing name for a stat. AttackInterval reads as "Attack Speed": a buff lowers the
	// interval (shorter = faster attacks), and showing "Attack Interval" with a negative number would
	// read backwards to a player, where every other stat's sign already matches "more is better".
	static FString FormatStatName(EGrantMoneyStat Stat);

	// "+50%" or "-20%" for a Multiplicative modifier, "+3" or "-1.5" for an Additive one. AttackInterval's
	// sign is flipped first (see FormatStatName) so a positive number always reads as a buff.
	static FString FormatStatMagnitude(EGrantMoneyStat Stat, EGrantMoneyStatModifierOp Op, float Magnitude);

	// What a gained buff's toast says: "Frenzy  Attack Speed +30%". Falls back to just DisplayName (or
	// "Buff gained" if that is also empty) when the effect is not a stat change.
	static FString FormatBuffToast(const FText& DisplayName, bool bHasStat, EGrantMoneyStat Stat, EGrantMoneyStatModifierOp Op, float Magnitude);
};
