#pragma once

#include "CoreMinimal.h"
#include "TerrainHeightField.h"
#include "TerrainTypes.h"

class AActor;
class USceneComponent;
class UStaticMesh;
class UInstancedStaticMeshComponent;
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

	// For every top and side above, in the same order: the ground surface over it as (Height, SlopeX,
	// SlopeY), relative to the map's root. The surface at (X, Y) is Height + SlopeX * X + SlopeY * Y.
	TArray<TArray<FVector>> TopSurfaces;
	TArray<FVector> SideSurfaces;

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
	static constexpr int32 MaxShadedSteps = 12;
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

	// What each block tells a theme's Surface Material, as per-instance custom data:
	// 0..2 = the ground surface over it in the world (height at the origin, slope along X, slope along Y),
	//        so the material knows how far below its own cliff's top a point is, at any elevation;
	// 3..6 = stone amount (0..1) at the block's corners (-X-Y, +X-Y, -X+Y, +X+Y in its own space).
	static constexpr int32 NumSurfaceData = 7;
	static constexpr int32 FirstStoneData = 3;

	// Stone amount at a world position: the strongest patch there.
	static float GetStoneAmount(const FVector& WorldLocation, const TArray<FTerrainStonePatch>& Patches);

	// Writes the patches into the tops Build made on this actor (nothing if they have no Surface Material).
	// Replaces earlier patches. Returns how many blocks show stone.
	static int32 ApplyStone(AActor* Owner, const TArray<FTerrainStonePatch>& Patches);

	// ComponentTags entry on tops that carry surface data.
	static const FName SurfaceTopsTag;

	// ComponentTags entry on the hidden collision component, so tests and tools can find it.
	static const FName CollisionComponentTag;
};
