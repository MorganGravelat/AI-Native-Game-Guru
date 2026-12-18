#pragma once

#include "CoreMinimal.h"

/**
 * Makes the playable footprint of a generated map (SCRUM-X2): which cells of the grid are part of the
 * map. Pure and deterministic, so the same seed always gives the same outline. FMapArrays stores the
 * result so generated maps look like any TileGen map to the rest of the game.
 */
class GRANTMONEY_API FGeneratedFootprint
{
public:
	// One irregular island filling most of a Size x Size grid: a single connected area with no holes
	// and no cell on the grid's outer ring. OutMask is indexed [X * Size + Y], non-zero = playable.
	// Fill (0.3..1) is how much of the grid's half-width the island reaches; Irregularity (0..1) is
	// how ragged the coast is.
	static void GenerateIsland(int32 Seed, int32 Size, TArray<uint8>& OutMask, float Fill = 0.92f, float Irregularity = 0.45f);

	// Number of playable cells in a mask.
	static int32 CountCells(const TArray<uint8>& Mask);

	// True if every playable cell can be reached from every other through side-by-side playable cells.
	static bool IsConnected(const TArray<uint8>& Mask, int32 Size);
};
