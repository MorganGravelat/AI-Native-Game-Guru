#include "TerrainBuilder.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

const FName FTerrainBuilder::CollisionComponentTag(TEXT("GrantMoney.TerrainCollision"));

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

	// The geometry of one ramp cell's slope.
	struct FRampSlope
	{
		FRotator Rotation = FRotator::ZeroRotator;
		FVector SurfaceCentre = FVector::ZeroVector;
		FVector Normal = FVector::UpVector;
		double SlopeLength = 100.0;
		double Rise = 0.0;

		// A slab lying in the slope, between two depths below its surface.
		FTransform MakeSlab(float CellSize, double DepthFrom, double DepthTo) const
		{
			return FTransform(
				Rotation,
				SurfaceCentre - Normal * ((DepthFrom + DepthTo) * 0.5),
				FVector(SlopeLength / CubeSize, CellSize / CubeSize, (DepthTo - DepthFrom) / CubeSize));
		}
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
		return FTransform(FRotator::ZeroRotator, FVector(Cell.X * CellSize, Cell.Y * CellSize, Field.GetCellSurfaceHeight(Cell)), FVector::OneVector);
	}

	// Stretched along the slope so it still covers the whole cell seen from above.
	const FRampSlope Slope = MakeRampSlope(Field, Cell, CellSize);
	return FTransform(Slope.Rotation, Slope.SurfaceCentre, FVector(Slope.SlopeLength / CellSize, 1.0, 1.0));
}

void FTerrainBuilder::ComputeInstances(const FTerrainHeightField& Field, float CellSize, const FTerrainTheme& Theme, float CollisionDepth, float TopInset, FTerrainInstances& OutInstances)
{
	OutInstances = FTerrainInstances();
	OutInstances.Tops.SetNum(GetShadeCount());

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
				OutInstances.Tops[Shade].Add(Slope.MakeSlab(CellSize, Inset, Band));
				OutInstances.Sides.Add(Slope.MakeSlab(CellSize, Band, Band + Fill));

				if (LowestNeighbour < Low - UE_DOUBLE_KINDA_SMALL_NUMBER)
				{
					OutInstances.Sides.Add(MakeColumn(Cell, CellSize, LowestNeighbour, Low));
				}
				continue;
			}

			OutInstances.Tops[Shade].Add(MakeColumn(Cell, CellSize, Low - Band, Low - Inset));

			if (LowestNeighbour < Low - Band - UE_DOUBLE_KINDA_SMALL_NUMBER)
			{
				OutInstances.Sides.Add(MakeColumn(Cell, CellSize, LowestNeighbour, Low - Band));
			}
		}
	}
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
		ApplyColor(Sides, Theme.SideMaterial, Theme.SideColor);
		Sides->RegisterComponent();
		Sides->AddInstances(Instances.Sides, false);
		Stats.SideInstances = Instances.Sides.Num();
	}

	for (int32 Shade = 0; Shade < Instances.Tops.Num(); ++Shade)
	{
		if (UHierarchicalInstancedStaticMeshComponent* Tops = AddComponent(*FString::Printf(TEXT("TerrainTops_%d"), Shade), Instances.Tops[Shade]))
		{
			Tops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ApplyColor(Tops, Theme.TopMaterial, GetShadeColor(Theme, Shade));
			Tops->RegisterComponent();
			Tops->AddInstances(Instances.Tops[Shade], false);
			Stats.TopInstances += Instances.Tops[Shade].Num();
		}
	}

	UE_LOG(LogTemp, Log, TEXT("TerrainBuilder: %d collision, %d top and %d side instances in %d components."),
		Stats.CollisionInstances, Stats.TopInstances, Stats.SideInstances, Stats.Components);
	return Stats;
}
