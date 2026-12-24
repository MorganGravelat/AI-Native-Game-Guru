#include "TerrainBuilder.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

const FName FTerrainBuilder::CollisionComponentTag(TEXT("GrantMoney.TerrainCollision"));
const FName FTerrainBuilder::SurfaceTopsTag(TEXT("GrantMoney.TerrainSurfaceTops"));

namespace
{
	// The engine cube is 100 units on each side.
	constexpr float CubeSize = 100.0f;

	const FName ColorParameterName(TEXT("Color"));

	float RampYaw(ETerrainRamp Direction)
	{
		switch (Direction)
		{
		case ETerrainRamp::PlusY: return 90.0f;
		case ETerrainRamp::MinusX: return 180.0f;
		case ETerrainRamp::MinusY: return 270.0f;
		default: return 0.0f;
		}
	}

	// A box standing on a cell from Bottom to Top.
	FTransform MakeColumn(const FIntPoint& Cell, float CellSize, double Bottom, double Top)
	{
		return FTransform(
			FRotator::ZeroRotator,
			FVector(Cell.X * CellSize, Cell.Y * CellSize, (Bottom + Top) * 0.5),
			FVector(CellSize / CubeSize, CellSize / CubeSize, (Top - Bottom) / CubeSize));
	}

	// How far the open sides of a ramp sit inside the cell's edge. A ramp's green band, the brown under it
	// and the flat blocks it joins overlap where the slope starts and ends. With all their sides in one
	// plane they would fight for the same depth and flicker, so each gets a plane of its own.
	constexpr double RampTopSideInset = 0.5;
	constexpr double RampFillSideInset = 1.0;

	// Which of a ramp cell's two sides (along the slab's own -Y and +Y) are open. A side against more of the
	// same ramp, or against something at least as high, is not, and gets no inset: that would leave a crack.
	struct FRampSides
	{
		bool bOpenMinus = false;
		bool bOpenPlus = false;
	};

	// The geometry of one ramp cell's slope.
	struct FRampSlope
	{
		FRotator Rotation = FRotator::ZeroRotator;
		FVector SurfaceCentre = FVector::ZeroVector;
		FVector Normal = FVector::UpVector;
		double SlopeLength = 100.0;
		double Rise = 0.0;

		// A slab lying in the slope, between two depths below its surface.
		FTransform MakeSlab(float CellSize, double DepthFrom, double DepthTo, const FRampSides& Sides = FRampSides(), double SideInset = 0.0) const
		{
			const double Minus = Sides.bOpenMinus ? SideInset : 0.0;
			const double Plus = Sides.bOpenPlus ? SideInset : 0.0;
			return FTransform(
				Rotation,
				SurfaceCentre - Normal * ((DepthFrom + DepthTo) * 0.5) + Across() * ((Minus - Plus) * 0.5),
				FVector(SlopeLength / CubeSize, (CellSize - Minus - Plus) / CubeSize, (DepthTo - DepthFrom) / CubeSize));
		}

		// The surface as (Height, SlopeX, SlopeY); see FTerrainInstances::TopSurfaces.
		FVector GetSurface() const
		{
			const double SlopeX = -Normal.X / Normal.Z;
			const double SlopeY = -Normal.Y / Normal.Z;
			return FVector(SurfaceCentre.Z - SlopeX * SurfaceCentre.X - SlopeY * SurfaceCentre.Y, SlopeX, SlopeY);
		}

		// Level, across the slope: the slab's own +Y.
		FVector Across() const { return Rotation.RotateVector(FVector::RightVector); }
	};

	FRampSlope MakeRampSlope(const FTerrainHeightField& Field, const FIntPoint& Cell, float CellSize)
	{
		const double Low = Field.GetLowSteps(Cell) * Field.GetStepHeight();
		const double High = Field.GetHighSteps(Cell) * Field.GetStepHeight();

		FRampSlope Slope;
		Slope.Rise = High - Low;
		Slope.SlopeLength = FMath::Sqrt(FMath::Square(static_cast<double>(CellSize)) + FMath::Square(Slope.Rise));

		// Positive pitch lifts the box's +X end, which the yaw points up the slope.
		Slope.Rotation = FRotator(FMath::RadiansToDegrees(FMath::Atan2(Slope.Rise, static_cast<double>(CellSize))), RampYaw(Field.GetCell(Cell).Ramp), 0.0);
		Slope.Normal = Slope.Rotation.RotateVector(FVector::UpVector);
		Slope.SurfaceCentre = FVector(Cell.X * CellSize, Cell.Y * CellSize, (Low + High) * 0.5);
		return Slope;
	}

