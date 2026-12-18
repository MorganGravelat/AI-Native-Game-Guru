#include "MapArrays.h"

#include "GeneratedFootprint.h"

// TileGen generated files. Generated names must only be referenced in this file.

// Level 1
#include "Maps/Map1_1.h"
#include "Maps/Map1_1_TileAssets.h"
// Level 2
#include "Maps/Map1_2.h"
#include "Maps/Map1_2_TileAssets.h"

namespace
{
    struct FRegisteredMap
    {
        int32 Level;
        const uint16 (*Ground)[FGrantMoneyMapData::MapSize];
        const uint8 (*Valid)[FGrantMoneyMapData::MapSize];
        const TCHAR* const* TileAssets;
        int32 TileAssetCount;
    };

    // Add one entry per generated map export.
    const FRegisteredMap* FindMap(int32 Level)
    {
        static const FRegisteredMap RegisteredMaps[] =
        {
            { 1, Map1_1, Map1_1_Valid, Map1_1_TileAssets, Map1_1_TileAssetCount },
            { 2, Map1_2, Map1_2_Valid, Map1_2_TileAssets, Map1_2_TileAssetCount },
        };

        for (const FRegisteredMap& Entry : RegisteredMaps)
        {
            if (Entry.Level == Level)
            {
                return &Entry;
            }
        }

        return nullptr;
    }
}

namespace
{
    // Storage for the one generated map. It has the same shape as a TileGen export, so the views
    // handed out by GetMap work the same way.
    struct FGeneratedMapStorage
    {
        uint16 Ground[FGrantMoneyMapData::MapSize][FGrantMoneyMapData::MapSize] = {};
        uint8 Valid[FGrantMoneyMapData::MapSize][FGrantMoneyMapData::MapSize] = {};
        int32 Seed = FMapArrays::DefaultGeneratedSeed;
        bool bBuilt = false;

        void Build(int32 InSeed)
        {
            constexpr int32 Size = FGrantMoneyMapData::MapSize;

            TArray<uint8> Mask;
            FGeneratedFootprint::GenerateIsland(InSeed, Size, Mask);

            for (int32 X = 0; X < Size; ++X)
            {
                for (int32 Y = 0; Y < Size; ++Y)
                {
                    const uint8 Playable = Mask.IsValidIndex(X * Size + Y) && Mask[X * Size + Y] != 0 ? 1 : 0;
                    Valid[X][Y] = Playable;
                    Ground[X][Y] = Playable;
                }
            }

            Seed = InSeed;
            bBuilt = true;
        }
    };

    FGeneratedMapStorage& GetHighlandsStorage()
    {
        static FGeneratedMapStorage Storage;
        return Storage;
    }
}

bool FMapArrays::IsGeneratedMap(int32 Level)
{
    return Level == HighlandsLevel;
}

bool FMapArrays::SetGeneratedMapSeed(int32 Level, int32 Seed)
{
    if (!IsGeneratedMap(Level))
    {
        return false;
    }

    FGeneratedMapStorage& Storage = GetHighlandsStorage();
    if (!Storage.bBuilt || Storage.Seed != Seed)
    {
        Storage.Build(Seed);
    }
    return true;
}

int32 FMapArrays::GetGeneratedMapSeed(int32 Level)
{
    return IsGeneratedMap(Level) ? GetHighlandsStorage().Seed : 0;
}

bool FMapArrays::GetMap(int32 Level, FGrantMoneyMapData& OutMap)
{
    OutMap.Reset();

    if (IsGeneratedMap(Level))
    {
        FGeneratedMapStorage& Storage = GetHighlandsStorage();
        if (!Storage.bBuilt)
        {
            Storage.Build(Storage.Seed);
        }

        OutMap.Ground = Storage.Ground;
        OutMap.Valid = Storage.Valid;
        OutMap.Width = FGrantMoneyMapData::MapSize;
        OutMap.Height = FGrantMoneyMapData::MapSize;
        return true;
    }

    const FRegisteredMap* Entry = FindMap(Level);

    if (!Entry || !Entry->Ground || !Entry->Valid)
    {
        return false;
    }

    OutMap.Ground = Entry->Ground;
    OutMap.Valid = Entry->Valid;
    OutMap.Width = FGrantMoneyMapData::MapSize;
    OutMap.Height = FGrantMoneyMapData::MapSize;

    return true;
}

const TCHAR* FMapArrays::GetTileAsset(int32 Level, int32 TileId)
{
    // Tile 0 is an empty cell.
    if (TileId <= 0)
    {
        return nullptr;
    }

    const FRegisteredMap* Entry = FindMap(Level);

    if (!Entry || !Entry->TileAssets || TileId >= Entry->TileAssetCount)
    {
        return nullptr;
    }

    const TCHAR* Path = Entry->TileAssets[TileId];

    if (!Path || Path[0] == TEXT('\0'))
    {
        return nullptr;
    }

    return Path;
}
