// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

/**
 * Jump arithmetic for the player, kept apart from the character so the numbers designers tune (a height in
 * cm) and the numbers the engine wants (a launch speed in cm/s) can be checked with plain values.
 * Gravity is a positive acceleration in cm/s^2 (world gravity times the character's gravity scale).
 */
class GRANTMONEY_API FJumpMath
{
public:
	// The upward launch speed (cm/s) that peaks at HeightCm under Gravity. 0 for a non-positive height or gravity.
	static float ZVelocityForHeight(float HeightCm, float Gravity);

	// The height (cm) a launch at ZVelocity reaches under Gravity.
	static float ApexHeight(float ZVelocity, float Gravity);

	// Seconds from take-off to landing at the same height.
	static float AirTime(float ZVelocity, float Gravity);

	// Ground distance (cm) covered by a jump that lands at the same height while moving at HorizontalSpeed.
	static float HorizontalDistance(float HorizontalSpeed, float ZVelocity, float Gravity);

	// True if a jump of JumpHeight gets over a ledge of StepHeight with at least Margin to spare.
	static bool ClearsStep(float JumpHeight, float StepHeight, float Margin = 0.0f);
};

// Forgiveness windows for the jump. Edited on the player character, passed in by value.
struct GRANTMONEY_API FJumpAssistSettings
{
	// A jump is still allowed this long after walking off a ledge. 0 turns coyote time off.
	float CoyoteSeconds = 0.12f;

	// A press this long before landing still jumps on touchdown. 0 turns buffering off.
	float BufferSeconds = 0.12f;
};

/**
 * Coyote time and jump buffering as pure rules. The character tells it when the jump key went down, feeds it
 * game-time deltas with whether it is standing on the ground, and performs a jump whenever told to.
 */
struct GRANTMONEY_API FJumpAssistState
{
	// Seconds since the owner last stood on the ground; 0 while grounded.
	float TimeSinceGrounded = 0.0f;

	// A jump was performed since the owner last stood on the ground, so there is no coyote jump left.
	bool bJumpedSinceGrounded = false;

	// Seconds a not-yet-used press stays alive; <= 0 means no press is waiting.
	float BufferRemaining = 0.0f;

	// The jump key went down. Returns true if a jump should happen now (grounded, or inside the coyote
	// window). Otherwise the press is kept for BufferSeconds. bAllowed false (for example mid-dash) only buffers.
	bool Press(const FJumpAssistSettings& Settings, bool bGrounded, bool bAllowed = true);

	// Moves time forward. Returns true if a buffered press should jump now (the owner is grounded and allowed).
	bool Advance(const FJumpAssistSettings& Settings, float DeltaSeconds, bool bGrounded, bool bAllowed = true);

	// The owner actually left the ground by jumping: no coyote jump until it lands, and the buffer is used up.
	void NotifyJumped();

	// True while a press made in the air would still jump.
	bool IsCoyoteOpen(const FJumpAssistSettings& Settings, bool bGrounded) const;

	bool HasBufferedPress() const { return BufferRemaining > 0.0f; }

	// Drops any waiting press (for example when the run ends).
	void ClearBuffer() { BufferRemaining = 0.0f; }
};

// Which animation slot the built-in (no Animation Blueprint) locomotion should show.
enum class EPlayerLocomotionPose : uint8
{
	Idle,
	Jog,
	Jump,
	Dash
};

class GRANTMONEY_API FPlayerLocomotion
{
public:
	// Dash wins over jump, jump over jog, jog over idle. A pose whose animation slot is empty falls through
	// to the next one, so empty Jump/Dash slots behave exactly like the original idle/jog logic.
	static EPlayerLocomotionPose SelectPose(bool bDashing, bool bAirborne, float GroundSpeed, float JogSpeedThreshold, bool bHasDashAnimation, bool bHasJumpAnimation);
};
