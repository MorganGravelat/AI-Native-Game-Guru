#include "GeneratedFootprint.h"

namespace
{
	float FootprintHash(uint32 Seed, int32 X, int32 Y)
	{
		uint32 Value = Seed ^ 0xA511E9B3u;
		Value ^= static_cast<uint32>(X) * 0x9E3779B1u;
		Value = (Value << 15) | (Value >> 17);
		Value ^= static_cast<uint32>(Y) * 0x85EBCA77u;
		Value ^= Value >> 16;
		Value *= 0x7FEB352Du;
		Value ^= Value >> 15;
		Value *= 0x846CA68Bu;
		Value ^= Value >> 16;
		return static_cast<float>(Value & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFFu);
	}

	float FootprintNoise(uint32 Seed, float X, float Y)
	{
		const int32 X0 = FMath::FloorToInt32(X);
		const int32 Y0 = FMath::FloorToInt32(Y);
		const float FX = FMath::SmoothStep(0.0f, 1.0f, X - X0);
		const float FY = FMath::SmoothStep(0.0f, 1.0f, Y - Y0);
		const float A = FMath::Lerp(FootprintHash(Seed, X0, Y0), FootprintHash(Seed, X0 + 1, Y0), FX);
		const float B = FMath::Lerp(FootprintHash(Seed, X0, Y0 + 1), FootprintHash(Seed, X0 + 1, Y0 + 1), FX);
		return FMath::Lerp(A, B, FY);
	}

	// Marks every cell with Mask == Wanted that is joined to Start through such cells.
	void Flood(const TArray<uint8>& Mask, int32 Size, const FIntPoint& Start, uint8 Wanted, TArray<uint8>& OutVisited)
	{
		TArray<FIntPoint> Stack;
		Stack.Add(Start);
		OutVisited[Start.X * Size + Start.Y] = 1;

		while (Stack.Num() > 0)
		{
			const FIntPoint Cell = Stack.Pop(EAllowShrinking::No);
			const FIntPoint Neighbours[4] = { Cell + FIntPoint(1, 0), Cell + FIntPoint(-1, 0), Cell + FIntPoint(0, 1), Cell + FIntPoint(0, -1) };
			for (const FIntPoint& Next : Neighbours)
			{
				if (Next.X < 0 || Next.Y < 0 || Next.X >= Size || Next.Y >= Size)
				{
					continue;
				}

				const int32 NextIndex = Next.X * Size + Next.Y;
				if (!OutVisited[NextIndex] && (Mask[NextIndex] != 0) == (Wanted != 0))
				{
					OutVisited[NextIndex] = 1;
					Stack.Add(Next);
				}
			}
		}
	}
}

void FGeneratedFootprint::GenerateIsland(int32 Seed, int32 Size, TArray<uint8>& OutMask, float Fill, float Irregularity)
{
	OutMask.Reset();
	if (Size < 8)
	{
		return;
	}

	OutMask.Init(0, Size * Size);

	const uint32 NoiseSeed = static_cast<uint32>(Seed);
	const float Centre = (Size - 1) * 0.5f;
	const float HalfWidth = Centre - 1.0f;
	const float Reach = FMath::Clamp(Fill, 0.3f, 1.0f);
	const float Ragged = FMath::Clamp(Irregularity, 0.0f, 1.0f) * 0.5f;

	// 1. A disc whose edge is pushed in and out by noise. The outer ring of the grid always stays empty,
	// so every edge of the island has room for its boundary wall.
	for (int32 X = 1; X < Size - 1; ++X)
	{
		for (int32 Y = 1; Y < Size - 1; ++Y)
		{
			const float Distance = FMath::Sqrt(FMath::Square(X - Centre) + FMath::Square(Y - Centre)) / HalfWidth;
			const float Broad = FootprintNoise(NoiseSeed, X * 0.09f, Y * 0.09f);
			const float Fine = FootprintNoise(NoiseSeed ^ 0x68E31DA4u, X * 0.23f + 11.0f, Y * 0.23f + 5.0f);
			const float Coast = Reach - Ragged * (0.75f * Broad + 0.25f * Fine);
			OutMask[X * Size + Y] = Distance <= Coast ? 1 : 0;
		}
	}

	// 2. Keep only the piece joined to the centre.
	const FIntPoint CentreCell(Size / 2, Size / 2);
	OutMask[CentreCell.X * Size + CentreCell.Y] = 1;

	TArray<uint8> Joined;
	Joined.Init(0, Size * Size);
	Flood(OutMask, Size, CentreCell, 1, Joined);
	OutMask = Joined;

	// 3. Fill holes: any empty cell the outside cannot reach becomes part of the island.
	TArray<uint8> Outside;
	Outside.Init(0, Size * Size);
	Flood(OutMask, Size, FIntPoint(0, 0), 0, Outside);
	for (int32 CellIndex = 0; CellIndex < OutMask.Num(); ++CellIndex)
	{
		if (!OutMask[CellIndex] && !Outside[CellIndex])
		{
			OutMask[CellIndex] = 1;
		}
	}
}

int32 FGeneratedFootprint::CountCells(const TArray<uint8>& Mask)
{
	int32 Count = 0;
	for (const uint8 Value : Mask)
	{
		Count += Value != 0 ? 1 : 0;
	}
	return Count;
}

bool FGeneratedFootprint::IsConnected(const TArray<uint8>& Mask, int32 Size)
{
	if (Size <= 0 || Mask.Num() != Size * Size)
	{
		return false;
	}

	const int32 First = Mask.IndexOfByPredicate([](uint8 Value) { return Value != 0; });
	if (First == INDEX_NONE)
	{
		return false;
	}

	TArray<uint8> Visited;
	Visited.Init(0, Mask.Num());
	Flood(Mask, Size, FIntPoint(First / Size, First % Size), 1, Visited);
	return CountCells(Visited) == CountCells(Mask);
}
