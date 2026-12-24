// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

struct FSpawnArena;

/**
 * Pure combat math and small state machines for the Module 4 enemy roster (SCRUM-X3): the Brute's leap,
 * the Flyer's hover, the Spitter's lead aim and ground telegraph, and the "keep your distance, aim, fire"
 * loop the Spitter and Archer share. No world access anywhere in this file: the enemy actors feed in
 * positions and game-time deltas and react to the results, and tests drive everything with synthetic numbers
 * (the same split as FBossLungeState / FBossLungeMath).
 */

// ---------------------------------------------------------------------------------------------------------
// Brute leap
// ---------------------------------------------------------------------------------------------------------

enum class EBruteLeapPhase : uint8
{
	// Walking at the target. The cooldown counts down here.
	Idle,
	// Standing still, crouching, landing ring already on the ground.
	Windup,
	// In the air on a fixed arc.
	Airborne,
	// Just landed: stands still for a moment so the player can punish it.
	Recover
};

enum class EBruteLeapEvent : uint8
{
	None,
	WindupStarted,
	Launched,
	Landed,
	Recovered
};

struct GRANTMONEY_API FBruteLeapSettings
{
	// Seconds crouched before take-off.
	float WindupSeconds = 0.7f;

	// Seconds standing still after the slam.
	float RecoverSeconds = 0.8f;

	// Seconds after recovering before the next leap may start.
	float CooldownSeconds = 5.0f;
};

/** Idle -> Windup -> Airborne -> Recover -> Idle. The owner sets AirSeconds when WindupStarted is returned. */
struct GRANTMONEY_API FBruteLeapState
{
	EBruteLeapPhase Phase = EBruteLeapPhase::Idle;

	// Seconds spent in the current phase.
	float PhaseElapsed = 0.0f;

	// Seconds the flight of this leap lasts. Set by the owner during the windup (from the distance to cover).
	float AirSeconds = 0.8f;

	// Seconds left before another leap may start. Counts down only in Idle.
	float CooldownRemaining = 0.0f;

	// Moves time forward. bWantsLeap is only read in Idle, once the cooldown is over: the owner passes true
	// when the target is in leap range and a landing spot was found. At most one event per call.
	EBruteLeapEvent Advance(const FBruteLeapSettings& Settings, float DeltaSeconds, bool bWantsLeap);

	// Back to Idle. CooldownSeconds (0 by default) is how long before a leap may start again.
	void Reset(float CooldownSeconds = 0.0f);

	// 0 at the start of the windup, 1 at take-off. 0 outside the windup.
	float GetWindupAlpha(const FBruteLeapSettings& Settings) const;

	// 0 at take-off, 1 at landing. 0 outside the flight.
	float GetAirAlpha() const;

	bool IsIdle() const { return Phase == EBruteLeapPhase::Idle; }
	bool IsAirborne() const { return Phase == EBruteLeapPhase::Airborne; }
};

class GRANTMONEY_API FLeapMath
{
public:
	// Seconds in the air for a leap covering FlatDistance at HorizontalSpeed, kept between MinSeconds and
	// MaxSeconds so a short hop still reads as a jump and a long one does not hang forever.
	static float ComputeAirSeconds(float FlatDistance, float HorizontalSpeed, float MinSeconds, float MaxSeconds);

	// Where the leaper comes down (ground plane; Z is copied from Target): on the line from Start to Target,
	// StandOff short of the target so the two bodies do not end up inside each other, and never further than
	// MaxDistance from Start. A target closer than StandOff gives Start (a hop on the spot).
	static FVector ComputeLandingPoint(const FVector& Start, const FVector& Target, float StandOff, float MaxDistance);

	// Moves Point over the ground plane toward Target at Speed for DeltaSeconds, and stops StopShort away from it.
	// Z is kept. This is how a slam's circle follows the player.
	static FVector ChasePoint(const FVector& Point, const FVector& Target, float Speed, float DeltaSeconds, float StopShort);

	// Position on the leap arc. Alpha 0 = Start, 1 = End; in between a straight line plus a parabola that
	// peaks ApexHeight above that line at the halfway point.
	static FVector ComputeArcPosition(const FVector& Start, const FVector& End, float ApexHeight, float Alpha);

	// The launch velocity that throws a target away from an impact: HorizontalSpeed directly away from
	// ImpactCentre on the ground plane, plus UpSpeed upward. A target standing exactly on the centre is
	// thrown along FallbackDirection (or +X if that is zero too).
	static FVector ComputeKnockbackVelocity(const FVector& ImpactCentre, const FVector& TargetLocation, float HorizontalSpeed, float UpSpeed, const FVector& FallbackDirection = FVector::ForwardVector);
};

// ---------------------------------------------------------------------------------------------------------
// Flyer hover
// ---------------------------------------------------------------------------------------------------------

