// Fill out your copyright notice in the Description page of Project Settings.

#include "PlayerAttackMath.h"

namespace
{
	// Engine basic shapes are 100 cm across at scale 1.
	constexpr double EngineShapeSize = 100.0;

	// A beam or ring segment is never scaled to nothing, which would make a degenerate transform.
	constexpr double MinShapeScale = 0.001;

	double WrapDegrees(double Degrees)
	{
		const double Wrapped = FMath::Fmod(Degrees, 360.0);
		return Wrapped < 0.0 ? Wrapped + 360.0 : Wrapped;
	}
}

float FAttackLevelMath::Scale(float BaseValue, float PerLevel, int32 Level)
{
	return BaseValue + PerLevel * static_cast<float>(FMath::Max(0, Level - 1));
}

int32 FAttackLevelMath::ScaleCount(int32 BaseCount, int32 PerLevel, int32 Level, int32 MaxCount)
{
	const int32 Count = FMath::Max(0, BaseCount + PerLevel * FMath::Max(0, Level - 1));
	return MaxCount > 0 ? FMath::Min(Count, MaxCount) : Count;
}

bool FAttackIntervalTimer::Advance(float DeltaSeconds)
{
	Remaining = FMath::Max(0.0f, Remaining - FMath::Max(0.0f, DeltaSeconds));
	return IsReady();
}

void FAttackIntervalTimer::Restart(float IntervalSeconds)
{
	Remaining = FMath::Max(0.0f, IntervalSeconds);
}

double FAttackGeometry::DistanceToSegment2D(const FVector& Point, const FVector& A, const FVector& B)
{
	const FVector2D P(Point.X, Point.Y);
	const FVector2D Start(A.X, A.Y);
	const FVector2D Segment = FVector2D(B.X, B.Y) - Start;

	const double LengthSquared = Segment.SizeSquared();
	if (LengthSquared <= UE_DOUBLE_SMALL_NUMBER)
	{
		return FVector2D::Distance(P, Start);
	}

	const double Alpha = FMath::Clamp(FVector2D::DotProduct(P - Start, Segment) / LengthSquared, 0.0, 1.0);
	return FVector2D::Distance(P, Start + Segment * Alpha);
}

FTransform FAttackGeometry::MakeBeamTransform(const FVector& From, const FVector& To, float Width, float Height)
{
	const FVector Line = To - From;
	const double Length = Line.Size();
	const FRotator Rotation = Length > UE_DOUBLE_KINDA_SMALL_NUMBER ? Line.Rotation() : FRotator::ZeroRotator;

	const FVector Scale(
		FMath::Max(Length / EngineShapeSize, MinShapeScale),
		FMath::Max(static_cast<double>(Width) / EngineShapeSize, MinShapeScale),
		FMath::Max(static_cast<double>(Height) / EngineShapeSize, MinShapeScale));

	return FTransform(Rotation, (From + To) * 0.5, Scale);
}

float FOrbitBladeMath::AdvancePhase(float PhaseDegrees, float DegreesPerSecond, float DeltaSeconds)
{
	return static_cast<float>(WrapDegrees(static_cast<double>(PhaseDegrees) + static_cast<double>(DegreesPerSecond) * FMath::Max(0.0f, DeltaSeconds)));
}

float FOrbitBladeMath::GetBladeAngle(int32 Index, int32 Count, float PhaseDegrees)
{
	const int32 SafeCount = FMath::Max(1, Count);
	return static_cast<float>(WrapDegrees(static_cast<double>(PhaseDegrees) + 360.0 * static_cast<double>(Index) / static_cast<double>(SafeCount)));
}

FVector FOrbitBladeMath::GetBladeOffset(int32 Index, int32 Count, float PhaseDegrees, float Radius)
{
	const double Radians = FMath::DegreesToRadians(static_cast<double>(GetBladeAngle(Index, Count, PhaseDegrees)));
	return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0) * static_cast<double>(FMath::Max(0.0f, Radius));
}

bool FOrbitBladeMath::SweepTouches(const FVector& PreviousBlade, const FVector& Blade, float BladeRadius, const FVector& Target, float TargetRadius)
{
	const double Reach = static_cast<double>(FMath::Max(0.0f, BladeRadius)) + static_cast<double>(FMath::Max(0.0f, TargetRadius));
	return FAttackGeometry::DistanceToSegment2D(Target, PreviousBlade, Blade) <= Reach;
}

float FShockwaveMath::GetRadiusAt(float ElapsedSeconds, float ExpandSeconds, float MaxRadius)
{
	const float Radius = FMath::Max(0.0f, MaxRadius);
	if (ExpandSeconds <= UE_KINDA_SMALL_NUMBER)
	{
		return ElapsedSeconds >= 0.0f ? Radius : 0.0f;
	}

	return Radius * FMath::Clamp(ElapsedSeconds / ExpandSeconds, 0.0f, 1.0f);
}

bool FShockwaveMath::HasReached(const FVector& Origin, float CurrentRadius, const FVector& Target, float TargetRadius)
{
	const double Distance = FVector::Dist2D(Origin, Target) - static_cast<double>(FMath::Max(0.0f, TargetRadius));
	return Distance <= static_cast<double>(CurrentRadius);
}

