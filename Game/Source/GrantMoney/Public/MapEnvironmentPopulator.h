#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnvironmentTypes.h"
#include "EnvironmentPlacer.h"
#include "MapEnvironmentPopulator.generated.h"

class USceneComponent;
class UHierarchicalInstancedStaticMeshComponent;
struct FGrantMoneyMapData;

// Thin spawner: asks FEnvironmentPlacer where every rule's assets go (one
// joint pass, so rules never overlap and shared tiles are split by Weight),
// then renders each rule's asset at its cells.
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

    // World units per cell. MUST match TileMapRenderer::TileSize (100),
    // which is private there, so it is duplicated here.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (ClampMin = "1.0"))
    float TileSize = 100.0f;

    // Seed for deciding which rule owns each cell of a tile that several rules
    // share (the Weight split). Change it to reshuffle the mix without
    // touching any rule's own Seed.
    UPROPERTY(EditAnywhere, Category = "Environment")
    int32 WeightSeed = 12345;

    // When true (default), every Play picks fresh random seeds for the weight
    // split and for each rule, so each run gets a new layout. The seeds used
    // are logged so a layout you like can be reproduced. When false, the
    // WeightSeed above and each rule's Seed are used exactly as written.
    UPROPERTY(EditAnywhere, Category = "Environment")
    bool bRandomizeSeedsOnPlay = true;

    // Weight seed used by the most recent Populate (read-only).
    UPROPERTY(VisibleInstanceOnly, Transient, Category = "Environment")
    int32 LastUsedWeightSeed = 0;

    // Add one rule per asset type (trees on grass, rocks on stone, ...).
    // Rules that share a tile ID split it by Weight. Earlier rules claim
    // space first.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (TitleProperty = "Label"))
    TArray<FEnvironmentAssetRule> Rules;

    // Removes everything previously generated, then rebuilds from all rules.
    void Populate();

#if WITH_EDITORONLY_DATA
    // Creates and saves a standalone fixed level using the configured seeds and rules.
    UPROPERTY(EditAnywhere, Category = "Export", meta = (DisplayName = "Export Package Path"))
    FString ExportPackagePath = TEXT("/Game/Maps/Map_Fixed");
#endif

#if WITH_EDITOR
    UFUNCTION(CallInEditor, Category = "Export")
    void ExportFixedLevel();
#endif

    // Removes generated instances and spawned actors.
    void ClearPopulated();

protected:
    virtual void BeginPlay() override;

private:
    // Renders the placements the joint pass produced for one rule.
    // Returns how many assets were placed.
    int32 PopulateRule(int32 RuleIndex, const TArray<FEnvironmentPlacement>& Placements, int32 Seed);

    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> RuleComponents;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> SpawnedActors;
};
