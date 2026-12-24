#include "MapEnvironmentPopulator.h"

#include "EnvironmentPlacer.h"
#include "MapArrays.h"
#include "PhysicsProp.h"
#include "PlayerSpawnResolver.h"
#include "TerrainHeightField.h"
#include "TileMapRenderer.h"

#include "Components/SceneComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

AMapEnvironmentPopulator::AMapEnvironmentPopulator()
{
    PrimaryActorTick.bCanEverTick = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    LevelRules.Add(MakeHighlandsRules());
}

FEnvironmentLevelRules AMapEnvironmentPopulator::MakeHighlandsRules()
{
    FEnvironmentLevelRules Level;
    Level.Label = TEXT("Highlands");
    Level.MapLevel = FMapArrays::HighlandsLevel;

    // The rules below are a full map; this is how much of it is used.
    Level.PropAmount = 0.4f;
    Level.GroundCoverAmount = 0.6f;

    // Every mesh keeps its own size (the assets are modelled at real size), on 2 m cells. Spacing is the
    // free cells kept around it. Connectivity is left out: with free cells around every solid prop the map
    // cannot be split, and the check would cost seconds on a map this size.
    auto Add = [&Level](const TCHAR* Label, const TCHAR* Path, int32 Seed, int32 MaxCount, int32 Footprint, int32 Spacing, FVector2D Scale) -> FEnvironmentAssetRule&
    {
        FEnvironmentAssetRule& Rule = Level.Rules.AddDefaulted_GetRef();
        ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Finder(Path);
        Rule.Label = Label;
        Rule.Mesh = Finder.Get();
        Rule.bFitToFootprint = false;
        Rule.ScaleVariation = Scale;
        Rule.bCollision = true;
        Rule.MaxCount = MaxCount;
        Rule.Settings.Seed = Seed;
        Rule.Settings.Density = 1.0f;
        Rule.Settings.FootprintCells = Footprint;
        Rule.Settings.MinSpacingCells = Spacing;
        Rule.Settings.bPreserveConnectivity = false;
        return Rule;
    };

    // Towers first, as they need the most room, then the largest: later rules fill in around the earlier ones.
    Add(TEXT("Tower Ruins"), TEXT("/Game/Environment/Ruins/SM_TowerRuin01.SM_TowerRuin01"), 1101, 7, 3, 16, FVector2D(1.0, 1.2));
    Add(TEXT("Huge Rocks"), TEXT("/Game/Environment/Rocks/SM_RockFormation01.SM_RockFormation01"), 1104, 24, 8, 2, FVector2D(2.0, 3.0));
    Add(TEXT("Wall Ruins"), TEXT("/Game/Environment/Ruins/SM_WallRuin01.SM_WallRuin01"), 1102, 18, 3, 4, FVector2D(0.9, 1.1));
    // The long square stone, standing on its end.
    FEnvironmentAssetRule& Pillars = Add(TEXT("Stone Pillars"), TEXT("/Game/Environment/Ruins/SM_StoneWall01.SM_StoneWall01"), 1103, 22, 2, 4, FVector2D(1.2, 1.6));
    Pillars.MeshRotation = FRotator(90.0f, 0.0f, 0.0f);
    Pillars.Movement = EEnvironmentMovement::KnockOver;
    Add(TEXT("Boulders"), TEXT("/Game/Environment/Rocks/SM_Boulder02.SM_Boulder02"), 1105, 60, 2, 2, FVector2D(0.7, 1.3));
    Add(TEXT("Round Boulders"), TEXT("/Game/Environment/Rocks/SM_Boulder03.SM_Boulder03"), 1106, 60, 2, 2, FVector2D(0.8, 1.6)).Movement = EEnvironmentMovement::Push;
    Add(TEXT("Flat Stones"), TEXT("/Game/Environment/Rocks/SM_Boulder01.SM_Boulder01"), 1107, 60, 2, 2, FVector2D(0.7, 1.4));
    Add(TEXT("Round Trees"), TEXT("/Game/Environment/Trees/SM_Tree01.SM_Tree01"), 1108, 260, 2, 1, FVector2D(0.8, 1.3)).Jitter = 0.3f;
    Add(TEXT("Tall Trees"), TEXT("/Game/Environment/Trees/SM_Tree02.SM_Tree02"), 1109, 260, 2, 1, FVector2D(0.8, 1.4)).Jitter = 0.4f;

    // Tufts stand anywhere on a cell nothing solid took. No shadows and not drawn far away: there are
    // tens of thousands.
    FEnvironmentAssetRule& Grass = Add(TEXT("Grass"), TEXT("/Game/Environment/Grass/SM_GrassClump.SM_GrassClump"), 1110, 0, 1, 0, FVector2D(1.0, 2.0));
    Grass.bCollision = false;
    Grass.Scale = 0.75f;
    Grass.bCastShadow = false;
    Grass.CullDistance = 9000.0f;
    Grass.CountPerSpot = 3;
    Grass.Jitter = 0.8f;
    Grass.Settings.Density = 0.45f;

    return Level;
}

