// Fill out your copyright notice in the Description page of Project Settings.

#include "BossSplit.h"

#include "BossLunge.h"
#include "EnemySpawnPlacement.h"

namespace
{
	// How many turns of the scatter pattern are tried to find the one with the most room.
	constexpr int32 ScatterTurns = 8;

	// True if a body of Radius can go straight from A to B without leaving the map.
	bool IsWayClear(const FSpawnArena& Arena, const FVector& A, const FVector& B, float Radius)
	{
		const FVector Along = FVector(B.X - A.X, B.Y - A.Y, 0.0).GetSafeNormal();
		const FVector Side = FVector(-Along.Y, Along.X, 0.0) * Radius;
		return Arena.IsSegmentPlayable(A, B) && Arena.IsSegmentPlayable(A + Side, B + Side) && Arena.IsSegmentPlayable(A - Side, B - Side);
	}
}

void FBossSplitState::Begin()
{
	Phase = EBossSplitPhase::Scattering;
	PhaseElapsed = 0.0f;
}

void FBossSplitState::Reset()
{
	Phase = EBossSplitPhase::None;
	PhaseElapsed = 0.0f;
}

EBossSplitEvent FBossSplitState::Advance(const FBossSplitSettings& Settings, float DeltaSeconds, bool bAllGathered)
{
	PhaseElapsed += FMath::Max(0.0f, DeltaSeconds);

	switch (Phase)
	{
	case EBossSplitPhase::Scattering:
		if (PhaseElapsed >= Settings.ScatterSeconds)
		{
			Phase = EBossSplitPhase::Landed;
			PhaseElapsed = 0.0f;
			return EBossSplitEvent::PiecesLanded;
		}
		return EBossSplitEvent::None;

	case EBossSplitPhase::Landed:
		if (PhaseElapsed >= Settings.LandedPauseSeconds)
		{
			Phase = EBossSplitPhase::Crawling;
			PhaseElapsed = 0.0f;
			return EBossSplitEvent::CrawlStarted;
		}
		return EBossSplitEvent::None;

	case EBossSplitPhase::Crawling:
		if (bAllGathered || PhaseElapsed >= Settings.MaxCrawlSeconds)
		{
			Reset();
			return EBossSplitEvent::Regrouped;
		}
		return EBossSplitEvent::None;

	default:
		PhaseElapsed = 0.0f;
		return EBossSplitEvent::None;
	}
}

TArray<FVector> FBossSplitMath::ComputeScatterPoints(const FSpawnArena& Arena, const FVector& Centre, float BaseYawDegrees, int32 Count, float Distance, float Radius)
{
	TArray<FVector> Best;
	if (Count <= 0)
	{
		return Best;
	}

	const double Spacing = 360.0 / Count;
	float BestRoom = -1.0f;
	for (int32 Turn = 0; Turn < ScatterTurns; ++Turn)
	{
		TArray<FVector> Points;
		float LeastRoom = Distance;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector Direction = FRotator(0.0, BaseYawDegrees + Spacing * (Index + static_cast<double>(Turn) / ScatterTurns), 0.0).Vector();
			// Cliffs do not matter: the pieces fly over them on the way out and climb them on the way back.
			const float Room = Arena.IsValid() ? FBossLungeMath::ComputeSafeDistance(Arena, Centre, Direction, Distance, Radius, 25.0f, false) : Distance;
			FVector Point = Centre + Direction * Room;
			if (Arena.IsValid())
			{
				Point.Z = Arena.GetGroundZAt(Point);
			}

			Points.Add(Point);
			LeastRoom = FMath::Min(LeastRoom, Room);
		}

		if (LeastRoom > BestRoom)
		{
			BestRoom = LeastRoom;
			Best = MoveTemp(Points);
		}

		if (BestRoom >= Distance)
		{
			break;
		}
	}

	return Best;
}

bool FBossSplitMath::IsGathered(const FVector& RallyPoint, const FVector& PieceFeet, float MergeDistance, float HeightTolerance)
{
	return FVector::Dist2D(RallyPoint, PieceFeet) <= MergeDistance && FMath::Abs(RallyPoint.Z - PieceFeet.Z) <= HeightTolerance;
}

bool FBossSplitMath::FindWaypoint(const FSpawnArena& Arena, const FVector& From, const FVector& To, float Radius, FVector& OutWaypoint)
{
	OutWaypoint = To;
	if (!Arena.IsValid() || IsWayClear(Arena, From, To, Radius))
	{
		return true;
	}

	FIntPoint FromCell;
	FIntPoint ToCell;
	Arena.WorldToCell(From, FromCell);
	Arena.WorldToCell(To, ToCell);
	if (!Arena.IsPlayableCell(FromCell) || !Arena.IsPlayableCell(ToCell))
	{
		return false;
	}

	// Breadth-first from the goal, so every visited cell knows the next cell on its way there.
	const int32 Width = Arena.Map.Width;
	const auto ToIndex = [Width](const FIntPoint& Cell) { return Cell.Y * Width + Cell.X; };
	TArray<int32> NextOnWay;
	NextOnWay.Init(INDEX_NONE, Width * Arena.Map.Height);
	TArray<FIntPoint> Queue;
	Queue.Add(ToCell);
	NextOnWay[ToIndex(ToCell)] = ToIndex(ToCell);

	static const FIntPoint Steps[] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1} };
	for (int32 Head = 0; Head < Queue.Num() && NextOnWay[ToIndex(FromCell)] == INDEX_NONE; ++Head)
	{
		const FIntPoint Cell = Queue[Head];
		for (const FIntPoint& Step : Steps)
		{
			// Diagonals may not cut a corner of the map.
			const FIntPoint Neighbour = Cell + Step;
			if (!Arena.IsPlayableCell(Neighbour) || NextOnWay[ToIndex(Neighbour)] != INDEX_NONE
				|| !Arena.IsPlayableCell(FIntPoint(Neighbour.X, Cell.Y)) || !Arena.IsPlayableCell(FIntPoint(Cell.X, Neighbour.Y)))
			{
				continue;
			}

			NextOnWay[ToIndex(Neighbour)] = ToIndex(Cell);
			Queue.Add(Neighbour);
		}
	}

	if (NextOnWay[ToIndex(FromCell)] == INDEX_NONE)
	{
		return false;
	}

	if (FromCell == ToCell)
	{
		return true;
	}

	// Always at least the next cell; further along the way while it can be reached in a straight line.
	int32 Index = NextOnWay[ToIndex(FromCell)];
	OutWaypoint = Arena.GetCellSurfaceLocation(FIntPoint(Index % Width, Index / Width));
	while (NextOnWay[Index] != Index)
	{
		Index = NextOnWay[Index];
		const FVector Further = Arena.GetCellSurfaceLocation(FIntPoint(Index % Width, Index / Width));
		if (!IsWayClear(Arena, From, Further, Radius))
		{
			break;
		}
		OutWaypoint = Further;
	}

	return true;
}

bool FBossFragmentProgress::Advance(float DeltaSeconds, const FVector& Location)
{
	if (!bStarted)
	{
		Reset(Location);
		return false;
	}

	WindowElapsed += FMath::Max(0.0f, DeltaSeconds);
	if (WindowElapsed < WindowSeconds)
	{
		return false;
	}

	const bool bStuck = FVector::Dist(Location, WindowStart) < MinDistance;
	Reset(Location);
	return bStuck;
}

void FBossFragmentProgress::Reset(const FVector& Location)
{
	WindowStart = Location;
	WindowElapsed = 0.0f;
	bStarted = true;
}
