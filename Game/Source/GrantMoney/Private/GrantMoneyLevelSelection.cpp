#include "GrantMoneyLevelSelection.h"

#include "ArcherEnemy.h"
#include "BruteEnemy.h"
#include "FlyerEnemy.h"
#include "GeneratedFootprint.h"
#include "Misc/Paths.h"
#include "TerrainPreview.h"
#include "SpitterEnemy.h"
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
const FName UGrantMoneyLevelSelection::DesertId(TEXT("Desert"));
const FName UGrantMoneyLevelSelection::HellId(TEXT("Hell"));

UGrantMoneyLevelSelection* UGrantMoneyLevelSelection::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UGrantMoneyLevelSelection>() : nullptr;
}

TArray<FGrantMoneyLevelDefinition> UGrantMoneyLevelSelection::MakeDefaultDefinitions()
{
	TArray<FGrantMoneyLevelDefinition> Result;

	// The Module 3 map: flat, TileGen tiles. The run is ten minutes long and gets harder the whole way: more
	// enemies, tougher enemies, and a new enemy type roughly every two minutes.
	FGrantMoneyLevelDefinition Plains;
	Plains.Id = PlainsId;
	Plains.DisplayName = FText::FromString(TEXT("Grassy Plains"));
	Plains.MapLevel = 1;
	Plains.bGenerateTerrain = false;
	Plains.RunDurationSeconds = 600.0f;
	Plains.EnemyHealthGrowth = 2.5f;
	// Slimes alone for two minutes, then one more type every two minutes. Which type comes at which of the
	// four times is mixed up at the start of each run (AEnemySpawner::RandomizeEnemyOrder).
	Plains.Roster.Emplace(nullptr, 10.0f, 0.0f, 0, 1);
	Plains.Roster.Emplace(AFlyerEnemy::StaticClass(), 2.0f, 120.0f, 18, 3);
	Plains.Roster.Emplace(AArcherEnemy::StaticClass(), 2.0f, 240.0f, 8, 1);
	Plains.Roster.Emplace(ASpitterEnemy::StaticClass(), 1.5f, 360.0f, 6, 1);
	Plains.Roster.Emplace(ABruteEnemy::StaticClass(), 1.5f, 480.0f, 6, 1);
	Result.Add(Plains);

	// Level 2 (SCRUM-X5): a wide open basin of low dunes. Flyers and Archers make the open ground dangerous.
	FGrantMoneyLevelDefinition Desert;
	Desert.Id = DesertId;
	Desert.DisplayName = FText::FromString(TEXT("Desert"));
	Desert.MapLevel = FMapArrays::DesertLevel;
	Desert.Footprint = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Basin);
	Desert.bGenerateTerrain = true;
	Desert.Terrain.Seed = 2101;
	Desert.Terrain.MaxHeightSteps = 2;
	Desert.Terrain.FeatureScaleCells = 22.0f;
	Desert.Terrain.Roughness = 0.15f;
	Desert.Terrain.PlateauBias = 0.1f;
	Desert.Terrain.CliffHeightSteps = 1;
	Desert.Terrain.SafeZoneRadiusCells = 5;
	Desert.Terrain.RampLengthCells = 3;
	Desert.Terrain.RampWidthCells = 3;
	Desert.Theme.TopColor = FLinearColor(0.76f, 0.60f, 0.32f);
	Desert.Theme.SideColor = FLinearColor(0.55f, 0.36f, 0.18f);
	Desert.Theme.HeightTint = 0.06f;
	Desert.Theme.CheckerTint = 0.04f;
	Desert.Theme.bTintBoundaryWall = true;
	Desert.Theme.WallColor = FLinearColor(0.62f, 0.45f, 0.25f);
	Desert.Sky.bEnabled = true;
	Desert.Sky.SunColor = FLinearColor(1.0f, 0.93f, 0.78f);
	Desert.Sky.SunIntensity = 7.0f;
	Desert.Sky.SkyLightColor = FLinearColor(1.0f, 0.95f, 0.85f);
	Desert.Sky.SkyLightIntensity = 1.1f;
	Desert.RunDurationSeconds = 600.0f;
	Desert.EnemyHealthGrowth = 2.5f;
	Desert.Roster.Emplace(nullptr, 8.0f, 0.0f, 0, 1);
	Desert.Roster.Emplace(AFlyerEnemy::StaticClass(), 4.0f, 120.0f, 24, 3);
	Desert.Roster.Emplace(AArcherEnemy::StaticClass(), 3.0f, 240.0f, 12, 1);
	Desert.Roster.Emplace(ASpitterEnemy::StaticClass(), 1.0f, 360.0f, 6, 1);
	Desert.Roster.Emplace(ABruteEnemy::StaticClass(), 1.0f, 480.0f, 6, 1);
	Desert.EnemyHealthMultiplier = 1.6f;
	Desert.EnemyDamageMultiplier = 1.3f;
	Desert.EnemyCapMultiplier = 1.2f;
	Desert.BossDisplayName = FText::FromString(TEXT("Dune Tyrant"));
	Desert.BossHealthMultiplier = 1.8f;
	Desert.bTintBoss = true;
	Desert.BossColor = FLinearColor(1.6f, 0.9f, 0.15f);
	Desert.Twist.Type = EGrantMoneyLevelTwist::FlyerSwarm;
	Desert.Twist.FirstDelaySeconds = 30.0f;
	Desert.Twist.IntervalSeconds = 35.0f;
	Desert.Twist.Count = 6;
	Desert.Twist.Announcement = FText::FromString(TEXT("Flyer swarm!"));
	Result.Add(Desert);

	// Level 3 (SCRUM-X5): jagged arenas of tall dark rock. Brutes and Spitters fill the tight ground.
	FGrantMoneyLevelDefinition Hell;
	Hell.Id = HellId;
	Hell.DisplayName = FText::FromString(TEXT("Hell"));
	Hell.MapLevel = FMapArrays::HellLevel;
	Hell.Footprint = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Shards);
	Hell.bGenerateTerrain = true;
	Hell.Terrain.Seed = 6660;
	Hell.Terrain.MaxHeightSteps = 6;
	Hell.Terrain.FeatureScaleCells = 8.0f;
	Hell.Terrain.Roughness = 0.7f;
	Hell.Terrain.PlateauBias = 0.9f;
	Hell.Terrain.CliffHeightSteps = 3;
	Hell.Terrain.SafeZoneRadiusCells = 4;
	Hell.Theme.TopColor = FLinearColor(0.16f, 0.06f, 0.05f);
	Hell.Theme.SideColor = FLinearColor(0.75f, 0.12f, 0.02f);
	Hell.Theme.HeightTint = 0.08f;
	Hell.Theme.CheckerTint = 0.05f;
	Hell.Theme.TopBandThickness = 30.0f;
	Hell.Theme.bTintBoundaryWall = true;
	Hell.Theme.WallColor = FLinearColor(0.10f, 0.03f, 0.03f);
	Hell.Sky.bEnabled = true;
	Hell.Sky.SunColor = FLinearColor(1.0f, 0.35f, 0.20f);
	Hell.Sky.SunIntensity = 3.5f;
	Hell.Sky.SkyLightColor = FLinearColor(1.0f, 0.45f, 0.35f);
	Hell.Sky.SkyLightIntensity = 0.6f;
	Hell.RunDurationSeconds = 600.0f;
	Hell.EnemyHealthGrowth = 2.5f;
	Hell.Roster.Emplace(nullptr, 7.0f, 0.0f, 0, 1);
	Hell.Roster.Emplace(ABruteEnemy::StaticClass(), 3.0f, 120.0f, 12, 1);
	Hell.Roster.Emplace(ASpitterEnemy::StaticClass(), 3.0f, 240.0f, 10, 1);
	Hell.Roster.Emplace(AFlyerEnemy::StaticClass(), 1.5f, 360.0f, 18, 3);
	Hell.Roster.Emplace(AArcherEnemy::StaticClass(), 1.5f, 480.0f, 8, 1);
	Hell.EnemyHealthMultiplier = 2.4f;
	Hell.EnemyDamageMultiplier = 1.7f;
	Hell.EnemyCapMultiplier = 1.4f;
	Hell.bSpawnWithClearPath = true;
	Hell.EnemySpawnMinDistance = 600.0f;
	Hell.EnemySpawnMaxDistance = 1500.0f;
	Hell.BossDisplayName = FText::FromString(TEXT("Infernal Slime"));
	Hell.BossHealthMultiplier = 3.0f;
	Hell.bTintBoss = true;
	Hell.BossColor = FLinearColor(2.5f, 0.25f, 0.05f);
	Hell.Twist.Type = EGrantMoneyLevelTwist::FireEruptions;
	Hell.Twist.FirstDelaySeconds = 20.0f;
	Hell.Twist.IntervalSeconds = 9.0f;
	Hell.Twist.Count = 3;
	Hell.Twist.Radius = 220.0f;
	Hell.Twist.ScatterRadius = 600.0f;
	Hell.Twist.FuseSeconds = 1.6f;
	Hell.Twist.Damage = 12.0f;
	Result.Add(Hell);

	// The experimental map: a generated island with strong hills. Not part of the campaign.
	FGrantMoneyLevelDefinition Highlands;
	Highlands.Id = HighlandsId;
	Highlands.DisplayName = FText::FromString(TEXT("Highlands"));
	Highlands.MapLevel = FMapArrays::HighlandsLevel;
	Highlands.Footprint = FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Island);
	// A big map: 192 x 192 cells of 2 m (384 m across), so every area, cliff line and slope is twice as wide
	// as with 1 m cells, without needing more blocks.
	Highlands.Footprint.GridSize = FMapArrays::HighlandsGridSize;
	Highlands.CellScale = 2.0f;
	Highlands.bGenerateTerrain = true;
	Highlands.Terrain.Seed = FMapArrays::DefaultGeneratedSeed;
	// Large flat areas joined by wide slopes, on four levels 8 m apart (0, 8, 16 and 24 m): cliffs more than
	// four times the player's height, and twice or three times that where two levels are skipped.
	Highlands.Terrain.StepHeight = 200.0f;
	Highlands.Terrain.Style = ETerrainStyle::Regions;
	Highlands.Terrain.RegionSizeCells = 32.0f;
	Highlands.Terrain.SlopeWidthCells = 8;
	Highlands.Terrain.MaxHeightSteps = 12;
	Highlands.Terrain.CliffHeightSteps = 4;
	Highlands.Terrain.Roughness = 0.25f;
	// 2 cells = 4 m along for each 2 m up: 27 degrees, steep enough for a fast slide and easy to walk.
	Highlands.Terrain.RampLengthCells = 2;
	Highlands.Terrain.SafeZoneRadiusCells = 5;
	// Twelve steps of it would turn the highest ground white at the default tint.
	Highlands.Theme.HeightTint = 0.05f;
	// The pixelated forest ground. The colours above are only seen if this material is missing.
	Highlands.Theme.SurfaceMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Environment/Terrain/MI_TerrainForest.MI_TerrainForest")));
	// The dark, muted forest look. The exposure has to be held, or a screen full of dark ground is brightened
	// again; the stronger ambient light keeps the shaded sides of cliffs readable.
	Highlands.Sky.bEnabled = true;
	Highlands.Sky.SkyLightIntensity = 3.0f;
	Highlands.Sky.bFixedExposure = true;
	Highlands.Sky.FixedExposure = 0.0f;
	// Three totems would be lost on a map this size.
	Highlands.RewardTotemCount = 12;
	// The same ten minutes as Plains, with the same enemies arriving at the same times.
	Highlands.RunDurationSeconds = Plains.RunDurationSeconds;
	Highlands.EnemyHealthGrowth = Plains.EnemyHealthGrowth;
	Highlands.Roster = Plains.Roster;
	Result.Add(Highlands);

	return Result;
}