	FRampSides FindOpenSides(const FTerrainHeightField& Field, const FIntPoint& Cell, const FRampSlope& Slope)
	{
		const FVector Across = Slope.Across();
		const FIntPoint Offset(FMath::RoundToInt32(Across.X), FMath::RoundToInt32(Across.Y));

		auto IsOpen = [&Field, &Cell](const FIntPoint& Neighbour)
		{
			const bool bSameRamp = Field.IsPlayable(Neighbour) && Field.GetCell(Neighbour).Ramp == Field.GetCell(Cell).Ramp
				&& FMath::IsNearlyEqual(Field.GetLowSteps(Neighbour), Field.GetLowSteps(Cell));
			return !bSameRamp && (!Field.IsPlayable(Neighbour) || Field.GetLowSteps(Neighbour) < Field.GetHighSteps(Cell));
		};

		FRampSides Sides;
		Sides.bOpenMinus = IsOpen(Cell - Offset);
		Sides.bOpenPlus = IsOpen(Cell + Offset);
		return Sides;
	}

	// The column under a ramp cell, with the same open sides as the slope above it.
	FTransform MakeRampColumn(const FIntPoint& Cell, float CellSize, double Bottom, double Top, const FRampSlope& Slope, const FRampSides& Sides)
	{
		const double Minus = Sides.bOpenMinus ? RampFillSideInset : 0.0;
		const double Plus = Sides.bOpenPlus ? RampFillSideInset : 0.0;
		const FVector Across = Slope.Across();

		FTransform Column = MakeColumn(Cell, CellSize, Bottom, Top);
		Column.AddToTranslation(Across * ((Minus - Plus) * 0.5));
		Column.SetScale3D(Column.GetScale3D() - Across.GetAbs() * ((Minus + Plus) / CubeSize));
		return Column;
	}
}

int32 FTerrainInstances::CountTops() const
{
	int32 Count = 0;
	for (const TArray<FTransform>& Shade : Tops)
	{
		Count += Shade.Num();
	}
	return Count;
}

int32 FTerrainBuilder::GetShadeIndex(const FIntPoint& Cell, int32 HeightSteps)
{
	return FMath::Clamp(HeightSteps, 0, MaxShadedSteps) * 2 + ((Cell.X + Cell.Y) & 1);
}

FLinearColor FTerrainBuilder::GetShadeColor(const FTerrainTheme& Theme, int32 ShadeIndex)
{
	const int32 Steps = FMath::Clamp(ShadeIndex / 2, 0, MaxShadedSteps);
	const bool bDarkSquare = (ShadeIndex & 1) != 0;
	const float Brightness = (1.0f + Theme.HeightTint * Steps) * (bDarkSquare ? 1.0f - Theme.CheckerTint : 1.0f);

	FLinearColor Color = Theme.TopColor * Brightness;
	Color.A = 1.0f;
	return Color.GetClamped();
}

FTransform FTerrainBuilder::GetSurfacePlaneTransform(const FTerrainHeightField& Field, const FIntPoint& Cell, float CellSize)
{
	if (!Field.IsValid() || !Field.IsRamp(Cell))
	{
		return FTransform(FRotator::ZeroRotator, FVector(Cell.X * CellSize, Cell.Y * CellSize, Field.GetCellSurfaceHeight(Cell)), FVector(CellSize / CubeSize, CellSize / CubeSize, 1.0));
	}

	// Stretched along the slope so it still covers the whole cell seen from above.
	const FRampSlope Slope = MakeRampSlope(Field, Cell, CellSize);
	return FTransform(Slope.Rotation, Slope.SurfaceCentre, FVector(Slope.SlopeLength / CubeSize, CellSize / CubeSize, 1.0));
}

