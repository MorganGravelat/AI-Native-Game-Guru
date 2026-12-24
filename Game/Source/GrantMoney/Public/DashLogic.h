// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

enum class EDashPhase : uint8
{
	// At least one charge is available and no dash is in progress.
	Ready,
	// Moving in a straight line at a fixed speed.
	Dashing,
	// No charge left; waiting for the next one.
	Cooldown
};

// What an Advance call changed. At most one of these happens per call.
enum class EDashEvent : uint8
{
	None,
	// The dash ran its full length (or was interrupted) this call.
	DashEnded,
	// A charge came back. The phase is Ready afterwards.
	ChargeRestored
};

// Designer-facing dash numbers. Edited on UDashComponent and passed in by value, so the state machine
// below stays pure and testable.
struct GRANTMONEY_API FDashSettings
{
	// How far one dash travels on open ground, in cm.
	float Distance = 450.0f;

	// How long one dash lasts, in seconds. Speed is Distance / DurationSeconds.
	float DurationSeconds = 0.18f;

	// Seconds to get one charge back. Counts only while no dash is in progress. 0 = back on the next update.
	float CooldownSeconds = 1.5f;

	// Dashes that can be stored. 1 is a single dash with a cooldown.
	int32 MaxCharges = 1;

	// Dashes allowed between leaving the ground and landing. 0 = no air dash, negative = unlimited.
	int32 MaxAirDashes = 1;

	// Whether a dash makes the dasher immune to damage for InvulnerabilitySeconds from its start.
	bool bInvulnerable = true;

	// Length of that immunity, in seconds. May be shorter or longer than the dash itself.
	float InvulnerabilitySeconds = 0.25f;
};

/**
 * The player dash as a small state machine: Ready -> Dashing -> Cooldown -> Ready (or straight back to Ready
 * when another charge is stored). Pure logic with no world access: UDashComponent feeds it game-time deltas
 * and whether the owner is in the air, and reacts to what it returns. Tests drive it with synthetic numbers.
 */
struct GRANTMONEY_API FDashState
{
	EDashPhase Phase = EDashPhase::Ready;

	// Time spent in the dash in progress.
	float DashElapsed = 0.0f;

	// Length of the dash in progress. The settings' duration, or shorter when the caller limits it
	// (for example to stay on the playable map).
	float ActiveDashDuration = 0.0f;

	// Charges available right now. Negative until the first use of the settings, see GetCharges.
	int32 Charges = -1;

	// Progress toward the next charge, in seconds.
	float RechargeElapsed = 0.0f;

	// Dashes started since the owner last stood on the ground.
	int32 AirDashesUsed = 0;

	// Seconds of dash immunity left. Counts down across the end of the dash.
	float InvulnerabilityRemaining = 0.0f;

	// True if a dash may start now: not already dashing, a charge is stored, and, in the air, the air-dash
	// limit is not used up.
	bool CanStart(const FDashSettings& Settings, bool bAirborne) const;

	// Starts a dash if CanStart allows it. DurationLimit, when >= 0, shortens this one dash (a limit of 0
	// refuses the dash without spending a charge). Returns true if the dash started.
	bool TryStart(const FDashSettings& Settings, bool bAirborne, float DurationLimit = -1.0f);

	// Moves time forward and applies at most one change.
	EDashEvent Advance(const FDashSettings& Settings, float DeltaSeconds);

	// Ends a dash in progress at once (for example a knockback). Returns true if there was one to end.
	// The charge stays spent and the immunity is cancelled.
	bool Interrupt(const FDashSettings& Settings);

	// The owner is standing on the ground: the air-dash allowance is whole again.
	void NotifyGrounded() { AirDashesUsed = 0; }

	// Everything back to the start: Ready with full charges.
	void Reset();

	bool IsDashing() const { return Phase == EDashPhase::Dashing; }
	bool IsInvulnerable() const { return InvulnerabilityRemaining > 0.0f; }

	// Charges available, treating the untouched starting state as full.
	int32 GetCharges(const FDashSettings& Settings) const;

	// Seconds until the next charge comes back; 0 when charges are full.
	float GetCooldownRemaining(const FDashSettings& Settings) const;

	// For the HUD bar: 1 when a dash is available, otherwise 0..1 progress toward the next charge.
	float GetReadyFraction(const FDashSettings& Settings) const;
};

class GRANTMONEY_API FDashMath
{
public:
	// Dash speed in cm/s for a distance and duration. 0 if either is not positive.
	static float ComputeSpeed(float Distance, float DurationSeconds);

	// The flat unit direction of a dash: the movement input when there is one, otherwise the facing
	// direction. Zero only if both are zero on the ground plane.
	static FVector ResolveDirection(const FVector& MovementInput, const FVector& Facing);

	// The dash cooldown after upgrades, never below MinimumSeconds.
	static float ClampCooldown(float CooldownSeconds, float MinimumSeconds);
};
