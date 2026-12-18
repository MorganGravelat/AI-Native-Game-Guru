#include "TerrainHeightField.h"

namespace
{
	constexpr float StepEpsilon = 0.001f;

	const ETerrainRamp AllDirections[] = { ETerrainRamp::PlusX, ETerrainRamp::MinusX, ETerrainRamp::PlusY, ETerrainRamp::MinusY };

	ETerrainRamp Opposite(ETerrainRamp Direction)
	{
		switch (Direction)
		{
		case ETerrainRamp::PlusX: return ETerrainRamp::MinusX;
		case ETerrainRamp::MinusX: return ETerrainRamp::PlusX;
		case ETerrainRamp::PlusY: return ETerrainRamp::MinusY;
		case ETerrainRamp::MinusY: return ETerrainRamp::PlusY;
		default: return ETerrainRamp::None;
		}
	}

	// Integer hash to 0..1. Hand-written (not FRandomStream / FMath::PerlinNoise) so a seed gives the
	// same terrain on every platform and engine version.
	float HashToUnit(uint32 Seed, int32 X, int32 Y)
	{
		uint32 Value = Seed;
		Value ^= static_cast<uint32>(X) * 0x85EBCA6Bu;
		Value = (Value << 13) | (Value >> 19);
		Value ^= static_cast<uint32>(Y) * 0xC2B2AE35u;
		Value ^= Value >> 16;
		Value *= 0x7FEB352Du;
		Value ^= Value >> 15;
		Value *= 0x846CA68Bu;
		Value ^= Value >> 16;
		return static_cast<float>(Value & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFFu);
	}

	// Smooth value noise in 0..1: random values on a lattice, blended with a smoothstep.
	float ValueNoise(uint32 Seed, float X, float Y)
	{
		const int32 X0 = FMath::FloorToInt32(X);
		const int32 Y0 = FMath::FloorToInt32(Y);
		const float FX = FMath::SmoothStep(0.0f, 1.0f, X - X0);
		const float FY = FMath::SmoothStep(0.0f, 1.0f, Y - Y0);

		const float A = FMath::Lerp(HashToUnit(Seed, X0, Y0), HashToUnit(Seed, X0 + 1, Y0), FX);
		const float B = FMath::Lerp(HashToUnit(Seed, X0, Y0 + 1), HashToUnit(Seed, X0 + 1, Y0 + 1), FX);
		return FMath::Lerp(A, B, FY);
	}

	// Value noise bunches up around 0.5; stretch it so the lowest and highest steps both show up.
	float Stretch(float Value)
	{
		return FMath::Clamp((Value - 0.5f) * 1.8f + 0.5f, 0.0f, 1.0f);
	}
}

FIntPoint FTerrainHeightField::RampOffset(ETerrainRamp Direction)
{
	switch (Direction)
	{
	case ETerrainRamp::PlusX: return FIntPoint(1, 0);
	case ETerrainRamp::MinusX: return FIntPoint(-1, 0);
	case ETerrainRamp::PlusY: return FIntPoint(0, 1);
	case ETerrainRamp::MinusY: return FIntPoint(0, -1);
	default: return FIntPoint::ZeroValue;
	}
}

void FTerrainHeightField::InitFlat(int32 InWidth, int32 InHeight, const TArray<uint8>& PlayableMask, float InStepHeight)
{
	Width = FMath::Max(0, InWidth);
	Height = FMath::Max(0, InHeight);
	StepHeight = FMath::Max(1.0f, InStepHeight);
	StartCell = FIntPoint::ZeroValue;
	Cells.Reset();
	Cells.SetNum(Width * Height);

	for (int32 CellIndex = 0; CellIndex < Cells.Num(); ++CellIndex)
	{
		Cells[CellIndex].bPlayable = PlayableMask.IsValidIndex(CellIndex) && PlayableMask[CellIndex] != 0;
	}
}

const FTerrainCell& FTerrainHeightField::GetCell(const FIntPoint& Cell) const
{
	static const FTerrainCell Empty;
	return IsInside(Cell) && Cells.IsValidIndex(Index(Cell)) ? Cells[Index(Cell)] : Empty;
}

void FTerrainHeightField::SetCellHeight(const FIntPoint& Cell, int32 HeightSteps)
{
	if (IsInside(Cell))
	{
		Cells[Index(Cell)].Height = static_cast<uint8>(FMath::Clamp(HeightSteps, 0, 255));
	}
}