FName UGrantMoneyLevelSelection::ResolveLevelName(const FString& Text) const
{
	const FString Wanted = Text.TrimStartAndEnd();
	if (Wanted.IsEmpty())
	{
		return NAME_None;
	}

	EnsureDefinitions();

	const bool bNumber = Wanted.IsNumeric();
	const int32 MapNumber = bNumber ? FCString::Atoi(*Wanted) : 0;
	for (const FGrantMoneyLevelDefinition& Definition : Definitions)
	{
		if (Definition.Id.ToString().Equals(Wanted, ESearchCase::IgnoreCase)
			|| Definition.DisplayName.ToString().Equals(Wanted, ESearchCase::IgnoreCase)
			|| (bNumber && Definition.MapLevel == MapNumber))
		{
			return Definition.Id;
		}
	}

	return NAME_None;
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

	// "GrantMoney.SetLevel" lives in CampaignDebugCommands.cpp (SCRUM-X5): it now also takes level names
	// and starts the run on that level.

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

	// "GrantMoney.TerrainPreview": saves a top-down picture of the current level's terrain.
	FAutoConsoleCommandWithWorldAndArgs GTerrainPreviewCommand(
		TEXT("GrantMoney.TerrainPreview"),
		TEXT("Dev only. Saves a top-down picture of this level's terrain to Saved/TerrainPreview (lighter = higher, dark = cliff, sand = slope, white = start)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			FSpawnArena Arena;
			const ATileMapRenderer* Renderer = ATileMapRenderer::Find(World);
			if (!Renderer || !FSpawnArena::FromRenderer(Renderer, Arena) || !Arena.HasTerrain())
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.TerrainPreview: this level has no terrain."));
				return;
			}

			const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / FString::Printf(TEXT("TerrainPreview/Level%d_%s.bmp"), Renderer->LevelToRender, *FDateTime::Now().ToString(TEXT("%H%M%S"))));
			if (FTerrainPreview::SaveBmp(*Arena.Terrain, Path, 4))
			{
				UE_LOG(LogTemp, Display, TEXT("GrantMoney.TerrainPreview: saved %s"), *Path);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.TerrainPreview: could not write %s"), *Path);
			}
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
