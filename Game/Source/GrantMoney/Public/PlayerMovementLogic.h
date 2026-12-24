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
	Dash,
	Fall,
	Land,
	Hurt,
	Death,
	Slide
};

// What the player is doing this frame, as far as choosing an animation goes (SCRUM-X7).
struct GRANTMONEY_API FPlayerLocomotionInput
{
	bool bOnGround = true;

	// cm/s, up is positive. Below zero in the air means falling.
	float VerticalSpeed = 0.0f;

	float GroundSpeed = 0.0f;
	bool bDashing = false;
	bool bSliding = false;
	bool bDead = false;

	// Inside the short window after touching down.
	bool bLanding = false;

	// Inside the short window after being hit.
	bool bHurt = false;

	// Ground speed (cm/s) above which the jog plays.
	float JogSpeedThreshold = 5.0f;

	// How fast (cm/s) a fall must be before the Fall pose takes over from Jump. 0 = as soon as it goes down.
	float FallPoseMinSpeed = 0.0f;
};

// When the landing pose shows (SCRUM-X13). All zero but LandSeconds: after every landing, for all of LandSeconds.
struct GRANTMONEY_API FPlayerLandingSettings
{
	float LandSeconds = 0.2f;

	// While moving, the pose lasts only this long, so running on does not drag a crouch along. 0 = no difference.
	float MovingLandSeconds = 0.0f;

	// Slower landings than this (cm/s), such as a step or a ramp's edge, show nothing.
	float MinFallSpeed = 0.0f;

	bool IsShown(float SecondsSinceLanding, float FallSpeed, bool bMoving) const;
};

// Which animation slots actually have an animation. Idle needs no flag: it is the last resort.
struct GRANTMONEY_API FPlayerAnimationSlots
{
	bool bJog = true;
	bool bJump = false;
	bool bFall = false;
	bool bLand = false;
	bool bDash = false;
	bool bSlide = false;
	bool bHurt = false;
	bool bDeath = false;
};

class GRANTMONEY_API FPlayerLocomotion
{
public:
	// The pose to show, in priority order: Death, Dash, the air poses (Fall while falling, Jump while
	// rising, each standing in for the other if only one exists), Hurt, Slide, Land, then Jog or Idle.
	// Sliding without a slide animation shows Idle, never the jog. Any other pose
	// whose slot is empty falls through to the next one, so with only Idle and Jog filled this is exactly
	// the original idle/jog logic.
	static EPlayerLocomotionPose SelectPose(const FPlayerLocomotionInput& Input, const FPlayerAnimationSlots& Slots);

	// The SCRUM-X1 form, kept for its callers: Dash over Jump over Jog over Idle.
	static EPlayerLocomotionPose SelectPose(bool bDashing, bool bAirborne, float GroundSpeed, float JogSpeedThreshold, bool bHasDashAnimation, bool bHasJumpAnimation);

	// True for the poses that repeat (Idle, Jog, Fall); the others play once and hold their last frame.
	// A slide holds too: its animation drops down once and must not get up and drop again while the key is held.
	static bool IsLoopingPose(EPlayerLocomotionPose Pose);
};
