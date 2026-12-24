// Fill out your copyright notice in the Description page of Project Settings.

#include "SlideLogic.h"

void FSlideState::Advance(const FSlideSettings& Settings, float DeltaSeconds, bool bHeld, bool bAllowed, bool bGrounded, float GroundSpeed)
{
	if (!bHeld)
	{
		bSpent = false;
	}

	if (!bAllowed)
	{
		bSliding = false;
		bCarryingMomentum = false;
		return;
	}

	if (!bGrounded)
	{
		// Off the ground, by a jump or over a ledge: the speed comes along.
		bCarryingMomentum |= bSliding;
		bSliding = false;
		bSpent = false;
		GroundedSeconds = 0.0f;
		return;
	}

	GroundedSeconds += FMath::Max(0.0f, DeltaSeconds);

	if (bSliding)
	{
		if (!bHeld)
		{
			bSliding = false;
		}
		else if (GroundSpeed < Settings.EndSpeed)
		{
			bSliding = false;
			bSpent = true;
		}
	}
	else if (bHeld && !bSpent && GroundSpeed >= Settings.StartSpeed)
	{
		bSliding = true;
	}

	if (bSliding || GroundedSeconds > Settings.LandingGraceSeconds)
	{
		bCarryingMomentum = false;
	}
}

float FSlideMath::ComputeStartSpeed(const FSlideSettings& Settings, float Speed, float RunSpeed)
{
	return FMath::Max(Speed, FMath::Min(Speed, RunSpeed) + Settings.StartBoost);
}

FVector FSlideMath::ComputeVelocity(const FSlideSettings& Settings, const FVector& Velocity, const FVector& FloorNormal, const FVector& Input, float DeltaSeconds)
{
	const FVector Flat(Velocity.X, Velocity.Y, 0.0);
	double Speed = Flat.Size();
	if (DeltaSeconds <= 0.0f || Speed <= UE_KINDA_SMALL_NUMBER)
	{
		return Flat;
	}

	FVector Direction = Flat / Speed;

	// Steering: turn toward the input at a limited rate, and pay for it by how far off it points.
	const FVector Wanted = FVector(Input.X, Input.Y, 0.0).GetSafeNormal();
	if (!Wanted.IsNearlyZero())
	{
		const double Cosine = FMath::Clamp(FVector::DotProduct(Direction, Wanted), -1.0, 1.0);
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(Cosine));
		const double Side = FVector::CrossProduct(Direction, Wanted).Z >= 0.0 ? 1.0 : -1.0;
		const double Turn = FMath::Min(Angle, static_cast<double>(Settings.TurnRateDegrees) * DeltaSeconds);
		Direction = Direction.RotateAngleAxis(Side * Turn, FVector::UpVector);
		Speed *= FMath::Exp(-Settings.SharpTurnDrag * (1.0 - Cosine) * DeltaSeconds);
	}

	Speed = FMath::Max(0.0, Speed - (Settings.Deceleration + Settings.SpeedDrag * Speed) * DeltaSeconds);

	// The flat part of a slope's normal points downhill; times its upward part that is sin x cos of the slope.
	const FVector Downhill = FVector(FloorNormal.X, FloorNormal.Y, 0.0) * FloorNormal.Z;
	const double Pull = Settings.SlopeAcceleration * (FVector::DotProduct(Downhill, Direction) < 0.0 ? Settings.UphillResistance : 1.0f);
	const FVector Result = Direction * Speed + Downhill * (Pull * DeltaSeconds);

	// A slope cannot push past the limit, but entering faster than it (a strong knockback) is not cut off at once.
	return Result.GetClampedToMaxSize(FMath::Max(static_cast<double>(Settings.MaxSpeed), Speed));
}
