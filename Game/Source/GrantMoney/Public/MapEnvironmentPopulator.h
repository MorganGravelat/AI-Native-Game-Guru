#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnvironmentTypes.h"
#include "TerrainTypes.h"
#include "MapEnvironmentPopulator.generated.h"

class USceneComponent;
class UHierarchicalInstancedStaticMeshComponent;
struct FGrantMoneyMapData;

// Thin spawner: for each rule, asks FEnvironmentPlacer where assets go (using
// that rule's settings), then renders the rule's asset at those cells.
// Place one in PlayGame at (0,0,0), next to TileMapRenderer.
UCLASS()
class GRANTMONEY_API AMapEnvironmentPopulator : public AActor
{
    GENERATED_BODY()

public:
    AMapEnvironmentPopulator();

    // Must match the TileMapRenderer's Level To Render.
    UPROPERTY(EditAnywhere, Category = "Map", meta = (ClampMin = "1"))
    int32 LevelToRender = 1;

    // World units per cell at a Cell Scale of 1. MUST match TileMapRenderer::TileSize (100),
    // which is private there, so it is duplicated here.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (ClampMin = "1.0"))
    float TileSize = 100.0f;

    // Add one rule per asset type (trees on grass, rocks on stone, ...). Used by every level that has no
    // entry in Level Rules.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (TitleProperty = "Label"))
    TArray<FEnvironmentAssetRule> Rules;

    // Levels with their own scenery. Such a level does not use Rules at all. Highlands is set up here.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (TitleProperty = "Label"))
    TArray<FEnvironmentLevelRules> LevelRules;

    // The Level Rules entry for a map number, or null if that level uses Rules.
    const FEnvironmentLevelRules* FindLevelRules(int32 MapLevel) const;

    // Removes everything previously generated, then rebuilds from all rules.
    void Populate();

    // Removes generated instances and spawned actors.
    void ClearPopulated();

protected:
    virtual void BeginPlay() override;

private:
    // Cells already used while a level's own rules are placed, indexed [X * Height + Y].
    struct FTakenCells
    {
        // Where nothing may go: slopes, and what earlier solid rules used.
        TArray<uint8> ForAll;

        // The same plus the start area, for solid rules.
        TArray<uint8> ForSolid;
    };

    // Returns how many assets were placed for the rule. Taken is null for the shared Rules, which do
    // not know about each other.
    int32 PopulateRule(const FEnvironmentAssetRule& Rule, const FGrantMoneyMapData& MapData, FTakenCells* Taken);

    // The slopes and the start area of the level being built.
    void InitTakenCells(const FGrantMoneyMapData& MapData, int32 StartClearanceCells, FTakenCells& OutTaken) const;

    // The built-in Highlands scenery. Only valid in the constructor (it finds the meshes).
    static FEnvironmentLevelRules MakeHighlandsRules();

    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> RuleComponents;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> SpawnedActors;

    // Stone paving asked for by the rules placed so far.
    TArray<FTerrainStonePatch> StonePatches;
};
