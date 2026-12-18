#include "GrantMoneyLevelSelection.h"

#include "DrawDebugHelpers.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnemySpawnPlacement.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "MapArrays.h"
#include "MapEnvironmentPopulator.h"
#include "TerrainHeightField.h"
#include "TileMapRenderer.h"

const FName UGrantMoneyLevelSelection::PlainsId(TEXT("Plains"));
const FName UGrantMoneyLevelSelection::HighlandsId(TEXT("Highlands"));

UGrantMoneyLevelSelection* UGrantMoneyLevelSelection::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UGrantMoneyLevelSelection>() : nullptr;
}

TArray<FGrantMoneyLevelDefinition> UGrantMoneyLevelSelection::MakeDefaultDefinitions()
{
	TArray<FGrantMoneyLevelDefinition> Result;

	// The Module 3 map, unchanged: flat, TileGen tiles.
	FGrantMoneyLevelDefinition Plains;
	Plains.Id = PlainsId;
	Plains.DisplayName = FText::FromString(TEXT("Grassy Plains"));
	Plains.MapLevel = 1;
	Plains.bGenerateTerrain = false;
	Result.Add(Plains);

	// The experimental map: a generated island with strong hills.
	FGrantMoneyLevelDefinition Highlands;
	Highlands.Id = HighlandsId;
	Highlands.DisplayName = FText::FromString(TEXT("Highlands"));
	Highlands.MapLevel = FMapArrays::HighlandsLevel;
	Highlands.bGenerateTerrain = true;
	Highlands.Terrain.Seed = FMapArrays::DefaultGeneratedSeed;
	Highlands.Terrain.MaxHeightSteps = 5;
	Highlands.Terrain.FeatureScaleCells = 12.0f;
	Highlands.Terrain.Roughness = 0.4f;
	Highlands.Terrain.PlateauBias = 0.7f;
	Highlands.Terrain.CliffHeightSteps = 2;
	Highlands.Terrain.SafeZoneRadiusCells = 4;
	Result.Add(Highlands);

	return Result;
}

void UGrantMoneyLevelSelection::EnsureDefinitions() const
{
	if (!bDefinitionsBuilt)
	{
		Definitions = MakeDefaultDefinitions();
		bDefinitionsBuilt = true;
	}
}

const TArray<FGrantMoneyLevelDefinition>& UGrantMoneyLevelSelection::GetDefinitions() const
{
	EnsureDefinitions();
	return Definitions;
}

void UGrantMoneyLevelSelection::RegisterDefinition(const FGrantMoneyLevelDefinition& Definition)
{
	EnsureDefinitions();

	for (FGrantMoneyLevelDefinition& Existing : Definitions)
	{
		if (Existing.Id == Definition.Id)
		{
			Existing = Definition;
			return;
		}
	}

	Definitions.Add(Definition);
}

const FGrantMoneyLevelDefinition* UGrantMoneyLevelSelection::FindDefinition(FName Id) const
{
	EnsureDefinitions();
	return Definitions.FindByPredicate([Id](const FGrantMoneyLevelDefinition& Definition) { return Definition.Id == Id; });
}

const FGrantMoneyLevelDefinition* UGrantMoneyLevelSelection::FindDefinitionByMapLevel(int32 MapLevel) const
{
	EnsureDefinitions();
	return Definitions.FindByPredicate([MapLevel](const FGrantMoneyLevelDefinition& Definition) { return Definition.MapLevel == MapLevel; });
}

bool UGrantMoneyLevelSelection::SelectLevel(FName Id)
{
	const FGrantMoneyLevelDefinition* Definition = FindDefinition(Id);
	if (!Definition)
	{
		return false;
	}

	Selected = *Definition;
	bHasSelection = true;
	return true;
}

bool UGrantMoneyLevelSelection::SelectMapLevel(int32 MapLevel)
{
	if (MapLevel < 1)
	{
		return false;
	}

	if (const FGrantMoneyLevelDefinition* Definition = FindDefinitionByMapLevel(MapLevel))
	{
		Selected = *Definition;
	}
	else
	{
		Selected = FGrantMoneyLevelDefinition();
		Selected.Id = FName(*FString::Printf(TEXT("Map%d"), MapLevel));
		Selected.DisplayName = FText::FromString(FString::Printf(TEXT("Map %d"), MapLevel));
		Selected.MapLevel = MapLevel;
	}

	bHasSelection = true;
	return true;
}

void UGrantMoneyLevelSelection::ClearSelection()
{
	Selected = FGrantMoneyLevelDefinition();
	bHasSelection = false;
	bHasSeedOverride = false;
	bHasTerrainEnabledOverride = false;
}

