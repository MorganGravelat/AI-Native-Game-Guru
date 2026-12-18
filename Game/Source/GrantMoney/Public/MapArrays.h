#pragma once

#include "CoreMinimal.h"

// Non-owning view of one map. The pointers reference storage owned by MapArrays.cpp and stay
// valid for the whole program. A TileGen export is MapSize x MapSize; a generated map can be
// larger, up to MaxMapSize x MaxMapSize. Always loop to Width / Height, never to a constant.
// Both arrays are indexed [X][Y]: X = column, Y = row.
struct GRANTMONEY_API FGrantMoneyMapData
{
    // Size of a TileGen export.
    static constexpr int32 MapSize = 64;

    // Largest map a view can describe (generated maps), and the length of one row of the arrays.
    static constexpr int32 MaxMapSize = 192;

    // TileGen ground tile IDs (16-bit, 0 = empty).
    const uint16 (*Ground)[MaxMapSize] = nullptr;

    // Playable-cell flags (8-bit, 0 = not part of the map).
    const uint8 (*Valid)[MaxMapSize] = nullptr;

    int32 Width = 0;
    int32 Height = 0;

    bool IsValid() const
    {
        return Ground && Valid
            && Width > 0 && Width <= MaxMapSize
            && Height > 0 && Height <= MaxMapSize;
    }

    void Reset()
    {
        *this = FGrantMoneyMapData();
    }
};

// The only boundary between generated TileGen exports and game systems.
// To add a map, register it in MapArrays.cpp.
class GRANTMONEY_API FMapArrays
{
public:
    // Resolves a game-facing level number. On failure returns false and
    // leaves OutMap reset to an invalid state.
    static bool GetMap(int32 Level, FGrantMoneyMapData& OutMap);

    // Returns the Unreal asset path (under /Game/Tiles/) for a tile ID of the
    // given level, or nullptr for tile 0 (empty), unknown levels, out-of-range
    // IDs, or missing paths.
    static const TCHAR* GetTileAsset(int32 Level, int32 TileId);

    // Level numbers of the generated maps. They have no TileGen export: each one's footprint is
    // generated from a seed and its ground is drawn by the terrain blocks. Every generated map has its
    // own storage, seed and footprint shape, so changing one never changes another.
    // Highlands (SCRUM-X2): the experimental island.
    static constexpr int32 HighlandsLevel = 100;

    // Highlands is a large map: this many cells along each side (a TileGen map is 64).
    static constexpr int32 HighlandsGridSize = 192;
    // Desert (SCRUM-X5): a wide basin pinched into two lobes.
    static constexpr int32 DesertLevel = 101;
    // Hell (SCRUM-X5): a central arena with jagged arenas around it.
    static constexpr int32 HellLevel = 102;

    // True for maps whose footprint is generated in code rather than exported by TileGen. They have
    // no tile textures (GetTileAsset returns nullptr); every playable cell has ground ID 1.
    static bool IsGeneratedMap(int32 Level);

    // Regenerates a generated map's footprint from a seed. Views handed out by GetMap stay valid and
    // see the new cells. False (and nothing changes) if Level is not a generated map.
    static bool SetGeneratedMapSeed(int32 Level, int32 Seed);

    // The seed a generated map's footprint was last built from (its default before any change).
    // 0 if Level is not a generated map.
    static int32 GetGeneratedMapSeed(int32 Level);

    // Changes a generated map's footprint shape (and rebuilds it if the shape really changed). False
    // if Level is not a generated map.
    static bool SetGeneratedMapFootprint(int32 Level, const struct FFootprintSettings& Settings);

    // The shape a generated map is currently built with. False if Level is not a generated map.
    static bool GetGeneratedMapFootprint(int32 Level, struct FFootprintSettings& OutSettings);

    // The seed generated maps start with.
    static constexpr int32 DefaultGeneratedSeed = 1337;
};
