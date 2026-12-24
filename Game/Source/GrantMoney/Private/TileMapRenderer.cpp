#include "TileMapRenderer.h"

#include "GrantMoneyLevelDefinition.h"
#include "MapArrays.h"
#include "MapBoundaryGenerator.h"
#include "PlayerSpawnResolver.h"
#include "TerrainBuilder.h"
#include "TerrainHeightField.h"

#include "EngineUtils.h"

// Unreal components/assets
#include "Components/SceneComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#if WITH_EDITOR
#include "CoreGlobals.h"
#include "Engine/World.h"
#endif

const FName ATileMapRenderer::GeneratedComponentTag(TEXT("TileMapRenderer.Generated"));

namespace
{
    // Generated components are rebuilt from MapArrays whenever needed, so
    // they must never be saved into the level, copied with the actor, or
    // duplicated into PIE (BeginPlay builds its own copy there).
    void MarkAsGenerated(UActorComponent* Component)
    {
        Component->SetFlags(
            RF_Transient | RF_DuplicateTransient | RF_TextExportTransient
        );

        Component->ComponentTags.AddUnique(ATileMapRenderer::GeneratedComponentTag);
    }
}

ATileMapRenderer::ATileMapRenderer()
{
    // Our tile map does not need to execute code every frame.
    PrimaryActorTick.bCanEverTick = false;

#if WITH_EDITORONLY_DATA
    // Generated components are attached to the root and move with the actor,
    // so there is no need to rebuild the whole map every frame of a drag.
    // The construction script still runs once when the drag finishes.
    bRunConstructionScriptOnDrag = false;
#endif

    // Create a root component for this Actor.
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    // Load Unreal's built-in 100x100 plane mesh.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMeshFinder(
        TEXT("/Engine/BasicShapes/Plane.Plane")
    );

    if (PlaneMeshFinder.Succeeded())
    {
        TilePlaneMesh = PlaneMeshFinder.Object;
    }

    // Load Unreal's built-in 100x100x100 cube mesh for boundary walls.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(
        TEXT("/Engine/BasicShapes/Cube.Cube")
    );

    if (CubeMeshFinder.Succeeded())
    {
        BoundaryCubeMesh = CubeMeshFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ColorMaterialFinder(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")
    );

    if (ColorMaterialFinder.Succeeded())
    {
        TerrainColorMaterial = ColorMaterialFinder.Object;
    }

    ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> ForestFinder(
        TEXT("/Game/Environment/Terrain/MI_TerrainForest.MI_TerrainForest")
    );

    if (UMaterialInterface* Forest = ForestFinder.Get())
    {
        LevelSurfaceMaterials.Add(Forest);
    }

    // Load the tile material we created in Content/Materials.
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(
        TEXT("/Game/Materials/M_Tile.M_Tile")
    );

    if (MaterialFinder.Succeeded())
    {
        TileBaseMaterial = MaterialFinder.Object;
    }
}

void ATileMapRenderer::BeginPlay()
{
    Super::BeginPlay();

    UE_LOG(LogTemp, Warning, TEXT("TileMapRenderer starting..."));

    // BeginPlay only runs in game worlds. Rebuild rather than build so any
    // generated component that reached this actor is cleared first.
    RebuildMap();
}

void ATileMapRenderer::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

#if WITH_EDITOR
    // Runs when the actor is placed, loaded, moved, or edited in the editor.
    // Game worlds are left to BeginPlay so an actor spawned at runtime is
    // not built twice.
    if (!IsEditorPreviewWorld())
    {
        return;
    }

    bConstructedDuringEdit = true;

    if (bPreviewInEditor)
    {
        RebuildMap();
    }
    else
    {
        ClearGeneratedComponents();
    }
#endif
}

#if WITH_EDITOR
void ATileMapRenderer::PostEditChangeProperty(
    FPropertyChangedEvent& PropertyChangedEvent)
{
    bConstructedDuringEdit = false;

    // AActor reruns the construction script here (including during slider
    // drags), which calls OnConstruction and refreshes the preview.
    Super::PostEditChangeProperty(PropertyChangedEvent);

    if (bConstructedDuringEdit || !IsEditorPreviewWorld())
    {
        return;
    }

    // Fallback for edits where the engine skipped the construction script.
    const FName PropertyName = PropertyChangedEvent.GetMemberPropertyName();

    const bool bAffectsMap =
        PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, LevelToRender)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, bGenerateBoundaries)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, WallHeight)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, WallThickness)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, BoundaryMaterial)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, bGenerateGroundCollision)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, GroundCollisionThickness)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, GroundCollisionProfile)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, bGenerateTerrain)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, TerrainSettings)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, CellScale)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, TerrainTheme)
        || PropertyName == GET_MEMBER_NAME_CHECKED(ATileMapRenderer, bPreviewInEditor);

    if (!bAffectsMap)
    {
        return;
    }

    if (bPreviewInEditor)
    {
        RebuildMap();
    }
    else
    {
        ClearGeneratedComponents();
    }
}

