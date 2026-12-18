// Fill out your copyright notice in the Description page of Project Settings.

#include "PortalLogic.h"

#include "TerrainHeightField.h"

bool FPortalCharge::Advance(float DeltaSeconds, bool bOccupied)
{
	if (bOpen || DeltaSeconds <= 0.0f)
	{
		return false;
	}

	if (bOccupied)
	{
		return SetProgress(Progress + DeltaSeconds / FMath::Max(ChargeSeconds, UE_KINDA_SMALL_NUMBER));
	}

	Progress = FMath::Max(0.0f, Progress - DeltaSeconds * FMath::Max(DrainPerSecond, 0.0f));
	return false;
}

bool FPortalCharge::SetProgress(float InProgress)
{
	if (bOpen)
	{
		return false;
	}

	Progress = FMath::Clamp(InProgress, 0.0f, 1.0f);
	if (Progress >= 1.0f)
	{
		bOpen = true;
		return true;
	}

	return false;
}

float FPortalCharge::GetSecondsToFull() const
{
	return bOpen ? 0.0f : (1.0f - Progress) * FMath::Max(ChargeSeconds, 0.0f);
}

void FPortalCharge::Reset()
{
	Progress = 0.0f;
	bOpen = false;
}

void FPortalPlacement::GatherCandidates(const FSpawnArena& Arena, const FVector& Origin, float FootprintRadius, TArray<FVector>& OutPositions)
{
	OutPositions.Reset();
	if (!Arena.IsValid())
	{
		return;
	}

	const int32 Width = Arena.Map.Width;
	const int32 Height = Arena.Map.Height;

	// Which cells can be walked (and one-step jumped) to from where the player is.
	TArray<uint8> Reached;
	FIntPoint OriginCell;
	const bool bCheckReach = Arena.WorldToCell(Origin, OriginCell) && Arena.IsPlayableCell(OriginCell);
	if (bCheckReach)
	{
		if (Arena.Terrain.IsValid() && Arena.Terrain->GetWidth() == Width && Arena.Terrain->GetHeight() == Height)
		{
			Arena.Terrain->FloodReachable(OriginCell, 1.0f, Reached);
		}
		else
		{
			// A flat level: everything joined to the player's cell through playable cells.
			Reached.Init(0, Width * Height);
			TArray<FIntPoint> Stack;
			Stack.Add(OriginCell);
			Reached[OriginCell.X * Height + OriginCell.Y] = 1;
			while (Stack.Num() > 0)
			{
				const FIntPoint Cell = Stack.Pop(EAllowShrinking::No);
				for (const FIntPoint& Offset : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					const FIntPoint Next = Cell + Offset;
					if (Arena.IsPlayableCell(Next) && !Reached[Next.X * Height + Next.Y])
					{
						Reached[Next.X * Height + Next.Y] = 1;
						Stack.Add(Next);
					}
				}
			}
		}
	}

	for (int32 X = 0; X < Width; ++X)
	{
		for (int32 Y = 0; Y < Height; ++Y)
		{
			const FIntPoint Cell(X, Y);
			if (!Arena.IsPlayableCell(Cell) || (bCheckReach && Reached.IsValidIndex(X * Height + Y) && !Reached[X * Height + Y]))
			{
				continue;
			}

			const FVector Position = Arena.GetCellSurfaceLocation(Cell);
			if (Arena.IsFootprintPlayable(Position, FootprintRadius) && Arena.IsLevelGround(Position))
			{
				OutPositions.Add(Position);
			}
		}
	}
}

float FPortalPlacement::DistanceOutsideRing(float Distance, float MinDistance, float MaxDistance)
{
	const float Low = FMath::Max(0.0f, MinDistance);
	const float High = FMath::Max(Low, MaxDistance);
	return Distance < Low ? Low - Distance : (Distance > High ? Distance - High : 0.0f);
}

bool FPortalPlacement::Choose(const TArray<FVector>& Candidates, const FVector& Origin, float MinDistance, float MaxDistance, float Roll01, FVector& OutPosition)
{
	if (Candidates.IsEmpty())
	{
		return false;
	}

	TArray<int32> InRing;
	int32 Nearest = 0;
	float NearestMiss = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const float Miss = DistanceOutsideRing(static_cast<float>(FVector::Dist2D(Origin, Candidates[Index])), MinDistance, MaxDistance);
		if (Miss <= 0.0f)
		{
			InRing.Add(Index);
		}
		else if (Miss < NearestMiss)
		{
			NearestMiss = Miss;
			Nearest = Index;
		}
	}

	if (InRing.IsEmpty())
	{
		OutPosition = Candidates[Nearest];
		return true;
	}

	const int32 Pick = FMath::Clamp(FMath::FloorToInt32(FMath::Clamp(Roll01, 0.0f, 1.0f) * InRing.Num()), 0, InRing.Num() - 1);
	OutPosition = Candidates[InRing[Pick]];
	return true;
}

FString FPortalHint::DescribeDirection(const FVector& ToPortal, float CameraYawDegrees)
{
	if (ToPortal.SizeSquared2D() < UE_KINDA_SMALL_NUMBER)
	{
		return TEXT("here");
	}

	// Angle of the portal relative to where the camera looks: 0 = ahead (screen up), 90 = to the right.
	const float PortalYaw = FMath::RadiansToDegrees(FMath::Atan2(ToPortal.Y, ToPortal.X));
	const float Relative = FRotator::NormalizeAxis(PortalYaw - CameraYawDegrees);

	static const TCHAR* Names[] = { TEXT("ahead"), TEXT("ahead-right"), TEXT("right"), TEXT("behind-right"), TEXT("behind"), TEXT("behind-left"), TEXT("left"), TEXT("ahead-left") };
	const int32 Sector = FMath::RoundToInt32((Relative < 0.0f ? Relative + 360.0f : Relative) / 45.0f) % 8;
	return Names[Sector];
}

FString FPortalHint::FormatStatus(float Progress, bool bOpen, bool bPlayerInZone, float DistanceCm, const FString& Direction)
{
	if (bOpen)
	{
		return bPlayerInZone
			? FString(TEXT("PORTAL OPEN  -  step into the vortex"))
			: FString::Printf(TEXT("PORTAL OPEN  -  %d m %s"), FMath::RoundToInt32(FMath::Max(0.0f, DistanceCm) / 100.0f), *Direction);
	}

	const int32 Percent = FMath::Clamp(FMath::FloorToInt32(FMath::Clamp(Progress, 0.0f, 1.0f) * 100.0f), 0, 99);
	if (bPlayerInZone)
	{
		return FString::Printf(TEXT("PORTAL %d%%  -  charging"), Percent);
	}

	return FString::Printf(TEXT("PORTAL %d%%  -  %d m %s"), Percent, FMath::RoundToInt32(FMath::Max(0.0f, DistanceCm) / 100.0f), *Direction);
}