void UGrantMoneyLevelSelection::SetTerrainSeedOverride(int32 Seed)
{
	SeedOverride = Seed;
	bHasSeedOverride = true;
}

void UGrantMoneyLevelSelection::ClearTerrainSeedOverride()
{
	bHasSeedOverride = false;
}

void UGrantMoneyLevelSelection::SetTerrainEnabledOverride(bool bEnabled)
{
	bTerrainEnabledOverride = bEnabled;
	bHasTerrainEnabledOverride = true;
}

void UGrantMoneyLevelSelection::ClearTerrainEnabledOverride()
{
	bHasTerrainEnabledOverride = false;
}

bool UGrantMoneyLevelSelection::GetSelectedDefinition(FGrantMoneyLevelDefinition& OutDefinition) const
{
	if (!bHasSelection)
	{
		return false;
	}

	OutDefinition = Selected;

	if (bHasSeedOverride)
	{
		OutDefinition.Terrain.Seed = SeedOverride;
	}

	if (bHasTerrainEnabledOverride)
	{
		OutDefinition.bGenerateTerrain = bTerrainEnabledOverride;
	}

	return true;
}

int32 UGrantMoneyLevelSelection::ApplyToWorld(UWorld* World) const
{
	FGrantMoneyLevelDefinition Definition;
	if (!World || !GetSelectedDefinition(Definition))
	{
		return 0;
	}

	int32 Changed = 0;

	for (TActorIterator<ATileMapRenderer> It(World); It; ++It)
	{
		It->ApplyLevelDefinition(Definition);
		++Changed;
	}

	// The populator has its own copy of the level number, which must match the renderer's.
	for (TActorIterator<AMapEnvironmentPopulator> It(World); It; ++It)
	{
		It->LevelToRender = Definition.MapLevel;
		++Changed;
	}

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyLevelSelection: building level '%s' (map %d, hills %s, seed %d) on %d actors."),
		*Definition.Id.ToString(), Definition.MapLevel, Definition.bGenerateTerrain ? TEXT("on") : TEXT("off"), Definition.Terrain.Seed, Changed);
	return Changed;
}

void UGrantMoneyLevelSelection::ReloadCurrentMap(const UObject* WorldContextObject)
{
	if (WorldContextObject && WorldContextObject->GetWorld())
	{
		UGameplayStatics::OpenLevel(WorldContextObject, FName(*UGameplayStatics::GetCurrentLevelName(WorldContextObject, true)));
	}
}