void ATileMapRenderer::PostEditUndo()
{
    bConstructedDuringEdit = false;

    Super::PostEditUndo();

    // Undo restores the property values; make the preview match them.
    if (!bConstructedDuringEdit && IsEditorPreviewWorld())
    {
        if (bPreviewInEditor)
        {
            RebuildMap();
        }
        else
        {
            ClearGeneratedComponents();
        }
    }
}

bool ATileMapRenderer::IsEditorPreviewWorld() const
{
    // Skip the class default object and commandlets (cooking, resaving):
    // the preview is only for a person looking at a viewport.
    if (!GIsEditor || IsTemplate() || IsRunningCommandlet())
    {
        return false;
    }

    const UWorld* World = GetWorld();

    return World && !World->IsGameWorld();
}
#endif

void ATileMapRenderer::RebuildMap()
{
    ClearGeneratedComponents();
    BuildMap();
}

FVector ATileMapRenderer::GetCellWorldLocation(const FIntPoint& Cell) const
{
    // Same grid-to-local conversion BuildMap uses for the tiles.
    return GetActorTransform().TransformPosition(
        FVector(Cell.X * GetCellSize(), Cell.Y * GetCellSize(), 0.0f)
    );
}

FVector ATileMapRenderer::GetCellSurfaceLocation(const FIntPoint& Cell) const
{
    const TSharedPtr<const FTerrainHeightField> Terrain = GetTerrain();
    const double Height = Terrain.IsValid() ? Terrain->GetCellSurfaceHeight(Cell) : 0.0;

    return GetActorTransform().TransformPosition(
        FVector(Cell.X * GetCellSize(), Cell.Y * GetCellSize(), Height)
    );
}

bool ATileMapRenderer::HasTerrain() const
{
    return GetTerrain().IsValid();
}

TSharedPtr<const FTerrainHeightField> ATileMapRenderer::GetTerrain() const
{
    const bool bGeneratedMap = FMapArrays::IsGeneratedMap(LevelToRender);

    if (!bGenerateTerrain && !bGeneratedMap)
    {
        CachedTerrain.Reset();
        return nullptr;
    }

    // A generated map shapes its footprint from the same seed as its hills.
    if (bGeneratedMap)
    {
        const bool bSeedChanged = FMapArrays::GetGeneratedMapSeed(LevelToRender) != TerrainSettings.Seed;
        FMapArrays::SetGeneratedMapSeed(LevelToRender, TerrainSettings.Seed);

        if (bSeedChanged)
        {
            CachedTerrain.Reset();
        }
    }

    const bool bUpToDate = CachedTerrain.IsValid()
        && CachedTerrainLevel == LevelToRender
        && bCachedTerrainHills == bGenerateTerrain
        && FTerrainSettings::StaticStruct()->CompareScriptStruct(&CachedTerrainSettings, &TerrainSettings, 0);

    if (bUpToDate)
    {
        return CachedTerrain;
    }

    CachedTerrain.Reset();

    FGrantMoneyMapData MapData;

    if (!FMapArrays::GetMap(LevelToRender, MapData) || !MapData.IsValid())
    {
        return nullptr;
    }

    // The hills are built around the cell the player starts on (the best safe start cell), which
    // keeps a flat area there.
    const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(MapData);
    const FIntPoint Start = SafeCells.IsEmpty() ? FIntPoint(MapData.Width / 2, MapData.Height / 2) : SafeCells[0];

    // A generated map with hills off still needs its ground blocks: a terrain with no height.
    FTerrainSettings Settings = TerrainSettings;

    if (!bGenerateTerrain)
    {
        Settings.MaxHeightSteps = 0;
    }

    CachedTerrain = MakeShared<FTerrainHeightField>(FTerrainHeightField::Generate(MapData, Settings, Start));
    CachedTerrainSettings = TerrainSettings;
    CachedTerrainLevel = LevelToRender;
    bCachedTerrainHills = bGenerateTerrain;

    if (!CachedTerrain->IsValid())
    {
        CachedTerrain.Reset();
    }

    return CachedTerrain;
}

