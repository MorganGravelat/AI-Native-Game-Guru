// Fill out your copyright notice in the Description page of Project Settings.

#include "StaticCharacterMotion.h"

FVector FStaticCharacterMotion::SwingScale(float Swing)
{
	// Never thinner than a sheet or flatter than a coin, whatever the settings add up to.
	const double Clamped = FMath::Clamp(static_cast<double>(Swing), -0.95, 1.5);
	return FVector(1.0 - Clamped * 0.5, 1.0 - Clamped * 0.5, 1.0 + Clamped);
}

FStaticCharacterPose FStaticCharacterMotion::ComputeTargetPose(const FStaticCharacterMotionSettings& Settings, const FStaticCharacterMotionInput& Input, float Phase)
{
	FStaticCharacterPose Pose;
	if (!Settings.bEnabled)
	{
		return Pose;
	}

	// Dead: flat on the ground, nothing else.
	if (Input.bDead)
	{
		Pose.Scale = SwingScale(-Settings.DeathSquash);
		return Pose;
	}

	// Dashing: stretched along the direction of travel and leaning into it.
	if (Input.bDashing)
	{
		const double Stretch = Settings.DashStretch;
		Pose.Scale = FVector(1.0 + Stretch, 1.0 - Stretch * 0.25, 1.0 - Stretch * 0.25);
		Pose.LeanDegrees = Settings.DashLeanDegrees;
		return Pose;
	}

	const float SpeedAlpha = FMath::Clamp(Input.GroundSpeed / FMath::Max(1.0f, Settings.ReferenceSpeed), 0.0f, 1.0f);

	// In the air: taller the faster it rises or falls, with the lean it took off with.
	if (!Input.bOnGround)
	{
		const float VerticalAlpha = FMath::Clamp(FMath::Abs(Input.VerticalSpeed) / FMath::Max(1.0f, Settings.StretchReferenceSpeed), 0.0f, 1.0f);
		const float Stretch = (Input.VerticalSpeed >= 0.0f ? Settings.JumpStretch : Settings.FallStretch) * VerticalAlpha;
		Pose.Scale = SwingScale(Stretch);
		Pose.LeanDegrees = Settings.LeanDegrees * SpeedAlpha;
		return Pose;
	}

	// On the ground: a hop and a squash per step, scaled by speed, plus what is left of a landing.
	const float Step = FMath::Sin(Phase);
	const float Swing = Step * Settings.WalkSquash * SpeedAlpha - Settings.LandSquash * FMath::Clamp(Input.LandAlpha, 0.0f, 1.0f);
	Pose.Scale = SwingScale(Swing);

	// The hop is the upper half of the step only: the feet never go below the ground.
	Pose.ZOffset = FMath::Max(0.0f, Step) * Settings.BobHeight * SpeedAlpha;
	Pose.LeanDegrees = Settings.LeanDegrees * SpeedAlpha;
	return Pose;
}

void FStaticCharacterMotion::Advance(FStaticCharacterMotionState& State, const FStaticCharacterMotionSettings& Settings, const FStaticCharacterMotionInput& Input, float DeltaSeconds)
{
	const float Delta = FMath::Max(0.0f, DeltaSeconds);

	// The step phase only runs while walking, and at the pace of the walk.
	if (Settings.bEnabled && Input.bOnGround && !Input.bDashing && !Input.bDead)
	{
		const float SpeedAlpha = FMath::Clamp(Input.GroundSpeed / FMath::Max(1.0f, Settings.ReferenceSpeed), 0.0f, 1.0f);
		State.Phase = FMath::Fmod(State.Phase + UE_TWO_PI * Settings.BobFrequency * SpeedAlpha * Delta, UE_TWO_PI);
	}

	const FStaticCharacterPose Target = ComputeTargetPose(Settings, Input, State.Phase);
	if (Settings.BlendSpeed <= 0.0f)
	{
		State.Pose = Target;
		return;
	}

	State.Pose.Scale = FMath::VInterpTo(State.Pose.Scale, Target.Scale, Delta, Settings.BlendSpeed);
	State.Pose.ZOffset = FMath::FInterpTo(State.Pose.ZOffset, Target.ZOffset, Delta, Settings.BlendSpeed);
	State.Pose.LeanDegrees = FMath::FInterpTo(State.Pose.LeanDegrees, Target.LeanDegrees, Delta, Settings.BlendSpeed);
}

float FStaticCharacterMotion::ComputeFitScale(float BoundsHeight, float TargetHeight)
{
	return (BoundsHeight > UE_KINDA_SMALL_NUMBER && TargetHeight > 0.0f) ? TargetHeight / BoundsHeight : 1.0f;
}

FVector FStaticCharacterMotion::ComputeAlignedLocation(const FBox& Bounds, bool bAlignBottom, bool bCentre, const FVector& Offset)
{
	FVector Location = Offset;
	if (!Bounds.IsValid)
	{
		return Location;
	}

	if (bAlignBottom)
	{
		Location.Z -= Bounds.Min.Z;
	}

	if (bCentre)
	{
		const FVector Centre = Bounds.GetCenter();
		Location.X -= Centre.X;
		Location.Y -= Centre.Y;
	}

	return Location;
}