const FEnvironmentLevelRules* AMapEnvironmentPopulator::FindLevelRules(int32 MapLevel) const
{
    return LevelRules.FindByPredicate([MapLevel](const FEnvironmentLevelRules& Entry) { return Entry.MapLevel == MapLevel; });
}

void AMapEnvironmentPopulator::InitTakenCells(const FGrantMoneyMapData& MapData, int32 StartClearanceCells, FTakenCells& OutTaken) const
{
    const int32 W = MapData.Width;
    const int32 H = MapData.Height;
    OutTaken.ForAll.Init(0, W * H);

    const ATileMapRenderer* Renderer = ATileMapRenderer::Find(GetWorld());
    const TSharedPtr<const FTerrainHeightField> Terrain =
        (Renderer && Renderer->LevelToRender == LevelToRender) ? Renderer->GetTerrain() : nullptr;

    // Slopes stay free, and with a solid rule's spacing so does the way on to them.
    if (Terrain.IsValid())
    {
        for (int32 X = 0; X < W; ++X)
        {
            for (int32 Y = 0; Y < H; ++Y)
            {
                OutTaken.ForAll[X * H + Y] = Terrain->IsRamp(FIntPoint(X, Y)) ? 1 : 0;
            }
        }
    }

    OutTaken.ForSolid = OutTaken.ForAll;

    FIntPoint Start(W / 2, H / 2);

    if (Terrain.IsValid())
    {
        Start = Terrain->GetStartCell();
    }
    else
    {
        const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(MapData);
        Start = SafeCells.IsEmpty() ? Start : SafeCells[0];
    }

    for (int32 X = FMath::Max(0, Start.X - StartClearanceCells); X <= FMath::Min(W - 1, Start.X + StartClearanceCells); ++X)
    {
        for (int32 Y = FMath::Max(0, Start.Y - StartClearanceCells); Y <= FMath::Min(H - 1, Start.Y + StartClearanceCells); ++Y)
        {
            OutTaken.ForSolid[X * H + Y] = 1;
        }
    }
}

void AMapEnvironmentPopulator::BeginPlay()
{
    Super::BeginPlay();
    Populate();
}

void AMapEnvironmentPopulator::ClearPopulated()
{
    for (const TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& Component : RuleComponents)
    {
        if (Component)
        {
            Component->DestroyComponent();
        }
    }

    RuleComponents.Reset();

    for (const TObjectPtr<AActor>& SpawnedActor : SpawnedActors)
    {
        if (IsValid(SpawnedActor))
        {
            SpawnedActor->Destroy();
        }
    }

    SpawnedActors.Reset();
}