void FTerrainHeightField::SetCellRamp(const FIntPoint& Cell, ETerrainRamp Direction, int32 RampIndex, int32 RampLength)
{
	if (IsInside(Cell))
	{
		FTerrainCell& Data = Cells[Index(Cell)];
		const int32 Length = FMath::Clamp(RampLength, 1, 255);
		Data.Ramp = Direction;
		Data.RampLength = static_cast<uint8>(Length);
		Data.RampIndex = static_cast<uint8>(Direction == ETerrainRamp::None ? 0 : FMath::Clamp(RampIndex, 0, Length - 1));
	}
}

float FTerrainHeightField::GetLowSteps(const FIntPoint& Cell) const
{
	const FTerrainCell& Data = GetCell(Cell);
	return Data.Ramp == ETerrainRamp::None ? Data.Height : Data.Height + static_cast<float>(Data.RampIndex) / Data.RampLength;
}

float FTerrainHeightField::GetHighSteps(const FIntPoint& Cell) const
{
	const FTerrainCell& Data = GetCell(Cell);
	return Data.Ramp == ETerrainRamp::None ? Data.Height : Data.Height + static_cast<float>(Data.RampIndex + 1) / Data.RampLength;
}

bool FTerrainHeightField::IsFlat(const FIntPoint& Cell) const
{
	const FTerrainCell& Data = GetCell(Cell);
	return Data.bPlayable && Data.Ramp == ETerrainRamp::None;
}

bool FTerrainHeightField::IsLevelGround(const FIntPoint& Cell) const
{
	if (!IsFlat(Cell))
	{
		return false;
	}

	const int32 CellHeight = GetHeightSteps(Cell);
	for (int32 DX = -1; DX <= 1; ++DX)
	{
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			const FIntPoint Neighbour(Cell.X + DX, Cell.Y + DY);
			if (!IsFlat(Neighbour) || GetHeightSteps(Neighbour) != CellHeight)
			{
				return false;
			}
		}
	}

	return true;
}

double FTerrainHeightField::GetSurfaceHeight(double LocalX, double LocalY, double CellSize) const
{
	if (!IsValid() || CellSize <= UE_DOUBLE_KINDA_SMALL_NUMBER)
	{
		return 0.0;
	}

	// Cell (X, Y) is centred on (X * CellSize, Y * CellSize), so it covers half a cell either side.
	const double U = LocalX / CellSize;
	const double V = LocalY / CellSize;
	const FIntPoint Cell(FMath::RoundToInt32(U), FMath::RoundToInt32(V));
	const FTerrainCell& Data = GetCell(Cell);
	if (!Data.bPlayable)
	{
		return 0.0;
	}

	double Steps = Data.Height;
	if (Data.Ramp != ETerrainRamp::None)
	{
		// 0 at the cell's low edge, 1 at its high edge.
		const double AlongX = FMath::Clamp(U - Cell.X + 0.5, 0.0, 1.0);
		const double AlongY = FMath::Clamp(V - Cell.Y + 0.5, 0.0, 1.0);
		double Along = 0.0;
		switch (Data.Ramp)
		{
		case ETerrainRamp::PlusX: Along = AlongX; break;
		case ETerrainRamp::MinusX: Along = 1.0 - AlongX; break;
		case ETerrainRamp::PlusY: Along = AlongY; break;
		case ETerrainRamp::MinusY: Along = 1.0 - AlongY; break;
		default: break;
		}

		Steps += (Data.RampIndex + Along) / Data.RampLength;
	}

	return Steps * StepHeight;
}

double FTerrainHeightField::GetCellSurfaceHeight(const FIntPoint& Cell) const
{
	return IsPlayable(Cell) ? (GetLowSteps(Cell) + GetHighSteps(Cell)) * 0.5 * StepHeight : 0.0;
}

int32 FTerrainHeightField::GetMaxHeightSteps() const
{
	int32 Max = 0;
	for (int32 X = 0; X < Width; ++X)
	{
		for (int32 Y = 0; Y < Height; ++Y)
		{
			const FIntPoint Cell(X, Y);
			if (IsPlayable(Cell))
			{
				Max = FMath::Max(Max, FMath::CeilToInt32(GetHighSteps(Cell) - StepEpsilon));
			}
		}
	}
	return Max;
}

int32 FTerrainHeightField::CountPlayable() const
{
	int32 Count = 0;
	for (const FTerrainCell& Data : Cells)
	{
		Count += Data.bPlayable ? 1 : 0;
	}
	return Count;
}

