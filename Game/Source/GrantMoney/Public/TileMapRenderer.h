#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TerrainTypes.h"
#include "TileMapRenderer.generated.h"

class FTerrainHeightField;
struct FGrantMoneyLevelDefinition;
class USceneComponent;
class UStaticMesh;
class UMaterialInterface;

UCLASS()
class GRANTMONEY_API ATileMapRenderer : public AActor
{
    GENERATED_BODY()

public:
    ATileMapRenderer();

    // Which registered map (see MapArrays.cpp) to build. Previewed in the
    // editor viewport at edit time and rebuilt when gameplay starts.
    UPROPERTY(
        EditAnywhere,
        Category = "Map",
        meta = (ClampMin = "1")
    )
    int32 LevelToRender = 1;

    // Builds a 3D wall along the exposed edges of the playable area.
    UPROPERTY(EditAnywhere, Category = "Boundary")
    bool bGenerateBoundaries = true;

    // Wall height in Unreal units.
    UPROPERTY(
        EditAnywhere,
        Category = "Boundary",
        meta = (ClampMin = "1.0", EditCondition = "bGenerateBoundaries")
    )
    float WallHeight = 300.0f;

    // Wall thickness in Unreal units.
    UPROPERTY(
        EditAnywhere,
        Category = "Boundary",
        meta = (ClampMin = "1.0", EditCondition = "bGenerateBoundaries")
    )
    float WallThickness = 20.0f;

    // Optional wall material. If empty, the cube's default material is used.
    // A custom material must enable "Used with Instanced Static Meshes".
    UPROPERTY(
        EditAnywhere,
        Category = "Boundary",
        meta = (EditCondition = "bGenerateBoundaries")
    )
    TObjectPtr<UMaterialInterface> BoundaryMaterial;

    // Adds an invisible blocking slab under every playable cell. The tile meshes
    // themselves have no collision.
    UPROPERTY(EditAnywhere, Category = "Collision")
    bool bGenerateGroundCollision = true;

    // Slab thickness in Unreal units. The top surface sits at the tile height (Z = 0).
    UPROPERTY(
        EditAnywhere,
        Category = "Collision",
        meta = (ClampMin = "1.0", EditCondition = "bGenerateGroundCollision")
    )
    float GroundCollisionThickness = 20.0f;

    // Collision profile applied to the ground slabs. Change this to experiment
    // with different blocking rules without touching code.
    UPROPERTY(
        EditAnywhere,
        Category = "Collision",
        meta = (EditCondition = "bGenerateGroundCollision")
    )
    FName GroundCollisionProfile = TEXT("BlockAll");

    // Raises the map into blocky hills, plateaus and ramps generated from Terrain Settings (SCRUM-X2).
    // Off = the flat map exactly as before. Generated maps (Highlands) always draw their ground as
    // blocks; with this off they are simply flat.
    UPROPERTY(EditAnywhere, Category = "Terrain")
    bool bGenerateTerrain = false;

    // How the hills are generated. The same seed always gives the same hills.
    UPROPERTY(EditAnywhere, Category = "Terrain", meta = (EditCondition = "bGenerateTerrain"))
    FTerrainSettings TerrainSettings;

    // How much wider each cell is than 100 units: 2 makes the whole map twice as wide and as long.
    // Set by the level definition. Heights do not change.
    UPROPERTY(EditAnywhere, Category = "Map", meta = (ClampMin = "0.5", ClampMax = "4.0"))
    float CellScale = 1.0f;

    // Colours (or real materials) of the terrain blocks.
    UPROPERTY(EditAnywhere, Category = "Terrain")
    FTerrainTheme TerrainTheme;

#if WITH_EDITORONLY_DATA
    // Draws the map in the editor viewport while editing the level.
    // The preview is never saved; gameplay always builds a fresh copy.
    UPROPERTY(EditAnywhere, Category = "Map")
    bool bPreviewInEditor = true;
#endif

    // Clears and rebuilds the generated tiles and walls.
    // Shows up as a "Rebuild Map" button in the Details panel.
    UFUNCTION(CallInEditor, Category = "Map")
    void RebuildMap();

    // World position of a cell's centre at tile height. Cells use the same
    // [X][Y] indices as FGrantMoneyMapData.
    FVector GetCellWorldLocation(const FIntPoint& Cell) const;

    // World position of the ground surface at a cell's centre: GetCellWorldLocation raised by the
    // terrain. The same as GetCellWorldLocation on a flat level.
    FVector GetCellSurfaceLocation(const FIntPoint& Cell) const;

    // True if this level's ground is built from terrain blocks (hills on, or a generated map).
    bool HasTerrain() const;

