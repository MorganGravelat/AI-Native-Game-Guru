// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StaticCharacterMotion.generated.h"

/**
 * How an unrigged (static mesh) player model moves (SCRUM-X7). A model with no skeleton cannot play an
 * animation, so it is bobbed, leaned and squashed in code instead. Edited on the visual data asset.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FStaticCharacterMotionSettings
{
	GENERATED_BODY()

	// Off = the model is a rigid statue that slides around.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion")
	bool bEnabled = true;

	// Ground speed at which the walk bob, squash and lean are at full strength (the player's top speed).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ReferenceSpeed = 600.0f;

	// How high the model hops with each step at full speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Walk", meta = (ClampMin = "0.0", Units = "cm"))
	float BobHeight = 8.0f;

	// Steps per second at full speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Walk", meta = (ClampMin = "0.0", Units = "Hz"))
	float BobFrequency = 2.6f;

	// How much taller / flatter the model gets with each step at full speed (0.06 = 6%).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Walk", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float WalkSquash = 0.06f;

	// Forward lean at full speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Walk", meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "deg"))
	float LeanDegrees = 10.0f;

	// How much taller the model gets while rising in a jump (0.15 = 15%), and while falling.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Jump", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float JumpStretch = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Jump", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float FallStretch = 0.08f;

	// Vertical speed at which the jump / fall stretch is at full strength.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Jump", meta = (ClampMin = "1.0", Units = "cm/s"))
	float StretchReferenceSpeed = 800.0f;

	// How much flatter the model gets on touching down (0.25 = 25%), fading out over the landing time.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Jump", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float LandSquash = 0.25f;

	// How much longer (front to back) the model gets while dashing, and how far it leans into the dash.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashStretch = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Dash", meta = (ClampMin = "0.0", ClampMax = "60.0", Units = "deg"))
	float DashLeanDegrees = 22.0f;

	// How flat the model ends up when the player dies (0.7 = 70% flatter).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion|Death", meta = (ClampMin = "0.0", ClampMax = "0.95"))
	float DeathSquash = 0.7f;

	// How quickly the model eases from one pose to the next. 0 snaps.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Motion", meta = (ClampMin = "0.0"))
	float BlendSpeed = 12.0f;
};

/** What the player is doing this frame, as far as the procedural motion cares. */
struct GRANTMONEY_API FStaticCharacterMotionInput
{
	bool bOnGround = true;
	float GroundSpeed = 0.0f;

	// cm/s, up is positive.
	float VerticalSpeed = 0.0f;

	bool bDashing = false;
	bool bDead = false;

	// 1 at the moment of touching down, falling to 0 over the landing time.
	float LandAlpha = 0.0f;
};

/**
 * A pose of the model's pivot, which sits at the player's feet: Scale multiplies the model's own scale
 * (X is forward, Z is up), ZOffset lifts it, LeanDegrees tips it forward. Because the pivot is at the
 * feet, squashing never pushes the feet into the ground.
 */
struct GRANTMONEY_API FStaticCharacterPose
{
	FVector Scale = FVector::OneVector;
	float ZOffset = 0.0f;
	float LeanDegrees = 0.0f;

	bool Equals(const FStaticCharacterPose& Other, float Tolerance = 1.e-3f) const
	{
		return Scale.Equals(Other.Scale, Tolerance) && FMath::IsNearlyEqual(ZOffset, Other.ZOffset, Tolerance) && FMath::IsNearlyEqual(LeanDegrees, Other.LeanDegrees, Tolerance);
	}
};

/** The step phase and the eased pose, kept between frames. */
struct GRANTMONEY_API FStaticCharacterMotionState
{
	// Radians. Advances with ground speed, so a slow walk steps slowly.
	float Phase = 0.0f;

	FStaticCharacterPose Pose;
};

/** The procedural motion of an unrigged player model, as pure math (SCRUM-X7). */
struct GRANTMONEY_API FStaticCharacterMotion
{
	// "Taller by Swing" with the bulk kept: the slime's squish rule (ASlimeEnemy::ComputeSwingPose).
	// Swing 0.1 = 10% taller and 5% thinner; negative = flatter and wider.
	static FVector SwingScale(float Swing);

	// The pose the model should be heading for, given what the player is doing and the step phase.
	static FStaticCharacterPose ComputeTargetPose(const FStaticCharacterMotionSettings& Settings, const FStaticCharacterMotionInput& Input, float Phase);

	// Moves the step phase on and eases the pose toward its target. Disabled settings return to rest.
	static void Advance(FStaticCharacterMotionState& State, const FStaticCharacterMotionSettings& Settings, const FStaticCharacterMotionInput& Input, float DeltaSeconds);

	// The uniform scale that makes a model BoundsHeight tall come out TargetHeight tall. 1 when either
	// is not positive (fitting is off, or the model has no height to measure).
	static float ComputeFitScale(float BoundsHeight, float TargetHeight);

	// Where to put a model, relative to a pivot at the player's feet, so that it stands on the ground and
	// is centred on the player wherever its own origin is. Bounds is the model's box after its rotation
	// and scale. bAlignBottom puts the lowest point on the ground; bCentre centres X and Y. Offset is
	// added on top.
	static FVector ComputeAlignedLocation(const FBox& Bounds, bool bAlignBottom, bool bCentre, const FVector& Offset);
};