int32 FTerrainHeightField::CountRampCells() const
{
	int32 Count = 0;
	for (const FTerrainCell& Data : Cells)
	{
		Count += (Data.bPlayable && Data.Ramp != ETerrainRamp::None) ? 1 : 0;
	}
	return Count;
}

float FTerrainHeightField::ExitSteps(const FIntPoint& Cell, ETerrainRamp Direction) const
{
	// Leaving a ramp down its slope means leaving at the low edge. Up the slope or off its side, the
	// mover can leave from the high end.
	const FTerrainCell& Data = GetCell(Cell);
	return (Data.Ramp != ETerrainRamp::None && Direction == Opposite(Data.Ramp)) ? GetLowSteps(Cell) : GetHighSteps(Cell);
}

float FTerrainHeightField::EntrySteps(const FIntPoint& Cell, ETerrainRamp Direction) const
{
	// Moving against a ramp's slope means arriving at its high edge. Up the slope or onto its side, the
	// mover arrives at the low end.
	const FTerrainCell& Data = GetCell(Cell);
	return (Data.Ramp != ETerrainRamp::None && Direction == Opposite(Data.Ramp)) ? GetHighSteps(Cell) : GetLowSteps(Cell);
}

void FTerrainHeightField::FloodReachable(const FIntPoint& Start, float MaxStepUp, TArray<uint8>& OutReached) const
{
	OutReached.Init(0, Cells.Num());
	if (!IsPlayable(Start))
	{
		return;
	}

	TArray<FIntPoint> Queue;
	Queue.Add(Start);
	OutReached[Index(Start)] = 1;

	while (Queue.Num() > 0)
	{
		const FIntPoint Cell = Queue.Pop(EAllowShrinking::No);
		for (const ETerrainRamp Direction : AllDirections)
		{
			const FIntPoint Next = Cell + RampOffset(Direction);
			if (IsPlayable(Next) && !OutReached[Index(Next)]
				&& EntrySteps(Next, Direction) - ExitSteps(Cell, Direction) <= MaxStepUp + StepEpsilon)
			{
				OutReached[Index(Next)] = 1;
				Queue.Add(Next);
			}
		}
	}
}

int32 FTerrainHeightField::CountUnreachable(const FIntPoint& Start, float MaxStepUp) const
{
	// Cells joined to the start through playable cells at all: a climb limit this large never blocks.
	TArray<uint8> Connected;
	FloodReachable(Start, 100000.0f, Connected);

	TArray<uint8> Reached;
	FloodReachable(Start, MaxStepUp, Reached);

	int32 Count = 0;
	for (int32 CellIndex = 0; CellIndex < Cells.Num(); ++CellIndex)
	{
		Count += (Connected[CellIndex] && !Reached[CellIndex]) ? 1 : 0;
	}
	return Count;
}

float FTerrainHeightField::GetMaxCliffSteps() const
{
	float Max = 0.0f;
	for (int32 X = 0; X < Width; ++X)
	{
		for (int32 Y = 0; Y < Height; ++Y)
		{
			const FIntPoint Cell(X, Y);
			if (!IsPlayable(Cell))
			{
				continue;
			}

			for (const ETerrainRamp Direction : AllDirections)
			{
				const FIntPoint Next = Cell + RampOffset(Direction);
				if (IsPlayable(Next))
				{
					Max = FMath::Max(Max, EntrySteps(Next, Direction) - ExitSteps(Cell, Direction));
				}
			}
		}
	}
	return Max;
}