class GRANTMONEY_API FHoverMath
{
public:
	// The height (world Z of the flyer's centre) to fly at. Far from the target that is HoverHeight above
	// the ground. Inside SwoopRange it dips toward TargetZ, reaching it at half of SwoopRange and closer, so
	// a flyer arrives at the player's height rather than passing overhead. Never lower than MinClearance
	// above the ground.
	static double ComputeDesiredZ(double GroundZ, float HoverHeight, double TargetZ, float FlatDistanceToTarget, float SwoopRange, float MinClearance);

	// Vertical speed (cm/s, signed) that closes the gap to DesiredZ: proportional to the gap (Gain per
	// second), never faster than MaxSpeed.
	static float ComputeVerticalSpeed(double CurrentZ, double DesiredZ, float MaxSpeed, float Gain);
};

// ---------------------------------------------------------------------------------------------------------
// Lead aim (Spitter, optionally Archer)
// ---------------------------------------------------------------------------------------------------------

class GRANTMONEY_API FLeadAimMath
{
public:
	// Where a target moving at FlatTargetVelocity will be after Seconds, scaled by LeadStrength (0 = aim at
	// where it is now, 1 = full prediction). The lead is on the ground plane only and never longer than
	// MaxLeadDistance (0 or less = no limit). Z is the target's current Z.
	static FVector PredictPosition(const FVector& TargetLocation, const FVector& FlatTargetVelocity, float Seconds, float LeadStrength, float MaxLeadDistance);

	// Pulls Desired back toward Anchor (in StepSize steps) until a circle of Radius around it lies on
	// playable cells, so an attack never lands off the map. Anchor itself is returned if nothing on the way
	// is playable. The result's Z is the ground height there (hills included). An invalid arena returns
	// Desired unchanged.
	static FVector ClampToArena(const FSpawnArena& Arena, const FVector& Anchor, const FVector& Desired, float Radius, float StepSize = 25.0f);
};

// ---------------------------------------------------------------------------------------------------------
// Ground telegraph (the red circle that fills up)
// ---------------------------------------------------------------------------------------------------------

/** Timing of one telegraphed ground attack: it fills for FuseSeconds, then detonates exactly once. */
struct GRANTMONEY_API FGroundTelegraphState
{
	float FuseSeconds = 1.0f;
	float Elapsed = 0.0f;
	bool bDetonated = false;

	void Start(float InFuseSeconds);

	// Moves time forward. Returns true on the one call where the fuse runs out and the attack should land;
	// false before and forever after. With bDetonateWhenFull false it never returns true: the owner calls
	// MarkDetonated itself (the Brute does, when it actually lands).
	bool Advance(float DeltaSeconds, bool bDetonateWhenFull = true);

	// Marks the attack as landed. Returns true the first time only.
	bool MarkDetonated();

	// How full the circle is: 0 when it appears, 1 when it is about to land.
	float GetFillAlpha() const;

	bool IsFull() const { return Elapsed >= FuseSeconds; }

	// True if a target is caught: its centre is within Radius of Centre on the ground plane, and its feet
	// are no more than MaxHeightAbove above (or MaxDepthBelow below) the circle.
	static bool IsInside(const FVector& Centre, float Radius, const FVector& TargetLocation, double TargetFeetZ, float MaxHeightAbove, float MaxDepthBelow);
};

// ---------------------------------------------------------------------------------------------------------
// Ranged enemies: keep a preferred distance, aim, fire
// ---------------------------------------------------------------------------------------------------------

enum class ERangeMove : uint8
{
	// Too far: walk toward the target.
	Approach,
	// In the preferred band: stand and shoot.
	Hold,
	// Too close: back away.
	Retreat
};

class GRANTMONEY_API FKeepRangeMath
{
public:
	// What a ranged enemy should do at Distance from its target, given the band MinRange..MaxRange it likes.
	// Hysteresis stops it flickering on a boundary: an approach carries on until it is Hysteresis inside the
	// band, and a retreat until it is Hysteresis clear of the minimum.
	static ERangeMove Decide(float Distance, float MinRange, float MaxRange, ERangeMove Current, float Hysteresis);
};

enum class ERangedShotEvent : uint8
{
	None,
	AimStarted,
	Fired
};

struct GRANTMONEY_API FRangedShotSettings
{
	// Seconds the enemy visibly aims (stands still, changes colour) before the shot leaves.
	float AimSeconds = 0.5f;

	// Seconds after a shot before the next aim may start.
	float CooldownSeconds = 2.5f;
};

/** Cooldown -> Aiming -> Fired -> Cooldown. Once aiming has started the shot always follows. */
struct GRANTMONEY_API FRangedShotState
{
	bool bAiming = false;
	float AimElapsed = 0.0f;
	float CooldownRemaining = 0.0f;

	// Moves time forward. bCanAttack (target in range, enemy not moving into position) is only read when the
	// cooldown is over and the enemy is not already aiming. At most one event per call.
	ERangedShotEvent Advance(const FRangedShotSettings& Settings, float DeltaSeconds, bool bCanAttack);

	// Stops aiming and waits CooldownSeconds before the next attempt.
	void Reset(float CooldownSeconds = 0.0f);

	// 0 when the aim starts, 1 when the shot leaves. 0 when not aiming.
	float GetAimAlpha(const FRangedShotSettings& Settings) const;
};
