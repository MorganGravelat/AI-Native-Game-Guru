// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SlideLogic.generated.h"

/** The slide's numbers. Edited in Project Settings > Game > Player Slide (USlideProjectSettings). */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FSlideSettings
{
	GENERATED_BODY()

	// Ground speed needed to start a slide. Running is 600.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start", meta = (ClampMin = "0.0", Units = "cm/s"))
	float StartSpeed = 300.0f;

	// A push at the start of a slide, so it is faster than running even on flat ground. It never takes the speed past the
	// running speed plus this, and not more than once every StartBoostCooldown. 0 = no push.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start", meta = (ClampMin = "0.0", Units = "cm/s"))
	float StartBoost = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start", meta = (ClampMin = "0.0", Units = "s"))
	float StartBoostCooldown = 1.5f;

	// How much of the dash's speed (2500) goes into a slide held through the dash, or started just after it. 0 = none, 1 = all.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashCarry = 0.75f;

	// How long after a dash a slide still gets that speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "0.0", Units = "s"))
	float DashCarryWindow = 0.25f;

	// How hard a slope pulls a slide downhill. A 20 degree slope gives about a third of this per second, a 45 degree
	// slope half. Higher = faster down hills.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hills", meta = (ClampMin = "0.0"))
	float SlopeAcceleration = 4200.0f;

	// How much of that pull works against you going uphill. 1 = the same as downhill, 0 = hills do not slow you.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hills", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float UphillResistance = 0.45f;

	// Slopes never push a slide beyond this.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hills", meta = (ClampMin = "0.0", Units = "cm/s"))
	float MaxSpeed = 3200.0f;

	// Speed lost every second, at any speed. Lower = longer slides.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slowing Down", meta = (ClampMin = "0.0"))
	float Deceleration = 100.0f;

	// Extra loss that grows with speed: this part of the current speed every second. It wears a fast slide down sooner than a
	// slow one. Lower = keeps high speed longer.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slowing Down", meta = (ClampMin = "0.0"))
	float SpeedDrag = 0.15f;

	// A slide that has slowed to this is over.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slowing Down", meta = (ClampMin = "0.0", Units = "cm/s"))
	float EndSpeed = 180.0f;

	// How fast the slide can be steered, in degrees per second.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "0.0"))
	float TurnRateDegrees = 150.0f;

	// How much speed steering costs. The cost grows with the angle between the slide and the input: nothing when they line
	// up, the most when the input points straight back. 0 = free.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "0.0"))
	float SharpTurnDrag = 0.9f;

	// After a landing, speed above the running speed is kept this long, so a well-timed jump carries it on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumping", meta = (ClampMin = "0.0", Units = "s"))
	float LandingGraceSeconds = 0.12f;
};

/** When the player is sliding, and when it is carrying slide speed through a hop. Pure rules, no world. */
struct GRANTMONEY_API FSlideState
{
	bool bSliding = false;

	// Speed gained by sliding is being carried: in the air, or just after landing.
	bool bCarryingMomentum = false;

	// The slide ran out of speed while the key stayed down. It takes a new press, or leaving the ground, to slide
	// again: otherwise holding the key while running would start and stop a slide over and over.
	bool bSpent = false;

	// Seconds since the last landing.
	float GroundedSeconds = 0.0f;

	// Moves time forward. bAllowed is false while something else owns the movement (a dash, death).
	void Advance(const FSlideSettings& Settings, float DeltaSeconds, bool bHeld, bool bAllowed, bool bGrounded, float GroundSpeed);

	void Reset() { *this = FSlideState(); }
};

class GRANTMONEY_API FSlideMath
{
public:
	// The speed a slide starts with: a push of StartBoost, up to the running speed plus StartBoost. Someone already
	// faster than that keeps their speed.
	static float ComputeStartSpeed(const FSlideSettings& Settings, float Speed, float RunSpeed);

	// The ground-plane velocity of a slide after DeltaSeconds. FloorNormal is the ground under the player;
	// Input is the movement input (any length; zero = no steering). The result never points against the old
	// velocity because of braking, only a slope can turn a slide around.
	static FVector ComputeVelocity(const FSlideSettings& Settings, const FVector& Velocity, const FVector& FloorNormal, const FVector& Input, float DeltaSeconds);
};
