#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TerrainBuilder.h"

namespace TerrainBuilderTest
{
    FTerrainHeightField MakeField(int32 Size, int32 HeightSteps)
    {
        TArray<uint8> Mask;
        Mask.Init(1, Size * Size);

        FTerrainHeightField Field;
        Field.InitFlat(Size, Size, Mask, 100.0f);
        for (int32 X = 0; X < Size; ++X)
        {
            for (int32 Y = 0; Y < Size; ++Y)
            {
                Field.SetCellHeight(FIntPoint(X, Y), HeightSteps);
            }
        }
        return Field;
    }

    // Top and bottom of an unrotated box instance.
    double Top(const FTransform& Box) { return Box.GetLocation().Z + Box.GetScale3D().Z * 50.0; }
    double Bottom(const FTransform& Box) { return Box.GetLocation().Z - Box.GetScale3D().Z * 50.0; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainBuilderFlatTest,
    "GrantMoney.Terrain.Builder.FlatGroundHasNoBuriedBlocks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainBuilderFlatTest::RunTest(const FString& Parameters)
{
    FTerrainTheme Theme;
    Theme.TopBandThickness = 20.0f;
    FTerrainInstances Instances;

    // Height 0 everywhere: one collision column and one top per cell, and no cliff faces at all.
    FTerrainBuilder::ComputeInstances(TerrainBuilderTest::MakeField(5, 0), 100.0f, Theme, 20.0f, 0.0f, Instances);
    TestEqual(TEXT("One collision column per cell"), Instances.Collision.Num(), 25);
    TestEqual(TEXT("One top per cell"), Instances.CountTops(), 25);
    TestEqual(TEXT("Flat ground at the tile height draws no sides"), Instances.Sides.Num(), 0);
    TestEqual(TEXT("Totals add up"), Instances.CountAll(), 50);

    for (const FTransform& Column : Instances.Collision)
    {
        TestEqual(TEXT("Collision top is the surface"), TerrainBuilderTest::Top(Column), 0.0, 0.01);
        TestEqual(TEXT("Collision reaches the depth below the tile plane"), TerrainBuilderTest::Bottom(Column), -20.0, 0.01);
        TestEqual(TEXT("A column is one cell wide"), Column.GetScale3D().X, 1.0, 0.001);
    }

    // A raised 5 x 5 block: only its 16 edge cells stand above a lower neighbour (the outside counts as
    // the tile plane); the 9 inner cells are buried and get no side column.
    FTerrainBuilder::ComputeInstances(TerrainBuilderTest::MakeField(5, 3), 100.0f, Theme, 20.0f, 0.0f, Instances);
    TestEqual(TEXT("Still one collision column per cell"), Instances.Collision.Num(), 25);
    TestEqual(TEXT("Still one top per cell"), Instances.CountTops(), 25);
    TestEqual(TEXT("Only the 16 exposed edge cells draw a side"), Instances.Sides.Num(), 16);

    for (const FTransform& Side : Instances.Sides)
    {
        TestEqual(TEXT("A side runs from the lowest neighbour"), TerrainBuilderTest::Bottom(Side), 0.0, 0.01);
        TestEqual(TEXT("up to the bottom of the top band"), TerrainBuilderTest::Top(Side), 280.0, 0.01);
    }

    for (const TArray<FTransform>& Shade : Instances.Tops)
    {
        for (const FTransform& TopBand : Shade)
        {
            TestEqual(TEXT("The top band ends at the surface"), TerrainBuilderTest::Top(TopBand), 300.0, 0.01);
            TestEqual(TEXT("and is TopBandThickness thick"), TerrainBuilderTest::Bottom(TopBand), 280.0, 0.01);
        }
    }

    // With tile textures drawn on the surface, the visible tops sit a little lower; collision does not.
    FTerrainBuilder::ComputeInstances(TerrainBuilderTest::MakeField(3, 1), 100.0f, Theme, 20.0f, 1.5f, Instances);
    for (const TArray<FTransform>& Shade : Instances.Tops)
    {
        for (const FTransform& TopBand : Shade)
        {
            TestEqual(TEXT("Inset tops stop short of the surface"), TerrainBuilderTest::Top(TopBand), 98.5, 0.01);
        }
    }
    TestEqual(TEXT("Collision is still at the true surface"), TerrainBuilderTest::Top(Instances.Collision[0]), 100.0, 0.01);

    FTerrainBuilder::ComputeInstances(FTerrainHeightField(), 100.0f, Theme, 20.0f, 0.0f, Instances);
    TestEqual(TEXT("An invalid field builds nothing"), Instances.CountAll(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainBuilderRampTest,
    "GrantMoney.Terrain.Builder.RampSlabLiesOnTheSlope",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainBuilderRampTest::RunTest(const FString& Parameters)
{
    // One ramp cell at (2, 2) rising a full step toward +Y from height 1; everything else flat at 1,
    // except the row beyond it at 2.
    FTerrainHeightField Field = TerrainBuilderTest::MakeField(5, 1);
    for (int32 X = 0; X < 5; ++X)
    {
        Field.SetCellHeight(FIntPoint(X, 3), 2);
        Field.SetCellHeight(FIntPoint(X, 4), 2);
    }
    Field.SetCellRamp(FIntPoint(2, 2), ETerrainRamp::PlusY, 0, 1);

    FTerrainTheme Theme;
    FTerrainInstances Instances;
    FTerrainBuilder::ComputeInstances(Field, 100.0f, Theme, 20.0f, 0.0f, Instances);

    TestEqual(TEXT("The ramp cell adds one collision slab to the 25 columns"), Instances.Collision.Num(), 26);

    // Find the slab: the only rotated collision instance.
    const FTransform* Slab = Instances.Collision.FindByPredicate([](const FTransform& Instance) { return !Instance.GetRotation().IsIdentity(0.001); });
    if (!TestNotNull(TEXT("There is a tilted collision slab"), Slab))
    {
        return false;
    }

    // Its top face must pass through the ramp's low edge (Y = 150, Z = 100) and high edge (Y = 250, Z = 200).
    const FVector Normal = Slab->GetRotation().GetUpVector();
    const FVector Along = Slab->GetRotation().GetForwardVector();
    const FVector TopCentre = Slab->GetLocation() + Normal * (Slab->GetScale3D().Z * 50.0);
    const FVector LowEdge = TopCentre - Along * (Slab->GetScale3D().X * 50.0);
    const FVector HighEdge = TopCentre + Along * (Slab->GetScale3D().X * 50.0);

    TestTrue(TEXT("Top face starts at the low edge"), LowEdge.Equals(FVector(200.0, 150.0, 100.0), 0.05));
    TestTrue(TEXT("Top face ends at the high edge"), HighEdge.Equals(FVector(200.0, 250.0, 200.0), 0.05));
    TestTrue(TEXT("The slab faces up"), Normal.Z > 0.5);
    TestEqual(TEXT("The slab is one cell wide"), Slab->GetScale3D().Y, 1.0, 0.001);

    // The tile plane for that cell lies in the same slope.
    const FTransform Plane = FTerrainBuilder::GetSurfacePlaneTransform(Field, FIntPoint(2, 2), 100.0f);
    TestTrue(TEXT("The tile plane is centred on the slope"), Plane.GetLocation().Equals(FVector(200.0, 200.0, 150.0), 0.05));
    TestTrue(TEXT("and tilted the same way"), Plane.GetRotation().GetUpVector().Equals(Normal, 0.001));
    TestEqual(TEXT("and stretched to cover the cell from above"), Plane.GetScale3D().X, FMath::Sqrt(2.0), 0.001);

    const FTransform FlatPlane = FTerrainBuilder::GetSurfacePlaneTransform(Field, FIntPoint(1, 3), 100.0f);
    TestTrue(TEXT("A flat cell's tile plane lies level at its height"), FlatPlane.GetLocation().Equals(FVector(100.0, 300.0, 200.0), 0.05) && FlatPlane.GetRotation().IsIdentity(0.001));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainBuilderShadeTest,
    "GrantMoney.Terrain.Builder.TopShadesShowHeight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainBuilderShadeTest::RunTest(const FString& Parameters)
{
    FTerrainTheme Theme;
    Theme.TopColor = FLinearColor(0.2f, 0.4f, 0.1f);
    Theme.HeightTint = 0.1f;
    Theme.CheckerTint = 0.05f;

    const int32 LowLight = FTerrainBuilder::GetShadeIndex(FIntPoint(0, 0), 0);
    const int32 LowDark = FTerrainBuilder::GetShadeIndex(FIntPoint(1, 0), 0);
    const int32 High = FTerrainBuilder::GetShadeIndex(FIntPoint(0, 0), 3);

    TestTrue(TEXT("Neighbouring cells alternate shade (checker)"), LowLight != LowDark);
    TestTrue(TEXT("Different heights use different shades"), LowLight != High);
    TestTrue(TEXT("Shade indices fit the shade count"), High < FTerrainBuilder::GetShadeCount() && FTerrainBuilder::GetShadeIndex(FIntPoint(1, 0), 99) < FTerrainBuilder::GetShadeCount());

    TestTrue(TEXT("The base shade is the theme colour"), FTerrainBuilder::GetShadeColor(Theme, LowLight).Equals(FLinearColor(0.2f, 0.4f, 0.1f), 0.001f));
    TestTrue(TEXT("The checker's other shade is darker"), FTerrainBuilder::GetShadeColor(Theme, LowDark).G < FTerrainBuilder::GetShadeColor(Theme, LowLight).G);
    TestTrue(TEXT("Higher ground is lighter"), FTerrainBuilder::GetShadeColor(Theme, High).G > FTerrainBuilder::GetShadeColor(Theme, LowLight).G);

    // Tops are grouped by shade, so each group can carry its own colour.
    FTerrainHeightField Field = TerrainBuilderTest::MakeField(4, 0);
    Field.SetCellHeight(FIntPoint(2, 2), 3);
    FTerrainInstances Instances;
    FTerrainBuilder::ComputeInstances(Field, 100.0f, Theme, 20.0f, 0.0f, Instances);
    TestEqual(TEXT("One group per shade"), Instances.Tops.Num(), FTerrainBuilder::GetShadeCount());
    TestEqual(TEXT("The raised cell is alone in its shade"), Instances.Tops[FTerrainBuilder::GetShadeIndex(FIntPoint(2, 2), 3)].Num(), 1);
    TestEqual(TEXT("The other cells split across the two checker shades"), Instances.Tops[LowLight].Num() + Instances.Tops[LowDark].Num(), 15);
    TestEqual(TEXT("Only the raised cell needs a side"), Instances.Sides.Num(), 1);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
