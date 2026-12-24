#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "EnvironmentTypes.generated.h"

class AActor;
class UStaticMesh;

// Tunable settings for the environment placer. Editable in the Details panel
// of AMapEnvironmentPopulator.
USTRUCT(BlueprintType)
struct GRANTMONEY_API FEnvironmentSettings
{
    GENERATED_BODY()

    // Same seed + same settings + same map = identical placements.
    UPROPERTY(EditAnywhere, Category = "Environment")
    int32 Seed = 12345;

    // 0 = no blocks, 1 = as many blocks as the usable space can fit.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float Density = 0.5f;

    // Block footprint in cells (square, FootprintCells x FootprintCells).
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (ClampMin = "1", ClampMax = "16"))
    int32 FootprintCells = 1;

    // Cells of clearance kept between a block and any wall/void/map edge.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (ClampMin = "0"))
    int32 BorderPaddingCells = 1;

    // Empty cells required between two blocks.
    UPROPERTY(EditAnywhere, Category = "Environment", meta = (ClampMin = "0"))
    int32 MinSpacingCells = 1;

    // Reject any block that would split the walkable area into more pieces.
    UPROPERTY(EditAnywhere, Category = "Environment")
    bool bPreserveConnectivity = true;

    // Ground tile IDs that blocks MAY be placed on (e.g. grass). Any tile not
    // listed (roads, stone paths, borders) is off limits. IDs are specific to
    // one TileGen export: check the Output Log tile table for your level.
    // Empty list = nothing is placeable.
    UPROPERTY(EditAnywhere, Category = "Environment|Tiles")
    TArray<int32> PlaceableTileIds = { 1 };

    // Cells of clearance kept between a block and any NON-placeable walkable
    // tile (so blocks do not hug roads). 0 = may touch the road edge.
    UPROPERTY(EditAnywhere, Category = "Environment|Tiles", meta = (ClampMin = "0"))
    int32 PathClearanceCells = 1;
};

// Whether a piece of scenery can be moved by the player.
UENUM(BlueprintType)
enum class EEnvironmentMovement : uint8
{
    // Part of the level (drawn as cheap instances).
    Fixed,
    // Rolls away when the player runs into it. For round things.
    Push,
    // Stands until the player runs into it, then falls over. For tall things.
    KnockOver,
};

// One "what goes where" rule: which tiles may receive which asset.
// Example: Rule "Trees" = grass tile IDs + a tree mesh,
//          Rule "Rocks" = stone tile IDs + a rock mesh.
// The placement settings (tiles, density, spacing, seed...) are the same
// FEnvironmentSettings the placer already uses; they are NOT changed here.
USTRUCT(BlueprintType)
struct GRANTMONEY_API FEnvironmentAssetRule
{
    GENERATED_BODY()

    // Name shown in the Details panel list.
    UPROPERTY(EditAnywhere, Category = "Rule")
    FString Label = TEXT("New Rule");

    UPROPERTY(EditAnywhere, Category = "Rule")
    bool bEnabled = true;

    // Drag a Static Mesh from the Content Browser here (recommended: rendered
    // as cheap instances).
    UPROPERTY(EditAnywhere, Category = "Asset")
    TObjectPtr<UStaticMesh> Mesh;

    // Optional alternative: a Blueprint "prefab" Actor. If set, it is used
    // INSTEAD of Mesh and one Actor is spawned per placement (slower).
    UPROPERTY(EditAnywhere, Category = "Asset")
    TSubclassOf<AActor> ActorClass;

    // Mesh only: scale the mesh uniformly so its widest side fills
    // FootprintCells * TileSize * FitFill. Turn off to use the mesh's own size.
    UPROPERTY(EditAnywhere, Category = "Asset")
    bool bFitToFootprint = true;

    UPROPERTY(EditAnywhere, Category = "Asset", meta = (ClampMin = "0.1", ClampMax = "1.0", EditCondition = "bFitToFootprint"))
    float FitFill = 0.8f;

    // Extra uniform scale multiplier applied on top.
    UPROPERTY(EditAnywhere, Category = "Asset", meta = (ClampMin = "0.01"))
    float Scale = 1.0f;

    // Each placement gets a random scale multiplier between X (min) and Y (max).
    UPROPERTY(EditAnywhere, Category = "Asset")
    FVector2D ScaleVariation = FVector2D(1.0, 1.0);

