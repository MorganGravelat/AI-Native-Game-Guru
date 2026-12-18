#pragma once

#include "CoreMinimal.h"
#include "TerrainHeightField.h"
#include "TerrainTypes.h"

class AActor;
class USceneComponent;
class UStaticMesh;
class UMaterialInterface;

// The instances that draw and collide one terrain, as transforms relative to the map's root. Every
// instance is the 100 cm engine cube, scaled (and, for ramps, pitched).
struct GRANTMONEY_API FTerrainInstances
{
	// Hidden blocking boxes: one column per playable cell from under the map up to its surface, plus
	// one tilted slab per ramp cell. This is what the player, enemies and traces stand on.
	TArray<FTransform> Collision;

	// The coloured top band of each block, grouped by shade (see FTerrainBuilder::GetShadeIndex).
	TArray<TArray<FTransform>> Tops;

	// The cliff faces: one column per cell that stands above a neighbour. Buried cells get none.
	TArray<FTransform> Sides;

	int32 CountTops() const;
	int32 CountVisible() const { return CountTops() + Sides.Num(); }
	int32 CountAll() const { return CountVisible() + Collision.Num(); }
};

// What FTerrainBuilder::Build created.
struct GRANTMONEY_API FTerrainBuildStats
{
	int32 CollisionInstances = 0;
	int32 TopInstances = 0;
	int32 SideInstances = 0;
	int32 Components = 0;
};

/**
 * Turns a height field into blocks (SCRUM-X2). ComputeInstances is pure and unit-tested; Build creates
 * the instanced-mesh components on an actor, the same way FMapBoundaryGenerator builds the walls.
 */
class GRANTMONEY_API FTerrainBuilder
{
public:
	// Shades of top colour: two (the checker pattern) per step of height, up to MaxShadedSteps.
	static constexpr int32 MaxShadedSteps = 8;
	static int32 GetShadeCount() { return (MaxShadedSteps + 1) * 2; }
	static int32 GetShadeIndex(const FIntPoint& Cell, int32 HeightSteps);
	static FLinearColor GetShadeColor(const FTerrainTheme& Theme, int32 ShadeIndex);

	// CollisionDepth: how far the collision columns reach below the tile plane (Z = 0).
	// TopInset: how far the visible tops sit below the true surface. Non-zero when tile textures are
	// drawn on the surface, so the two never fight for the same depth.
	static void ComputeInstances(const FTerrainHeightField& Field, float CellSize, const FTerrainTheme& Theme, float CollisionDepth, float TopInset, FTerrainInstances& OutInstances);

	// Transform, relative to the map's root, of a flat 100 cm plane lying on a cell's surface (tilted
	// on a ramp). Used to lift the TileGen tile planes onto the terrain.
	static FTransform GetSurfacePlaneTransform(const FTerrainHeightField& Field, const FIntPoint& Cell, float CellSize);

	// Creates the components on Owner, attached to Parent. Colours come from Theme through
	// ColorMaterial (the engine's BasicShapeMaterial, "Color" parameter) unless the theme has real
	// materials. GeneratedTag marks them transient so the owner can clear and rebuild them.
	static FTerrainBuildStats Build(
		AActor* Owner,
		USceneComponent* Parent,
		const FTerrainHeightField& Field,
		const FTerrainTheme& Theme,
		UStaticMesh* CubeMesh,
		UMaterialInterface* ColorMaterial,
		float CellSize,
		float CollisionDepth,
		float TopInset,
		FName CollisionProfile,
		FName GeneratedTag);

	// ComponentTags entry on the hidden collision component, so tests and tools can find it.
	static const FName CollisionComponentTag;
};
