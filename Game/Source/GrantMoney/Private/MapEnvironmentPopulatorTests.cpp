#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnemySpawnPlacement.h"
#include "EnvironmentPlacer.h"
#include "GrantMoneyLevelSelection.h"
#include "HAL/PlatformTime.h"
#include "MapArrays.h"
#include "MapEnvironmentPopulator.h"
#include "PhysicsProp.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "TerrainBuilder.h"
#include "TerrainHeightField.h"
#include "Tests/AutomationCommon.h"
#include "TileMapRenderer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnvironmentTakenCellsTest,
    "GrantMoney.Environment.Placer.KeepsOffTakenCells",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnvironmentTakenCellsTest::RunTest(const FString& Parameters)
{
    FGrantMoneyMapData Map;
    if (!TestTrue(TEXT("Map loads"), FMapArrays::GetMap(FMapArrays::HighlandsLevel, Map)))
    {
        return false;
    }

    FEnvironmentSettings Settings;
    Settings.Density = 1.0f;
    Settings.MinSpacingCells = 1;
    Settings.bPreserveConnectivity = false;

    // Everything left of the middle is taken.
    TArray<uint8> Taken;
    Taken.Init(0, Map.Width * Map.Height);
    const int32 Middle = Map.Width / 2;
    for (int32 X = 0; X < Middle; ++X)
    {
        for (int32 Y = 0; Y < Map.Height; ++Y)
        {
            Taken[X * Map.Height + Y] = 1;
        }
    }

    TArray<FEnvironmentPlacement> Free;
    TArray<FEnvironmentPlacement> Limited;
    FEnvironmentPlacer::Populate(Map, Settings, Free);
    FEnvironmentPlacer::Populate(Map, Settings, Limited, &Taken);
    TestTrue(TEXT("Some spots are left"), Limited.Num() > 0);
    TestTrue(TEXT("but fewer than without taken cells"), Limited.Num() < Free.Num());

    int32 TooClose = 0;
    for (const FEnvironmentPlacement& Placement : Limited)
    {
        TooClose += Placement.CellX <= Middle ? 1 : 0;
    }
    TestEqual(TEXT("None on a taken cell or within the spacing of one"), TooClose, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnvironmentLevelRulesTest,
    "GrantMoney.Environment.Populator.HighlandsHasItsOwnScenery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnvironmentLevelRulesTest::RunTest(const FString& Parameters)
{
    const AMapEnvironmentPopulator* Defaults = GetDefault<AMapEnvironmentPopulator>();
    const FEnvironmentLevelRules* Highlands = Defaults->FindLevelRules(FMapArrays::HighlandsLevel);
    if (!TestNotNull(TEXT("Highlands has its own rules"), Highlands))
    {
        return false;
    }

    TestEqual(TEXT("Nine models and the grass"), Highlands->Rules.Num(), 10);
    TSet<UStaticMesh*> Meshes;
    for (const FEnvironmentAssetRule& Rule : Highlands->Rules)
    {
        TestNotNull(*FString::Printf(TEXT("%s has its mesh"), *Rule.Label), Rule.Mesh.Get());
        Meshes.Add(Rule.Mesh);
    }
    TestEqual(TEXT("Each a different mesh"), Meshes.Num(), Highlands->Rules.Num());

    for (const int32 Other : { 1, 2, FMapArrays::DesertLevel, FMapArrays::HellLevel })
    {
        TestNull(*FString::Printf(TEXT("Map %d still uses the shared rules"), Other), Defaults->FindLevelRules(Other));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnvironmentAmountTest,
    "GrantMoney.Environment.Populator.AmountsScaleTheRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnvironmentAmountTest::RunTest(const FString& Parameters)
{
    FEnvironmentLevelRules Level;
    FEnvironmentAssetRule Tree;
    Tree.bCollision = true;
    Tree.MaxCount = 10;
    FEnvironmentAssetRule Grass;
    Grass.Settings.Density = 0.4f;

    TestEqual(TEXT("1 leaves a count alone"), Level.ApplyAmount(Tree).MaxCount, 10);
    TestEqual(TEXT("and a density"), Level.ApplyAmount(Grass).Settings.Density, 0.4f);

    Level.PropAmount = 0.5f;
    TestEqual(TEXT("Half the props"), Level.ApplyAmount(Tree).MaxCount, 5);
    TestEqual(TEXT("The grass has its own amount"), Level.ApplyAmount(Grass).Settings.Density, 0.4f);

    Level.GroundCoverAmount = 0.5f;
    TestEqual(TEXT("Half the grass"), Level.ApplyAmount(Grass).Settings.Density, 0.2f);

    Level.PropAmount = 0.01f;
    TestEqual(TEXT("A small amount keeps one"), Level.ApplyAmount(Tree).MaxCount, 1);

    Level.PropAmount = 0.0f;
    TestFalse(TEXT("0 places none, not an unlimited number"), Level.ApplyAmount(Tree).bEnabled);
    TestTrue(TEXT("and leaves the grass"), Level.ApplyAmount(Grass).bEnabled);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnvironmentHighlandsBuildTest,
    "GrantMoney.Environment.Populator.HighlandsPropsStandClearOnTheGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnvironmentHighlandsBuildTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();

    // The populator first, so it also begins play first: the order must not matter.
    AMapEnvironmentPopulator* Populator = World->SpawnActor<AMapEnvironmentPopulator>();
    ATileMapRenderer* Renderer = World->SpawnActor<ATileMapRenderer>();
    UGrantMoneyLevelSelection* Selection = NewObject<UGrantMoneyLevelSelection>(NewObject<UGameInstance>(GEngine));
    if (!TestNotNull(TEXT("Populator"), Populator) || !TestNotNull(TEXT("Renderer"), Renderer) || !TestNotNull(TEXT("Selection"), Selection))
    {
        return false;
    }

    // A shared rule that must not appear on this level.
    FEnvironmentAssetRule Shared;
    Shared.Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    Populator->Rules.Add(Shared);

    Selection->SelectLevel(UGrantMoneyLevelSelection::HighlandsId);
    Selection->ApplyToWorld(World);
    if (!WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    // The full numbers: if those fit, every smaller amount does.
    FEnvironmentLevelRules* Editable = Populator->LevelRules.FindByPredicate(
        [](const FEnvironmentLevelRules& Entry) { return Entry.MapLevel == FMapArrays::HighlandsLevel; });
    if (!TestNotNull(TEXT("Highlands rules"), Editable))
    {
        return false;
    }
    Editable->PropAmount = 1.0f;
    Editable->GroundCoverAmount = 1.0f;

    // No built-in rule paves the ground, so ask for it on the wall ruins.
    for (FEnvironmentAssetRule& Rule : Editable->Rules)
    {
        TestEqual(TEXT("Nothing paves the ground by itself"), Rule.StoneRadius, 0.0f);
        Rule.StoneRadius = Rule.Label == TEXT("Wall Ruins") ? 750.0f : 0.0f;
    }

    const double Started = FPlatformTime::Seconds();
    Populator->Populate();
    AddInfo(FString::Printf(TEXT("Placing the scenery took %.0f ms."), (FPlatformTime::Seconds() - Started) * 1000.0));

    FSpawnArena Arena;
    if (!TestTrue(TEXT("Arena"), FSpawnArena::FromRenderer(Renderer, Arena)) || !TestTrue(TEXT("Terrain"), Arena.HasTerrain()))
    {
        return false;
    }

    const FEnvironmentLevelRules* Level = Populator->FindLevelRules(FMapArrays::HighlandsLevel);
    const FVector Start = Arena.GetCellSurfaceLocation(Arena.Terrain->GetStartCell());

    TArray<UHierarchicalInstancedStaticMeshComponent*> Components;
    Populator->GetComponents(Components);
    int32 FixedRules = 0;
    for (const FEnvironmentAssetRule& Rule : Level->Rules)
    {
        FixedRules += Rule.Movement == EEnvironmentMovement::Fixed ? 1 : 0;
    }
    TestEqual(TEXT("Pillars and round boulders can be moved"), Level->Rules.Num() - FixedRules, 2);
    TestEqual(TEXT("One component per fixed rule, and none for the shared rule"), Components.Num(), FixedRules);

    struct FSolid { FVector Centre; double Radius; };
    TArray<FSolid> Solids;
    int32 OffGround = 0;
    int32 OnSlope = 0;
    int32 NearStart = 0;
    int32 GrassInSolids = 0;

    for (const FEnvironmentAssetRule& Rule : Level->Rules)
    {
        // Movable props are actors of their own.
        if (Rule.Movement != EEnvironmentMovement::Fixed)
        {
            int32 Props = 0;
            for (TActorIterator<APhysicsProp> It(World); It; ++It)
            {
                const UStaticMeshComponent* PropMesh = It->GetMesh();
                if (IsValid(*It) && PropMesh->GetStaticMesh() == Rule.Mesh)
                {
                    ++Props;
                    const FVector Base = PropMesh->Bounds.Origin - FVector(0.0, 0.0, PropMesh->Bounds.BoxExtent.Z);
                    OffGround += FMath::Abs(Base.Z - Arena.GetGroundZAt(Base)) > 2.0 ? 1 : 0;
                    Solids.Add({ Base, Rule.Settings.FootprintCells * Arena.CellSize * 0.5 });
                    NearStart += FVector::Dist2D(Base, Start) < Level->StartClearanceCells * Arena.CellSize ? 1 : 0;
                    if (Rule.Movement == EEnvironmentMovement::KnockOver)
                    {
                        TestTrue(TEXT("Pillars stand upright"), PropMesh->Bounds.BoxExtent.Z > 250.0);
                    }
                }
            }
            AddInfo(FString::Printf(TEXT("%s: %d"), *Rule.Label, Props));
            TestEqual(*FString::Printf(TEXT("%s: the full number fits"), *Rule.Label), Props, Rule.MaxCount);
            continue;
        }

        UHierarchicalInstancedStaticMeshComponent* const* Found = Components.FindByPredicate(
            [&Rule](const UHierarchicalInstancedStaticMeshComponent* Component) { return Component->GetStaticMesh() == Rule.Mesh; });
        if (!TestTrue(*FString::Printf(TEXT("%s was placed"), *Rule.Label), Found != nullptr))
        {
            continue;
        }

        const int32 Count = (*Found)->GetInstanceCount();
        AddInfo(FString::Printf(TEXT("%s: %d"), *Rule.Label, Count));
        const FEnvironmentAssetRule Placed = Level->ApplyAmount(Rule);
        if (Placed.MaxCount > 0)
        {
            TestEqual(*FString::Printf(TEXT("%s: the full number fits"), *Rule.Label), Count, Placed.MaxCount * Placed.CountPerSpot);
        }
        TestEqual(TEXT("Only solid rules collide"), (*Found)->GetCollisionEnabled() != ECollisionEnabled::NoCollision, Rule.bCollision);

        const FBoxSphereBounds Bounds = Rule.Mesh->GetBounds();
        for (int32 Index = 0; Index < Count; ++Index)
        {
            FTransform Transform;
            (*Found)->GetInstanceTransform(Index, Transform, true);
            const FVector Base = Transform.TransformPosition(FVector(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - Bounds.BoxExtent.Z));
            OffGround += FMath::Abs(Base.Z - Arena.GetGroundZAt(Base)) > 1.0 ? 1 : 0;

            FIntPoint Cell;
            OnSlope += Arena.WorldToCell(Base, Cell) && Arena.Terrain->IsRamp(Cell) ? 1 : 0;

            if (Rule.bCollision)
            {
                // A circle inside the footprint is enough to show two props share a spot.
                Solids.Add({ Base, Rule.Settings.FootprintCells * Arena.CellSize * 0.5 * (1.0 - Rule.Jitter) });
                NearStart += FVector::Dist2D(Base, Start) < Level->StartClearanceCells * Arena.CellSize ? 1 : 0;
            }
            else
            {
                for (const FSolid& Solid : Solids)
                {
                    GrassInSolids += FVector::Dist2D(Base, Solid.Centre) < Solid.Radius * 0.9 ? 1 : 0;
                }
            }
        }
    }

    int32 Overlaps = 0;
    for (int32 A = 0; A < Solids.Num(); ++A)
    {
        for (int32 B = A + 1; B < Solids.Num(); ++B)
        {
            Overlaps += FVector::Dist2D(Solids[A].Centre, Solids[B].Centre) < Solids[A].Radius + Solids[B].Radius ? 1 : 0;
        }
    }

    TestEqual(TEXT("Everything stands on the ground"), OffGround, 0);
    TestEqual(TEXT("Nothing stands on a slope"), OnSlope, 0);
    TestEqual(TEXT("Nothing solid stands where the player starts"), NearStart, 0);
    TestEqual(TEXT("No two solid props share a spot"), Overlaps, 0);
    TestEqual(TEXT("No grass grows inside a solid prop"), GrassInSolids, 0);

    // The ground: one material for tops and cliffs, stone around the ruins and nowhere else.
    auto CheckGround = [&](const TCHAR* When)
    {
        UMaterialInterface* Forest = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Terrain/MI_TerrainForest.MI_TerrainForest"));
        if (!TestNotNull(TEXT("The forest material exists"), Forest))
        {
            return;
        }

        TArray<UHierarchicalInstancedStaticMeshComponent*> Ground;
        Renderer->GetComponents(Ground);
        int32 Dressed = 0;
        int32 Stone = 0;
        int32 Stray = 0;
        for (const UHierarchicalInstancedStaticMeshComponent* Component : Ground)
        {
            if (Component->GetMaterial(0) != Forest)
            {
                continue;
            }

            ++Dressed;
            for (int32 Index = 0; Index < Component->GetInstanceCount(); ++Index)
            {
                const float* Data = &Component->PerInstanceSMCustomData[Index * FTerrainBuilder::NumSurfaceData];
                if (Data[3] + Data[4] + Data[5] + Data[6] <= 0.0f)
                {
                    continue;
                }

                ++Stone;
                FTransform Block;
                Component->GetInstanceTransform(Index, Block, true);
                bool bNearRuin = false;
                for (const FEnvironmentAssetRule& Rule : Level->Rules)
                {
                    for (const UHierarchicalInstancedStaticMeshComponent* Props : Components)
                    {
                        for (int32 Prop = 0; Rule.StoneRadius > 0.0f && !bNearRuin && Props->GetStaticMesh() == Rule.Mesh && Prop < Props->GetInstanceCount(); ++Prop)
                        {
                            FTransform Ruin;
                            Props->GetInstanceTransform(Prop, Ruin, true);
                            bNearRuin = FVector::Dist2D(Ruin.GetLocation(), Block.GetLocation()) < Rule.StoneRadius + Arena.CellSize;
                        }
                    }
                }
                Stray += bNearRuin ? 0 : 1;
            }
        }
        TestEqual(*FString::Printf(TEXT("%s: tops and cliffs are one component each, with the forest material itself"), When), Dressed, 2);
        TestTrue(*FString::Printf(TEXT("%s: there is stone"), When), Stone > 0);
        TestEqual(*FString::Printf(TEXT("%s: and only around ruins"), When), Stray, 0);
    };
    CheckGround(TEXT("Built"));
    const double RebuildStarted = FPlatformTime::Seconds();
    Renderer->RebuildMap();
    AddInfo(FString::Printf(TEXT("Rebuilding the map took %.0f ms."), (FPlatformTime::Seconds() - RebuildStarted) * 1000.0));
    CheckGround(TEXT("Rebuilt"));

    // No props, but still grass.
    Editable->PropAmount = 0.0f;
    Populator->Populate();
    Components.Reset();
    Populator->GetComponents(Components);
    TestEqual(TEXT("With no props only the grass is left"), Components.Num(), 1);

    // Another level goes back to the shared rules.
    Selection->SelectLevel(UGrantMoneyLevelSelection::PlainsId);
    Selection->ApplyToWorld(World);
    Renderer->RebuildMap();
    Populator->Populate();
    Components.Reset();
    Populator->GetComponents(Components);
    TestEqual(TEXT("Plains uses the shared rule only"), Components.Num(), 1);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