double ATileMapRenderer::GetGroundHeightAt(const FVector2D& WorldXY) const
{
    const FTransform MapToWorld = GetActorTransform();
    const TSharedPtr<const FTerrainHeightField> Terrain = GetTerrain();

    if (!Terrain.IsValid())
    {
        return MapToWorld.GetLocation().Z;
    }

    const FVector Local = MapToWorld.InverseTransformPosition(FVector(WorldXY.X, WorldXY.Y, MapToWorld.GetLocation().Z));
    const double Height = Terrain->GetSurfaceHeight(Local.X, Local.Y, GetCellSize());

    return MapToWorld.TransformPosition(FVector(Local.X, Local.Y, Height)).Z;
}

ATileMapRenderer* ATileMapRenderer::Find(const UWorld* World)
{
    if (World)
    {
        for (TActorIterator<ATileMapRenderer> It(World); It; ++It)
        {
            return *It;
        }
    }

    return nullptr;
}

double ATileMapRenderer::GetGroundHeightInWorld(const UWorld* World, const FVector& WorldLocation)
{
    const ATileMapRenderer* Renderer = Find(World);

    return Renderer ? Renderer->GetGroundHeightAt(FVector2D(WorldLocation.X, WorldLocation.Y)) : WorldLocation.Z;
}

void ATileMapRenderer::ApplyLevelDefinition(const FGrantMoneyLevelDefinition& Definition)
{
    LevelToRender = Definition.MapLevel;
    bGenerateTerrain = Definition.bGenerateTerrain;
    TerrainSettings = Definition.Terrain;
    TerrainTheme = Definition.Theme;
    CellScale = Definition.CellScale;
    CachedTerrain.Reset();
    StonePatches.Reset();

    // A generated map is shaped here, before anything reads it: the player's start cell is picked from
    // the map data before the terrain is first asked for (SCRUM-X5).
    if (FMapArrays::IsGeneratedMap(LevelToRender))
    {
        FMapArrays::SetGeneratedMapFootprint(LevelToRender, Definition.Footprint);
        FMapArrays::SetGeneratedMapSeed(LevelToRender, TerrainSettings.Seed);
    }
}

void ATileMapRenderer::SetStonePatches(const TArray<FTerrainStonePatch>& Patches)
{
    StonePatches = Patches;
    FTerrainBuilder::ApplyStone(this, StonePatches);
}

void ATileMapRenderer::ClearGeneratedComponents()
{
    bMapReady = false;

    // Find by tag rather than a cached list: the tag survives any copy of
    // the actor, so stale components are always caught.
    TArray<UActorComponent*> Generated;

    for (UActorComponent* Component : GetComponents())
    {
        if (Component && Component->ComponentHasTag(GeneratedComponentTag))
        {
            Generated.Add(Component);
        }
    }

    for (UActorComponent* Component : Generated)
    {
        RemoveInstanceComponent(Component);
        Component->DestroyComponent();
    }
}

void ATileMapRenderer::BuildGroundCollision(const TArray<FTransform>& TileTransforms)
{
    if (!BoundaryCubeMesh || TileTransforms.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("TileMapRenderer: Ground collision skipped (no cube mesh or no tiles)."));
        return;
    }

    // The engine cube is 100 units on each side.
    constexpr float GroundCollisionCubeSize = 100.0f;

    const FVector SlabScale(
        GetCellSize() / GroundCollisionCubeSize,
        GetCellSize() / GroundCollisionCubeSize,
        GroundCollisionThickness / GroundCollisionCubeSize
    );

    TArray<FTransform> SlabTransforms;
    SlabTransforms.Reserve(TileTransforms.Num());

    for (const FTransform& TileTransform : TileTransforms)
    {
        FVector SlabLocation = TileTransform.GetLocation();
        SlabLocation.Z -= GroundCollisionThickness * 0.5f;

        SlabTransforms.Emplace(FRotator::ZeroRotator, SlabLocation, SlabScale);
    }

    const FName ComponentName = MakeUniqueObjectName(
        this,
        UHierarchicalInstancedStaticMeshComponent::StaticClass(),
        TEXT("GroundCollision")
    );

    UHierarchicalInstancedStaticMeshComponent* Ground =
        NewObject<UHierarchicalInstancedStaticMeshComponent>(this, ComponentName);

    if (!Ground)
    {
        return;
    }

    MarkAsGenerated(Ground);
    AddInstanceComponent(Ground);

    Ground->SetupAttachment(SceneRoot);
    Ground->SetStaticMesh(BoundaryCubeMesh);

    // Collision only: the tile planes are what the player sees.
    Ground->SetVisibility(false);
    Ground->SetCastShadow(false);
    Ground->SetCanEverAffectNavigation(false);
    Ground->SetCollisionProfileName(GroundCollisionProfile);
    Ground->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

    Ground->RegisterComponent();
    Ground->AddInstances(SlabTransforms, false);

    UE_LOG(LogTemp, Log, TEXT("TileMapRenderer: Created %d ground collision slabs."), SlabTransforms.Num());
}

