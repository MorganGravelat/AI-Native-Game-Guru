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

namespace
{
	// Keeps only the cells joined to Centre, and (optionally) fills every hole the outside cannot reach.
	void KeepJoinedPiece(TArray<uint8>& Mask, int32 Size, const FIntPoint& Centre, bool bFillHoles)
	{
		Mask[Centre.X * Size + Centre.Y] = 1;

		TArray<uint8> Joined;
		Joined.Init(0, Size * Size);
		Flood(Mask, Size, Centre, 1, Joined);
		Mask = Joined;

		if (!bFillHoles)
		{
			return;
		}

		TArray<uint8> Outside;
		Outside.Init(0, Size * Size);
		Flood(Mask, Size, FIntPoint(0, 0), 0, Outside);
		for (int32 CellIndex = 0; CellIndex < Mask.Num(); ++CellIndex)
		{
			if (!Mask[CellIndex] && !Outside[CellIndex])
			{
				Mask[CellIndex] = 1;
			}
		}
	}

	// Distance from point P to the segment A-B.
	float DistanceToSegment(const FVector2f& P, const FVector2f& A, const FVector2f& B)
	{
		const FVector2f AB = B - A;
		const float LengthSquared = AB.SizeSquared();
		const float T = LengthSquared > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(FVector2f::DotProduct(P - A, AB) / LengthSquared, 0.0f, 1.0f) : 0.0f;
		return FVector2f::Distance(P, A + AB * T);
	}

	// A rounded square (a "squircle") that reaches almost to the grid's edge, squeezed in the middle
	// along Y by Pinch so it reads as two lobes joined by a pass.
	void GenerateBasin(const FFootprintSettings& Settings, uint32 NoiseSeed, int32 Size, TArray<uint8>& OutMask)
	{
		const float Centre = (Size - 1) * 0.5f;
		const float HalfWidth = Centre - 1.0f;
		const float Reach = FMath::Clamp(Settings.Fill, 0.3f, 1.0f);
		const float Ragged = FMath::Clamp(Settings.Irregularity, 0.0f, 1.0f) * 0.3f;
		const float Pinch = FMath::Clamp(Settings.Pinch, 0.0f, 0.85f);

		// The pass is about a fifth of the grid long.
		const float PinchHalfLength = Size * 0.11f;

		for (int32 X = 1; X < Size - 1; ++X)
		{
			for (int32 Y = 1; Y < Size - 1; ++Y)
			{
				const float DX = (X - Centre) / HalfWidth;
				const float DY = (Y - Centre) / HalfWidth;

				// 1 at the middle column, fading to 0 either side: how much this column is squeezed.
				const float Squeeze = Pinch * FMath::Exp(-FMath::Square((X - Centre) / PinchHalfLength));
				const float SqueezedDY = DY / FMath::Max(1.0f - Squeeze, 0.15f);

				const float Distance = FMath::Pow(FMath::Pow(FMath::Abs(DX), 4.0f) + FMath::Pow(FMath::Abs(SqueezedDY), 4.0f), 0.25f);
				const float Broad = FootprintNoise(NoiseSeed, X * 0.08f, Y * 0.08f);
				const float Fine = FootprintNoise(NoiseSeed ^ 0x68E31DA4u, X * 0.21f + 11.0f, Y * 0.21f + 5.0f);
				const float Coast = Reach - Ragged * (0.75f * Broad + 0.25f * Fine);
				OutMask[X * Size + Y] = Distance <= Coast ? 1 : 0;
			}
		}
	}

