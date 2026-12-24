// Fill out your copyright notice in the Description page of Project Settings.

#include "BossSkyFall.h"

#include "EnemySpawnPlacement.h"

namespace
{
	// The screen is this dark when the last part of the fall begins, and goes fully black during that part.
	constexpr float DarknessBeforeLastPart = 0.55f;
	constexpr float LastPartStart = 0.88f;

	// The level's light at its darkest.
	constexpr float DarkestLight = 0.1f;

	constexpr int32 RainTriesPerPoint = 30;

	// The camera starts back down at the first part of the fall and is down at the second.
	constexpr float LookUpUntil = 0.4f;
	constexpr float LookDownBy = 0.6f;

	// When the picture comes back the view is this far up, to show the rain, and settles in the last part of the fade.
	constexpr float RainLookUp = 0.4f;
	constexpr float RainLookUntil = 0.6f;
}

void FBossSkyFallState::Begin()
{
	Phase = EBossSkyFallPhase::Rising;
	PhaseElapsed = 0.0f;
}

void FBossSkyFallState::Reset()
{
	Phase = EBossSkyFallPhase::None;
	PhaseElapsed = 0.0f;
}

float FBossSkyFallState::GetPhaseSeconds(const FBossSkyFallSettings& Settings, EBossSkyFallPhase InPhase)
{
	switch (InPhase)
	{
	case EBossSkyFallPhase::Rising:   return Settings.RiseSeconds;
	case EBossSkyFallPhase::Falling:  return Settings.FallSeconds;
	case EBossSkyFallPhase::Blackout: return Settings.BlackoutSeconds;
	case EBossSkyFallPhase::FadeIn:   return Settings.FadeInSeconds;
	default:                          return 0.0f;
	}
}

float FBossSkyFallState::GetAlpha(const FBossSkyFallSettings& Settings) const
{
	const float Seconds = GetPhaseSeconds(Settings, Phase);
	return Seconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(PhaseElapsed / Seconds, 0.0f, 1.0f) : 1.0f;
}

EBossSkyFallEvent FBossSkyFallState::Advance(const FBossSkyFallSettings& Settings, float DeltaSeconds)
{
	if (!IsActive())
	{
		return EBossSkyFallEvent::None;
	}

	PhaseElapsed += FMath::Max(0.0f, DeltaSeconds);
	if (PhaseElapsed < GetPhaseSeconds(Settings, Phase))
	{
		return EBossSkyFallEvent::None;
	}

	PhaseElapsed = 0.0f;
	switch (Phase)
	{
	case EBossSkyFallPhase::Rising:
		Phase = EBossSkyFallPhase::Falling;
		return EBossSkyFallEvent::FallStarted;
	case EBossSkyFallPhase::Falling:
		Phase = EBossSkyFallPhase::Blackout;
		return EBossSkyFallEvent::BlackoutStarted;
	case EBossSkyFallPhase::Blackout:
		Phase = EBossSkyFallPhase::FadeIn;
		return EBossSkyFallEvent::Impact;
	default:
		Phase = EBossSkyFallPhase::None;
		return EBossSkyFallEvent::Finished;
	}
}

float FBossSkyFallMath::ComputeScreenDarkness(EBossSkyFallPhase Phase, float Alpha)
{
	switch (Phase)
	{
	case EBossSkyFallPhase::Falling:
		return Alpha < LastPartStart
			? DarknessBeforeLastPart * FMath::Square(Alpha / LastPartStart)
			: FMath::GetMappedRangeValueClamped(FVector2f(LastPartStart, 1.0f), FVector2f(DarknessBeforeLastPart, 1.0f), Alpha);
	case EBossSkyFallPhase::Blackout:
		return 1.0f;
	case EBossSkyFallPhase::FadeIn:
		return 1.0f - FMath::SmoothStep(0.0f, 1.0f, Alpha);
	default:
		return 0.0f;
	}
}