void ATileMapRenderer::BuildMap()
{
    if (!TilePlaneMesh)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("TileMapRenderer: Could not load the plane mesh.")
        );

        return;
    }

    if (!TileBaseMaterial)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("TileMapRenderer: Could not load M_Tile.")
        );

        return;
    }

    // Ask MapArrays for the selected level. For a generated map, asking for the terrain first makes
    // its footprint match the terrain seed.
    GetTerrain();

    FGrantMoneyMapData MapData;

    if (!FMapArrays::GetMap(LevelToRender, MapData))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("TileMapRenderer: Failed to load level %d. It is not registered in MapArrays."),
            LevelToRender
        );

        return;
    }

    if (!MapData.IsValid())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("TileMapRenderer: MapArrays returned invalid data for level %d (Width=%d Height=%d)."),
            LevelToRender,
            MapData.Width,
            MapData.Height
        );

        return;
    }

    // Null on a flat level. With terrain, tiles are lifted onto the blocks and the blocks are the
    // ground collision. A generated map has no tile textures: its block tops are the visible ground.
    const TSharedPtr<const FTerrainHeightField> Terrain = GetTerrain();
    const bool bGeneratedMap = FMapArrays::IsGeneratedMap(LevelToRender);

    // One instanced-mesh component will be created for each tile type.
    TMap<int32, UHierarchicalInstancedStaticMeshComponent*> TileGroups;

    // Instance transforms are collected per tile type and added in one batch,
    // so each HISM component builds its spatial tree once instead of per tile.
    TMap<int32, TArray<FTransform>> PendingTransforms;

    // Tile IDs with no usable asset path; logged once per ID, not per cell.
    TSet<int32> InvalidTileIds;

    // Location of every playable cell (Valid and Ground != 0), whether or not its
    // tile could be drawn. Matches the cells the boundary walls enclose, so the
    // floor never has a hole inside the walls.
    TArray<FTransform> PlayableCellTransforms;

    int32 TilesCreated = 0;

    // The generated data uses [x][y].
    for (int32 X = 0; X < MapData.Width; ++X)
    {
        for (int32 Y = 0; Y < MapData.Height; ++Y)
        {
            // Skip cells that TileGen says are not part of the map.
            if (MapData.Valid[X][Y] == 0)
            {
                continue;
            }

            const int32 TileId = MapData.Ground[X][Y];

            // Tile ID 0 means no ground tile.
            if (TileId == 0)
            {
                continue;
            }

            PlayableCellTransforms.Emplace(
                FRotator::ZeroRotator,
                FVector(X * GetCellSize(), Y * GetCellSize(), 0.0f),
                FVector::OneVector
            );

            if (bGeneratedMap || InvalidTileIds.Contains(TileId))
            {
                continue;
            }

            UHierarchicalInstancedStaticMeshComponent* TileGroup = nullptr;

            // Have we already created a group for this tile type?
            if (UHierarchicalInstancedStaticMeshComponent** ExistingGroup =
                TileGroups.Find(TileId))
            {
                TileGroup = *ExistingGroup;
            }
            else
            {
                // Find the texture path TileGen generated for this level.
                const TCHAR* TexturePath =
                    FMapArrays::GetTileAsset(LevelToRender, TileId);

                if (!TexturePath)
                {
                    UE_LOG(
                        LogTemp,
                        Warning,
                        TEXT("Level %d: no asset for Tile ID %d (first seen at X=%d Y=%d). Skipping all tiles with this ID."),
                        LevelToRender,
                        TileId,
                        X,
                        Y
                    );

                    InvalidTileIds.Add(TileId);
                    continue;
                }

                // First time we have encountered this Tile ID.
                // Create an instanced mesh component for it.
                // A destroyed group keeps its name until garbage collection,
                // so editor rebuilds need a unique name to avoid a clash.
                const FName ComponentName = MakeUniqueObjectName(
                    this,
                    UHierarchicalInstancedStaticMeshComponent::StaticClass(),
                    *FString::Printf(TEXT("TileGroup_%d"), TileId)
                );

                TileGroup =
                    NewObject<UHierarchicalInstancedStaticMeshComponent>(
                        this,
                        ComponentName
                    );

                MarkAsGenerated(TileGroup);
                AddInstanceComponent(TileGroup);

                TileGroup->SetupAttachment(SceneRoot);
                TileGroup->SetStaticMesh(TilePlaneMesh);

                // The tile planes are visual only; ground collision comes from BuildGroundCollision.
                TileGroup->SetCollisionEnabled(ECollisionEnabled::NoCollision);

                TileGroup->RegisterComponent();

                UTexture2D* TileTexture =
                    LoadObject<UTexture2D>(
                        nullptr,
                        TexturePath
                    );

                if (TileTexture)
                {
                    UMaterialInstanceDynamic* DynamicMaterial =
                        UMaterialInstanceDynamic::Create(
                            TileBaseMaterial,
                            this
                        );

                    if (DynamicMaterial)
                    {
                        // Only the transient tile group uses it; never save it.
                        DynamicMaterial->SetFlags(RF_Transient);

                        DynamicMaterial->SetTextureParameterValue(
                            TEXT("TileTexture"),
                            TileTexture
                        );

                        TileGroup->SetMaterial(
                            0,
                            DynamicMaterial
                        );
                    }
                }
                else
                {
                    UE_LOG(
                        LogTemp,
                        Warning,
                        TEXT("Could not load texture for Tile ID %d: %s"),
                        TileId,
                        TexturePath
                    );
                }

                TileGroups.Add(TileId, TileGroup);
            }

            // Convert TileGen's grid position into an Unreal world position.
            const FVector TileLocation(
                X * GetCellSize(),
                Y * GetCellSize(),
                0.0f
            );

            // On terrain the tile lies on top of its block (tilted on a ramp).
            const FTransform TileTransform = Terrain.IsValid()
                ? FTerrainBuilder::GetSurfacePlaneTransform(*Terrain, FIntPoint(X, Y), GetCellSize())
                : FTransform(FRotator::ZeroRotator, TileLocation, FVector(GetCellSize() / TileSize, GetCellSize() / TileSize, 1.0f));

            PendingTransforms.FindOrAdd(TileId).Add(TileTransform);

            ++TilesCreated;
        }
    }

    for (const TPair<int32, TArray<FTransform>>& Pending : PendingTransforms)
    {
        if (UHierarchicalInstancedStaticMeshComponent* const* Group =
            TileGroups.Find(Pending.Key))
        {
            (*Group)->AddInstances(Pending.Value, false);
        }
    }

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("TileMapRenderer finished. Created %d tiles."),
        TilesCreated
    );

    if (Terrain.IsValid())
    {
        // The terrain blocks are the ground: they replace the flat collision slabs. Their tops sit
        // just under the tile planes where a tile texture is drawn, so the two never flicker.
        FTerrainBuilder::Build(
            this,
            SceneRoot,
            *Terrain,
            TerrainTheme,
            BoundaryCubeMesh,
            TerrainColorMaterial,
            GetCellSize(),
            GroundCollisionThickness,
            bGeneratedMap ? 0.0f : TileOverTerrainInset,
            GroundCollisionProfile,
            GeneratedComponentTag
        );
        FTerrainBuilder::ApplyStone(this, StonePatches);
    }
    else if (bGenerateGroundCollision)
    {
        BuildGroundCollision(PlayableCellTransforms);
    }

    if (bGenerateBoundaries)
    {
        // A level's theme can paint the wall (SCRUM-X5). A Boundary Material set on the actor still wins.
        UMaterialInterface* WallMaterial = BoundaryMaterial;

        if (!WallMaterial && TerrainTheme.bTintBoundaryWall && TerrainColorMaterial)
        {
            UMaterialInstanceDynamic* TintedWall = UMaterialInstanceDynamic::Create(TerrainColorMaterial, this);

            if (TintedWall)
            {
                TintedWall->SetFlags(RF_Transient);
                TintedWall->SetVectorParameterValue(TEXT("Color"), TerrainTheme.WallColor);
                WallMaterial = TintedWall;
            }
        }

        FMapBoundaryGenerator::GenerateBoundary(
            this,
            SceneRoot,
            MapData,
            BoundaryCubeMesh,
            WallMaterial,
            GetCellSize(),
            WallHeight,
            WallThickness,
            GeneratedComponentTag,
            Terrain.Get()
        );
    }

    bMapReady = true;
}