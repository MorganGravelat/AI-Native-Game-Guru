// Fill out your copyright notice in the Description page of Project Settings.

#include "EnemyAttackMath.h"

#include "EnemySpawnPlacement.h"

EBruteLeapEvent FBruteLeapState::Advance(const FBruteLeapSettings& Settings, float DeltaSeconds, bool bWantsLeap)
{
	const float Delta = FMath::Max(0.0f, DeltaSeconds);

	switch (Phase)
	{
	case EBruteLeapPhase::Idle:
		CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - Delta);
		if (CooldownRemaining <= 0.0f && bWantsLeap)
		{
			Phase = EBruteLeapPhase::Windup;
			PhaseElapsed = 0.0f;
			return EBruteLeapEvent::WindupStarted;
		}
		return EBruteLeapEvent::None;

	case EBruteLeapPhase::Windup:
		PhaseElapsed += Delta;
		if (PhaseElapsed >= Settings.WindupSeconds)
		{
			Phase = EBruteLeapPhase::Airborne;
			PhaseElapsed = 0.0f;
			return EBruteLeapEvent::Launched;
		}
		return EBruteLeapEvent::None;

	case EBruteLeapPhase::Airborne:
		PhaseElapsed += Delta;
		if (PhaseElapsed >= AirSeconds)
		{
			Phase = EBruteLeapPhase::Recover;
			PhaseElapsed = 0.0f;
			return EBruteLeapEvent::Landed;
		}
		return EBruteLeapEvent::None;

	case EBruteLeapPhase::Recover:
		PhaseElapsed += Delta;
		if (PhaseElapsed >= Settings.RecoverSeconds)
		{
			Phase = EBruteLeapPhase::Idle;
			PhaseElapsed = 0.0f;
			CooldownRemaining = FMath::Max(0.0f, Settings.CooldownSeconds);
			return EBruteLeapEvent::Recovered;
		}
		return EBruteLeapEvent::None;

	default:
		return EBruteLeapEvent::None;
	}
}

void FBruteLeapState::Reset(float CooldownSeconds)
{
	Phase = EBruteLeapPhase::Idle;
	PhaseElapsed = 0.0f;
	CooldownRemaining = FMath::Max(0.0f, CooldownSeconds);
}

float FBruteLeapState::GetWindupAlpha(const FBruteLeapSettings& Settings) const
{
	if (Phase != EBruteLeapPhase::Windup)
	{
		return 0.0f;
	}

	return Settings.WindupSeconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(PhaseElapsed / Settings.WindupSeconds, 0.0f, 1.0f) : 1.0f;
}

float FBruteLeapState::GetAirAlpha() const
{
	if (Phase != EBruteLeapPhase::Airborne)
	{
		return 0.0f;
	}

	return AirSeconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(PhaseElapsed / AirSeconds, 0.0f, 1.0f) : 1.0f;
}

float FLeapMath::ComputeAirSeconds(float FlatDistance, float HorizontalSpeed, float MinSeconds, float MaxSeconds)
{
	const float Low = FMath::Max(0.0f, MinSeconds);
	const float High = FMath::Max(Low, MaxSeconds);
	if (HorizontalSpeed <= UE_KINDA_SMALL_NUMBER)
	{
		return High;
	}

	return FMath::Clamp(FMath::Max(0.0f, FlatDistance) / HorizontalSpeed, Low, High);
}

FVector FLeapMath::ComputeLandingPoint(const FVector& Start, const FVector& Target, float StandOff, float MaxDistance)
{
	FVector Flat = Target - Start;
	Flat.Z = 0.0;
	const double Distance = Flat.Size();
	const double Travel = FMath::Clamp(Distance - FMath::Max(0.0f, StandOff), 0.0, static_cast<double>(FMath::Max(0.0f, MaxDistance)));

	FVector Landing = Start;
	if (Distance > UE_KINDA_SMALL_NUMBER)
	{
		Landing += Flat / Distance * Travel;
	}

	Landing.Z = Target.Z;
	return Landing;
}