float FBossSkyFallMath::ComputeLightScale(EBossSkyFallPhase Phase, float Alpha)
{
	switch (Phase)
	{
	case EBossSkyFallPhase::Falling:
		return FMath::Lerp(1.0f, DarkestLight, FMath::SmoothStep(0.0f, 1.0f, Alpha));
	case EBossSkyFallPhase::Blackout:
		return DarkestLight;
	case EBossSkyFallPhase::FadeIn:
		return FMath::Lerp(DarkestLight, 1.0f, FMath::SmoothStep(0.0f, 1.0f, Alpha));
	default:
		return 1.0f;
	}
}

float FBossSkyFallMath::ComputeLookUp(EBossSkyFallPhase Phase, float Alpha)
{
	switch (Phase)
	{
	case EBossSkyFallPhase::Rising:
		return FMath::SmoothStep(0.0f, 1.0f, Alpha);
	case EBossSkyFallPhase::Falling:
		return 1.0f - FMath::SmoothStep(LookUpUntil, LookDownBy, Alpha);
	case EBossSkyFallPhase::Blackout:
		return RainLookUp;
	case EBossSkyFallPhase::FadeIn:
		return RainLookUp * (1.0f - FMath::SmoothStep(RainLookUntil, 1.0f, Alpha));
	default:
		return 0.0f;
	}
}

double FBossSkyFallMath::ComputeRiseHeight(float Alpha, double FullHeight)
{
	return FullHeight * FMath::Square(static_cast<double>(Alpha));
}

double FBossSkyFallMath::ComputeRiseScale(float Alpha, double GiantScale)
{
	return FMath::Lerp(1.0, GiantScale, FMath::Cube(static_cast<double>(Alpha)));
}

TArray<FVector> FBossSkyFallMath::PickRainPoints(const FSpawnArena& Arena, const FVector& Centre, int32 Count, float Distance, float Radius, float Spacing, float KeepClear, FRandomStream& Random)
{
	// Every cell that will do, found once. Guessing spots around a player in a corner of the map would mostly miss it.
	TArray<FVector> Cells;
	if (Arena.IsValid())
	{
		for (int32 X = 0; X < Arena.Map.Width; ++X)
		{
			for (int32 Y = 0; Y < Arena.Map.Height; ++Y)
			{
				const FIntPoint Cell(X, Y);
				if (!Arena.IsPlayableCell(Cell))
				{
					continue;
				}

				const FVector Location = Arena.GetCellSurfaceLocation(Cell);
				if (FEnemySpawnPlacement::IsInRing(Centre, Location, KeepClear, Distance) && Arena.IsFootprintPlayable(Location, Radius))
				{
					Cells.Add(Location);
				}
			}
		}
	}

	TArray<FVector> Points;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// The first spot with enough room around it, else the roomiest of all those tried.
		FVector Chosen = Centre;
		double BestRoom = -1.0;
		for (int32 Try = 0; Try < RainTriesPerPoint && BestRoom < Spacing; ++Try)
		{
			FVector Candidate = Centre;
			if (!Arena.IsValid())
			{
				const FVector2D Offset = FEnemySpawnPlacement::SampleRingOffset(FMath::Min(KeepClear, Distance), Distance, Random.GetFraction(), Random.GetFraction());
				Candidate += FVector(Offset.X, Offset.Y, 0.0);
			}
			else if (!Cells.IsEmpty())
			{
				// Off the middle of the cell where that fits, so they do not land on a grid.
				const FVector Cell = Cells[Random.RandHelper(Cells.Num())];
				const double HalfCell = Arena.CellSize * 0.5;
				const FVector Nudged = Cell + FVector(Random.FRandRange(-HalfCell, HalfCell), Random.FRandRange(-HalfCell, HalfCell), 0.0);
				const bool bNudgeFits = Arena.IsFootprintPlayable(Nudged, Radius) && FEnemySpawnPlacement::IsInRing(Centre, Nudged, KeepClear, Distance);
				Candidate = bNudgeFits ? Nudged : Cell;
			}

			double Room = TNumericLimits<double>::Max();
			for (const FVector& Other : Points)
			{
				Room = FMath::Min(Room, FVector::Dist2D(Other, Candidate));
			}

			if (Room > BestRoom)
			{
				BestRoom = Room;
				Chosen = Candidate;
			}
		}

		if (Arena.IsValid())
		{
			Chosen.Z = Arena.GetGroundZAt(Chosen);
		}
		Points.Add(Chosen);
	}

	return Points;
}