bool FTerrainHeightField::CanPlaceRampLane(const FIntPoint& From, ETerrainRamp Direction, bool bCarve, int32 Length) const
{
	if (!IsFlat(From))
	{
		return false;
	}

	const FIntPoint Step = RampOffset(Direction);
	const int32 LowHeight = GetHeightSteps(From);

	auto IsFlatAt = [this](const FIntPoint& Cell, int32 WantedHeight)
	{
		return IsFlat(Cell) && GetHeightSteps(Cell) == WantedHeight;
	};

	// A cell a ramp may be laid on: not in the safe zone and not another ramp's landing.
	auto CanBecomeRamp = [this](const FIntPoint& Cell)
	{
		const FTerrainCell& Data = GetCell(Cell);
		return !Data.bSafeZone && !Data.bRampLanding;
	};

	if (bCarve)
	{
		// The ramp is cut into the higher ground: the Length cells after From, which must leave higher
		// ground beyond them to arrive on.
		for (int32 Offset = 1; Offset <= Length; ++Offset)
		{
			const FIntPoint Cell = From + Step * Offset;
			if (!IsFlatAt(Cell, LowHeight + 1) || !CanBecomeRamp(Cell))
			{
				return false;
			}
		}

		return IsFlatAt(From + Step * (Length + 1), LowHeight + 1);
	}

	// The ramp is laid on the lower ground: From and the cells behind it, which must leave lower ground
	// behind them to walk on from.
	for (int32 Offset = 0; Offset < Length; ++Offset)
	{
		const FIntPoint Cell = From - Step * Offset;
		if (!IsFlatAt(Cell, LowHeight) || !CanBecomeRamp(Cell))
		{
			return false;
		}
	}

	return IsFlatAt(From - Step * Length, LowHeight) && IsFlatAt(From + Step, LowHeight + 1);
}

void FTerrainHeightField::PlaceRampLane(const FIntPoint& From, ETerrainRamp Direction, bool bCarve, int32 Length, TArray<FIntPoint>& OutRampCells)
{
	const FIntPoint Step = RampOffset(Direction);
	const int32 LowHeight = GetHeightSteps(From);

	for (int32 RampIndex = 0; RampIndex < Length; ++RampIndex)
	{
		// Index 0 is the ramp's lowest cell.
		const FIntPoint Cell = bCarve ? From + Step * (RampIndex + 1) : From - Step * (Length - 1 - RampIndex);
		SetCellHeight(Cell, LowHeight);
		SetCellRamp(Cell, Direction, RampIndex, Length);
		OutRampCells.Add(Cell);
	}

	// The flat cells at the foot and the top of the ramp stay flat, so a later ramp cannot block it.
	const FIntPoint Foot = bCarve ? From : From - Step * Length;
	const FIntPoint Head = bCarve ? From + Step * (Length + 1) : From + Step;
	for (const FIntPoint& Landing : { Foot, Head })
	{
		if (IsInside(Landing))
		{
			Cells[Index(Landing)].bRampLanding = true;
		}
	}
}

bool FTerrainHeightField::TryPlaceRamp(const FIntPoint& From, ETerrainRamp Direction, bool bCarve, const FTerrainSettings& Settings, TArray<FIntPoint>& OutRampCells)
{
	const int32 Length = FMath::Clamp(Settings.RampLengthCells, 1, 4);
	if (!CanPlaceRampLane(From, Direction, bCarve, Length))
	{
		return false;
	}

	// Find the extra lanes before changing anything, so every lane is checked against untouched ground.
	const FIntPoint Step = RampOffset(Direction);
	const FIntPoint Sideways(Step.Y, Step.X);
	const int32 WantedLanes = FMath::Clamp(Settings.RampWidthCells, 1, 4);
	const int32 LowHeight = GetHeightSteps(From);

	TArray<FIntPoint> Lanes;
	Lanes.Add(From);
	for (const int32 Side : { 1, -1 })
	{
		for (int32 Offset = 1; Lanes.Num() < WantedLanes; ++Offset)
		{
			const FIntPoint Lane = From + Sideways * (Side * Offset);
			if (!IsFlat(Lane) || GetHeightSteps(Lane) != LowHeight || !CanPlaceRampLane(Lane, Direction, bCarve, Length))
			{
				break;
			}
			Lanes.Add(Lane);
		}
	}

	for (const FIntPoint& Lane : Lanes)
	{
		PlaceRampLane(Lane, Direction, bCarve, Length, OutRampCells);
	}
	return true;
}

