#pragma once

#include "CoreMinimal.h"
#include "MapArrays.h"
#include "TerrainTypes.h"

// Which way a ramp cell rises. None = a flat block.
enum class ETerrainRamp : uint8
{
	None,
	PlusX,
	MinusX,
	PlusY,
	MinusY,
};

// One map cell of terrain. A flat cell's surface is Height steps up. A ramp cell rises from
// Height + RampIndex / RampLength (its low edge) to Height + (RampIndex + 1) / RampLength.
struct FTerrainCell
{
	uint8 Height = 0;
	ETerrainRamp Ramp = ETerrainRamp::None;
	uint8 RampIndex = 0;
	uint8 RampLength = 1;
	bool bPlayable = false;
	bool bSafeZone = false;

	// A ramp starts or ends on this cell, so it must stay flat: no other ramp is laid over it.
	bool bRampLanding = false;
};

/**
 * The heights of a level's blocky terrain: one whole step per map cell, plus ramp cells (SCRUM-X2).
 * Pure data and math (no UObjects, no world), so it can be unit-tested with synthetic maps. This is the
 * only code that knows how heights are stored; everything else asks it, through FSpawnArena or
 * ATileMapRenderer, for the ground height at a position.
 *
 * Cells use the same [X][Y] indices as FGrantMoneyMapData, and cell (X, Y) is centred on local position
 * (X * CellSize, Y * CellSize), the same as the tiles.
 */
class GRANTMONEY_API FTerrainHeightField
{
public:
	// Generates the terrain for a map. Start is the player's start cell: the safe zone around it stays
	// flat and every playable cell connected to it ends up reachable (see Generate's steps in the .cpp).
	static FTerrainHeightField Generate(const FGrantMoneyMapData& Map, const FTerrainSettings& Settings, const FIntPoint& Start);

	// The same, from a playable mask indexed [X * Height + Y] (non-zero = playable). For tests.
	static FTerrainHeightField GenerateFromMask(int32 Width, int32 Height, const TArray<uint8>& PlayableMask, const FTerrainSettings& Settings, const FIntPoint& Start);

	// An all-flat field (every cell at height 0) to build test cases on by hand.
	void InitFlat(int32 InWidth, int32 InHeight, const TArray<uint8>& PlayableMask, float InStepHeight);

	bool IsValid() const { return Width > 0 && Height > 0 && Cells.Num() == Width * Height && StepHeight > 0.0f; }

	int32 GetWidth() const { return Width; }
	int32 GetHeight() const { return Height; }
	float GetStepHeight() const { return StepHeight; }
	FIntPoint GetStartCell() const { return StartCell; }

	bool IsInside(const FIntPoint& Cell) const { return Cell.X >= 0 && Cell.X < Width && Cell.Y >= 0 && Cell.Y < Height; }
	bool IsPlayable(const FIntPoint& Cell) const { return IsInside(Cell) && Cells[Index(Cell)].bPlayable; }

	// The cell's data; a default (height 0, not playable) cell outside the field.
	const FTerrainCell& GetCell(const FIntPoint& Cell) const;

	// Hand-editing for tests and for the generator.
	void SetCellHeight(const FIntPoint& Cell, int32 HeightSteps);
	void SetCellRamp(const FIntPoint& Cell, ETerrainRamp Direction, int32 RampIndex, int32 RampLength);

	// Whole-step height of the cell (a ramp's base). 0 outside the field.
	int32 GetHeightSteps(const FIntPoint& Cell) const { return GetCell(Cell).Height; }

	// Surface height in steps at the cell's lowest and highest edge (equal for a flat cell).
	float GetLowSteps(const FIntPoint& Cell) const;
	float GetHighSteps(const FIntPoint& Cell) const;

	bool IsRamp(const FIntPoint& Cell) const { return GetCell(Cell).Ramp != ETerrainRamp::None; }

	// True for a playable flat (non-ramp) cell.
	bool IsFlat(const FIntPoint& Cell) const;

	// True if the cell is flat and its eight neighbours are playable, flat and at the same height:
	// a spot with no cliff or ramp next to it. Totems and props stand on these.
	bool IsLevelGround(const FIntPoint& Cell) const;

