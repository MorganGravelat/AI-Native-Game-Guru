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

#endif // WITH_DEV_AUTOMATION_TESTS
