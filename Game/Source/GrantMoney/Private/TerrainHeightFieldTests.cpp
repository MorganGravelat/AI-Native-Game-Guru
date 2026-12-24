#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GrantMoneyLevelSelection.h"
#include "MapArrays.h"
#include "PlayerSpawnResolver.h"
#include "TerrainHeightField.h"

namespace TerrainTest
{
    TArray<uint8> FullMask(int32 Width, int32 Height)
    {
        TArray<uint8> Mask;
        Mask.Init(1, Width * Height);
        return Mask;
    }

    FTerrainSettings Settings(int32 Seed, bool bRamps)
    {
        FTerrainSettings Result;
        Result.Seed = Seed;
        Result.MaxHeightSteps = 5;
        Result.FeatureScaleCells = 10.0f;
        Result.PlateauBias = 0.7f;
        Result.bGenerateRamps = bRamps;
        return Result;
    }

    bool SameHeights(const FTerrainHeightField& A, const FTerrainHeightField& B)
    {
        if (A.GetWidth() != B.GetWidth() || A.GetHeight() != B.GetHeight())
        {
            return false;
        }

        for (int32 X = 0; X < A.GetWidth(); ++X)
        {
            for (int32 Y = 0; Y < A.GetHeight(); ++Y)
            {
                const FTerrainCell& CellA = A.GetCell(FIntPoint(X, Y));
                const FTerrainCell& CellB = B.GetCell(FIntPoint(X, Y));
                if (CellA.Height != CellB.Height || CellA.Ramp != CellB.Ramp || CellA.RampIndex != CellB.RampIndex)
                {
                    return false;
                }
            }
        }
        return true;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainHeightFieldDeterministicTest,
    "GrantMoney.Terrain.HeightField.SameSeedSameTerrain",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainHeightFieldDeterministicTest::RunTest(const FString& Parameters)
{
    const TArray<uint8> Mask = TerrainTest::FullMask(40, 40);
    const FIntPoint Start(20, 20);

    for (const bool bRamps : { false, true })
    {
        const FTerrainHeightField A = FTerrainHeightField::GenerateFromMask(40, 40, Mask, TerrainTest::Settings(7, bRamps), Start);
        const FTerrainHeightField B = FTerrainHeightField::GenerateFromMask(40, 40, Mask, TerrainTest::Settings(7, bRamps), Start);
        const FTerrainHeightField C = FTerrainHeightField::GenerateFromMask(40, 40, Mask, TerrainTest::Settings(8, bRamps), Start);

        TestTrue(TEXT("The field is valid"), A.IsValid());
        TestTrue(TEXT("Same seed and settings give the same terrain"), TerrainTest::SameHeights(A, B));
        TestFalse(TEXT("A different seed gives different terrain"), TerrainTest::SameHeights(A, C));
        TestTrue(TEXT("The terrain is not flat"), A.GetMaxHeightSteps() > 0);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainHeightFieldBoundsTest,
    "GrantMoney.Terrain.HeightField.HeightsStayInBounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainHeightFieldBoundsTest::RunTest(const FString& Parameters)
{
    // A mask with a hole, so non-playable cells are covered too.
    TArray<uint8> Mask = TerrainTest::FullMask(32, 32);
    for (int32 X = 5; X < 9; ++X)
    {
        for (int32 Y = 5; Y < 9; ++Y)
        {
            Mask[X * 32 + Y] = 0;
        }
    }

    for (int32 Seed = 1; Seed <= 10; ++Seed)
    {
        FTerrainSettings Settings = TerrainTest::Settings(Seed, (Seed % 2) == 0);
        Settings.MaxHeightSteps = 3;
        const FTerrainHeightField Field = FTerrainHeightField::GenerateFromMask(32, 32, Mask, Settings, FIntPoint(16, 16));

        TestTrue(TEXT("No ground above MaxHeightSteps"), Field.GetMaxHeightSteps() <= 3);
        TestEqual(TEXT("Playable cells match the mask"), Field.CountPlayable(), 32 * 32 - 16);
        TestFalse(TEXT("A masked-out cell is not playable"), Field.IsPlayable(FIntPoint(6, 6)));
        TestEqual(TEXT("A masked-out cell has no height"), Field.GetSurfaceHeight(600.0, 600.0, 100.0), 0.0);
        TestFalse(TEXT("Outside the grid is not playable"), Field.IsPlayable(FIntPoint(-1, 4)));
        TestEqual(TEXT("Outside the grid has no height"), Field.GetSurfaceHeight(-500.0, 9000.0, 100.0), 0.0);
        TestEqual(TEXT("Step height comes from the settings"), Field.GetStepHeight(), 100.0f);
    }

    FTerrainSettings Flat = TerrainTest::Settings(3, true);
    Flat.MaxHeightSteps = 0;
    const FTerrainHeightField FlatField = FTerrainHeightField::GenerateFromMask(32, 32, Mask, Flat, FIntPoint(16, 16));
    TestTrue(TEXT("MaxHeightSteps 0 is still a valid field"), FlatField.IsValid());
    TestEqual(TEXT("MaxHeightSteps 0 is flat"), FlatField.GetMaxHeightSteps(), 0);
    TestEqual(TEXT("A flat field has no ramps"), FlatField.CountRampCells(), 0);

    TestFalse(TEXT("An empty grid is not a valid field"), FTerrainHeightField::GenerateFromMask(0, 0, TArray<uint8>(), Flat, FIntPoint(0, 0)).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainHeightFieldSafeZoneTest,
    "GrantMoney.Terrain.HeightField.SafeZoneIsFlat",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainHeightFieldSafeZoneTest::RunTest(const FString& Parameters)
{
    const TArray<uint8> Mask = TerrainTest::FullMask(40, 40);
    const FIntPoint Start(18, 22);

    for (int32 Seed = 1; Seed <= 12; ++Seed)
    {
        FTerrainSettings Settings = TerrainTest::Settings(Seed, (Seed % 2) == 0);
        Settings.SafeZoneRadiusCells = 4;
        const FTerrainHeightField Field = FTerrainHeightField::GenerateFromMask(40, 40, Mask, Settings, Start);
        const int32 StartHeight = Field.GetHeightSteps(Start);

        TestEqual(TEXT("The start cell is remembered"), Field.GetStartCell(), Start);

        for (int32 DX = -4; DX <= 4; ++DX)
        {
            for (int32 DY = -4; DY <= 4; ++DY)
            {
                if (DX * DX + DY * DY > 16)
                {
                    continue;
                }

                const FIntPoint Cell = Start + FIntPoint(DX, DY);
                if (Field.GetHeightSteps(Cell) != StartHeight || Field.IsRamp(Cell))
                {
                    AddError(FString::Printf(TEXT("Seed %d: safe-zone cell (%d, %d) is not flat at the start height"), Seed, Cell.X, Cell.Y));
                }
            }
        }

        TestTrue(TEXT("The start stands on level ground"), Field.IsLevelGround(Start));
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainHeightFieldReachableTest,
    "GrantMoney.Terrain.HeightField.EveryCellIsReachable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainHeightFieldReachableTest::RunTest(const FString& Parameters)
{
    const TArray<uint8> Mask = TerrainTest::FullMask(48, 48);
    const FIntPoint Start(24, 24);
    int32 SeedsWithTallCliffs = 0;
    int32 SeedsWithRamps = 0;

    for (int32 Seed = 1; Seed <= 25; ++Seed)
    {
        // Without ramps: every cell can be reached by jumping one step at a time.
        const FTerrainHeightField Jump = FTerrainHeightField::GenerateFromMask(48, 48, Mask, TerrainTest::Settings(Seed, false), Start);
        TestEqual(*FString::Printf(TEXT("Seed %d, no ramps: nothing is out of reach of a one-step jump"), Seed), Jump.CountUnreachable(Start, 1.0f), 0);
        TestEqual(TEXT("No ramps were generated"), Jump.CountRampCells(), 0);
        SeedsWithTallCliffs += Jump.GetMaxCliffSteps() >= 2.0f ? 1 : 0;

        // With ramps: every cell can be walked to, with no jump at all.
        const FTerrainHeightField Walk = FTerrainHeightField::GenerateFromMask(48, 48, Mask, TerrainTest::Settings(Seed, true), Start);
        TestEqual(*FString::Printf(TEXT("Seed %d, ramps: nothing is out of reach on foot"), Seed), Walk.CountUnreachable(Start, 0.0f), 0);
        TestEqual(*FString::Printf(TEXT("Seed %d, ramps: nothing is out of reach of a jump either"), Seed), Walk.CountUnreachable(Start, 1.0f), 0);
        SeedsWithRamps += Walk.CountRampCells() > 0 ? 1 : 0;
    }

    TestTrue(TEXT("Plateau bias leaves cliffs taller than one step on most seeds"), SeedsWithTallCliffs >= 15);
    TestTrue(TEXT("Hilly terrain needs ramps on most seeds"), SeedsWithRamps >= 20);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainHeightFieldRealMapsTest,
    "GrantMoney.Terrain.HeightField.RealMapsAreReachable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainHeightFieldRealMapsTest::RunTest(const FString& Parameters)
{
    // The TileGen starter map and the generated Highlands island, each with a handful of seeds.
    for (const int32 Level : { 1, FMapArrays::HighlandsLevel })
    {
        FGrantMoneyMapData Map;
        if (!TestTrue(TEXT("The map is registered"), FMapArrays::GetMap(Level, Map)))
        {
            return false;
        }

        const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(Map);
        if (!TestFalse(TEXT("The map has a safe start"), SafeCells.IsEmpty()))
        {
            return false;
        }

        for (int32 Seed = 100; Seed < 108; ++Seed)
        {
            const FTerrainHeightField Field = FTerrainHeightField::Generate(Map, TerrainTest::Settings(Seed, true), SafeCells[0]);
            TestTrue(TEXT("Valid field"), Field.IsValid());
            TestEqual(*FString::Printf(TEXT("Level %d seed %d: walkable everywhere"), Level, Seed), Field.CountUnreachable(SafeCells[0], 0.0f), 0);
            TestTrue(TEXT("Hills were generated"), Field.GetMaxHeightSteps() > 0);

            // The field marks exactly the cells the map marks as playable.
            int32 Mismatches = 0;
            for (int32 X = 0; X < Map.Width; ++X)
            {
                for (int32 Y = 0; Y < Map.Height; ++Y)
                {
                    const bool bMapPlayable = Map.Valid[X][Y] != 0 && Map.Ground[X][Y] != 0;
                    Mismatches += (Field.IsPlayable(FIntPoint(X, Y)) != bMapPlayable) ? 1 : 0;
                }
            }
            TestEqual(TEXT("Playable cells match the map"), Mismatches, 0);
        }
    }

    FGrantMoneyMapData Invalid;
    TestFalse(TEXT("An invalid map gives an invalid field"), FTerrainHeightField::Generate(Invalid, FTerrainSettings(), FIntPoint(0, 0)).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainHeightFieldSurfaceTest,
    "GrantMoney.Terrain.HeightField.SurfaceHeightFollowsRamps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainHeightFieldSurfaceTest::RunTest(const FString& Parameters)
{
    // 8 x 8, 100 cm cells and steps. Column X = 5 and up is two steps high; cells (3, 2) and (4, 2) are a
    // two-cell ramp rising toward +X from height 1.
    FTerrainHeightField Field;
    Field.InitFlat(8, 8, TerrainTest::FullMask(8, 8), 100.0f);
    for (int32 X = 0; X < 8; ++X)
    {
        for (int32 Y = 0; Y < 8; ++Y)
        {
            Field.SetCellHeight(FIntPoint(X, Y), X >= 5 ? 2 : 1);
        }
    }
    Field.SetCellRamp(FIntPoint(3, 2), ETerrainRamp::PlusX, 0, 2);
    Field.SetCellRamp(FIntPoint(4, 2), ETerrainRamp::PlusX, 1, 2);

    TestEqual(TEXT("Flat low ground"), Field.GetSurfaceHeight(100.0, 200.0, 100.0), 100.0);
    TestEqual(TEXT("Flat high ground"), Field.GetSurfaceHeight(600.0, 200.0, 100.0), 200.0);
    TestEqual(TEXT("A cell covers half a cell either side of its centre"), Field.GetSurfaceHeight(549.0, 200.0, 100.0), 200.0);

    // The ramp runs from X = 250 (height 100) to X = 450 (height 200).
    TestEqual(TEXT("Ramp foot"), Field.GetSurfaceHeight(250.0, 200.0, 100.0), 100.0, 0.01);
    TestEqual(TEXT("Middle of the first ramp cell"), Field.GetSurfaceHeight(300.0, 200.0, 100.0), 125.0, 0.01);
    TestEqual(TEXT("Middle of the second ramp cell"), Field.GetSurfaceHeight(400.0, 200.0, 100.0), 175.0, 0.01);
    TestEqual(TEXT("Ramp top"), Field.GetSurfaceHeight(449.9, 200.0, 100.0), 200.0, 0.1);
    TestEqual(TEXT("Cell centre height is the middle of the slope"), Field.GetCellSurfaceHeight(FIntPoint(3, 2)), 125.0, 0.01);
    TestEqual(TEXT("Cell top is the ramp's high edge"), Field.GetCellTopHeight(FIntPoint(4, 2)), 200.0, 0.01);
    TestEqual(TEXT("Across the slope the height does not change"), Field.GetSurfaceHeight(300.0, 240.0, 100.0), 125.0, 0.01);

    // The other three directions, on one cell.
    Field.SetCellRamp(FIntPoint(1, 5), ETerrainRamp::MinusX, 0, 1);
    TestEqual(TEXT("MinusX rises toward lower X"), Field.GetSurfaceHeight(60.0, 500.0, 100.0), 190.0, 0.01);
    Field.SetCellRamp(FIntPoint(1, 5), ETerrainRamp::PlusY, 0, 1);
    TestEqual(TEXT("PlusY rises toward higher Y"), Field.GetSurfaceHeight(100.0, 540.0, 100.0), 190.0, 0.01);
    Field.SetCellRamp(FIntPoint(1, 5), ETerrainRamp::MinusY, 0, 1);
    TestEqual(TEXT("MinusY rises toward lower Y"), Field.GetSurfaceHeight(100.0, 460.0, 100.0), 190.0, 0.01);
    Field.SetCellRamp(FIntPoint(1, 5), ETerrainRamp::None, 0, 1);
    TestEqual(TEXT("Clearing the ramp makes it flat again"), Field.GetSurfaceHeight(100.0, 460.0, 100.0), 100.0, 0.01);

    // Reachability on this layout: the ramp is the only way up on foot.
    TestEqual(TEXT("With the ramp, everything can be walked to"), Field.CountUnreachable(FIntPoint(0, 0), 0.0f), 0);
    Field.SetCellRamp(FIntPoint(3, 2), ETerrainRamp::None, 0, 1);
    Field.SetCellRamp(FIntPoint(4, 2), ETerrainRamp::None, 0, 1);
    TestEqual(TEXT("Without it, the high ground (3 columns of 8) cannot be walked to"), Field.CountUnreachable(FIntPoint(0, 0), 0.0f), 24);
    TestEqual(TEXT("But a one-step jump still reaches it"), Field.CountUnreachable(FIntPoint(0, 0), 1.0f), 0);
    TestEqual(TEXT("And walking down from the top reaches everything"), Field.CountUnreachable(FIntPoint(7, 7), 0.0f), 0);
    TestEqual(TEXT("The tallest cliff is one step"), Field.GetMaxCliffSteps(), 1.0f);

    // Level ground: flat, with flat neighbours at the same height.
    TestTrue(TEXT("Open low ground is level"), Field.IsLevelGround(FIntPoint(2, 5)));
    TestFalse(TEXT("Next to the cliff is not level"), Field.IsLevelGround(FIntPoint(4, 5)));
    TestFalse(TEXT("The map edge is not level"), Field.IsLevelGround(FIntPoint(0, 5)));
    return true;
}

namespace TerrainTest
{
    // The settings Highlands uses, on a full square map of the size given.
    FTerrainSettings RegionSettings(int32 Seed)
    {
        FTerrainSettings Result;
        Result.Seed = Seed;
        Result.Style = ETerrainStyle::Regions;
        Result.RegionSizeCells = 32.0f;
        Result.SlopeWidthCells = 8;
        Result.MaxHeightSteps = 9;
        Result.CliffHeightSteps = 3;
        Result.Roughness = 0.25f;
        Result.RampLengthCells = 3;
        Result.SafeZoneRadiusCells = 5;
        return Result;
    }

    // Share of the flat ground that lies in areas of at least MinCells.
    float ShareInLargeAreas(const FTerrainHeightField& Field, int32 MinCells, int32& OutAreaCount, int32& OutLargest)
    {
        TArray<int32> Sizes;
        Field.GetFlatAreaSizes(Sizes);

        int32 Total = 0;
        int32 Large = 0;
        OutLargest = 0;
        for (const int32 Size : Sizes)
        {
            Total += Size;
            Large += Size >= MinCells ? Size : 0;
            OutLargest = FMath::Max(OutLargest, Size);
        }
        OutAreaCount = Sizes.Num();
        return Total > 0 ? static_cast<float>(Large) / Total : 0.0f;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainRegionsAreLargeTest,
    "GrantMoney.Terrain.HeightField.RegionsAreLargeFlatAreas",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainRegionsAreLargeTest::RunTest(const FString& Parameters)
{
    constexpr int32 Size = 192;
    const FIntPoint Start(Size / 2, Size / 2);

    for (const int32 Seed : { 1337, 7, 21, 42, 2024 })
    {
        const FTerrainSettings Regions = TerrainTest::RegionSettings(Seed);
        const FTerrainHeightField Field = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), Regions, Start);
        if (!TestTrue(TEXT("Generated"), Field.IsValid()))
        {
            return false;
        }

        // Sprawling: nearly all the flat ground is in areas hundreds of cells large.
        int32 AreaCount = 0;
        int32 Largest = 0;
        const float Share = TerrainTest::ShareInLargeAreas(Field, 400, AreaCount, Largest);
        TestTrue(*FString::Printf(TEXT("Seed %d: at least 95%% of flat ground is in areas of 400+ cells (%.3f)"), Seed, Share), Share >= 0.95f);
        TestTrue(*FString::Printf(TEXT("Seed %d: a handful of areas, not hundreds (%d)"), Seed, AreaCount), AreaCount >= 4 && AreaCount <= 80);
        TestTrue(*FString::Printf(TEXT("Seed %d: no single area swallows the map (%d)"), Seed, Largest), Largest < Size * Size * 3 / 4);

        // More than one level of ground, each a whole number of cliffs high.
        TSet<int32> Levels;
        int32 OffTier = 0;
        int32 Flat = 0;
        for (int32 X = 0; X < Size; ++X)
        {
            for (int32 Y = 0; Y < Size; ++Y)
            {
                const FIntPoint Cell(X, Y);
                if (Field.IsFlat(Cell))
                {
                    ++Flat;
                    Levels.Add(Field.GetHeightSteps(Cell));
                    OffTier += (Field.GetHeightSteps(Cell) % Regions.CliffHeightSteps) != 0 ? 1 : 0;
                }
            }
        }
        TestTrue(*FString::Printf(TEXT("Seed %d: at least three levels of ground (%d)"), Seed, Levels.Num()), Levels.Num() >= 3);
        TestTrue(*FString::Printf(TEXT("Seed %d: flat ground sits on whole cliff heights (%d of %d off)"), Seed, OffTier, Flat), OffTier <= Flat / 100);
        TestTrue(*FString::Printf(TEXT("Seed %d: heights stay in bounds"), Seed), Field.GetMaxHeightSteps() <= Regions.MaxHeightSteps);

        // Walkable everywhere, by slopes: wide ones, not single-file ramps.
        TestEqual(*FString::Printf(TEXT("Seed %d: every cell can be walked to"), Seed), Field.CountUnreachable(Start, 0.0f), 0);
        TestTrue(*FString::Printf(TEXT("Seed %d: it has slopes (%d ramp cells)"), Seed, Field.CountRampCells()), Field.CountRampCells() >= 2 * Regions.SlopeWidthCells * Regions.CliffHeightSteps * Regions.RampLengthCells);
        TestTrue(*FString::Printf(TEXT("Seed %d: the start stands on flat ground"), Seed), Field.IsFlat(Start));

        // The same seed gives the same ground.
        const FTerrainHeightField Again = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), Regions, Start);
        TestTrue(*FString::Printf(TEXT("Seed %d: deterministic"), Seed), TerrainTest::SameHeights(Field, Again));
    }

    // A different seed gives different ground.
    const FTerrainHeightField A = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), TerrainTest::RegionSettings(7), Start);
    const FTerrainHeightField B = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), TerrainTest::RegionSettings(8), Start);
    TestFalse(TEXT("Different seeds differ"), TerrainTest::SameHeights(A, B));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainRegionsVersusTerracesTest,
    "GrantMoney.Terrain.HeightField.RegionsAreFarLessBumpyThanTerraces",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainRegionsVersusTerracesTest::RunTest(const FString& Parameters)
{
    constexpr int32 Size = 192;
    const FIntPoint Start(Size / 2, Size / 2);

    // The first version of Highlands: noise terraces.
    FTerrainSettings Terraces;
    Terraces.Seed = 1337;
    Terraces.MaxHeightSteps = 8;
    Terraces.FeatureScaleCells = 24.0f;
    Terraces.Roughness = 0.4f;
    Terraces.PlateauBias = 0.7f;
    Terraces.CliffHeightSteps = 2;

    const FTerrainHeightField Bumpy = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), Terraces, Start);
    const FTerrainHeightField Sprawling = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), TerrainTest::RegionSettings(1337), Start);

    int32 BumpyAreas = 0;
    int32 SprawlingAreas = 0;
    int32 Unused = 0;
    TerrainTest::ShareInLargeAreas(Bumpy, 400, BumpyAreas, Unused);
    TerrainTest::ShareInLargeAreas(Sprawling, 400, SprawlingAreas, Unused);
    TestTrue(*FString::Printf(TEXT("Regions has far fewer separate areas (%d) than terraces (%d)"), SprawlingAreas, BumpyAreas), SprawlingAreas * 3 <= BumpyAreas);

    // Terraces is still the default style, so levels that do not ask for regions are unchanged.
    TestTrue(TEXT("Default style is terraces"), FTerrainSettings().Style == ETerrainStyle::Terraces);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainRegionSlopeTest,
    "GrantMoney.Terrain.HeightField.RegionSlopesAreWideAndWalkable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainRegionSlopeTest::RunTest(const FString& Parameters)
{
    // A small map, so a slope narrower than asked for is also exercised.
    constexpr int32 Size = 96;
    const FIntPoint Start(Size / 2, Size / 2);
    FTerrainSettings Regions = TerrainTest::RegionSettings(99);
    Regions.RegionSizeCells = 28.0f;

    const FTerrainHeightField Field = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), Regions, Start);
    TestEqual(TEXT("Every cell can be walked to"), Field.CountUnreachable(Start, 0.0f), 0);

    // Every ramp cell rises along its direction and never jumps: walking up a slope is one continuous
    // surface from the cell before it to the cell after it.
    int32 RampCells = 0;
    int32 Broken = 0;
    int32 WithRampBeside = 0;
    for (int32 X = 0; X < Size; ++X)
    {
        for (int32 Y = 0; Y < Size; ++Y)
        {
            const FIntPoint Cell(X, Y);
            if (!Field.IsRamp(Cell))
            {
                continue;
            }

            ++RampCells;
            const FTerrainCell& Data = Field.GetCell(Cell);
            const FIntPoint Step = FTerrainHeightField::RampOffset(Data.Ramp);
            const FIntPoint Before = Cell - Step;
            const FIntPoint After = Cell + Step;
            const bool bJoinsBelow = Field.IsPlayable(Before) && FMath::IsNearlyEqual(Field.GetHighSteps(Before), Field.GetLowSteps(Cell), 0.01f);
            const bool bJoinsAbove = Field.IsPlayable(After) && FMath::IsNearlyEqual(Field.GetLowSteps(After), Field.GetHighSteps(Cell), 0.01f);
            Broken += (bJoinsBelow && bJoinsAbove) ? 0 : 1;

            const FIntPoint Sideways(Step.Y, Step.X);
            WithRampBeside += (Field.IsRamp(Cell + Sideways) || Field.IsRamp(Cell - Sideways)) ? 1 : 0;
        }
    }

    TestTrue(TEXT("It has slopes"), RampCells > 0);
    TestEqual(TEXT("No slope has a break in it"), Broken, 0);
    TestEqual(TEXT("No single-file ramps: every ramp cell has another beside it"), WithRampBeside, RampCells);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainHighlandsIsTallTest,
    "GrantMoney.Terrain.HeightField.HighlandsHasTallCliffsAndWaysUp",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainHighlandsIsTallTest::RunTest(const FString& Parameters)
{
    FGrantMoneyLevelDefinition Highlands;
    for (const FGrantMoneyLevelDefinition& Definition : UGrantMoneyLevelSelection::MakeDefaultDefinitions())
    {
        if (Definition.Id == UGrantMoneyLevelSelection::HighlandsId)
        {
            Highlands = Definition;
        }
    }

    const float CliffCm = Highlands.Terrain.CliffHeightSteps * Highlands.Terrain.StepHeight;
    TestTrue(TEXT("The lowest cliff is several times the player's height"), CliffCm >= 700.0f);

    // A slope the player can walk (the engine's limit is 44 degrees) and slide down.
    const double SlopeDegrees = FMath::RadiansToDegrees(FMath::Atan2(Highlands.Terrain.StepHeight, Highlands.Terrain.RampLengthCells * 100.0f * Highlands.CellScale));
    TestTrue(FString::Printf(TEXT("Slopes are %.0f degrees"), SlopeDegrees), SlopeDegrees > 20.0 && SlopeDegrees < 35.0);

    constexpr int32 Size = 192;
    const FIntPoint Start(Size / 2, Size / 2);
    for (const int32 Seed : { Highlands.Terrain.Seed, 7, 42, 2101 })
    {
        FTerrainSettings Settings = Highlands.Terrain;
        Settings.Seed = Seed;
        const FTerrainHeightField Field = FTerrainHeightField::GenerateFromMask(Size, Size, TerrainTest::FullMask(Size, Size), Settings, Start);

        TMap<int32, int32> CellsAtLevel;
        int32 Flat = 0;
        int32 OffLevel = 0;
        for (int32 X = 0; X < Size; ++X)
        {
            for (int32 Y = 0; Y < Size; ++Y)
            {
                if (Field.IsFlat(FIntPoint(X, Y)))
                {
                    const int32 Steps = Field.GetHeightSteps(FIntPoint(X, Y));
                    ++Flat;
                    ++CellsAtLevel.FindOrAdd(Steps / Settings.CliffHeightSteps);
                    OffLevel += Steps % Settings.CliffHeightSteps != 0 ? 1 : 0;
                }
            }
        }
        AddInfo(FString::Printf(TEXT("Seed %d: top %.0f m, tallest cliff %.0f m, flat cells per level %d / %d / %d / %d, %d slope cells, %d of %d flat cells between levels."),
            Seed, Field.GetMaxHeightSteps() * Settings.StepHeight / 100.0f, Field.GetMaxCliffSteps() * Settings.StepHeight / 100.0f,
            CellsAtLevel.FindRef(0), CellsAtLevel.FindRef(1), CellsAtLevel.FindRef(2), CellsAtLevel.FindRef(3), Field.CountRampCells(), OffLevel, Flat));

        TestEqual(*FString::Printf(TEXT("Seed %d: every cell can be walked to"), Seed), Field.CountUnreachable(Start, 0.0f), 0);
        TestTrue(*FString::Printf(TEXT("Seed %d: at least three levels of ground"), Seed), CellsAtLevel.Num() >= 3);
        TestTrue(*FString::Printf(TEXT("Seed %d: the map is at least 16 m tall"), Seed), Field.GetMaxHeightSteps() * Settings.StepHeight >= 1600.0f);
        TestTrue(*FString::Printf(TEXT("Seed %d: hardly any ground between the levels"), Seed), OffLevel <= Flat / 50);
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
