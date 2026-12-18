#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GeneratedFootprint.h"
#include "MapArrays.h"
#include "PlayerSpawnResolver.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGeneratedFootprintIslandTest,
    "GrantMoney.Map.GeneratedFootprint.IslandIsOnePieceWithNoHoles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGeneratedFootprintIslandTest::RunTest(const FString& Parameters)
{
    constexpr int32 Size = 64;

    for (int32 Seed = 1; Seed <= 20; ++Seed)
    {
        TArray<uint8> Mask;
        FGeneratedFootprint::GenerateIsland(Seed, Size, Mask);

        if (!TestEqual(TEXT("One value per cell"), Mask.Num(), Size * Size))
        {
            return false;
        }

        TestTrue(*FString::Printf(TEXT("Seed %d: the island is one connected piece"), Seed), FGeneratedFootprint::IsConnected(Mask, Size));
        TestTrue(*FString::Printf(TEXT("Seed %d: the island is a big play area"), Seed), FGeneratedFootprint::CountCells(Mask) > 1200);
        TestTrue(TEXT("The centre is playable"), Mask[(Size / 2) * Size + Size / 2] != 0);

        // The outer ring is empty (room for the boundary wall), and the empty cells are one piece too:
        // no holes inside the island.
        TArray<uint8> Empty;
        Empty.Init(0, Mask.Num());
        for (int32 Index = 0; Index < Mask.Num(); ++Index)
        {
            Empty[Index] = Mask[Index] ? 0 : 1;
        }
        TestTrue(*FString::Printf(TEXT("Seed %d: no holes"), Seed), FGeneratedFootprint::IsConnected(Empty, Size));

        for (int32 Index = 0; Index < Size; ++Index)
        {
            if (Mask[Index] || Mask[(Size - 1) * Size + Index] || Mask[Index * Size] || Mask[Index * Size + Size - 1])
            {
                AddError(FString::Printf(TEXT("Seed %d: a cell on the grid's outer ring is playable"), Seed));
                break;
            }
        }
    }

    TArray<uint8> A;
    TArray<uint8> B;
    TArray<uint8> C;
    FGeneratedFootprint::GenerateIsland(5, Size, A);
    FGeneratedFootprint::GenerateIsland(5, Size, B);
    FGeneratedFootprint::GenerateIsland(6, Size, C);
    TestTrue(TEXT("Same seed, same island"), A == B);
    TestFalse(TEXT("Different seed, different island"), A == C);

    FGeneratedFootprint::GenerateIsland(5, 4, A);
    TestEqual(TEXT("A grid too small for an island gives nothing"), A.Num(), 0);
    TestFalse(TEXT("An empty mask is not connected"), FGeneratedFootprint::IsConnected(A, 4));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGeneratedFootprintMapArraysTest,
    "GrantMoney.Map.GeneratedFootprint.HighlandsIsARegisteredMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGeneratedFootprintMapArraysTest::RunTest(const FString& Parameters)
{
    const int32 Level = FMapArrays::HighlandsLevel;
    const int32 SeedBefore = FMapArrays::GetGeneratedMapSeed(Level);

    TestTrue(TEXT("Highlands is a generated map"), FMapArrays::IsGeneratedMap(Level));
    TestFalse(TEXT("The TileGen maps are not"), FMapArrays::IsGeneratedMap(1));
    TestFalse(TEXT("A TileGen map has no generated seed to set"), FMapArrays::SetGeneratedMapSeed(1, 5));
    TestEqual(TEXT("A TileGen map reports no generated seed"), FMapArrays::GetGeneratedMapSeed(1), 0);

    FGrantMoneyMapData Map;
    if (!TestTrue(TEXT("Highlands resolves like any other map"), FMapArrays::GetMap(Level, Map)) || !TestTrue(TEXT("Its data is valid"), Map.IsValid()))
    {
        return false;
    }

    TestNull(TEXT("It has no tile textures"), FMapArrays::GetTileAsset(Level, 1));
    TestFalse(TEXT("It has safe start cells"), FPlayerSpawnResolver::FindSafeStartCells(Map).IsEmpty());

    auto CountPlayable = [&Map]()
    {
        int32 Count = 0;
        for (int32 X = 0; X < Map.Width; ++X)
        {
            for (int32 Y = 0; Y < Map.Height; ++Y)
            {
                Count += (Map.Valid[X][Y] != 0 && Map.Ground[X][Y] != 0) ? 1 : 0;
            }
        }
        return Count;
    };

    auto Snapshot = [&Map]()
    {
        TArray<uint8> Cells;
        for (int32 X = 0; X < Map.Width; ++X)
        {
            for (int32 Y = 0; Y < Map.Height; ++Y)
            {
                Cells.Add(Map.Valid[X][Y]);
            }
        }
        return Cells;
    };

    // A new seed reshapes the island in place: the view handed out earlier sees the new cells.
    TestTrue(TEXT("Seed 11 applies"), FMapArrays::SetGeneratedMapSeed(Level, 11));
    TestEqual(TEXT("The seed is remembered"), FMapArrays::GetGeneratedMapSeed(Level), 11);
    const TArray<uint8> Seed11 = Snapshot();
    TestTrue(TEXT("Seed 11 has a big play area"), CountPlayable() > 1200);

    TestTrue(TEXT("Seed 12 applies"), FMapArrays::SetGeneratedMapSeed(Level, 12));
    TestFalse(TEXT("A different seed gives a different island through the same view"), Seed11 == Snapshot());

    TestTrue(TEXT("Seed 11 again"), FMapArrays::SetGeneratedMapSeed(Level, 11));
    TestTrue(TEXT("The same seed gives the same island"), Seed11 == Snapshot());

    // Leave the shared map as it was found, for the tests that follow.
    FMapArrays::SetGeneratedMapSeed(Level, SeedBefore);
    return true;
}

namespace FootprintTest
{
    constexpr int32 Size = 64;

    bool OuterRingIsEmpty(const TArray<uint8>& Mask)
    {
        for (int32 Index = 0; Index < Size; ++Index)
        {
            if (Mask[Index] || Mask[(Size - 1) * Size + Index] || Mask[Index * Size] || Mask[Index * Size + Size - 1])
            {
                return false;
            }
        }
        return true;
    }

    bool HasNoHoles(const TArray<uint8>& Mask)
    {
        TArray<uint8> Empty;
        Empty.Init(0, Mask.Num());
        for (int32 Index = 0; Index < Mask.Num(); ++Index)
        {
            Empty[Index] = Mask[Index] ? 0 : 1;
        }
        return FGeneratedFootprint::IsConnected(Empty, Size);
    }

    // Playable cells in column X.
    int32 ColumnWidth(const TArray<uint8>& Mask, int32 X)
    {
        int32 Count = 0;
        for (int32 Y = 0; Y < Size; ++Y)
        {
            Count += Mask[X * Size + Y] ? 1 : 0;
        }
        return Count;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGeneratedFootprintBasinTest,
    "GrantMoney.Map.GeneratedFootprint.BasinIsWideOpenAndPinchedInTheMiddle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGeneratedFootprintBasinTest::RunTest(const FString& Parameters)
{
    using namespace FootprintTest;
    const FFootprintSettings Basin = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Basin);
    TestTrue(TEXT("The default basin is pinched"), Basin.Shape == EFootprintShape::Basin && Basin.Pinch > 0.3f);

    for (int32 Seed = 1; Seed <= 12; ++Seed)
    {
        TArray<uint8> Mask;
        FGeneratedFootprint::Generate(Basin, Seed, Size, Mask);
        if (!TestEqual(TEXT("One value per cell"), Mask.Num(), Size * Size))
        {
            return false;
        }

        TArray<uint8> Island;
        FGeneratedFootprint::GenerateIsland(Seed, Size, Island);

        TestTrue(*FString::Printf(TEXT("Seed %d: one connected piece"), Seed), FGeneratedFootprint::IsConnected(Mask, Size));
        TestTrue(*FString::Printf(TEXT("Seed %d: no holes"), Seed), HasNoHoles(Mask));
        TestTrue(*FString::Printf(TEXT("Seed %d: the outer ring is empty"), Seed), OuterRingIsEmpty(Mask));
        TestTrue(*FString::Printf(TEXT("Seed %d: bigger than the Highlands island"), Seed), FGeneratedFootprint::CountCells(Mask) > FGeneratedFootprint::CountCells(Island));
        TestTrue(TEXT("The centre is playable"), Mask[(Size / 2) * Size + Size / 2] != 0);

        // Two lobes joined by a pass: the middle column is clearly narrower than the columns either side.
        const int32 Middle = ColumnWidth(Mask, Size / 2);
        const int32 Left = ColumnWidth(Mask, Size / 4);
        const int32 Right = ColumnWidth(Mask, 3 * Size / 4);
        TestTrue(*FString::Printf(TEXT("Seed %d: the pass is narrower than the lobes (%d vs %d and %d)"), Seed, Middle, Left, Right), Middle < Left * 0.75f && Middle < Right * 0.75f);
        TestTrue(*FString::Printf(TEXT("Seed %d: the pass is still wide enough to fight in"), Seed), Middle >= 12);
    }

    // No pinch = one open basin; the same seed and settings always give the same outline.
    FFootprintSettings Open = Basin;
    Open.Pinch = 0.0f;
    TArray<uint8> A;
    TArray<uint8> B;
    TArray<uint8> Unpinched;
    FGeneratedFootprint::Generate(Basin, 5, Size, A);
    FGeneratedFootprint::Generate(Basin, 5, Size, B);
    FGeneratedFootprint::Generate(Open, 5, Size, Unpinched);
    TestTrue(TEXT("Deterministic"), A == B);
    TestTrue(TEXT("Without the pinch the middle is as wide as the rest"), ColumnWidth(Unpinched, Size / 2) > ColumnWidth(A, Size / 2) + 10);

    FGeneratedFootprint::Generate(Basin, 5, 4, A);
    TestEqual(TEXT("A grid too small to hold a map gives nothing"), A.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGeneratedFootprintShardsTest,
    "GrantMoney.Map.GeneratedFootprint.ShardsAreArenasJoinedToTheCentre",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGeneratedFootprintShardsTest::RunTest(const FString& Parameters)
{
    using namespace FootprintTest;
    const FFootprintSettings Shards = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Shards);
    TestTrue(TEXT("The default has several outer arenas"), Shards.Shape == EFootprintShape::Shards && Shards.LobeCount >= 3);

    for (int32 Seed = 1; Seed <= 12; ++Seed)
    {
        TArray<uint8> Mask;
        FGeneratedFootprint::Generate(Shards, Seed, Size, Mask);
        if (!TestEqual(TEXT("One value per cell"), Mask.Num(), Size * Size))
        {
            return false;
        }

        TArray<uint8> Island;
        FGeneratedFootprint::GenerateIsland(Seed, Size, Island);
        const int32 Cells = FGeneratedFootprint::CountCells(Mask);

        // One piece (every arena can be walked to), never touching the grid's edge.
        TestTrue(*FString::Printf(TEXT("Seed %d: one connected piece"), Seed), FGeneratedFootprint::IsConnected(Mask, Size));
        TestTrue(*FString::Printf(TEXT("Seed %d: the outer ring is empty"), Seed), OuterRingIsEmpty(Mask));
        TestTrue(TEXT("The centre is playable"), Mask[(Size / 2) * Size + Size / 2] != 0);

        // Tighter than the open levels, but still a real play area.
        TestTrue(*FString::Printf(TEXT("Seed %d: smaller than the Highlands island (%d cells)"), Seed, Cells), Cells < FGeneratedFootprint::CountCells(Island));
        TestTrue(*FString::Printf(TEXT("Seed %d: still a real play area (%d cells)"), Seed, Cells), Cells > 700);

        // Walking round the map at the outer arenas' distance crosses arenas and the gaps between them:
        // one run of playable cells per arena. The edges are jagged, so a lone stray sample either side
        // of an edge is smoothed away first.
        constexpr int32 Samples = 360;
        TArray<bool> Inside;
        for (int32 Sample = 0; Sample < Samples; ++Sample)
        {
            const float Angle = UE_TWO_PI * Sample / Samples;
            const int32 X = FMath::RoundToInt32(31.5f + FMath::Cos(Angle) * 20.0f);
            const int32 Y = FMath::RoundToInt32(31.5f + FMath::Sin(Angle) * 20.0f);
            Inside.Add(Mask[X * Size + Y] != 0);
        }

        TArray<bool> Smoothed;
        for (int32 Sample = 0; Sample < Samples; ++Sample)
        {
            int32 Votes = 0;
            for (int32 Offset = -3; Offset <= 3; ++Offset)
            {
                Votes += Inside[(Sample + Offset + Samples) % Samples] ? 1 : 0;
            }
            Smoothed.Add(Votes >= 4);
        }

        int32 Arms = 0;
        for (int32 Sample = 0; Sample < Samples; ++Sample)
        {
            Arms += (Smoothed[Sample] && !Smoothed[(Sample + Samples - 1) % Samples]) ? 1 : 0;
        }
        TestEqual(*FString::Printf(TEXT("Seed %d: one arena per lobe, with gaps between them"), Seed), Arms, Shards.LobeCount);
    }

    TArray<uint8> A;
    TArray<uint8> B;
    TArray<uint8> C;
    FGeneratedFootprint::Generate(Shards, 5, Size, A);
    FGeneratedFootprint::Generate(Shards, 5, Size, B);
    FGeneratedFootprint::Generate(Shards, 6, Size, C);
    TestTrue(TEXT("Deterministic"), A == B);
    TestFalse(TEXT("A different seed gives a different layout"), A == C);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGeneratedFootprintSeparateMapsTest,
    "GrantMoney.Map.GeneratedFootprint.EachGeneratedLevelHasItsOwnMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGeneratedFootprintSeparateMapsTest::RunTest(const FString& Parameters)
{
    const int32 Levels[] = { FMapArrays::HighlandsLevel, FMapArrays::DesertLevel, FMapArrays::HellLevel };

    int32 SeedsBefore[3];
    FFootprintSettings ShapesBefore[3];
    FGrantMoneyMapData Maps[3];
    for (int32 Index = 0; Index < 3; ++Index)
    {
        TestTrue(TEXT("A generated map"), FMapArrays::IsGeneratedMap(Levels[Index]));
        SeedsBefore[Index] = FMapArrays::GetGeneratedMapSeed(Levels[Index]);
        TestTrue(TEXT("It has a footprint shape"), FMapArrays::GetGeneratedMapFootprint(Levels[Index], ShapesBefore[Index]));
        if (!TestTrue(TEXT("It resolves like any other map"), FMapArrays::GetMap(Levels[Index], Maps[Index])) || !TestTrue(TEXT("Its data is valid"), Maps[Index].IsValid()))
        {
            return false;
        }
        TestFalse(TEXT("It has safe start cells"), FPlayerSpawnResolver::FindSafeStartCells(Maps[Index]).IsEmpty());
        TestNull(TEXT("It has no tile textures"), FMapArrays::GetTileAsset(Levels[Index], 1));
    }

    TestTrue(TEXT("Three different level numbers"), Levels[0] != Levels[1] && Levels[1] != Levels[2] && Levels[0] != Levels[2]);
    TestTrue(TEXT("Three separate storages"), Maps[0].Valid != Maps[1].Valid && Maps[1].Valid != Maps[2].Valid && Maps[0].Valid != Maps[2].Valid);
    TestTrue(TEXT("Highlands is an island"), ShapesBefore[0].Shape == EFootprintShape::Island);
    TestTrue(TEXT("Desert is a basin"), ShapesBefore[1].Shape == EFootprintShape::Basin);
    TestTrue(TEXT("Hell is shards"), ShapesBefore[2].Shape == EFootprintShape::Shards);
    TestFalse(TEXT("A TileGen map has no footprint to set"), FMapArrays::SetGeneratedMapFootprint(1, ShapesBefore[0]));

    auto Snapshot = [](const FGrantMoneyMapData& Map)
    {
        TArray<uint8> Cells;
        for (int32 X = 0; X < Map.Width; ++X)
        {
            for (int32 Y = 0; Y < Map.Height; ++Y)
            {
                Cells.Add(Map.Valid[X][Y]);
            }
        }
        return Cells;
    };

    // Reseeding the Desert leaves the other two exactly as they were.
    const TArray<uint8> HighlandsCells = Snapshot(Maps[0]);
    const TArray<uint8> DesertCells = Snapshot(Maps[1]);
    const TArray<uint8> HellCells = Snapshot(Maps[2]);
    TestTrue(TEXT("The Desert takes a new seed"), FMapArrays::SetGeneratedMapSeed(FMapArrays::DesertLevel, SeedsBefore[1] + 77));
    TestFalse(TEXT("The Desert changed"), DesertCells == Snapshot(Maps[1]));
    TestTrue(TEXT("Highlands did not"), HighlandsCells == Snapshot(Maps[0]));
    TestTrue(TEXT("Hell did not"), HellCells == Snapshot(Maps[2]));
    TestEqual(TEXT("Highlands kept its seed"), FMapArrays::GetGeneratedMapSeed(FMapArrays::HighlandsLevel), SeedsBefore[0]);

    // Changing a map's shape rebuilds only that map, through the same view.
    FFootprintSettings Round = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Island);
    TestTrue(TEXT("Hell can be given another shape"), FMapArrays::SetGeneratedMapFootprint(FMapArrays::HellLevel, Round));
    TestFalse(TEXT("Hell changed"), HellCells == Snapshot(Maps[2]));
    TestTrue(TEXT("Highlands still did not"), HighlandsCells == Snapshot(Maps[0]));

    // Leave the shared maps as they were found, for the tests that follow.
    for (int32 Index = 0; Index < 3; ++Index)
    {
        FMapArrays::SetGeneratedMapFootprint(Levels[Index], ShapesBefore[Index]);
        FMapArrays::SetGeneratedMapSeed(Levels[Index], SeedsBefore[Index]);
    }
    TestTrue(TEXT("Restored"), HellCells == Snapshot(Maps[2]) && DesertCells == Snapshot(Maps[1]));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGeneratedFootprintLargeMapTest,
    "GrantMoney.Map.GeneratedFootprint.HighlandsIsALargeMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGeneratedFootprintLargeMapTest::RunTest(const FString& Parameters)
{
    auto CountPlayable = [](const FGrantMoneyMapData& Map, int32 FromX, int32 FromY)
    {
        int32 Count = 0;
        for (int32 X = FromX; X < FGrantMoneyMapData::MaxMapSize; ++X)
        {
            for (int32 Y = FromY; Y < FGrantMoneyMapData::MaxMapSize; ++Y)
            {
                Count += (Map.Valid[X][Y] != 0 && Map.Ground[X][Y] != 0) ? 1 : 0;
            }
        }
        return Count;
    };

    // A TileGen map keeps its 64 x 64 size, whatever the largest map is.
    FGrantMoneyMapData TileGen;
    if (!TestTrue(TEXT("Level 1 resolves"), FMapArrays::GetMap(1, TileGen)))
    {
        return false;
    }
    TestEqual(TEXT("TileGen width"), TileGen.Width, FGrantMoneyMapData::MapSize);
    TestEqual(TEXT("TileGen height"), TileGen.Height, FGrantMoneyMapData::MapSize);
    TestTrue(TEXT("TileGen data is valid"), TileGen.IsValid());

    int32 TileGenCells = 0;
    for (int32 X = 0; X < TileGen.Width; ++X)
    {
        for (int32 Y = 0; Y < TileGen.Height; ++Y)
        {
            TileGenCells += (TileGen.Valid[X][Y] != 0 && TileGen.Ground[X][Y] != 0) ? 1 : 0;
        }
    }
    TestTrue(TEXT("Level 1 has its playable cells"), TileGenCells > 1000);

    // Highlands uses the whole 192 x 192 grid.
    FFootprintSettings Before;
    TestTrue(TEXT("Highlands has a footprint"), FMapArrays::GetGeneratedMapFootprint(FMapArrays::HighlandsLevel, Before));
    TestEqual(TEXT("Highlands asks for the large grid"), Before.GridSize, FMapArrays::HighlandsGridSize);

    FGrantMoneyMapData Highlands;
    if (!TestTrue(TEXT("Highlands resolves"), FMapArrays::GetMap(FMapArrays::HighlandsLevel, Highlands)))
    {
        return false;
    }
    TestTrue(TEXT("Its data is valid"), Highlands.IsValid());
    TestEqual(TEXT("Highlands width"), Highlands.Width, FMapArrays::HighlandsGridSize);
    TestEqual(TEXT("Highlands height"), Highlands.Height, FMapArrays::HighlandsGridSize);

    const int32 LargeCells = CountPlayable(Highlands, 0, 0);
    TestTrue(TEXT("Several times the play area of a TileGen map"), LargeCells > TileGenCells * 5);
    TestTrue(TEXT("The island reaches past the old 64-cell limit"), CountPlayable(Highlands, FGrantMoneyMapData::MapSize, FGrantMoneyMapData::MapSize) > 0);
    TestFalse(TEXT("It has safe start cells"), FPlayerSpawnResolver::FindSafeStartCells(Highlands).IsEmpty());

    TArray<uint8> Mask;
    Mask.Init(0, Highlands.Width * Highlands.Height);
    for (int32 X = 0; X < Highlands.Width; ++X)
    {
        for (int32 Y = 0; Y < Highlands.Height; ++Y)
        {
            Mask[X * Highlands.Width + Y] = (Highlands.Valid[X][Y] != 0 && Highlands.Ground[X][Y] != 0) ? 1 : 0;
        }
    }
    TestTrue(TEXT("One piece"), FGeneratedFootprint::IsConnected(Mask, Highlands.Width));

    // Shrinking a generated map leaves nothing of the larger one behind.
    FFootprintSettings Small = Before;
    Small.GridSize = FGrantMoneyMapData::MapSize;
    TestTrue(TEXT("Footprint can be changed"), FMapArrays::SetGeneratedMapFootprint(FMapArrays::HighlandsLevel, Small));
    FGrantMoneyMapData Shrunk;
    TestTrue(TEXT("Shrunk map resolves"), FMapArrays::GetMap(FMapArrays::HighlandsLevel, Shrunk));
    TestEqual(TEXT("Shrunk width"), Shrunk.Width, FGrantMoneyMapData::MapSize);
    TestEqual(TEXT("No cells left beyond the smaller grid (X)"), CountPlayable(Shrunk, FGrantMoneyMapData::MapSize, 0), 0);
    TestEqual(TEXT("No cells left beyond the smaller grid (Y)"), CountPlayable(Shrunk, 0, FGrantMoneyMapData::MapSize), 0);
    TestTrue(TEXT("The small map still has cells"), CountPlayable(Shrunk, 0, 0) > 600);

    TestTrue(TEXT("Restored"), FMapArrays::SetGeneratedMapFootprint(FMapArrays::HighlandsLevel, Before));
    FGrantMoneyMapData Restored;
    TestTrue(TEXT("Restored map resolves"), FMapArrays::GetMap(FMapArrays::HighlandsLevel, Restored));
    TestEqual(TEXT("Back to the large grid"), Restored.Width, FMapArrays::HighlandsGridSize);
    TestEqual(TEXT("Same island as before"), CountPlayable(Restored, 0, 0), LargeCells);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
