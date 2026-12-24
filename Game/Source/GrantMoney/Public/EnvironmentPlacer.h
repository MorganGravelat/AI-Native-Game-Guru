#pragma once

#include "CoreMinimal.h"
#include "EnvironmentTypes.h"

struct FGrantMoneyMapData;
class FTerrainHeightField;

// One placed block, in grid cells. (CellX, CellY) is the min corner of the
// footprint; the block covers [CellX, CellX+FootprintCells) x [CellY, CellY+FootprintCells).
// Indexing follows the TileGen convention: X = column (outer), Y = row (inner).
struct FEnvironmentPlacement
{
    int32 CellX = 0;
    int32 CellY = 0;
    int32 FootprintCells = 1;
};

// Pure, deterministic placement logic. No UObjects, no spawning, so it can be
// unit-tested with synthetic maps.
class GRANTMONEY_API FEnvironmentPlacer
{
public:
    // Fills OutPlacements. Returns false only if the map view is invalid.
    // Density 0 returns true with an empty list.
    // TakenCells (optional, indexed [X * Height + Y], non-zero = taken) are spots something else
    // already stands on; they count as blocks for MinSpacingCells too.
    static bool Populate(
        const FGrantMoneyMapData& Map,
        const FEnvironmentSettings& Settings,
        TArray<FEnvironmentPlacement>& OutPlacements,
        const TArray<uint8>* TakenCells = nullptr);
};

// Fits a placement onto blocky terrain (SCRUM-X2). Pure, so it can be unit-tested.
class GRANTMONEY_API FEnvironmentTerrainFit
{
public:
    // True if every cell under the placement's footprint is playable, flat (no ramp) and at one
    // height, so a prop can stand there. OutHeight is that surface height in Unreal units above the
    // tile plane.
    static bool GetFootprintHeight(const FTerrainHeightField& Terrain, const FEnvironmentPlacement& Placement, float& OutHeight);
};
