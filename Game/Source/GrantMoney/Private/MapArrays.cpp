#include "MapArrays.h"

#include "GeneratedFootprint.h"
#include "TerrainTypes.h"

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
        // The TileGen export as generated (MapSize x MapSize).
        const unsigned short (*SourceGround)[FGrantMoneyMapData::MapSize];
        const unsigned char (*SourceValid)[FGrantMoneyMapData::MapSize];
        const TCHAR* const* TileAssets;
        int32 TileAssetCount;
    };

    // A TileGen export copied once into rows of MaxMapSize, the row length every map view uses, so
    // TileGen maps and the larger generated maps are read the same way.
    struct FWidenedMap
    {
        uint16 Ground[FGrantMoneyMapData::MapSize][FGrantMoneyMapData::MaxMapSize] = {};
        uint8 Valid[FGrantMoneyMapData::MapSize][FGrantMoneyMapData::MaxMapSize] = {};
        bool bBuilt = false;

        void Build(const FRegisteredMap& Source)
        {
            for (int32 X = 0; X < FGrantMoneyMapData::MapSize; ++X)
            {
                for (int32 Y = 0; Y < FGrantMoneyMapData::MapSize; ++Y)
                {
                    Ground[X][Y] = Source.SourceGround[X][Y];
                    Valid[X][Y] = Source.SourceValid[X][Y];
                }
            }
            bBuilt = true;
        }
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
    // Storage for one generated map. It has the same shape as a TileGen export, so the views
    // handed out by GetMap work the same way.
    struct FGeneratedMapStorage
    {
        uint16 Ground[FGrantMoneyMapData::MaxMapSize][FGrantMoneyMapData::MaxMapSize] = {};
        uint8 Valid[FGrantMoneyMapData::MaxMapSize][FGrantMoneyMapData::MaxMapSize] = {};
        FFootprintSettings Footprint;
        // Width and height of the built map, in cells (from Footprint.GridSize).
        int32 Size = FGrantMoneyMapData::MapSize;
        int32 Seed = FMapArrays::DefaultGeneratedSeed;
        bool bBuilt = false;

        void Build(int32 InSeed)
        {
            Size = FMath::Clamp(Footprint.GridSize, 16, FGrantMoneyMapData::MaxMapSize);

            // A smaller rebuild must not leave cells of a larger earlier one behind.
            FMemory::Memzero(Ground, sizeof(Ground));
            FMemory::Memzero(Valid, sizeof(Valid));

            TArray<uint8> Mask;
            FGeneratedFootprint::Generate(Footprint, InSeed, Size, Mask);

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

    // One storage per generated level, each starting with its own shape and seed. Null for any other level.
    FGeneratedMapStorage* FindGeneratedStorage(int32 Level)
    {
        struct FGeneratedMaps
        {
            FGeneratedMapStorage Highlands;
            FGeneratedMapStorage Desert;
            FGeneratedMapStorage Hell;

            FGeneratedMaps()
            {
                Highlands.Footprint = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Island);
                Highlands.Footprint.GridSize = FMapArrays::HighlandsGridSize;
                Desert.Footprint = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Basin);
                Desert.Seed = FMapArrays::DefaultGeneratedSeed + 1;
                Hell.Footprint = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Shards);
                Hell.Seed = FMapArrays::DefaultGeneratedSeed + 2;
            }
        };

        static FGeneratedMaps Maps;

        switch (Level)
        {
        case FMapArrays::HighlandsLevel: return &Maps.Highlands;
        case FMapArrays::DesertLevel:    return &Maps.Desert;
        case FMapArrays::HellLevel:      return &Maps.Hell;
        default:                         return nullptr;
        }
    }
}

bool FMapArrays::IsGeneratedMap(int32 Level)
{
    return FindGeneratedStorage(Level) != nullptr;
}

bool FMapArrays::SetGeneratedMapSeed(int32 Level, int32 Seed)
{
    FGeneratedMapStorage* Storage = FindGeneratedStorage(Level);
    if (!Storage)
    {
        return false;
    }

    if (!Storage->bBuilt || Storage->Seed != Seed)
    {
        Storage->Build(Seed);
    }

    return true;
}

int32 FMapArrays::GetGeneratedMapSeed(int32 Level)
{
    const FGeneratedMapStorage* Storage = FindGeneratedStorage(Level);
    return Storage ? Storage->Seed : 0;
}

bool FMapArrays::SetGeneratedMapFootprint(int32 Level, const FFootprintSettings& Settings)
{
    FGeneratedMapStorage* Storage = FindGeneratedStorage(Level);
    if (!Storage)
    {
        return false;
    }

    if (Storage->Footprint != Settings)
    {
        Storage->Footprint = Settings;

        // Only a map that has already been built needs building again; an unbuilt one is built on first use.
        if (Storage->bBuilt)
        {
            Storage->Build(Storage->Seed);
        }
    }

    return true;
}

bool FMapArrays::GetGeneratedMapFootprint(int32 Level, FFootprintSettings& OutSettings)
{
    const FGeneratedMapStorage* Storage = FindGeneratedStorage(Level);
    if (!Storage)
    {
        return false;
    }

    OutSettings = Storage->Footprint;
    return true;
}

bool FMapArrays::GetMap(int32 Level, FGrantMoneyMapData& OutMap)
{
    OutMap.Reset();

    if (FGeneratedMapStorage* Storage = FindGeneratedStorage(Level))
    {
        if (!Storage->bBuilt)
        {
            Storage->Build(Storage->Seed);
        }

        OutMap.Ground = Storage->Ground;
        OutMap.Valid = Storage->Valid;
        OutMap.Width = Storage->Size;
        OutMap.Height = Storage->Size;
        return true;
    }

    const FRegisteredMap* Entry = FindMap(Level);

    if (!Entry || !Entry->SourceGround || !Entry->SourceValid)
    {
        return false;
    }

    // Copied once per TileGen map, on first use, and kept for the whole program.
    static TMap<int32, FWidenedMap*> WidenedMaps;
    FWidenedMap*& Widened = WidenedMaps.FindOrAdd(Level);
    if (!Widened)
    {
        Widened = new FWidenedMap();
        Widened->Build(*Entry);
    }

    OutMap.Ground = Widened->Ground;
    OutMap.Valid = Widened->Valid;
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