void AMapEnvironmentPopulator::Populate()
{
    ClearPopulated();

    // A generated map takes its outline from the renderer's seed, so let the renderer settle that
    // first: this actor may begin play before it.
    ATileMapRenderer* Renderer = ATileMapRenderer::Find(GetWorld());
    StonePatches.Reset();

    if (Renderer && Renderer->LevelToRender == LevelToRender)
    {
        Renderer->GetTerrain();
    }

    // A level with scenery of its own uses that instead of the shared rules.
    const FEnvironmentLevelRules* OwnRules = FindLevelRules(LevelToRender);
    const TArray<FEnvironmentAssetRule>& ActiveRules = OwnRules ? OwnRules->Rules : Rules;

    FGrantMoneyMapData MapData;

    if (!FMapArrays::GetMap(LevelToRender, MapData))
    {
        UE_LOG(LogTemp, Error,
            TEXT("MapEnvironmentPopulator: level %d is not registered in MapArrays."), LevelToRender);
        return;
    }

    // Print this level's tile table, and which rules use each tile, so
    // Placeable Tile Ids can be chosen.
    for (int32 TileId = 1; TileId < 64; ++TileId)
    {
        const TCHAR* Path = FMapArrays::GetTileAsset(LevelToRender, TileId);

        if (!Path)
        {
            continue;
        }

        FString Users;
        int32 UserCount = 0;

        for (int32 i = 0; i < ActiveRules.Num(); ++i)
        {
            if (ActiveRules[i].bEnabled && ActiveRules[i].Settings.PlaceableTileIds.Contains(TileId))
            {
                Users += (UserCount > 0 ? TEXT(", ") : TEXT("")) + ActiveRules[i].Label;
                ++UserCount;
            }
        }

        UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator: Level %d Tile ID %d = %s [used by: %s]"),
            LevelToRender, TileId, Path, UserCount > 0 ? *Users : TEXT("no rule"));

        if (UserCount > 1 && !OwnRules)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("MapEnvironmentPopulator: Tile ID %d is used by several rules (%s). Their assets may overlap."),
                TileId, *Users);
        }
    }

    if (ActiveRules.Num() == 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("MapEnvironmentPopulator: no Rules configured. Add a rule in the Details panel."));
        return;
    }

    FTakenCells Taken;

    if (OwnRules)
    {
        InitTakenCells(MapData, OwnRules->StartClearanceCells, Taken);
    }

    int32 Total = 0;

    for (const FEnvironmentAssetRule& Rule : ActiveRules)
    {
        Total += OwnRules ? PopulateRule(OwnRules->ApplyAmount(Rule), MapData, &Taken) : PopulateRule(Rule, MapData, nullptr);
    }

    if (Renderer && Renderer->LevelToRender == LevelToRender)
    {
        Renderer->SetStonePatches(StonePatches);
    }

    UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator finished. Placed %d assets across %d rules (Level %d)."),
        Total, ActiveRules.Num(), LevelToRender);
}

