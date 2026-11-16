#pragma once

#include "CoreMinimal.h"
#include "EnvironmentTypes.h"

struct FGrantMoneyMapData;

// One placed block, in grid cells. (CellX, CellY) is the min corner of the
// footprint; the block covers [CellX, CellX+FootprintCells) x [CellY, CellY+FootprintCells).
// Indexing follows the TileGen convention: X = column (outer), Y = row (inner).
struct FEnvironmentPlacement
{
    int32 CellX = 0;
    int32 CellY = 0;
    int32 FootprintCells = 1;
};

// One rule as seen by the placer: its settings plus its share (Weight) of any
// tile it has to compete for with other rules.
struct FEnvironmentRuleInput
{
    const FEnvironmentSettings* Settings = nullptr;
    float Weight = 1.0f;
};

// Pure, deterministic placement logic. No UObjects, no spawning, so it can be
// unit-tested with synthetic maps.
class GRANTMONEY_API FEnvironmentPlacer
{
public:
    // Single-rule placement (unchanged behavior).
    // Fills OutPlacements. Returns false only if the map view is invalid.
    // Density 0 returns true with an empty list.
    static bool Populate(
        const FGrantMoneyMapData& Map,
        const FEnvironmentSettings& Settings,
        TArray<FEnvironmentPlacement>& OutPlacements);

    // Joint placement for several rules that share one map.
    //  - A cell allowed by several rules is owned by exactly one of them,
    //    chosen by a deterministic roll weighted by FEnvironmentRuleInput::Weight.
    //  - All rules share one occupancy/spacing/connectivity state, so objects
    //    from different rules never overlap or crowd each other.
    //  - Rules are processed in array order (earlier rules claim space first).
    // OutPlacements gets one list per input rule, same order. Rules with null
    // settings, Density 0 or Weight <= 0 get an empty list.
    // Returns false only if the map view is invalid.
    static bool PopulateRules(
        const FGrantMoneyMapData& Map,
        const TArray<FEnvironmentRuleInput>& Rules,
        int32 OwnershipSeed,
        TArray<TArray<FEnvironmentPlacement>>& OutPlacements);
};