void FTerrainBuilder::ComputeInstances(const FTerrainHeightField& Field, float CellSize, const FTerrainTheme& Theme, float CollisionDepth, float TopInset, FTerrainInstances& OutInstances)
{
	OutInstances = FTerrainInstances();
	OutInstances.Tops.SetNum(GetShadeCount());
	OutInstances.TopSurfaces.SetNum(GetShadeCount());

	if (!Field.IsValid() || CellSize <= 0.0f)
	{
		return;
	}

	const double Depth = FMath::Max(1.0f, CollisionDepth);
	const double Inset = FMath::Max(0.0f, TopInset);
	const double Band = FMath::Max(static_cast<double>(Theme.TopBandThickness), Inset + 1.0);
	const double StepHeight = Field.GetStepHeight();

	for (int32 X = 0; X < Field.GetWidth(); ++X)
	{
		for (int32 Y = 0; Y < Field.GetHeight(); ++Y)
		{
			const FIntPoint Cell(X, Y);
			if (!Field.IsPlayable(Cell))
			{
				continue;
			}

			const double Low = Field.GetLowSteps(Cell) * StepHeight;
			const bool bRamp = Field.IsRamp(Cell);
			const int32 Shade = GetShadeIndex(Cell, Field.GetHeightSteps(Cell));

			// Solid from under the map up to the cell's (low) surface.
			OutInstances.Collision.Add(MakeColumn(Cell, CellSize, -Depth, Low));

			// The lowest ground next to this cell: below that nothing of this cell can be seen. Cells
			// outside the map count as the tile plane (Z = 0), where the boundary wall stands.
			double LowestNeighbour = Low;
			for (const ETerrainRamp Direction : { ETerrainRamp::PlusX, ETerrainRamp::MinusX, ETerrainRamp::PlusY, ETerrainRamp::MinusY })
			{
				const FIntPoint Neighbour = Cell + FTerrainHeightField::RampOffset(Direction);
				LowestNeighbour = FMath::Min(LowestNeighbour, Field.IsPlayable(Neighbour) ? Field.GetLowSteps(Neighbour) * StepHeight : 0.0);
			}

			if (bRamp)
			{
				const FRampSlope Slope = MakeRampSlope(Field, Cell, CellSize);

				// Thick enough to fill the wedge under the slope down to the cell's low surface.
				const double Fill = FMath::Max(Slope.Rise, 10.0);
				OutInstances.Collision.Add(Slope.MakeSlab(CellSize, 0.0, FMath::Max(Fill, 20.0)));
				const FRampSides OpenSides = FindOpenSides(Field, Cell, Slope);
				OutInstances.Tops[Shade].Add(Slope.MakeSlab(CellSize, Inset, Band, OpenSides, RampTopSideInset));
				OutInstances.TopSurfaces[Shade].Add(Slope.GetSurface());
				OutInstances.Sides.Add(Slope.MakeSlab(CellSize, Band, Band + Fill, OpenSides, RampFillSideInset));
				OutInstances.SideSurfaces.Add(Slope.GetSurface());

				if (LowestNeighbour < Low - UE_DOUBLE_KINDA_SMALL_NUMBER)
				{
					OutInstances.Sides.Add(MakeRampColumn(Cell, CellSize, LowestNeighbour, Low, Slope, OpenSides));
					OutInstances.SideSurfaces.Add(Slope.GetSurface());
				}
				continue;
			}

			OutInstances.Tops[Shade].Add(MakeColumn(Cell, CellSize, Low - Band, Low - Inset));
			OutInstances.TopSurfaces[Shade].Add(FVector(Low, 0.0, 0.0));

			if (LowestNeighbour < Low - Band - UE_DOUBLE_KINDA_SMALL_NUMBER)
			{
				OutInstances.Sides.Add(MakeColumn(Cell, CellSize, LowestNeighbour, Low - Band));
				OutInstances.SideSurfaces.Add(FVector(Low, 0.0, 0.0));
			}
		}
	}
}

float FTerrainBuilder::GetStoneAmount(const FVector& WorldLocation, const TArray<FTerrainStonePatch>& Patches)
{
	float Amount = 0.0f;
	for (const FTerrainStonePatch& Patch : Patches)
	{
		if (Patch.Radius > 0.0f)
		{
			const float Distance = static_cast<float>(FVector::Dist2D(WorldLocation, Patch.Location));
			Amount = FMath::Max(Amount, 1.0f - FMath::SmoothStep(Patch.Radius * 0.5f, Patch.Radius, Distance));
		}
	}
	return Amount;
}