    // The level's terrain heights, or null on a flat level. Generated on first use from the level and
    // Terrain Settings, so it is available before the map is built (the player is spawned earlier).
    // Most code should go through FSpawnArena (FromRenderer fills its Terrain) or the queries below.
    TSharedPtr<const FTerrainHeightField> GetTerrain() const;

    // World Z of the ground surface at a world position: the one place to ask "how high is the ground
    // here". Follows hills and ramps. The tile height on a flat level, off the map and on
    // non-playable cells.
    double GetGroundHeightAt(const FVector2D& WorldXY) const;

    // The first TileMapRenderer in a world, or null.
    static ATileMapRenderer* Find(const UWorld* World);

    // GetGroundHeightAt on the world's renderer. Returns the location's own Z if the world has none.
    static double GetGroundHeightInWorld(const UWorld* World, const FVector& WorldLocation);

    // Makes this renderer build a level definition: its map, hills and colours. Call before the map
    // is built (the GameMode does, from UGrantMoneyLevelSelection); call RebuildMap after to apply it
    // to a map that is already built.
    void ApplyLevelDefinition(const FGrantMoneyLevelDefinition& Definition);

    // Stone paving on the ground, for a theme with a Surface Material. Kept through a rebuild, replaced by
    // the next call, and dropped when another level is applied. The scenery calls it for its ruins.
    void SetStonePatches(const TArray<FTerrainStonePatch>& Patches);

    // How far the visible block tops sit below the surface when tile textures are drawn on them.
    static constexpr float TileOverTerrainInset = 1.5f;

    // Width of one map cell in Unreal units (the grid spacing GetCellWorldLocation uses).
    float GetCellSize() const { return TileSize * FMath::Max(0.1f, CellScale); }

    // True once the map, its ground collision and its walls have been built (at BeginPlay in a
    // game world). False before that, after the map is cleared, and when the build failed.
    // Gameplay that traces against the ground should wait for it.
    bool IsMapReady() const { return bMapReady; }

    virtual void OnConstruction(const FTransform& Transform) override;

    // ComponentTags entry on every generated component, so they can be found
    // and cleared again (also on a PIE copy of the actor).
    static const FName GeneratedComponentTag;

#if WITH_EDITOR
    virtual void PostEditChangeProperty(
        FPropertyChangedEvent& PropertyChangedEvent
    ) override;

    virtual void PostEditUndo() override;
#endif

protected:
    virtual void BeginPlay() override;

private:

    // Root component that the generated tile components attach to.
    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    // A simple flat Unreal plane used for every map tile.
    UPROPERTY()
    TObjectPtr<UStaticMesh> TilePlaneMesh;

    // Built-in cube used for boundary wall segments.
    UPROPERTY()
    TObjectPtr<UStaticMesh> BoundaryCubeMesh;

    // The engine's BasicShapeMaterial ("Color" parameter): the placeholder colour of terrain blocks.
    UPROPERTY()
    TObjectPtr<UMaterialInterface> TerrainColorMaterial;

    // Terrain surface materials the level definitions name by path. Held here so a packaged game has them.
    UPROPERTY()
    TArray<TObjectPtr<UMaterialInterface>> LevelSurfaceMaterials;

    // Base material containing the "TileTexture" parameter.
    UPROPERTY()
    TObjectPtr<UMaterialInterface> TileBaseMaterial;

    // Builds the TileGen map selected by LevelToRender.
    // Expects a clean actor; RebuildMap clears first.
    void BuildMap();

    // Adds one hidden collision-only instance per transform (one per playable cell).
    void BuildGroundCollision(const TArray<FTransform>& TileTransforms);

    // Destroys every component that BuildMap created.
    void ClearGeneratedComponents();

#if WITH_EDITOR
    // True for editor (non-game) worlds where the preview should be drawn.
    bool IsEditorPreviewWorld() const;

    // Set by OnConstruction so PostEditChangeProperty does not rebuild twice.
    bool bConstructedDuringEdit = false;
#endif

    TArray<FTerrainStonePatch> StonePatches;

    // Set at the end of a successful BuildMap, cleared by ClearGeneratedComponents.
    bool bMapReady = false;

    // The terrain GetTerrain generated, and what it was generated from (to notice a change).
    mutable TSharedPtr<FTerrainHeightField> CachedTerrain;
    mutable FTerrainSettings CachedTerrainSettings;
    mutable int32 CachedTerrainLevel = 0;
    mutable bool bCachedTerrainHills = false;

    // Unreal uses centimeters.
    // The built-in plane is approximately 100 x 100 Unreal units. The width of a cell at CellScale 1:
    // use GetCellSize() for anything placed on the map.
    static constexpr float TileSize = 100.0f;
};