FVector FLeapMath::ChasePoint(const FVector& Point, const FVector& Target, float Speed, float DeltaSeconds, float StopShort)
{
	const FVector Offset(Target.X - Point.X, Target.Y - Point.Y, 0.0);
	const double Room = Offset.Size() - FMath::Max(0.0f, StopShort);
	const double Step = FMath::Min(Room, static_cast<double>(FMath::Max(0.0f, Speed) * FMath::Max(0.0f, DeltaSeconds)));
	return Step > 0.0 ? Point + Offset.GetSafeNormal() * Step : Point;
}

FVector FLeapMath::ComputeArcPosition(const FVector& Start, const FVector& End, float ApexHeight, float Alpha)
{
	const double T = FMath::Clamp(static_cast<double>(Alpha), 0.0, 1.0);
	FVector Position = FMath::Lerp(Start, End, T);

	// 4t(1-t) is 0 at both ends and 1 in the middle.
	Position.Z += ApexHeight * 4.0 * T * (1.0 - T);
	return Position;
}

FVector FLeapMath::ComputeKnockbackVelocity(const FVector& ImpactCentre, const FVector& TargetLocation, float HorizontalSpeed, float UpSpeed, const FVector& FallbackDirection)
{
	FVector Away = TargetLocation - ImpactCentre;
	Away.Z = 0.0;
	if (!Away.Normalize())
	{
		Away = FVector(FallbackDirection.X, FallbackDirection.Y, 0.0);
		if (!Away.Normalize())
		{
			Away = FVector::ForwardVector;
		}
	}

	return Away * HorizontalSpeed + FVector(0.0, 0.0, UpSpeed);
}

double FHoverMath::ComputeDesiredZ(double GroundZ, float HoverHeight, double TargetZ, float FlatDistanceToTarget, float SwoopRange, float MinClearance)
{
	const double CruiseZ = GroundZ + HoverHeight;
	double DesiredZ = CruiseZ;

	if (SwoopRange > UE_KINDA_SMALL_NUMBER && FlatDistanceToTarget < SwoopRange)
	{
		// 0 at the edge of the swoop range, 1 from half of it inward.
		const double Half = SwoopRange * 0.5;
		const double SwoopAlpha = FMath::Clamp((SwoopRange - FlatDistanceToTarget) / Half, 0.0, 1.0);
		DesiredZ = FMath::Lerp(CruiseZ, TargetZ, SwoopAlpha);
	}

	return FMath::Max(DesiredZ, GroundZ + MinClearance);
}

float FHoverMath::ComputeVerticalSpeed(double CurrentZ, double DesiredZ, float MaxSpeed, float Gain)
{
	const float Limit = FMath::Max(0.0f, MaxSpeed);
	return FMath::Clamp(static_cast<float>(DesiredZ - CurrentZ) * FMath::Max(0.0f, Gain), -Limit, Limit);
}

FVector FLeadAimMath::PredictPosition(const FVector& TargetLocation, const FVector& FlatTargetVelocity, float Seconds, float LeadStrength, float MaxLeadDistance)
{
	FVector Lead(FlatTargetVelocity.X, FlatTargetVelocity.Y, 0.0);
	Lead *= FMath::Max(0.0f, Seconds) * FMath::Max(0.0f, LeadStrength);

	if (MaxLeadDistance > 0.0f)
	{
		Lead = Lead.GetClampedToMaxSize(MaxLeadDistance);
	}

	return TargetLocation + Lead;
}

FVector FLeadAimMath::ClampToArena(const FSpawnArena& Arena, const FVector& Anchor, const FVector& Desired, float Radius, float StepSize)
{
	if (!Arena.IsValid())
	{
		return Desired;
	}

	FVector Back = Anchor - Desired;
	Back.Z = 0.0;
	const double Distance = Back.Size();
	const double Step = FMath::Max(1.0f, StepSize);
	const int32 Steps = FMath::CeilToInt32(Distance / Step);

	FVector Result = Anchor;
	for (int32 Index = 0; Index <= Steps; ++Index)
	{
		const double Alpha = Steps > 0 ? static_cast<double>(Index) / Steps : 1.0;
		const FVector Candidate = FMath::Lerp(Desired, Anchor, Alpha);
		if (Arena.IsFootprintPlayable(Candidate, Radius))
		{
			Result = Candidate;
			break;
		}
	}

	Result.Z = Arena.GetGroundZAt(Result);
	return Result;
}