	// A central arena with LobeCount arenas around it. Each outer arena is joined to the centre by a
	// straight neck, so the whole map is one piece with gaps between the arms.
	void GenerateShards(const FFootprintSettings& Settings, uint32 NoiseSeed, int32 Size, TArray<uint8>& OutMask)
	{
		const float Centre = (Size - 1) * 0.5f;
		const float HalfWidth = Centre - 1.0f;
		const float Reach = FMath::Clamp(Settings.Fill, 0.3f, 1.0f) * HalfWidth;
		const float Ragged = FMath::Clamp(Settings.Irregularity, 0.0f, 1.0f);
		const int32 Lobes = FMath::Clamp(Settings.LobeCount, 2, 8);

		// The outer arenas must fit inside the reach, and the central arena must not swallow them.
		const float LobeRadius = FMath::Clamp(Settings.LobeRadiusCells, 4.0f, Reach * 0.45f);
		const float CentreRadius = LobeRadius * 0.95f;
		const float HalfNeck = FMath::Clamp(Settings.NeckWidthCells, 3.0f, LobeRadius * 1.6f) * 0.5f;
		const float RingRadius = Reach - LobeRadius;
		const float FirstAngle = FootprintHash(NoiseSeed, 17, 3) * UE_TWO_PI;
		const FVector2f Middle(Centre, Centre);

		TArray<FVector2f> LobeCentres;
		TArray<float> LobeRadii;
		for (int32 Lobe = 0; Lobe < Lobes; ++Lobe)
		{
			// Evenly spread, each nudged a little by the seed so no two seeds give the same flower.
			// The nudge is small on purpose: two neighbours pushed toward each other must still leave a gap.
			const float Angle = FirstAngle + (Lobe + (FootprintHash(NoiseSeed, Lobe, 29) - 0.5f) * 0.15f) * UE_TWO_PI / Lobes;
			const float Distance = RingRadius * (0.92f + 0.08f * FootprintHash(NoiseSeed, Lobe, 41));
			LobeCentres.Add(Middle + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Distance);
			LobeRadii.Add(LobeRadius * (0.88f + 0.12f * FootprintHash(NoiseSeed, Lobe, 53)));
		}

		for (int32 X = 1; X < Size - 1; ++X)
		{
			for (int32 Y = 1; Y < Size - 1; ++Y)
			{
				const FVector2f P(static_cast<float>(X), static_cast<float>(Y));

				// Jagged edges: up to a quarter of an arena's radius is bitten off by fine noise.
				const float Bite = Ragged * 0.25f * FootprintNoise(NoiseSeed ^ 0x5BD1E995u, X * 0.37f, Y * 0.37f);

				bool bInside = FVector2f::Distance(P, Middle) <= CentreRadius * (1.0f - Bite);
				for (int32 Lobe = 0; Lobe < Lobes && !bInside; ++Lobe)
				{
					bInside = FVector2f::Distance(P, LobeCentres[Lobe]) <= LobeRadii[Lobe] * (1.0f - Bite)
						|| DistanceToSegment(P, Middle, LobeCentres[Lobe]) <= HalfNeck;
				}

				OutMask[X * Size + Y] = bInside ? 1 : 0;
			}
		}
	}
}

FFootprintSettings FGeneratedFootprint::MakeDefaultSettings(EFootprintShape Shape)
{
	FFootprintSettings Settings;
	Settings.Shape = Shape;

	switch (Shape)
	{
	case EFootprintShape::Basin:
		// Wide and open: nearly the whole grid, a smooth edge, and a broad pass across the middle.
		Settings.Fill = 0.97f;
		Settings.Irregularity = 0.25f;
		Settings.Pinch = 0.55f;
		break;

	case EFootprintShape::Shards:
		// Tight arenas with jagged edges.
		Settings.Fill = 0.97f;
		Settings.Irregularity = 0.7f;
		Settings.LobeCount = 5;
		Settings.LobeRadiusCells = 9.0f;
		Settings.NeckWidthCells = 7.0f;
		break;

	default:
		break;
	}

	return Settings;
}

void FGeneratedFootprint::Generate(const FFootprintSettings& Settings, int32 Seed, int32 Size, TArray<uint8>& OutMask)
{
	if (Settings.Shape == EFootprintShape::Island)
	{
		GenerateIsland(Seed, Size, OutMask, Settings.Fill, Settings.Irregularity);
		return;
	}

	OutMask.Reset();
	if (Size < 8)
	{
		return;
	}

	OutMask.Init(0, Size * Size);

	const uint32 NoiseSeed = static_cast<uint32>(Seed);
	const bool bShards = Settings.Shape == EFootprintShape::Shards;
	if (bShards)
	{
		GenerateShards(Settings, NoiseSeed, Size, OutMask);
	}
	else
	{
		GenerateBasin(Settings, NoiseSeed, Size, OutMask);
	}

	// One piece, joined to the middle (where the player starts). The gaps between a Shards map's arms
	// are part of its layout, so only the other shapes have their holes filled.
	KeepJoinedPiece(OutMask, Size, FIntPoint(Size / 2, Size / 2), !bShards);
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
