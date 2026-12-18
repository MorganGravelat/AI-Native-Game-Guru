#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GrantMoneyLevelSelection.h"
#include "HAL/FileManager.h"
#include "MapArrays.h"
#include "Misc/Paths.h"
#include "PlayerSpawnResolver.h"
#include "TerrainHeightField.h"
#include "TerrainPreview.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainPreviewColorsTest,
    "GrantMoney.Terrain.Preview.ColoursShowHeightCliffsAndSlopes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainPreviewColorsTest::RunTest(const FString& Parameters)
{
    // A 6 x 3 map: low ground, a two-cell slope up one step, high ground; one cell off the map.
    TArray<uint8> Mask;
    Mask.Init(1, 6 * 3);
    Mask[5 * 3 + 2] = 0;

    FTerrainHeightField Field;
    Field.InitFlat(6, 3, Mask, 100.0f);
    for (int32 Y = 0; Y < 3; ++Y)
    {
        Field.SetCellHeight(FIntPoint(4, Y), 1);
        Field.SetCellHeight(FIntPoint(5, Y), 1);
    }
    Field.SetCellRamp(FIntPoint(2, 1), ETerrainRamp::PlusX, 0, 2);
    Field.SetCellRamp(FIntPoint(3, 1), ETerrainRamp::PlusX, 1, 2);

    const FColor Low = FTerrainPreview::GetCellColor(Field, FIntPoint(1, 0), 1);
    const FColor High = FTerrainPreview::GetCellColor(Field, FIntPoint(5, 1), 1);
    const FColor Slope = FTerrainPreview::GetCellColor(Field, FIntPoint(2, 1), 1);
    const FColor Cliff = FTerrainPreview::GetCellColor(Field, FIntPoint(4, 0), 1);

    TestTrue(TEXT("Off the map is black"), FTerrainPreview::GetCellColor(Field, FIntPoint(5, 2), 1) == FColor::Black);
    TestTrue(TEXT("Outside the grid is black"), FTerrainPreview::GetCellColor(Field, FIntPoint(-1, 0), 1) == FColor::Black);
    TestTrue(TEXT("The start is white"), FTerrainPreview::GetCellColor(Field, Field.GetStartCell(), 1) == FColor::White);
    TestTrue(TEXT("Higher ground is lighter"), High.G > Low.G);
    TestTrue(TEXT("Ground is green"), Low.G > Low.R && Low.G > Low.B);
    TestTrue(TEXT("A slope is sand, not green"), Slope.R > Slope.G && Slope.G > Slope.B);
    TestTrue(TEXT("A cliff edge is dark"), Cliff.G < Low.G);
    TestTrue(TEXT("The cell at the top of the slope is not a cliff"), FTerrainPreview::GetCellColor(Field, FIntPoint(4, 1), 1) == High);

    // Pixels: each cell is a square, X to the right and Y down.
    TArray<FColor> Pixels;
    int32 Width = 0;
    int32 Height = 0;
    FTerrainPreview::Render(Field, 2, Pixels, Width, Height);
    TestEqual(TEXT("Width"), Width, 12);
    TestEqual(TEXT("Height"), Height, 6);
    TestEqual(TEXT("Pixel count"), Pixels.Num(), 72);
    TestTrue(TEXT("Cell (2,1) fills pixel (4,2)"), Pixels[2 * Width + 4] == Slope);
    TestTrue(TEXT("Cell (2,1) fills pixel (5,3)"), Pixels[3 * Width + 5] == Slope);

    // The file: a BMP header, padded rows, bottom row first, blue-green-red.
    TArray<uint8> Bytes;
    FTerrainPreview::EncodeBmp(Pixels, Width, Height, Bytes);
    TestEqual(TEXT("File size: 54 byte header + 6 rows of 36 bytes"), Bytes.Num(), 54 + 6 * 36);
    TestTrue(TEXT("Starts with BM"), Bytes.Num() > 1 && Bytes[0] == 'B' && Bytes[1] == 'M');
    if (Bytes.Num() == 54 + 6 * 36)
    {
        // Pixel (4,2) is in the fourth row from the bottom.
        const int32 Offset = 54 + (Height - 1 - 2) * 36 + 4 * 3;
        TestTrue(TEXT("Stored as blue, green, red"), Bytes[Offset] == Slope.B && Bytes[Offset + 1] == Slope.G && Bytes[Offset + 2] == Slope.R);
    }

    TArray<uint8> Empty;
    FTerrainPreview::EncodeBmp(Pixels, 5, 5, Empty);
    TestEqual(TEXT("A size that does not match the pixels gives nothing"), Empty.Num(), 0);
    TestFalse(TEXT("An empty field is not saved"), FTerrainPreview::SaveBmp(FTerrainHeightField(), FPaths::ProjectSavedDir() / TEXT("TerrainPreview/Empty.bmp")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainPreviewHighlandsTest,
    "GrantMoney.Terrain.Preview.WritesHighlandsPictures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainPreviewHighlandsTest::RunTest(const FString& Parameters)
{
    // The real Highlands map and terrain, exactly as the game builds them, for three seeds. The pictures
    // are left in Saved/TerrainPreview so the layouts can be looked at.
    FGrantMoneyLevelDefinition Highlands;
    bool bFound = false;
    for (const FGrantMoneyLevelDefinition& Definition : UGrantMoneyLevelSelection::MakeDefaultDefinitions())
    {
        if (Definition.Id == UGrantMoneyLevelSelection::HighlandsId)
        {
            Highlands = Definition;
            bFound = true;
        }
    }
    if (!TestTrue(TEXT("Highlands is a built-in level"), bFound))
    {
        return false;
    }

    const int32 SeedBefore = FMapArrays::GetGeneratedMapSeed(Highlands.MapLevel);
    FFootprintSettings FootprintBefore;
    FMapArrays::GetGeneratedMapFootprint(Highlands.MapLevel, FootprintBefore);
    FMapArrays::SetGeneratedMapFootprint(Highlands.MapLevel, Highlands.Footprint);

    for (const int32 Seed : { Highlands.Terrain.Seed, 7, 42 })
    {
        FMapArrays::SetGeneratedMapSeed(Highlands.MapLevel, Seed);
        FGrantMoneyMapData Map;
        if (!TestTrue(TEXT("The map resolves"), FMapArrays::GetMap(Highlands.MapLevel, Map)))
        {
            continue;
        }

        const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(Map);
        if (!TestFalse(TEXT("It has a safe start"), SafeCells.IsEmpty()))
        {
            continue;
        }

        FTerrainSettings Settings = Highlands.Terrain;
        Settings.Seed = Seed;
        const FTerrainHeightField Field = FTerrainHeightField::Generate(Map, Settings, SafeCells[0]);
        TestEqual(*FString::Printf(TEXT("Seed %d: every cell can be walked to"), Seed), Field.CountUnreachable(SafeCells[0], 0.0f), 0);

        const FString Path = FPaths::ProjectSavedDir() / FString::Printf(TEXT("TerrainPreview/Highlands_%d.bmp"), Seed);
        TestTrue(*FString::Printf(TEXT("Seed %d: picture written"), Seed), FTerrainPreview::SaveBmp(Field, Path, 4));
        TestTrue(*FString::Printf(TEXT("Seed %d: the file has the whole picture"), Seed), IFileManager::Get().FileSize(*Path) == 54 + static_cast<int64>(Map.Width) * 4 * 3 * Map.Height * 4);
    }

    FMapArrays::SetGeneratedMapFootprint(Highlands.MapLevel, FootprintBefore);
    FMapArrays::SetGeneratedMapSeed(Highlands.MapLevel, SeedBefore);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
