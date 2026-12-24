// Fill out your copyright notice in the Description page of Project Settings.

#include "PlayerMovementLogic.h"

float FJumpMath::ZVelocityForHeight(float HeightCm, float Gravity)
{
	return (HeightCm > 0.0f && Gravity > 0.0f) ? FMath::Sqrt(2.0f * Gravity * HeightCm) : 0.0f;
}

float FJumpMath::ApexHeight(float ZVelocity, float Gravity)
{
	return (ZVelocity > 0.0f && Gravity > 0.0f) ? (ZVelocity * ZVelocity) / (2.0f * Gravity) : 0.0f;
}

float FJumpMath::AirTime(float ZVelocity, float Gravity)
{
	return (ZVelocity > 0.0f && Gravity > 0.0f) ? 2.0f * ZVelocity / Gravity : 0.0f;
}

float FJumpMath::HorizontalDistance(float HorizontalSpeed, float ZVelocity, float Gravity)
{
	return FMath::Max(0.0f, HorizontalSpeed) * AirTime(ZVelocity, Gravity);
}

bool FJumpMath::ClearsStep(float JumpHeight, float StepHeight, float Margin)
{
	return JumpHeight >= StepHeight + FMath::Max(0.0f, Margin);
}

bool FJumpAssistState::IsCoyoteOpen(const FJumpAssistSettings& Settings, bool bGrounded) const
{
	return !bGrounded && !bJumpedSinceGrounded && Settings.CoyoteSeconds > 0.0f && TimeSinceGrounded <= Settings.CoyoteSeconds;
}

bool FJumpAssistState::Press(const FJumpAssistSettings& Settings, bool bGrounded, bool bAllowed)
{
	if (bAllowed && (bGrounded || IsCoyoteOpen(Settings, bGrounded)))
	{
		BufferRemaining = 0.0f;
		return true;
	}

	BufferRemaining = FMath::Max(0.0f, Settings.BufferSeconds);
	return false;
}

bool FJumpAssistState::Advance(const FJumpAssistSettings& Settings, float DeltaSeconds, bool bGrounded, bool bAllowed)
{
	const float Delta = FMath::Max(0.0f, DeltaSeconds);

	if (bGrounded)
	{
		TimeSinceGrounded = 0.0f;
		bJumpedSinceGrounded = false;
	}
	else
	{
		TimeSinceGrounded += Delta;
	}

	if (BufferRemaining <= 0.0f)
	{
		return false;
	}

	if (bGrounded && bAllowed)
	{
		BufferRemaining = 0.0f;
		return true;
	}

	BufferRemaining = FMath::Max(0.0f, BufferRemaining - Delta);
	return false;
}

void FJumpAssistState::NotifyJumped()
{
	bJumpedSinceGrounded = true;
	BufferRemaining = 0.0f;
}

bool FPlayerLandingSettings::IsShown(float SecondsSinceLanding, float FallSpeed, bool bMoving) const
{
	const float Seconds = bMoving && MovingLandSeconds > 0.0f ? FMath::Min(MovingLandSeconds, LandSeconds) : LandSeconds;
	return FallSpeed >= MinFallSpeed && SecondsSinceLanding < Seconds;
}

EPlayerLocomotionPose FPlayerLocomotion::SelectPose(const FPlayerLocomotionInput& Input, const FPlayerAnimationSlots& Slots)
{
	if (Input.bDead && Slots.bDeath)
	{
		return EPlayerLocomotionPose::Death;
	}

	if (Input.bDashing && Slots.bDash)
	{
		return EPlayerLocomotionPose::Dash;
	}

	if (!Input.bOnGround)
	{
		// Each air pose stands in for the other: one "in the air" animation covers the whole jump.
		const bool bFalling = Input.VerticalSpeed < 0.0f && -Input.VerticalSpeed >= Input.FallPoseMinSpeed;
		if (bFalling ? Slots.bFall : Slots.bJump)
		{
			return bFalling ? EPlayerLocomotionPose::Fall : EPlayerLocomotionPose::Jump;
		}

		if (bFalling ? Slots.bJump : Slots.bFall)
		{
			return bFalling ? EPlayerLocomotionPose::Jump : EPlayerLocomotionPose::Fall;
		}
	}

	if (Input.bHurt && Slots.bHurt && !Input.bDead)
	{
		return EPlayerLocomotionPose::Hurt;
	}

	if (Input.bOnGround && Input.bSliding)
	{
		return Slots.bSlide ? EPlayerLocomotionPose::Slide : EPlayerLocomotionPose::Idle;
	}

	if (Input.bOnGround && Input.bLanding && Slots.bLand)
	{
		return EPlayerLocomotionPose::Land;
	}

	return (Input.GroundSpeed > Input.JogSpeedThreshold && Slots.bJog) ? EPlayerLocomotionPose::Jog : EPlayerLocomotionPose::Idle;
}

EPlayerLocomotionPose FPlayerLocomotion::SelectPose(bool bDashing, bool bAirborne, float GroundSpeed, float JogSpeedThreshold, bool bHasDashAnimation, bool bHasJumpAnimation)
{
	FPlayerLocomotionInput Input;
	Input.bOnGround = !bAirborne;
	Input.GroundSpeed = GroundSpeed;
	Input.bDashing = bDashing;
	Input.JogSpeedThreshold = JogSpeedThreshold;

	FPlayerAnimationSlots Slots;
	Slots.bDash = bHasDashAnimation;
	Slots.bJump = bHasJumpAnimation;
	return SelectPose(Input, Slots);
}

bool FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose Pose)
{
	return Pose == EPlayerLocomotionPose::Idle || Pose == EPlayerLocomotionPose::Jog || Pose == EPlayerLocomotionPose::Fall;
}