FTransform FShockwaveMath::GetRingSegmentTransform(int32 Index, int32 Count, float Radius, float Thickness, float Height)
{
	const int32 SafeCount = FMath::Max(3, Count);
	const double SafeRadius = FMath::Max(0.0, static_cast<double>(Radius));
	const double AngleDegrees = 360.0 * static_cast<double>(Index) / static_cast<double>(SafeCount);
	const double Radians = FMath::DegreesToRadians(AngleDegrees);

	// Each box spans one side of the polygon, plus half its own width so neighbours overlap at the corners.
	const double Chord = 2.0 * SafeRadius * FMath::Sin(UE_DOUBLE_PI / static_cast<double>(SafeCount)) + static_cast<double>(Thickness) * 0.5;

	const FVector Location(FMath::Cos(Radians) * SafeRadius, FMath::Sin(Radians) * SafeRadius, 0.0);
	const FVector Scale(
		FMath::Max(Chord / EngineShapeSize, MinShapeScale),
		FMath::Max(static_cast<double>(Thickness) / EngineShapeSize, MinShapeScale),
		FMath::Max(static_cast<double>(Height) / EngineShapeSize, MinShapeScale));

	// The box's long (X) axis lies along the circle, at right angles to the line out from the centre.
	return FTransform(FRotator(0.0, AngleDegrees + 90.0, 0.0), Location, Scale);
}

TArray<int32> FChainLightningMath::SelectChain(const FVector& Origin, TConstArrayView<FVector> Candidates, float FirstRange, float JumpRange, int32 MaxJumps)
{
	TArray<int32> Chain;
	TArray<bool> bStruck;
	bStruck.Init(false, Candidates.Num());

	FVector From = Origin;
	double Range = static_cast<double>(FMath::Max(0.0f, FirstRange));
	const int32 MaxTargets = 1 + FMath::Max(0, MaxJumps);

	while (Chain.Num() < MaxTargets)
	{
		int32 Best = INDEX_NONE;
		double BestSquared = FMath::Square(Range);

		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			if (bStruck[Index])
			{
				continue;
			}

			// Strictly nearer wins, so of two candidates at exactly the same distance the earlier one is kept.
			const double DistanceSquared = FVector::DistSquared2D(From, Candidates[Index]);
			if (DistanceSquared <= BestSquared && (Best == INDEX_NONE || DistanceSquared < BestSquared))
			{
				Best = Index;
				BestSquared = DistanceSquared;
			}
		}

		if (Best == INDEX_NONE)
		{
			break;
		}

		bStruck[Best] = true;
		Chain.Add(Best);
		From = Candidates[Best];
		Range = static_cast<double>(FMath::Max(0.0f, JumpRange));
	}

	return Chain;
}

float FChainLightningMath::GetJumpDamage(float Damage, int32 HitIndex, float FalloffPerJump)
{
	const float Falloff = FMath::Clamp(FalloffPerJump, 0.0f, 1.0f);
	return FMath::Max(0.0f, Damage) * FMath::Pow(Falloff, static_cast<float>(FMath::Max(0, HitIndex)));
}

bool FDashStrikeMath::IsInSweep(const FVector& Start, const FVector& End, float HalfWidth, const FVector& Target, float TargetRadius)
{
	const double Reach = static_cast<double>(FMath::Max(0.0f, HalfWidth)) + static_cast<double>(FMath::Max(0.0f, TargetRadius));
	return FAttackGeometry::DistanceToSegment2D(Target, Start, End) <= Reach;
}

TArray<int32> FDashStrikeMath::SelectSweepTargets(const FVector& Start, const FVector& End, float HalfWidth, TConstArrayView<FVector> Positions, TConstArrayView<float> Radii)
{
	TArray<int32> Selected;
	for (int32 Index = 0; Index < Positions.Num(); ++Index)
	{
		const float Radius = Radii.IsValidIndex(Index) ? Radii[Index] : 0.0f;
		if (IsInSweep(Start, End, HalfWidth, Positions[Index], Radius))
		{
			Selected.Add(Index);
		}
	}

	return Selected;
}

FVector FDashStrikeMath::ComputeSideKnock(const FVector& DashDirection, const FVector& PlayerLocation, const FVector& Target, float SideSpeed, float UpSpeed)
{
	const FVector Forward = FVector(DashDirection.X, DashDirection.Y, 0.0).GetSafeNormal();
	const FVector ToTarget(Target.X - PlayerLocation.X, Target.Y - PlayerLocation.Y, 0.0);

	FVector Side;
	if (Forward.IsNearlyZero())
	{
		// No dash direction to be "beside": push straight away from the player.
		Side = ToTarget.GetSafeNormal();
		if (Side.IsNearlyZero())
		{
			Side = FVector::RightVector;
		}
	}
	else
	{
		// Unreal is left-handed: the right-hand side of Forward is (-Forward.Y, Forward.X).
		const FVector Right(-Forward.Y, Forward.X, 0.0);
		Side = FVector::DotProduct(ToTarget, Right) >= 0.0 ? Right : -Right;
	}

	return Side * static_cast<double>(FMath::Max(0.0f, SideSpeed)) + FVector(0.0, 0.0, static_cast<double>(FMath::Max(0.0f, UpSpeed)));
}