int32 FTerrainBuilder::ApplyStone(AActor* Owner, const TArray<FTerrainStonePatch>& Patches)
{
	int32 StoneBlocks = 0;
	if (!Owner)
	{
		return StoneBlocks;
	}

	TInlineComponentArray<UInstancedStaticMeshComponent*> Components(Owner);
	for (UInstancedStaticMeshComponent* Component : Components)
	{
		if (!Component->ComponentHasTag(SurfaceTopsTag) || Component->NumCustomDataFloats != NumSurfaceData)
		{
			continue;
		}

		bool bChanged = false;
		for (int32 Index = 0; Index < Component->GetInstanceCount(); ++Index)
		{
			FTransform Block;
			Component->GetInstanceTransform(Index, Block, true);

			bool bStone = false;
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				const FVector Local((Corner & 1) ? 50.0 : -50.0, (Corner & 2) ? 50.0 : -50.0, 50.0);
				const float Amount = GetStoneAmount(Block.TransformPosition(Local), Patches);
				const int32 Slot = FirstStoneData + Corner;
				bStone |= Amount > 0.0f;

				// Most of the map has no stone before or after, so only real changes are written.
				if (Component->PerInstanceSMCustomData[Index * NumSurfaceData + Slot] != Amount)
				{
					Component->SetCustomDataValue(Index, Slot, Amount, false);
					bChanged = true;
				}
			}
			StoneBlocks += bStone ? 1 : 0;
		}

		if (bChanged)
		{
			Component->MarkRenderStateDirty();
		}
	}

	return StoneBlocks;
}