int32 AMapEnvironmentPopulator::PopulateRule(const FEnvironmentAssetRule& Rule, const FGrantMoneyMapData& MapData, FTakenCells* Taken)
{
    if (!Rule.bEnabled)
    {
        return 0;
    }

    UStaticMesh* Mesh = Rule.Mesh;
    const bool bUseActor = (Rule.ActorClass != nullptr);

    if (!bUseActor && !Mesh)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("MapEnvironmentPopulator: rule '%s' has no Mesh or Actor Class. Skipped."), *Rule.Label);
        return 0;
    }

    if (Rule.Settings.PlaceableTileIds.Num() == 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("MapEnvironmentPopulator: rule '%s' has no Placeable Tile Ids, so nothing will be placed."),
            *Rule.Label);
        return 0;
    }

    // On a level with terrain (SCRUM-X2) props stand on the blocks. Null on a flat level.
    const ATileMapRenderer* Renderer = ATileMapRenderer::Find(GetWorld());
    const TSharedPtr<const FTerrainHeightField> Terrain =
        (Renderer && Renderer->LevelToRender == LevelToRender) ? Renderer->GetTerrain() : nullptr;
    int32 SkippedOnSlopes = 0;

    // Wider cells spread the props out; the props themselves keep their size (the fit below uses TileSize).
    const float CellWidth = (Renderer && Renderer->LevelToRender == LevelToRender) ? TileSize * Renderer->CellScale : TileSize;

    // Placement logic is unchanged: where assets may go is decided entirely
    // by FEnvironmentPlacer using this rule's settings.
    TArray<FEnvironmentPlacement> Placements;

    const TArray<uint8>* TakenCells = Taken ? (Rule.bCollision ? &Taken->ForSolid : &Taken->ForAll) : nullptr;

    if (!FEnvironmentPlacer::Populate(MapData, Rule.Settings, Placements, TakenCells))
    {
        UE_LOG(LogTemp, Error, TEXT("MapEnvironmentPopulator: rule '%s': map data was invalid."), *Rule.Label);
        return 0;
    }

    // Visual-only randomness (yaw, scale) uses its own stream so it can never
    // influence placement. Both values are always drawn, in a fixed order, so
    // toggling bRandomYaw does not change the scale sequence. Jitter has its own stream too, so it does
    // not change how anything is turned or sized.
    FRandomStream Visual(static_cast<int32>(static_cast<uint32>(Rule.Settings.Seed) ^ 0x9E3779B9u));
    FRandomStream JitterStream(static_cast<int32>(static_cast<uint32>(Rule.Settings.Seed) ^ 0x7F4A7C15u));
    const int32 CountPerSpot = FMath::Clamp(Rule.CountPerSpot, 1, 16);
    int32 SpotsUsed = 0;

    const float ScaleLo = FMath::Min(Rule.ScaleVariation.X, Rule.ScaleVariation.Y);
    const float ScaleHi = FMath::Max(Rule.ScaleVariation.X, Rule.ScaleVariation.Y);

    // Mesh bounds are used to center the mesh on its cell and sit it on the
    // ground no matter where its pivot is.
    FBoxSphereBounds Bounds(ForceInit);

    if (Mesh)
    {
        Bounds = FBoxSphereBounds(Mesh->GetBoundingBox().TransformBy(FTransform(Rule.MeshRotation)));
    }

    TArray<FTransform> Transforms;
    Transforms.Reserve(Placements.Num() * CountPerSpot);

    for (const FEnvironmentPlacement& P : Placements)
    {
        if (Rule.MaxCount > 0 && SpotsUsed >= Rule.MaxCount)
        {
            break;
        }

        // TileMapRenderer puts cell (X,Y)'s CENTER at (X*CellWidth, Y*CellWidth),
        // so a multi-cell footprint's center is offset by (Footprint-1)/2 cells.
        const float CenterX = (P.CellX + (P.FootprintCells - 1) * 0.5f) * CellWidth;
        const float CenterY = (P.CellY + (P.FootprintCells - 1) * 0.5f) * CellWidth;

        // Terrain: the prop needs one flat height under its whole footprint (no ramp, no cliff
        // through it), and stands at that height.
        float SurfaceHeight = 0.0f;
        const bool bFits = !Terrain.IsValid()
            || FEnvironmentTerrainFit::GetFootprintHeight(*Terrain, P, SurfaceHeight);

        for (int32 Copy = 0; Copy < CountPerSpot; ++Copy)
        {
            // Drawn even for a spot that is then skipped, so skipping one does not change how the
            // others look.
            const float YawRoll = Visual.FRand();
            const float ScaleRoll = Visual.FRand();

            if (!bFits)
            {
                continue;
            }

            const float Yaw = Rule.bRandomYaw ? YawRoll * 360.0f : 0.0f;
            float Uniform = Rule.Scale * FMath::Lerp(ScaleLo, ScaleHi, ScaleRoll);

            const FRotator Rotation(0.0f, Yaw, 0.0f);
            FVector Location(CenterX, CenterY, Rule.ZOffset + SurfaceHeight);

            if (Rule.Jitter > 0.0f)
            {
                const float Range = Rule.Jitter * P.FootprintCells * CellWidth;
                Location.X += (JitterStream.FRand() - 0.5f) * Range;
                Location.Y += (JitterStream.FRand() - 0.5f) * Range;
            }

            if (!bUseActor && Mesh)
            {
                if (Rule.bFitToFootprint)
                {
                    const float MeshSize = FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * 2.0f;

                    if (MeshSize > KINDA_SMALL_NUMBER)
                    {
                        Uniform *= (P.FootprintCells * TileSize * Rule.FitFill) / MeshSize;
                    }
                }

                // Move the bounds center onto the cell center and the bounds
                // bottom onto the ground.
                const FVector Offset(-Bounds.Origin.X, -Bounds.Origin.Y, -(Bounds.Origin.Z - Bounds.BoxExtent.Z));
                Location += Rotation.RotateVector(Offset * Uniform);
            }

            Transforms.Emplace(Rotation.Quaternion() * Rule.MeshRotation.Quaternion(), Location, FVector(Uniform));
        }

        if (!bFits)
        {
            ++SkippedOnSlopes;
            continue;
        }

        ++SpotsUsed;

        if (Rule.StoneRadius > 0.0f)
        {
            StonePatches.Add({ GetActorTransform().TransformPosition(FVector(CenterX, CenterY, SurfaceHeight)), Rule.StoneRadius });
        }

        // Later rules of the same level keep off what a solid prop stands on.
        if (Taken && Rule.bCollision)
        {
            for (int32 X = P.CellX; X < P.CellX + P.FootprintCells; ++X)
            {
                for (int32 Y = P.CellY; Y < P.CellY + P.FootprintCells; ++Y)
                {
                    Taken->ForAll[X * MapData.Height + Y] = 1;
                    Taken->ForSolid[X * MapData.Height + Y] = 1;
                }
            }
        }
    }

    if (SkippedOnSlopes > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("MapEnvironmentPopulator: rule '%s' skipped %d placements on ramps or cliff edges."),
            *Rule.Label, SkippedOnSlopes);
    }

    if (Transforms.Num() == 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("MapEnvironmentPopulator: rule '%s' placed 0 assets (Seed %d, Density %.2f). Check its Placeable Tile Ids."),
            *Rule.Label, Rule.Settings.Seed, Rule.Settings.Density);
        return 0;
    }

    if (bUseActor)
    {
        UWorld* World = GetWorld();

        if (!World)
        {
            return 0;
        }

        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

        for (const FTransform& Local : Transforms)
        {
            const FTransform WorldTransform = Local * GetActorTransform();

            if (AActor* Spawned = World->SpawnActor<AActor>(Rule.ActorClass, WorldTransform, Params))
            {
                SpawnedActors.Add(Spawned);
            }
        }
    }
    else if (Rule.Movement != EEnvironmentMovement::Fixed)
    {
        for (const FTransform& Local : Transforms)
        {
            const FTransform WorldTransform = Local * GetActorTransform();

            if (APhysicsProp* Prop = GetWorld()->SpawnActorDeferred<APhysicsProp>(APhysicsProp::StaticClass(), WorldTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
            {
                Prop->Setup(Mesh, Rule.Movement);
                Prop->FinishSpawning(WorldTransform);
                SpawnedActors.Add(Prop);
            }
        }
    }
    else
    {
        UHierarchicalInstancedStaticMeshComponent* Component =
            NewObject<UHierarchicalInstancedStaticMeshComponent>(this);

        AddInstanceComponent(Component);
        Component->SetupAttachment(SceneRoot);
        Component->SetStaticMesh(Mesh);
        Component->SetCastShadow(Rule.bCastShadow);

        if (Rule.CullDistance > 0.0f)
        {
            Component->SetCullDistances(FMath::RoundToInt32(Rule.CullDistance * 0.8f), FMath::RoundToInt32(Rule.CullDistance));
        }

        if (Rule.bCollision)
        {
            Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Component->SetCollisionProfileName(TEXT("BlockAll"));
        }
        else
        {
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }

        Component->RegisterComponent();
        Component->AddInstances(Transforms, false);

        RuleComponents.Add(Component);
    }

    UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator: rule '%s' placed %d assets (Seed %d, Density %.2f)."),
        *Rule.Label, Transforms.Num(), Rule.Settings.Seed, Rule.Settings.Density);

    return Transforms.Num();
}