void FTerrainHeightField::MakeReachable(const FTerrainSettings& Settings)
{
	if (!IsPlayable(StartCell))
	{
		return;
	}

	// With ramps the player must be able to walk everywhere (no up-step at all); without, to jump there.
	const bool bRamps = Settings.bGenerateRamps;
	const float MaxStepUp = bRamps ? 0.0f : 1.0f;

	TArray<uint8> Reached;

	struct FFrontierEdge
	{
		FIntPoint From = FIntPoint::ZeroValue;
		ETerrainRamp Direction = ETerrainRamp::None;
		float Gap = 0.0f;
	};

	// Every pass lays a ramp (on cells that are never ramped twice) or lowers a cell, so this ends; the
	// guard is only a backstop.
	for (int32 Guard = 0; Guard < Cells.Num() * 8; ++Guard)
	{
		// Flood again from scratch each pass: a change can cut off ground that was reachable before.
		FloodReachable(StartCell, MaxStepUp, Reached);

		// The frontier: edges from a reached cell up to a cell that is too high to reach.
		bool bHasBest = false;
		FFrontierEdge Best;
		TArray<FFrontierEdge> OneStepEdges;

		for (int32 X = 0; X < Width; ++X)
		{
			for (int32 Y = 0; Y < Height; ++Y)
			{
				const FIntPoint Cell(X, Y);
				if (!IsPlayable(Cell) || !Reached[Index(Cell)])
				{
					continue;
				}

				for (const ETerrainRamp Direction : AllDirections)
				{
					const FIntPoint Next = Cell + RampOffset(Direction);
					if (!IsPlayable(Next) || Reached[Index(Next)])
					{
						continue;
					}

					FFrontierEdge Edge;
					Edge.From = Cell;
					Edge.Direction = Direction;
					Edge.Gap = EntrySteps(Next, Direction) - ExitSteps(Cell, Direction);

					if (!bHasBest || Edge.Gap < Best.Gap - StepEpsilon)
					{
						Best = Edge;
						bHasBest = true;
					}

					if (bRamps && IsFlat(Cell) && FMath::IsNearlyEqual(Edge.Gap, 1.0f, StepEpsilon))
					{
						OneStepEdges.Add(Edge);
					}
				}
			}
		}

		if (!bHasBest)
		{
			// Everything joined to the start is reachable.
			return;
		}

		// 1. A ramp up a one-step rise: laid on the lower ground if it fits, else cut into the higher.
		bool bPlacedRamp = false;
		for (const bool bCarve : { false, true })
		{
			for (const FFrontierEdge& Edge : OneStepEdges)
			{
				TArray<FIntPoint> RampCells;
				if (TryPlaceRamp(Edge.From, Edge.Direction, bCarve, Settings, RampCells))
				{
					bPlacedRamp = true;
					break;
				}
			}

			if (bPlacedRamp)
			{
				break;
			}
		}

		if (bPlacedRamp)
		{
			continue;
		}

		// 2. No ramp fits: lower the cell on the far side of the smallest rise. A taller cliff becomes a
		// one-step notch (jumpable, and a ramp can then be tried against it); a one-step rise that has
		// no room for a ramp is levelled.
		const FIntPoint Lowered = Best.From + RampOffset(Best.Direction);
		const int32 ExitWhole = FMath::FloorToInt32(ExitSteps(Best.From, Best.Direction) + StepEpsilon);
		const int32 NewHeight = (!bRamps || Best.Gap > 1.0f + StepEpsilon) ? ExitWhole + 1 : ExitWhole;
		FTerrainCell& LoweredCell = Cells[Index(Lowered)];
		if (LoweredCell.Ramp != ETerrainRamp::None)
		{
			// A ramp that got cut off: make it plain ground again, and keep it that way.
			LoweredCell.Ramp = ETerrainRamp::None;
			LoweredCell.RampIndex = 0;
			LoweredCell.RampLength = 1;
			LoweredCell.bRampLanding = true;
		}
		SetCellHeight(Lowered, FMath::Min(GetHeightSteps(Lowered), NewHeight));
	}
}

FTerrainHeightField FTerrainHeightField::Generate(const FGrantMoneyMapData& Map, const FTerrainSettings& Settings, const FIntPoint& Start)
{
	if (!Map.IsValid())
	{
		return FTerrainHeightField();
	}

	// Same definition of playable as the boundary walls and the spawners.
	TArray<uint8> Mask;
	Mask.Init(0, Map.Width * Map.Height);
	for (int32 X = 0; X < Map.Width; ++X)
	{
		for (int32 Y = 0; Y < Map.Height; ++Y)
		{
			Mask[X * Map.Height + Y] = (Map.Valid[X][Y] != 0 && Map.Ground[X][Y] != 0) ? 1 : 0;
		}
	}

	return GenerateFromMask(Map.Width, Map.Height, Mask, Settings, Start);
}