FTerrainBuildStats FTerrainBuilder::Build(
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
	FName GeneratedTag)
{
	FTerrainBuildStats Stats;

	if (!Owner || !Parent || !CubeMesh || !Field.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("TerrainBuilder: missing owner, parent, cube mesh or height field."));
		return Stats;
	}

	FTerrainInstances Instances;
	ComputeInstances(Field, CellSize, Theme, CollisionDepth, TopInset, Instances);

	// One material for everything: the shades mean nothing to it, so all tops go in one component.
	UMaterialInterface* SurfaceMaterial = Theme.SurfaceMaterial.LoadSynchronous();
	UMaterialInterface* TopMaterial = Theme.TopMaterial ? Theme.TopMaterial.Get() : SurfaceMaterial;
	UMaterialInterface* SideMaterial = Theme.SideMaterial ? Theme.SideMaterial.Get() : SurfaceMaterial;

	if (TopMaterial)
	{
		for (int32 Shade = 1; Shade < Instances.Tops.Num(); ++Shade)
		{
			Instances.Tops[0].Append(Instances.Tops[Shade]);
			Instances.TopSurfaces[0].Append(Instances.TopSurfaces[Shade]);
			Instances.Tops[Shade].Reset();
			Instances.TopSurfaces[Shade].Reset();
		}
	}

	// Adds the blocks, with the ground surface over each if a Surface Material needs it.
	const FTransform RootToWorld = Parent->GetComponentTransform();
	auto AddBlocks = [&RootToWorld](UHierarchicalInstancedStaticMeshComponent* Component, const TArray<FTransform>& Transforms, const TArray<FVector>& Surfaces, bool bSurfaceData)
	{
		if (bSurfaceData)
		{
			Component->SetNumCustomDataFloats(NumSurfaceData);
		}

		Component->AddInstances(Transforms, false);

		if (bSurfaceData)
		{
			float Data[NumSurfaceData] = {};
			for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
			{
				// The surface plane, moved into the world with the map.
				const FVector& Surface = Surfaces[Index];
				const FVector Point = RootToWorld.TransformPosition(FVector(0.0, 0.0, Surface.X));
				const FVector Normal = RootToWorld.TransformVectorNoScale(FVector(-Surface.Y, -Surface.Z, 1.0));
				const double SlopeX = -Normal.X / Normal.Z;
				const double SlopeY = -Normal.Y / Normal.Z;
				Data[0] = static_cast<float>(Point.Z - SlopeX * Point.X - SlopeY * Point.Y);
				Data[1] = static_cast<float>(SlopeX);
				Data[2] = static_cast<float>(SlopeY);
				Component->SetCustomData(Index, MakeArrayView(Data, NumSurfaceData), false);
			}
			Component->MarkRenderStateDirty();
		}
	};

	auto AddComponent = [&](const TCHAR* BaseName, const TArray<FTransform>& Transforms) -> UHierarchicalInstancedStaticMeshComponent*
	{
		if (Transforms.IsEmpty())
		{
			return nullptr;
		}

		// A destroyed component keeps its name until garbage collection, so rebuilds need a unique one.
		const FName ComponentName = MakeUniqueObjectName(Owner, UHierarchicalInstancedStaticMeshComponent::StaticClass(), BaseName);
		UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner, ComponentName);

		if (!GeneratedTag.IsNone())
		{
			Component->SetFlags(RF_Transient | RF_DuplicateTransient | RF_TextExportTransient);
			Component->ComponentTags.AddUnique(GeneratedTag);
		}

		Owner->AddInstanceComponent(Component);
		Component->SetupAttachment(Parent);
		Component->SetStaticMesh(CubeMesh);
		Component->SetCanEverAffectNavigation(false);
		++Stats.Components;
		return Component;
	};

	auto ApplyColor = [&](UHierarchicalInstancedStaticMeshComponent* Component, UMaterialInterface* RealMaterial, const FLinearColor& Color)
	{
		if (RealMaterial)
		{
			Component->SetMaterial(0, RealMaterial);
		}
		else if (ColorMaterial)
		{
			UMaterialInstanceDynamic* Tinted = UMaterialInstanceDynamic::Create(ColorMaterial, Owner);

			// Only the transient terrain component uses it; never save it.
			Tinted->SetFlags(RF_Transient);
			Tinted->SetVectorParameterValue(ColorParameterName, Color);
			Component->SetMaterial(0, Tinted);
		}
	};

	// Collision only: one hidden component carries all of it, so the visible ones stay cheap.
	if (UHierarchicalInstancedStaticMeshComponent* Collision = AddComponent(TEXT("TerrainCollision"), Instances.Collision))
	{
		Collision->ComponentTags.AddUnique(CollisionComponentTag);
		Collision->SetVisibility(false);
		Collision->SetCastShadow(false);
		Collision->SetCollisionProfileName(CollisionProfile);
		Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Collision->RegisterComponent();
		Collision->AddInstances(Instances.Collision, false);
		Stats.CollisionInstances = Instances.Collision.Num();
	}

	if (UHierarchicalInstancedStaticMeshComponent* Sides = AddComponent(TEXT("TerrainSides"), Instances.Sides))
	{
		Sides->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ApplyColor(Sides, SideMaterial, Theme.SideColor);
		Sides->RegisterComponent();
		AddBlocks(Sides, Instances.Sides, Instances.SideSurfaces, SurfaceMaterial && SideMaterial == SurfaceMaterial);
		Stats.SideInstances = Instances.Sides.Num();
	}

	for (int32 Shade = 0; Shade < Instances.Tops.Num(); ++Shade)
	{
		if (UHierarchicalInstancedStaticMeshComponent* Tops = AddComponent(*FString::Printf(TEXT("TerrainTops_%d"), Shade), Instances.Tops[Shade]))
		{
			Tops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ApplyColor(Tops, TopMaterial, GetShadeColor(Theme, Shade));
			const bool bSurfaceData = SurfaceMaterial && TopMaterial == SurfaceMaterial;
			if (bSurfaceData)
			{
				Tops->ComponentTags.AddUnique(SurfaceTopsTag);
			}
			Tops->RegisterComponent();
			AddBlocks(Tops, Instances.Tops[Shade], Instances.TopSurfaces[Shade], bSurfaceData);
			Stats.TopInstances += Instances.Tops[Shade].Num();
		}
	}

	UE_LOG(LogTemp, Log, TEXT("TerrainBuilder: %d collision, %d top and %d side instances in %d components."),
		Stats.CollisionInstances, Stats.TopInstances, Stats.SideInstances, Stats.Components);
	return Stats;
}