	// Surface height in Unreal units (above the tile plane) at a map-local position. Follows ramps'
	// slopes. 0 outside the field and on non-playable cells.
	double GetSurfaceHeight(double LocalX, double LocalY, double CellSize) const;

	// Surface height in Unreal units at the cell's centre.
	double GetCellSurfaceHeight(const FIntPoint& Cell) const;

	// Highest surface on the cell, in Unreal units (a ramp's high edge).
	double GetCellTopHeight(const FIntPoint& Cell) const { return GetHighSteps(Cell) * StepHeight; }

	// Tallest surface anywhere, in whole steps.
	int32 GetMaxHeightSteps() const;

	int32 CountPlayable() const;
	int32 CountRampCells() const;

	// Marks every cell reachable from Start by moving between side-by-side playable cells, going up at
	// most MaxStepUp steps per move (any drop is allowed). MaxStepUp 1 = what a jumping player can do,
	// 0 = walking only (up-moves need a ramp). OutReached is indexed like the cells.
	void FloodReachable(const FIntPoint& Start, float MaxStepUp, TArray<uint8>& OutReached) const;

	// Playable cells joined to Start through playable cells that FloodReachable does not reach.
	// 0 means the whole connected map is reachable.
	int32 CountUnreachable(const FIntPoint& Start, float MaxStepUp) const;

	// Largest rise between two side-by-side playable cells, in steps (how tall the tallest cliff is).
	float GetMaxCliffSteps() const;

	// Sizes, in cells, of every flat area: side-by-side flat cells at the same height. Ramp cells are
	// not counted. A map of a few large areas reads as sprawling; many small ones as bumpy.
	void GetFlatAreaSizes(TArray<int32>& OutSizes) const;

	int32 Index(const FIntPoint& Cell) const { return Cell.X * Height + Cell.Y; }

	// The four side-by-side neighbour offsets, in the order of ETerrainRamp (PlusX, MinusX, PlusY, MinusY).
	static FIntPoint RampOffset(ETerrainRamp Direction);

private:
	// ETerrainStyle::Terraces: heights from noise, a step at a time, plus raised plateaus.
	void GenerateTerraceHeights(const FTerrainSettings& Settings, int32 MaxSteps);

	// ETerrainStyle::Regions: a few large flat areas, each a whole number of cliffs high.
	void GenerateRegionHeights(const FTerrainSettings& Settings, int32 MaxSteps);

	// Regions: joins every pair of neighbouring areas with one or more wide slopes.
	void PlaceRegionSlopes(const FTerrainSettings& Settings);

	// One slope across the border between LowCell and the higher cell next to it in Direction.
	bool TryPlaceSlope(const FIntPoint& LowCell, ETerrainRamp Direction, int32 WidthCells, int32 LengthPerStep);

	// Labels every flat area (see GetFlatAreaSizes). OutLabels is indexed like the cells, -1 = none.
	int32 LabelFlatAreas(TArray<int32>& OutLabels, TArray<int32>* OutSizes = nullptr) const;

	// Lowers cells or adds ramps until every playable cell joined to Start is reachable.
	void MakeReachable(const FTerrainSettings& Settings);

	// Surface height a mover leaves a cell at / arrives on a cell at when moving in Direction.
	float ExitSteps(const FIntPoint& Cell, ETerrainRamp Direction) const;
	float EntrySteps(const FIntPoint& Cell, ETerrainRamp Direction) const;

	bool TryPlaceRamp(const FIntPoint& From, ETerrainRamp Direction, bool bCarve, const FTerrainSettings& Settings, TArray<FIntPoint>& OutRampCells);
	bool CanPlaceRampLane(const FIntPoint& From, ETerrainRamp Direction, bool bCarve, int32 Length) const;
	void PlaceRampLane(const FIntPoint& From, ETerrainRamp Direction, bool bCarve, int32 Length, TArray<FIntPoint>& OutRampCells);

	int32 Width = 0;
	int32 Height = 0;
	float StepHeight = 100.0f;
	FIntPoint StartCell = FIntPoint::ZeroValue;
	TArray<FTerrainCell> Cells;
};