#if !UE_BUILD_SHIPPING
namespace
{
	UGrantMoneyLevelSelection* GetSelectionForCommand(UWorld* World, const TCHAR* Command)
	{
		UGrantMoneyLevelSelection* Selection = UGrantMoneyLevelSelection::Get(World);
		if (!Selection)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: only works while the game is running (Play In Editor)."), Command);
		}
		return Selection;
	}

	// Seed and hill changes need a level to act on; with nothing selected yet, start from the level
	// the renderer is showing.
	void EnsureSelection(UGrantMoneyLevelSelection* Selection, UWorld* World)
	{
		if (!Selection->HasSelection())
		{
			const ATileMapRenderer* Renderer = ATileMapRenderer::Find(World);
			Selection->SelectMapLevel(Renderer ? Renderer->LevelToRender : 1);
		}
	}

	// "GrantMoney.SetLevel 100": reloads the map as the given registered map number.
	FAutoConsoleCommandWithWorldAndArgs GSetLevelCommand(
		TEXT("GrantMoney.SetLevel"),
		TEXT("Dev only. GrantMoney.SetLevel <map number>: reloads the map as that registered map (1 = Grassy Plains, 100 = Highlands). 0 clears the choice."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			UGrantMoneyLevelSelection* Selection = GetSelectionForCommand(World, TEXT("GrantMoney.SetLevel"));
			if (!Selection || Args.Num() < 1)
			{
				UE_LOG(LogTemp, Warning, TEXT("Usage: GrantMoney.SetLevel <map number> (1 = Grassy Plains, 100 = Highlands, 0 = as set up in the Editor)."));
				return;
			}

			const int32 MapLevel = FCString::Atoi(*Args[0]);
			FGrantMoneyMapData MapData;
			if (MapLevel <= 0)
			{
				Selection->ClearSelection();
			}
			else if (!FMapArrays::GetMap(MapLevel, MapData))
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.SetLevel: map %d is not registered in MapArrays."), MapLevel);
				return;
			}
			else
			{
				Selection->ClearSelection();
				Selection->SelectMapLevel(MapLevel);
			}

			UGrantMoneyLevelSelection::ReloadCurrentMap(World);
		}));

	// "GrantMoney.Highlands 42": reloads as the Highlands map, optionally with a seed.
	FAutoConsoleCommandWithWorldAndArgs GHighlandsCommand(
		TEXT("GrantMoney.Highlands"),
		TEXT("Dev only. GrantMoney.Highlands [seed]: reloads the map as the experimental Highlands level. A seed gives a different island and hills."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			UGrantMoneyLevelSelection* Selection = GetSelectionForCommand(World, TEXT("GrantMoney.Highlands"));
			if (!Selection)
			{
				return;
			}

			Selection->ClearSelection();
			Selection->SelectLevel(UGrantMoneyLevelSelection::HighlandsId);
			if (Args.Num() > 0)
			{
				Selection->SetTerrainSeedOverride(FCString::Atoi(*Args[0]));
			}

			UGrantMoneyLevelSelection::ReloadCurrentMap(World);
		}));

	// "GrantMoney.TerrainSeed 7": the same level again with different hills.
	FAutoConsoleCommandWithWorldAndArgs GTerrainSeedCommand(
		TEXT("GrantMoney.TerrainSeed"),
		TEXT("Dev only. GrantMoney.TerrainSeed <seed>: reloads the current level with hills generated from that seed."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			UGrantMoneyLevelSelection* Selection = GetSelectionForCommand(World, TEXT("GrantMoney.TerrainSeed"));
			if (!Selection || Args.Num() < 1)
			{
				UE_LOG(LogTemp, Warning, TEXT("Usage: GrantMoney.TerrainSeed <seed>."));
				return;
			}

			EnsureSelection(Selection, World);
			Selection->SetTerrainSeedOverride(FCString::Atoi(*Args[0]));
			UGrantMoneyLevelSelection::ReloadCurrentMap(World);
		}));

	// "GrantMoney.Hills 1": hills on the current level, including the TileGen maps.
	FAutoConsoleCommandWithWorldAndArgs GHillsCommand(
		TEXT("GrantMoney.Hills"),
		TEXT("Dev only. GrantMoney.Hills <0|1>: reloads the current level with terrain off or on (works on the TileGen maps too)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			UGrantMoneyLevelSelection* Selection = GetSelectionForCommand(World, TEXT("GrantMoney.Hills"));
			if (!Selection || Args.Num() < 1)
			{
				UE_LOG(LogTemp, Warning, TEXT("Usage: GrantMoney.Hills <0|1>."));
				return;
			}

			EnsureSelection(Selection, World);
			Selection->SetTerrainEnabledOverride(FCString::Atoi(*Args[0]) != 0);
			UGrantMoneyLevelSelection::ReloadCurrentMap(World);
		}));

	// "GrantMoney.TerrainHeights 10": numbers each cell near the player with its height in steps.
	FAutoConsoleCommandWithWorldAndArgs GTerrainHeightsCommand(
		TEXT("GrantMoney.TerrainHeights"),
		TEXT("Dev only. GrantMoney.TerrainHeights [seconds]: draws each cell's height in steps (R = ramp) around the player for that long (default 10)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			FSpawnArena Arena;
			const ATileMapRenderer* Renderer = ATileMapRenderer::Find(World);
			if (!Renderer || !FSpawnArena::FromRenderer(Renderer, Arena) || !Arena.HasTerrain())
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.TerrainHeights: this level has no terrain."));
				return;
			}

			const float Seconds = Args.Num() > 0 ? FMath::Max(0.1f, FCString::Atof(*Args[0])) : 10.0f;
			const APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
			FIntPoint Centre = Arena.Terrain->GetStartCell();
			if (Player)
			{
				Arena.WorldToCell(Player->GetActorLocation(), Centre);
			}

			constexpr int32 Radius = 12;
			for (int32 X = Centre.X - Radius; X <= Centre.X + Radius; ++X)
			{
				for (int32 Y = Centre.Y - Radius; Y <= Centre.Y + Radius; ++Y)
				{
					const FIntPoint Cell(X, Y);
					if (!Arena.IsPlayableCell(Cell))
					{
						continue;
					}

					const bool bRamp = Arena.Terrain->IsRamp(Cell);
					const FString Label = bRamp ? FString::Printf(TEXT("R%d"), Arena.Terrain->GetHeightSteps(Cell)) : FString::FromInt(Arena.Terrain->GetHeightSteps(Cell));
					DrawDebugString(World, Arena.GetCellSurfaceLocation(Cell) + FVector(0.0, 0.0, 20.0), Label, nullptr, bRamp ? FColor::Yellow : FColor::White, Seconds, true);
				}
			}
		}));
}
#endif