void FGroundTelegraphState::Start(float InFuseSeconds)
{
	FuseSeconds = FMath::Max(0.0f, InFuseSeconds);
	Elapsed = 0.0f;
	bDetonated = false;
}

bool FGroundTelegraphState::Advance(float DeltaSeconds, bool bDetonateWhenFull)
{
	if (bDetonated)
	{
		return false;
	}

	Elapsed += FMath::Max(0.0f, DeltaSeconds);
	if (bDetonateWhenFull && Elapsed >= FuseSeconds)
	{
		bDetonated = true;
		return true;
	}

	return false;
}

bool FGroundTelegraphState::MarkDetonated()
{
	if (bDetonated)
	{
		return false;
	}

	bDetonated = true;
	return true;
}

float FGroundTelegraphState::GetFillAlpha() const
{
	return FuseSeconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Elapsed / FuseSeconds, 0.0f, 1.0f) : 1.0f;
}

bool FGroundTelegraphState::IsInside(const FVector& Centre, float Radius, const FVector& TargetLocation, double TargetFeetZ, float MaxHeightAbove, float MaxDepthBelow)
{
	if (FVector::DistSquared2D(Centre, TargetLocation) > FMath::Square(static_cast<double>(FMath::Max(0.0f, Radius))))
	{
		return false;
	}

	const double Height = TargetFeetZ - Centre.Z;
	return Height <= MaxHeightAbove && Height >= -MaxDepthBelow;
}

ERangeMove FKeepRangeMath::Decide(float Distance, float MinRange, float MaxRange, ERangeMove Current, float Hysteresis)
{
	const float Low = FMath::Max(0.0f, MinRange);
	const float High = FMath::Max(Low, MaxRange);

	// The margin can never be wider than half the band, or the two rules below would fight.
	const float Margin = FMath::Clamp(Hysteresis, 0.0f, (High - Low) * 0.5f);

	switch (Current)
	{
	case ERangeMove::Approach:
		if (Distance < Low)
		{
			return ERangeMove::Retreat;
		}
		return Distance <= High - Margin ? ERangeMove::Hold : ERangeMove::Approach;

	case ERangeMove::Retreat:
		if (Distance > High)
		{
			return ERangeMove::Approach;
		}
		return Distance >= Low + Margin ? ERangeMove::Hold : ERangeMove::Retreat;

	default:
		if (Distance > High)
		{
			return ERangeMove::Approach;
		}
		return Distance < Low ? ERangeMove::Retreat : ERangeMove::Hold;
	}
}

ERangedShotEvent FRangedShotState::Advance(const FRangedShotSettings& Settings, float DeltaSeconds, bool bCanAttack)
{
	const float Delta = FMath::Max(0.0f, DeltaSeconds);

	if (bAiming)
	{
		AimElapsed += Delta;
		if (AimElapsed >= Settings.AimSeconds)
		{
			bAiming = false;
			AimElapsed = 0.0f;
			CooldownRemaining = FMath::Max(0.0f, Settings.CooldownSeconds);
			return ERangedShotEvent::Fired;
		}
		return ERangedShotEvent::None;
	}

	CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - Delta);
	if (CooldownRemaining <= 0.0f && bCanAttack)
	{
		bAiming = true;
		AimElapsed = 0.0f;
		return ERangedShotEvent::AimStarted;
	}

	return ERangedShotEvent::None;
}

void FRangedShotState::Reset(float CooldownSeconds)
{
	bAiming = false;
	AimElapsed = 0.0f;
	CooldownRemaining = FMath::Max(0.0f, CooldownSeconds);
}

float FRangedShotState::GetAimAlpha(const FRangedShotSettings& Settings) const
{
	if (!bAiming)
	{
		return 0.0f;
	}

	return Settings.AimSeconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(AimElapsed / Settings.AimSeconds, 0.0f, 1.0f) : 1.0f;
}