FTerrainHeightField FTerrainHeightField::GenerateFromMask(int32 InWidth, int32 InHeight, const TArray<uint8>& PlayableMask, const FTerrainSettings& Settings, const FIntPoint& Start)
{
	FTerrainHeightField Field;
	Field.InitFlat(InWidth, InHeight, PlayableMask, Settings.StepHeight);
	Field.StartCell = Start;

	if (!Field.IsValid())
	{
		return Field;
	}

	// A start off the map falls back to the first playable cell, so the result is still usable.
	if (!Field.IsPlayable(Field.StartCell))
	{
		for (int32 CellIndex = 0; CellIndex < Field.Cells.Num(); ++CellIndex)
		{
			if (Field.Cells[CellIndex].bPlayable)
			{
				Field.StartCell = FIntPoint(CellIndex / Field.Height, CellIndex % Field.Height);
				break;
			}
		}
	}

	const int32 MaxSteps = FMath::Clamp(Settings.MaxHeightSteps, 0, 12);
	if (MaxSteps <= 0 || !Field.IsPlayable(Field.StartCell))
	{
		return Field;
	}

	// 1. Heights from noise. Rolling ground rises a step at a time; on top of it, plateaus add a cliff.
	const uint32 Seed = static_cast<uint32>(Settings.Seed);
	const float Scale = 1.0f / FMath::Clamp(Settings.FeatureScaleCells, 2.0f, 64.0f);
	const float Roughness = FMath::Clamp(Settings.Roughness, 0.0f, 1.0f);
	const float PlateauBias = FMath::Clamp(Settings.PlateauBias, 0.0f, 1.0f);
	const int32 CliffSteps = FMath::Clamp(Settings.CliffHeightSteps, 1, 6);
	const bool bPlateaus = PlateauBias > 0.0f && CliffSteps <= MaxSteps;
	const int32 RollingMax = bPlateaus ? MaxSteps - CliffSteps : MaxSteps;
	const float PlateauThreshold = 1.0f - 0.6f * PlateauBias;

	for (int32 X = 0; X < Field.Width; ++X)
	{
		for (int32 Y = 0; Y < Field.Height; ++Y)
		{
			FTerrainCell& Data = Field.Cells[Field.Index(FIntPoint(X, Y))];
			if (!Data.bPlayable)
			{
				continue;
			}

			const float Broad = ValueNoise(Seed, X * Scale, Y * Scale);
			const float Fine = ValueNoise(Seed ^ 0x9E3779B9u, X * Scale * 2.7f + 31.4f, Y * Scale * 2.7f + 15.9f);
			const float Rolling = Stretch((Broad + Fine * Roughness) / (1.0f + Roughness));

			int32 Steps = FMath::Min(RollingMax, FMath::FloorToInt32(Rolling * (RollingMax + 1)));
			if (bPlateaus)
			{
				// A separate, broader noise decides where the plateaus are, so their edges are cliffs
				// rather than following the rolling ground's contours.
				const float Plateau = Stretch(ValueNoise(Seed ^ 0x51ED270Bu, X * Scale * 0.8f + 7.7f, Y * Scale * 0.8f + 3.3f));
				if (Plateau > PlateauThreshold)
				{
					Steps += CliffSteps;
				}
			}

			Data.Height = static_cast<uint8>(FMath::Clamp(Steps, 0, MaxSteps));
		}
	}

	// 2. The safe zone: playable cells joined to the start within the radius, levelled to its height.
	{
		const int32 Radius = FMath::Clamp(Settings.SafeZoneRadiusCells, 0, 16);
		const uint8 StartHeight = Field.Cells[Field.Index(Field.StartCell)].Height;
		TArray<FIntPoint> Queue;
		Queue.Add(Field.StartCell);
		Field.Cells[Field.Index(Field.StartCell)].bSafeZone = true;

		while (Queue.Num() > 0)
		{
			const FIntPoint Cell = Queue.Pop(EAllowShrinking::No);
			Field.Cells[Field.Index(Cell)].Height = StartHeight;

			for (const ETerrainRamp Direction : AllDirections)
			{
				const FIntPoint Next = Cell + RampOffset(Direction);
				const FIntPoint Delta = Next - Field.StartCell;
				if (Field.IsPlayable(Next) && !Field.Cells[Field.Index(Next)].bSafeZone
					&& Delta.X * Delta.X + Delta.Y * Delta.Y <= Radius * Radius)
				{
					Field.Cells[Field.Index(Next)].bSafeZone = true;
					Queue.Add(Next);
				}
			}
		}
	}

	// 3. Reachability: ramps and notches until the player can get everywhere.
	Field.MakeReachable(Settings);
	return Field;
}
