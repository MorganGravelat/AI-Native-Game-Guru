#pragma once

#include "CoreMinimal.h"
#include "TerrainTypes.generated.h"

class UMaterialInterface;

// The overall shape of generated terrain.
UENUM(BlueprintType)
enum class ETerrainStyle : uint8
{
	// Noise terraces: many small rises and dips, with raised plateaus on top (the first version).
	Terraces,
	// A few large flat areas at different heights, separated by long cliffs and joined by wide slopes.
	// Sprawling ground with room to fight on each level.
	Regions,
};

/**
 * How a level's blocky terrain is generated (SCRUM-X2). Heights are whole steps per map cell, so the
 * result is plateaus, cliffs and ramps rather than a smooth surface. The same seed, settings and map
 * always give the same terrain.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FTerrainSettings
{
	GENERATED_BODY()

	// Same seed + same settings + same map = identical hills. Generated maps (Highlands) also shape
	// their playable footprint from it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	int32 Seed = 1337;

	// Terraces = many small rises and dips. Regions = a few large flat areas joined by wide slopes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	ETerrainStyle Style = ETerrainStyle::Terraces;

	// Height of one step in Unreal units. The player's jump clears 160, so one 100 step can be jumped
	// and two cannot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "10.0", Units = "cm"))
	float StepHeight = 100.0f;

	// Tallest ground, in steps above the lowest. 0 gives a flat map.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "0", ClampMax = "12"))
	int32 MaxHeightSteps = 4;

	// Rough width of one hill, in cells. Small = many small bumps, large = a few broad hills.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "2.0", ClampMax = "64.0"))
	float FeatureScaleCells = 14.0f;

	// How much fine detail is mixed into the broad hills. 0 = smooth outlines, 1 = ragged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Roughness = 0.35f;

	// 0 = gentle terraces that rise one step at a time. Towards 1, more of the map becomes raised
	// flat-topped plateaus with cliffs CliffHeightSteps tall.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PlateauBias = 0.6f;

	// Height of a plateau's cliff, in steps. Two or more cannot be jumped: the player needs a ramp.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "1", ClampMax = "6"))
	int32 CliffHeightSteps = 2;

	// Regions only: rough width of one flat area, in cells. Each area sits CliffHeightSteps above or
	// below its neighbours (or level with them).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain|Regions", meta = (ClampMin = "12.0", ClampMax = "96.0", EditCondition = "Style == ETerrainStyle::Regions"))
	float RegionSizeCells = 40.0f;

	// Regions only: width in cells of the slopes that join two areas.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain|Regions", meta = (ClampMin = "2", ClampMax = "16", EditCondition = "Style == ETerrainStyle::Regions"))
	int32 SlopeWidthCells = 6;

	// Cells around the player start that stay flat, so the run never begins on a cliff edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "0", ClampMax = "16"))
	int32 SafeZoneRadiusCells = 4;

	// Adds sloped ramps until every part of the map can be walked to from the start. Off = the map is
	// only guaranteed reachable by jumping one step at a time.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain|Ramps")
	bool bGenerateRamps = true;

	// Cells a ramp takes to rise one step. 2 = about 27 degrees with 100 cm cells and steps; 1 is too
	// steep to walk.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain|Ramps", meta = (ClampMin = "1", ClampMax = "4", EditCondition = "bGenerateRamps"))
	int32 RampLengthCells = 2;

	// Ramp width in cells (narrower where the wider one does not fit).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain|Ramps", meta = (ClampMin = "1", ClampMax = "4", EditCondition = "bGenerateRamps"))
	int32 RampWidthCells = 2;
};

/**
 * Colours of a level's terrain blocks. Placeholder colours go through the engine's BasicShapeMaterial;
 * assign real materials later and the colours for that part are ignored.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FTerrainTheme
{
	GENERATED_BODY()

	// Block tops (the ground the player walks on).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme")
	FLinearColor TopColor = FLinearColor(0.16f, 0.42f, 0.10f);

	// Block sides (cliff faces), below the top band.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme")
	FLinearColor SideColor = FLinearColor(0.23f, 0.13f, 0.06f);

	// How much lighter the top gets per step of height (0 = one flat colour). Makes elevation readable
	// from the top-down camera.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float HeightTint = 0.10f;

	// Brightness difference between the two shades of the checker pattern on the tops (0 = no checker).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float CheckerTint = 0.06f;

	// Thickness of the coloured top band on each block (the grass over the dirt).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme", meta = (ClampMin = "1.0", ClampMax = "100.0", Units = "cm"))
	float TopBandThickness = 20.0f;

	// Optional: one material for the whole ground, tops and cliffs, that tells them apart itself (such as
	// MI_TerrainForest). Replaces the colours and tints. The blocks give it the ground height above every
	// point and the stone amount (see FTerrainBuilder::NumSurfaceData). Top/Side Material below still win.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme")
	TSoftObjectPtr<UMaterialInterface> SurfaceMaterial;

	// Optional real material for the tops. Replaces TopColor and the tints. Must enable
	// "Used with Instanced Static Meshes".
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme")
	TObjectPtr<UMaterialInterface> TopMaterial;

	// Optional real material for the sides. Replaces SideColor. Must enable
	// "Used with Instanced Static Meshes".
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme")
	TObjectPtr<UMaterialInterface> SideMaterial;

	// On: the boundary wall is painted WallColor (SCRUM-X5), unless the renderer has its own Boundary
	// Material. Off = the wall looks as it always did.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme")
	bool bTintBoundaryWall = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme", meta = (EditCondition = "bTintBoundaryWall"))
	FLinearColor WallColor = FLinearColor(0.30f, 0.30f, 0.32f);
};

// A round patch of stone paving on the ground, for a Surface Material that shows it.
struct FTerrainStonePatch
{
	// World position of the middle. Only X and Y count.
	FVector Location = FVector::ZeroVector;

	// Full stone out to half of this, then less and less to none at the edge.
	float Radius = 0.0f;
};

// The outline a generated map's playable area is cut to (SCRUM-X5).
UENUM(BlueprintType)
enum class EFootprintShape : uint8
{
	// One irregular round island filling most of the grid (Highlands).
	Island,
	// A wide rounded square reaching almost to the grid's edge, optionally pinched in the middle into
	// two lobes joined by a pass (Desert).
	Basin,
	// A central arena with smaller arenas around it, each joined to the centre by a neck (Hell).
	Shards,
};

/**
 * How a generated map's playable footprint is shaped (SCRUM-X5). The same settings and seed always give
 * the same outline. Every shape is one connected area that never touches the grid's outer ring.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FFootprintSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint")
	EFootprintShape Shape = EFootprintShape::Island;

	// Width and height of the map's grid, in cells (one cell is 100 cm). 64 is the size of a TileGen map;
	// 192 is the largest a map can be (FGrantMoneyMapData::MaxMapSize).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint", meta = (ClampMin = "16", ClampMax = "192"))
	int32 GridSize = 64;

	// How much of the grid's half-width the shape reaches (0.3..1).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint", meta = (ClampMin = "0.3", ClampMax = "1.0"))
	float Fill = 0.92f;

	// How ragged the edge is (0 = smooth, 1 = very ragged).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Irregularity = 0.45f;

	// Basin only: how far the middle is squeezed in (0 = one open basin, 0.8 = two lobes and a narrow pass).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint", meta = (ClampMin = "0.0", ClampMax = "0.85"))
	float Pinch = 0.0f;

	// Shards only: how many outer arenas surround the central one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint", meta = (ClampMin = "2", ClampMax = "8"))
	int32 LobeCount = 5;

	// Shards only: radius of each outer arena, in cells.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint", meta = (ClampMin = "4.0", ClampMax = "16.0"))
	float LobeRadiusCells = 9.0f;

	// Shards only: width of the neck joining an outer arena to the centre, in cells.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprint", meta = (ClampMin = "3.0", ClampMax = "16.0"))
	float NeckWidthCells = 7.0f;

	bool operator==(const FFootprintSettings& Other) const
	{
		return Shape == Other.Shape && GridSize == Other.GridSize && Fill == Other.Fill && Irregularity == Other.Irregularity && Pinch == Other.Pinch
			&& LobeCount == Other.LobeCount && LobeRadiusCells == Other.LobeRadiusCells && NeckWidthCells == Other.NeckWidthCells;
	}

	bool operator!=(const FFootprintSettings& Other) const { return !(*this == Other); }
};