#if !UE_BUILD_SHIPPING
namespace
{
    // "GrantMoney.Scenery 0.3 0.5": places this level's scenery again with other amounts, to find good
    // values while playing. Nothing is saved.
    FAutoConsoleCommandWithWorldAndArgs GSceneryCommand(
        TEXT("GrantMoney.Scenery"),
        TEXT("Dev only. GrantMoney.Scenery <props> [grass]: places this level's scenery again with these amounts (1 = the full numbers in Level Rules). Not saved."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
        {
            for (TActorIterator<AMapEnvironmentPopulator> It(World); It; ++It)
            {
                FEnvironmentLevelRules* Level = It->LevelRules.FindByPredicate(
                    [&It](const FEnvironmentLevelRules& Entry) { return Entry.MapLevel == It->LevelToRender; });

                if (!Level)
                {
                    UE_LOG(LogTemp, Warning, TEXT("GrantMoney.Scenery: this level uses the shared Rules, which have no amount. Change Density in each rule."));
                    continue;
                }

                if (Args.Num() > 0)
                {
                    Level->PropAmount = FMath::Clamp(FCString::Atof(*Args[0]), 0.0f, 4.0f);
                }

                if (Args.Num() > 1)
                {
                    Level->GroundCoverAmount = FMath::Clamp(FCString::Atof(*Args[1]), 0.0f, 4.0f);
                }

                It->Populate();
                UE_LOG(LogTemp, Display, TEXT("GrantMoney.Scenery: Prop Amount %.2f, Ground Cover Amount %.2f."), Level->PropAmount, Level->GroundCoverAmount);
            }
        }));
}
#endif