    UPROPERTY(EditAnywhere, Category = "Asset")
    bool bRandomYaw = true;

    // Lift above the ground plane (world units).
    UPROPERTY(EditAnywhere, Category = "Asset")
    float ZOffset = 0.0f;

    UPROPERTY(EditAnywhere, Category = "Asset")
    bool bCollision = false;

    UPROPERTY(EditAnywhere, Category = "Asset")
    bool bCastShadow = true;

    // Not drawn beyond this distance from the camera. 0 = always drawn. For small things like grass.
    UPROPERTY(EditAnywhere, Category = "Asset", meta = (ClampMin = "0.0", Units = "cm"))
    float CullDistance = 0.0f;

    // Push and Knock Over make each one a separate physics object instead of an instance: use them for tens
    // of props, not hundreds.
    UPROPERTY(EditAnywhere, Category = "Asset")
    EEnvironmentMovement Movement = EEnvironmentMovement::Fixed;

    // Turns the mesh before it is placed, for example Pitch 90 to stand a beam on its end.
    UPROPERTY(EditAnywhere, Category = "Asset")
    FRotator MeshRotation = FRotator::ZeroRotator;

    // Paves the ground this far around each one with stone, on a level whose ground material shows stone.
    // 0 = none.
    UPROPERTY(EditAnywhere, Category = "Asset", meta = (ClampMin = "0.0", Units = "cm"))
    float StoneRadius = 0.0f;

    // Most spots this rule may use on the level. 0 = no limit (Density alone decides).
    UPROPERTY(EditAnywhere, Category = "Placement", meta = (ClampMin = "0"))
    int32 MaxCount = 0;

    // Meshes put on every spot. Use with Jitter, or they all stand in the same place.
    UPROPERTY(EditAnywhere, Category = "Placement", meta = (ClampMin = "1", ClampMax = "16"))
    int32 CountPerSpot = 1;

    // Moves each mesh a random way off the middle of its spot, so rows of cells do not show.
    // 0 = always the middle, 1 = anywhere in the footprint.
    UPROPERTY(EditAnywhere, Category = "Placement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float Jitter = 0.0f;

    // Tiles, density, seed, footprint, spacing, clearance, connectivity.
    UPROPERTY(EditAnywhere, Category = "Placement")
    FEnvironmentSettings Settings;
};

// The scenery of one level, used there INSTEAD of the populator's shared Rules. These rules also know
// about each other: nothing is placed on a spot an earlier rule took, so list the largest things first.
USTRUCT(BlueprintType)
struct GRANTMONEY_API FEnvironmentLevelRules
{
    GENERATED_BODY()

    // Name shown in the Details panel list.
    UPROPERTY(EditAnywhere, Category = "Level")
    FString Label = TEXT("New Level");

    // The map number of the level (see MapArrays.h; Highlands is 100).
    UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "1"))
    int32 MapLevel = 1;

    // How much of the solid scenery (trees, rocks, ruins: every rule with Collision on) is placed.
    // 1 = the numbers in the rules, 0.5 = half of them, 0 = none.
    UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0.0", ClampMax = "4.0", UIMax = "2.0"))
    float PropAmount = 1.0f;

    // The same for everything the player walks through (rules with Collision off, like the grass).
    UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0.0", ClampMax = "4.0", UIMax = "2.0"))
    float GroundCoverAmount = 1.0f;

    // Nothing solid is placed within this many cells of where the player starts.
    UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0"))
    int32 StartClearanceCells = 6;

    UPROPERTY(EditAnywhere, Category = "Level", meta = (TitleProperty = "Label"))
    TArray<FEnvironmentAssetRule> Rules;

    // The rule as it is placed: Max Count, or Density for a rule without one, times the amount above.
    // A rule keeps at least one spot unless the amount is 0.
    FEnvironmentAssetRule ApplyAmount(const FEnvironmentAssetRule& Rule) const
    {
        FEnvironmentAssetRule Result = Rule;
        const float Amount = Rule.bCollision ? PropAmount : GroundCoverAmount;

        if (Amount <= 0.0f)
        {
            Result.bEnabled = false;
        }
        else if (Rule.MaxCount > 0)
        {
            Result.MaxCount = FMath::Max(1, FMath::RoundToInt32(Rule.MaxCount * Amount));
        }
        else
        {
            Result.Settings.Density = FMath::Clamp(Rule.Settings.Density * Amount, 0.0f, 1.0f);
        }

        return Result;
    }
};
