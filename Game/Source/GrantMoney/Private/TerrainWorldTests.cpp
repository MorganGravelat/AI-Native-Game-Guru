#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossLunge.h"
#include "Components/CapsuleComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "EnemyBase.h"
#include "EnemySpawnPlacement.h"
#include "EnemySpawner.h"
#include "GrantMoneyLevelSelection.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnvironmentPlacer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HealthComponent.h"
#include "MapArrays.h"
#include "MapCameraPawn.h"
#include "PlayerSpawnResolver.h"
#include "RewardTotemSpawner.h"
#include "TerrainBuilder.h"
#include "TerrainHeightField.h"
#include "Tests/AutomationCommon.h"
#include "Tests/BossTestTypes.h"
#include "Tests/EmergenceTestTypes.h"
#include "TileMapRenderer.h"
#include "XpOrbPickup.h"

// SCRUM-X2: the terrain in a world. These tests build real terrain (the Highlands map through the real
// renderer, or a hand-made cliff through FTerrainBuilder) in an empty test world, and check the systems
// that have to follow the ground: traces, the spawner, enemy climbing, drops, the boss lunge, totems,
// props and the camera.

namespace TerrainWorldTest
{
    // A synthetic map with a hand-made terrain on it. Cell (X, Y) is centred on (X * 100, Y * 100).
    struct FTerrainArena
    {
        BossTest::FTestArena Map;
        TSharedPtr<FTerrainHeightField> Field;

        void Init(int32 Size)
        {
            Map.Init(FIntPoint(0, 0), FIntPoint(Size - 1, Size - 1));

            TArray<uint8> Mask;
            Mask.Init(0, BossTest::N * BossTest::N);
            for (int32 X = 0; X < Size; ++X)
            {
                for (int32 Y = 0; Y < Size; ++Y)
                {
                    Mask[X * BossTest::N + Y] = 1;
                }
            }

            Field = MakeShared<FTerrainHeightField>();
            Field->InitFlat(BossTest::N, BossTest::N, Mask, 100.0f);
            Map.Arena.Terrain = Field;
        }

        // Raises every cell from column FromX on.
        void RaiseFromColumn(int32 FromX, int32 Size, int32 HeightSteps)
        {
            for (int32 X = FromX; X < Size; ++X)
            {
                for (int32 Y = 0; Y < Size; ++Y)
                {
                    Field->SetCellHeight(FIntPoint(X, Y), HeightSteps);
                }
            }
        }

        const FSpawnArena& Arena() const { return Map.Arena; }
    };

    // A renderer set up as the Highlands level, spawned before play begins so BeginPlay builds it.
    ATileMapRenderer* SpawnHighlands(UWorld* World, int32 Seed)
    {
        ATileMapRenderer* Renderer = World->SpawnActor<ATileMapRenderer>();
        if (Renderer)
        {
            Renderer->LevelToRender = FMapArrays::HighlandsLevel;
            Renderer->bGenerateTerrain = true;
            Renderer->TerrainSettings.Seed = Seed;
            Renderer->TerrainSettings.MaxHeightSteps = 5;
            Renderer->TerrainSettings.FeatureScaleCells = 12.0f;
            Renderer->TerrainSettings.PlateauBias = 0.7f;
        }
        return Renderer;
    }

    UHierarchicalInstancedStaticMeshComponent* FindTagged(const AActor* Actor, FName Tag)
    {
        TArray<UHierarchicalInstancedStaticMeshComponent*> Components;
        Actor->GetComponents(Components);
        for (UHierarchicalInstancedStaticMeshComponent* Component : Components)
        {
            if (Component->ComponentHasTag(Tag))
            {
                return Component;
            }
        }
        return nullptr;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainWorldHighlandsTest,
    "GrantMoney.Terrain.World.HighlandsBuildsSolidGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainWorldHighlandsTest::RunTest(const FString& Parameters)
{
    const int32 SeedBefore = FMapArrays::GetGeneratedMapSeed(FMapArrays::HighlandsLevel);

    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    ATileMapRenderer* Renderer = TerrainWorldTest::SpawnHighlands(World, 21);
    if (!TestNotNull(TEXT("Renderer spawned"), Renderer))
    {
        return false;
    }

    // The real level: its cell size, its step height and its cliffs. Only the seed is the test's own.
    for (const FGrantMoneyLevelDefinition& Definition : UGrantMoneyLevelSelection::MakeDefaultDefinitions())
    {
        if (Definition.Id == UGrantMoneyLevelSelection::HighlandsId)
        {
            Renderer->CellScale = Definition.CellScale;
            Renderer->TerrainSettings = Definition.Terrain;
            Renderer->TerrainSettings.Seed = 21;
        }
    }

    // The heights exist before the map is built: the player is spawned on them before BeginPlay.
    TestFalse(TEXT("Not ready before play begins"), Renderer->IsMapReady());
    TestTrue(TEXT("The level has terrain"), Renderer->HasTerrain());

    FSpawnArena Arena;
    if (!TestTrue(TEXT("An arena can be built before play"), FSpawnArena::FromRenderer(Renderer, Arena)) || !TestTrue(TEXT("with its terrain"), Arena.HasTerrain()))
    {
        return false;
    }

    TestEqual(TEXT("The arena knows the cells are 2 m wide"), Arena.CellSize, 200.0f);

    const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(Arena.Map);
    if (!TestFalse(TEXT("The island has safe start cells"), SafeCells.IsEmpty()))
    {
        return false;
    }

    const FVector StartSurface = Renderer->GetCellSurfaceLocation(SafeCells[0]);
    TestEqual(TEXT("The player start is on the terrain surface"), StartSurface.Z, Renderer->GetGroundHeightAt(FVector2D(StartSurface.X, StartSurface.Y)), 0.01);
    TestEqual(TEXT("The arena agrees with the renderer about the ground height"), Arena.GetGroundZAt(StartSurface), StartSurface.Z, 0.01);
    TestEqual(TEXT("The world-level query agrees too"), ATileMapRenderer::GetGroundHeightInWorld(World, StartSurface + FVector(0.0, 0.0, 900.0)), StartSurface.Z, 0.01);
    TestTrue(TEXT("The start stands on level ground"), Arena.IsLevelGround(StartSurface));
    TestTrue(TEXT("Find returns the renderer"), ATileMapRenderer::Find(World) == Renderer);

    if (!WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    TestTrue(TEXT("Ready once BeginPlay has built the terrain"), Renderer->IsMapReady());

    const UHierarchicalInstancedStaticMeshComponent* Collision = TerrainWorldTest::FindTagged(Renderer, FTerrainBuilder::CollisionComponentTag);
    if (!TestNotNull(TEXT("The terrain collision component exists"), Collision))
    {
        return false;
    }

    TestTrue(TEXT("It has collision"), Collision->IsCollisionEnabled());
    TestFalse(TEXT("It is hidden: the coloured blocks are separate"), Collision->IsVisible());
    TestTrue(TEXT("It blocks pawns"), Collision->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
    TestTrue(TEXT("It blocks ground traces"), Collision->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);
    TestTrue(TEXT("At least one box per playable cell"), Collision->GetInstanceCount() >= Arena.Terrain->CountPlayable());

    // Every playable cell: a trace straight down lands on the height the query reports. Covers flat
    // blocks at every height and the tilted ramp slabs.
    int32 Checked = 0;
    int32 Raised = 0;
    int32 Ramps = 0;
    int32 Wrong = 0;
    int32 WrongCorners = 0;
    const double Top = (Arena.Terrain->GetMaxHeightSteps() + 2) * Arena.GetTerrainStepHeight();

    for (int32 X = 0; X < Arena.Map.Width; ++X)
    {
        for (int32 Y = 0; Y < Arena.Map.Height; ++Y)
        {
            const FIntPoint Cell(X, Y);
            if (!Arena.IsPlayableCell(Cell))
            {
                continue;
            }

            // A few cm off the centre: a long ray down the exact centre line of a tilted slab can slip past it
            // (rounding in the physics engine; a shorter ray at the same spot, or one 1 cm away, hits).
            FVector Surface = Arena.GetCellSurfaceLocation(Cell) + FVector(3.0, 7.0, 0.0);
            Surface.Z = Arena.GetGroundZAt(Surface);
            FHitResult Hit;
            const bool bHit = World->LineTraceSingleByChannel(Hit, FVector(Surface.X, Surface.Y, Top), FVector(Surface.X, Surface.Y, -200.0), ECC_Visibility);
            if (!bHit || FMath::Abs(Hit.ImpactPoint.Z - Surface.Z) > 1.0)
            {
                ++Wrong;
                if (Wrong <= 5)
                {
                    AddError(FString::Printf(TEXT("Cell (%d, %d): expected ground at %.1f, trace %s %.1f"), X, Y, Surface.Z, bHit ? TEXT("hit at") : TEXT("missed, Z"), bHit ? Hit.ImpactPoint.Z : 0.0));
                }
            }

            // And near the cell's corner, so wide cells leave no gaps between blocks. From just above the ground: at the
            // edge of the map the boundary wall stands over the corner.
            const FVector Corner = Surface + FVector(0.45, 0.45, 0.0) * Arena.CellSize;
            const double CornerZ = Arena.GetGroundZAt(Corner);
            const bool bCornerHit = World->LineTraceSingleByChannel(Hit, FVector(Corner.X, Corner.Y, CornerZ + 100.0), FVector(Corner.X, Corner.Y, -200.0), ECC_Visibility);
            WrongCorners += (!bCornerHit || FMath::Abs(Hit.ImpactPoint.Z - CornerZ) > 1.0) ? 1 : 0;

            ++Checked;
            Raised += Surface.Z > 50.0 ? 1 : 0;
            Ramps += Arena.Terrain->IsRamp(Cell) ? 1 : 0;
        }
    }

    TestEqual(TEXT("Every cell's ground is where the height query says"), Wrong, 0);
    TestEqual(TEXT("Near the corners too"), WrongCorners, 0);
    TestTrue(TEXT("The island is a big play area"), Checked > 1200);
    TestTrue(TEXT("Much of it is raised"), Raised > 200);
    TestTrue(TEXT("It has ramps"), Ramps > 0);
    AddInfo(FString::Printf(TEXT("Highlands seed 21: %d playable cells, %d raised, %d ramp cells, %d collision instances."), Checked, Raised, Ramps, Collision->GetInstanceCount()));

    // The boundary wall keeps its no-climb tag and rises WallHeight above the tallest ground.
    const UHierarchicalInstancedStaticMeshComponent* Walls = TerrainWorldTest::FindTagged(Renderer, AEnemyBase::NoClimbTag);
    if (TestNotNull(TEXT("The boundary wall is tagged so enemies never climb it"), Walls) && TestTrue(TEXT("The wall has segments"), Walls->GetInstanceCount() > 0))
    {
        FTransform Segment;
        Walls->GetInstanceTransform(0, Segment, false);
        const double WallTop = Segment.GetLocation().Z + Segment.GetScale3D().Z * 50.0;
        TestEqual(TEXT("The wall stands on the tile plane"), Segment.GetLocation().Z - Segment.GetScale3D().Z * 50.0, 0.0, 0.01);
        TestEqual(TEXT("and tops out WallHeight above the tallest ground"), WallTop, static_cast<double>(Arena.Terrain->GetMaxHeightSteps() * Arena.GetTerrainStepHeight() + Renderer->WallHeight), 0.01);
    }

    // A different seed rebuilds a different island, and ends ready again.
    Renderer->TerrainSettings.Seed = 22;
    Renderer->RebuildMap();
    FSpawnArena Rebuilt;
    TestTrue(TEXT("Still ready after a rebuild with a new seed"), Renderer->IsMapReady());
    TestTrue(TEXT("The rebuilt arena has terrain"), FSpawnArena::FromRenderer(Renderer, Rebuilt) && Rebuilt.HasTerrain());
    TestTrue(TEXT("It is a new terrain"), Rebuilt.Terrain != Arena.Terrain);
    TestEqual(TEXT("The island follows the terrain seed"), FMapArrays::GetGeneratedMapSeed(FMapArrays::HighlandsLevel), 22);

    FMapArrays::SetGeneratedMapSeed(FMapArrays::HighlandsLevel, SeedBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainWorldFlatLevelTest,
    "GrantMoney.Terrain.World.FlatLevelIsUnchanged",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainWorldFlatLevelTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    ATileMapRenderer* Renderer = World->SpawnActor<ATileMapRenderer>();
    if (!TestNotNull(TEXT("Renderer spawned"), Renderer) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    // Defaults: level 1, no terrain.
    TestEqual(TEXT("Level 1 by default"), Renderer->LevelToRender, 1);
    TestFalse(TEXT("Terrain is off by default"), Renderer->bGenerateTerrain);
    TestFalse(TEXT("So the level has no terrain"), Renderer->HasTerrain());
    TestTrue(TEXT("The flat map is ready"), Renderer->IsMapReady());
    TestNull(TEXT("No terrain collision component is built"), TerrainWorldTest::FindTagged(Renderer, FTerrainBuilder::CollisionComponentTag));

    FSpawnArena Arena;
    if (!TestTrue(TEXT("Arena from the renderer"), FSpawnArena::FromRenderer(Renderer, Arena)))
    {
        return false;
    }

    TestFalse(TEXT("The arena has no terrain"), Arena.HasTerrain());
    TestEqual(TEXT("No terrain, no step height"), Arena.GetTerrainStepHeight(), 0.0f);

    const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(Arena.Map);
    if (!TestFalse(TEXT("Safe cells"), SafeCells.IsEmpty()))
    {
        return false;
    }

    const FVector Cell = Renderer->GetCellWorldLocation(SafeCells[0]);
    TestTrue(TEXT("The surface location is the tile location"), Renderer->GetCellSurfaceLocation(SafeCells[0]).Equals(Cell, 0.001));
    TestEqual(TEXT("Ground height is the tile height everywhere"), Renderer->GetGroundHeightAt(FVector2D(Cell.X, Cell.Y)), 0.0, 0.001);
    TestEqual(TEXT("and through the arena"), Arena.GetGroundZAt(Cell), Arena.GetGroundZ(), 0.001);
    TestTrue(TEXT("Playable flat ground counts as level"), Arena.IsLevelGround(Cell));
    TestFalse(TEXT("Off the map is not level ground"), Arena.IsLevelGround(FVector(-5000.0, -5000.0, 0.0)));

    // Level 1 with hills switched on: the TileGen map gets terrain too, and the ground follows it.
    Renderer->bGenerateTerrain = true;
    Renderer->TerrainSettings.Seed = 5;
    Renderer->RebuildMap();

    FSpawnArena Hilly;
    TestTrue(TEXT("Ready with hills on"), Renderer->IsMapReady());
    if (!TestTrue(TEXT("Level 1 has terrain now"), FSpawnArena::FromRenderer(Renderer, Hilly) && Hilly.HasTerrain()))
    {
        return false;
    }

    int32 Wrong = 0;
    int32 Raised = 0;
    for (int32 X = 0; X < Hilly.Map.Width; X += 2)
    {
        for (int32 Y = 0; Y < Hilly.Map.Height; Y += 2)
        {
            const FIntPoint MapCell(X, Y);
            if (!Hilly.IsPlayableCell(MapCell))
            {
                continue;
            }

            const FVector Surface = Hilly.GetCellSurfaceLocation(MapCell);
            FHitResult Hit;
            const bool bHit = World->LineTraceSingleByChannel(Hit, FVector(Surface.X, Surface.Y, 1500.0), FVector(Surface.X, Surface.Y, -200.0), ECC_Visibility);
            Wrong += (!bHit || FMath::Abs(Hit.ImpactPoint.Z - Surface.Z) > 1.0) ? 1 : 0;
            Raised += Surface.Z > 50.0 ? 1 : 0;
        }
    }
    TestEqual(TEXT("The ground is where the height query says on the TileGen map too"), Wrong, 0);
    TestTrue(TEXT("Some of level 1 is raised"), Raised > 0);

    // And off again: back to the flat map.
    Renderer->bGenerateTerrain = false;
    Renderer->RebuildMap();
    TestFalse(TEXT("Hills off again: no terrain"), Renderer->HasTerrain());
    FHitResult FlatHit;
    TestTrue(TEXT("The flat ground slab is back"), World->LineTraceSingleByChannel(FlatHit, Cell + FVector(0.0, 0.0, 400.0), Cell - FVector(0.0, 0.0, 400.0), ECC_Visibility));
    TestEqual(TEXT("at the tile height"), FlatHit.ImpactPoint.Z, 0.0, 1.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainWorldSpawnerTest,
    "GrantMoney.Terrain.World.SpawnerPlacesEnemiesOnTheHills",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainWorldSpawnerTest::RunTest(const FString& Parameters)
{
    const int32 SeedBefore = FMapArrays::GetGeneratedMapSeed(FMapArrays::HighlandsLevel);

    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    ATileMapRenderer* Renderer = TerrainWorldTest::SpawnHighlands(World, 21);
    FSpawnArena Arena;
    if (!TestNotNull(TEXT("Renderer spawned"), Renderer) || !WorldWrapper.BeginPlayInTestWorld()
        || !TestTrue(TEXT("Map built"), Renderer->IsMapReady()) || !FSpawnArena::FromRenderer(Renderer, Arena))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    const FVector Start = Arena.GetCellSurfaceLocation(Arena.Terrain->GetStartCell());

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ACharacter* Player = World->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(Start + FVector(0.0, 0.0, 100.0)), Params);
    AEnemySpawner* Spawner = World->SpawnActor<AEnemySpawner>();
    if (!TestNotNull(TEXT("Player spawned"), Player) || !TestNotNull(TEXT("Spawner spawned"), Spawner))
    {
        return false;
    }

    // No arena override: the spawner finds the renderer, its map and its terrain by itself.
    Player->GetCharacterMovement()->DisableMovement();
    Spawner->bRequireActiveRun = false;
    Spawner->SetCentreActor(Player);
    Spawner->SetRandomSeed(7);
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 2200.0f;
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 20;
    Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 200;

    int32 Spawned = 0;
    for (int32 Batch = 0; Batch < 5; ++Batch)
    {
        Spawned += Spawner->SpawnBatch().Spawned;
    }

    TestTrue(TEXT("Enemies spawn on the terrain"), Spawned >= 40);

    TSet<int32> Heights;
    for (TActorIterator<AEnemyBase> It(World); It; ++It)
    {
        float Radius = 0.0f;
        float HalfHeight = 0.0f;
        It->GetCapsuleComponent()->GetScaledCapsuleSize(Radius, HalfHeight);

        const FVector Location = It->GetActorLocation();
        const double GroundZ = Arena.GetGroundZAt(Location);
        if (FMath::Abs((Location.Z - HalfHeight) - (GroundZ + Spawner->GroundClearance)) > 1.5)
        {
            AddError(FString::Printf(TEXT("%s stands at %.1f but the ground there is at %.1f"), *It->GetName(), Location.Z - HalfHeight, GroundZ));
        }

        if (!Arena.IsFootprintPlayable(Location, Radius))
        {
            AddError(FString::Printf(TEXT("%s spawned off the playable cells"), *It->GetName()));
        }

        Heights.Add(FMath::RoundToInt32(GroundZ / 100.0));
    }

    TestTrue(TEXT("They stand at several different heights, not all on one level"), Heights.Num() >= 2);

    FMapArrays::SetGeneratedMapSeed(FMapArrays::HighlandsLevel, SeedBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainWorldClimbTest,
    "GrantMoney.Terrain.World.EnemyClimbsATerrainCliff",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainWorldClimbTest::RunTest(const FString& Parameters)
{
    // A two-step (200 cm) terrain cliff built by the real terrain builder: low ground up to X = 1150,
    // high ground after it. The player cannot jump it; an enemy climbs it to reach a target on top.
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();

    constexpr int32 Size = 24;
    TerrainWorldTest::FTerrainArena Terrain;
    Terrain.Init(Size);
    Terrain.RaiseFromColumn(12, Size, 2);

    AActor* Ground = World->SpawnActor<AActor>();
    USceneComponent* Root = NewObject<USceneComponent>(Ground, TEXT("Root"));
    Ground->SetRootComponent(Root);
    Root->RegisterComponent();

    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("Engine cube loads"), Cube))
    {
        return false;
    }

    const FTerrainBuildStats Stats = FTerrainBuilder::Build(Ground, Root, *Terrain.Field, FTerrainTheme(), Cube, nullptr, 100.0f, 20.0f, 0.0f, TEXT("BlockAll"), NAME_None);
    TestEqual(TEXT("One collision column per playable cell"), Stats.CollisionInstances, Size * Size);
    TestTrue(TEXT("The cliff face and the raised edge are drawn"), Stats.SideInstances > 0);
    TestEqual(TEXT("One top per cell"), Stats.TopInstances, Size * Size);

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AChaseTestEnemy* Chaser = World->SpawnActor<AChaseTestEnemy>(AChaseTestEnemy::StaticClass(), FTransform(FVector(600.0, 1000.0, 100.0)), Params);
    AActor* Target = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Chaser spawned"), Chaser) || !TestNotNull(TEXT("Target spawned"), Target))
    {
        return false;
    }

    USceneComponent* TargetRoot = NewObject<USceneComponent>(Target, TEXT("Root"));
    Target->SetRootComponent(TargetRoot);
    TargetRoot->RegisterComponent();
    TargetRoot->SetWorldLocation(FVector(1900.0, 1000.0, 300.0));
    Chaser->ChaseTarget = Target;

    auto Bottom = [Chaser]() { return Chaser->GetActorLocation().Z - Chaser->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); };

    constexpr float Step = 1.0f / 60.0f;
    bool bClimbed = false;
    for (float Time = 0.0f; Time < 14.0f; Time += Step)
    {
        WorldWrapper.TickTestWorld(Step);
        bClimbed |= Chaser->IsClimbing();
    }

    TestTrue(TEXT("The enemy climbed the cliff face"), bClimbed);
    TestFalse(TEXT("It is no longer climbing"), Chaser->IsClimbing());
    TestTrue(TEXT("It ended past the cliff, on the high ground"), Chaser->GetActorLocation().X > 1200.0);
    TestEqual(TEXT("Standing on top of the two-step plateau"), static_cast<float>(Bottom()), 200.0f, 5.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainWorldDropTest,
    "GrantMoney.Terrain.World.DropsLandOnTheGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainWorldDropTest::RunTest(const FString& Parameters)
{
    const int32 SeedBefore = FMapArrays::GetGeneratedMapSeed(FMapArrays::HighlandsLevel);

    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    ATileMapRenderer* Renderer = TerrainWorldTest::SpawnHighlands(World, 21);
    FSpawnArena Arena;
    if (!TestNotNull(TEXT("Renderer spawned"), Renderer) || !WorldWrapper.BeginPlayInTestWorld() || !FSpawnArena::FromRenderer(Renderer, Arena))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    // An enemy that dies well above the ground (part-way up a cliff, or flying): its XP orb goes to the
    // ground under it rather than hanging in the air.
    const FVector Ground = Arena.GetCellSurfaceLocation(Arena.Terrain->GetStartCell());

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AEnemyBase* Enemy = World->SpawnActor<AEnemyBase>(AEnemyBase::StaticClass(), FTransform(Ground + FVector(0.0, 0.0, 600.0)), Params);
    if (!TestNotNull(TEXT("Enemy spawned"), Enemy))
    {
        return false;
    }

    Enemy->GetCharacterMovement()->DisableMovement();
    Enemy->bDropsXpOrb = true;
    const double HalfHeight = Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    TestTrue(TEXT("The enemy dies"), Enemy->GetHealth()->ApplyDamage(100000.0f, nullptr) > 0.0f);

    int32 Orbs = 0;
    for (TActorIterator<AXpOrbPickup> It(World); It; ++It)
    {
        ++Orbs;
        TestEqual(TEXT("The orb rests at enemy-centre height above the ground, not where the enemy died"), It->GetActorLocation().Z, Ground.Z + HalfHeight, 0.5);
        TestEqual(TEXT("Directly under where it died (X)"), It->GetActorLocation().X, Ground.X, 0.01);
    }
    TestEqual(TEXT("One orb dropped"), Orbs, 1);

    FMapArrays::SetGeneratedMapSeed(FMapArrays::HighlandsLevel, SeedBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainArenaLungeTest,
    "GrantMoney.Terrain.Arena.BossLungeStopsAtCliffs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainArenaLungeTest::RunTest(const FString& Parameters)
{
    // 20 x 20, low ground up to X = 1150, a two-step plateau after it.
    constexpr int32 Size = 20;
    TerrainWorldTest::FTerrainArena Terrain;
    Terrain.Init(Size);
    Terrain.RaiseFromColumn(12, Size, 2);
    const FSpawnArena& Arena = Terrain.Arena();

    TestTrue(TEXT("The arena has terrain"), Arena.HasTerrain());
    TestEqual(TEXT("Step height comes from the terrain"), Arena.GetTerrainStepHeight(), 100.0f);
    TestEqual(TEXT("Low ground"), Arena.GetGroundZAt(FVector(800.0, 1000.0, 55.0)), 0.0, 0.01);
    TestEqual(TEXT("High ground"), Arena.GetGroundZAt(FVector(1500.0, 1000.0, -9.0)), 200.0, 0.01);
    TestEqual(TEXT("Cell surface location carries the height"), Arena.GetCellSurfaceLocation(FIntPoint(15, 3)).Z, 200.0, 0.01);

    const float Radius = 50.0f;
    const FVector LowStart(800.0, 1000.0, 0.0);

    const float Blocked = FBossLungeMath::ComputeSafeDistance(Arena, LowStart, FVector::ForwardVector, 800.0f, Radius);
    TestTrue(TEXT("A charge at the cliff is cut short"), Blocked > 0.0f && Blocked < 800.0f);
    TestTrue(TEXT("It stops with the capsule's front at the foot of the cliff"), LowStart.X + Blocked + Radius <= 1150.0f + 0.5f);
    TestTrue(TEXT("and not far short of it"), LowStart.X + Blocked + Radius >= 1150.0f - 26.0f);

    TestEqual(TEXT("Along the foot of the cliff nothing stops it"), FBossLungeMath::ComputeSafeDistance(Arena, LowStart, FVector::RightVector, 800.0f, Radius), 800.0f);
    TestEqual(TEXT("Off the top of the cliff it runs on (and falls)"), FBossLungeMath::ComputeSafeDistance(Arena, FVector(1600.0, 1000.0, 200.0), FVector::BackwardVector, 800.0f, Radius), 800.0f);
    TestEqual(TEXT("The player's dash is not stopped by cliffs (bStopAtCliffs false)"), FBossLungeMath::ComputeSafeDistance(Arena, LowStart, FVector::ForwardVector, 800.0f, 0.0f, 25.0f, false), 800.0f);

    // A ramp up a one-step rise does not stop the charge; the same rise as a cliff does.
    TerrainWorldTest::FTerrainArena Ramped;
    Ramped.Init(Size);
    Ramped.RaiseFromColumn(12, Size, 1);
    TestTrue(TEXT("A one-step cliff stops it too"), FBossLungeMath::ComputeSafeDistance(Ramped.Arena(), LowStart, FVector::ForwardVector, 800.0f, Radius) < 800.0f);

    for (int32 Y = 0; Y < Size; ++Y)
    {
        Ramped.Field->SetCellHeight(FIntPoint(12, Y), 0);
        Ramped.Field->SetCellHeight(FIntPoint(13, Y), 0);
        Ramped.Field->SetCellRamp(FIntPoint(12, Y), ETerrainRamp::PlusX, 0, 2);
        Ramped.Field->SetCellRamp(FIntPoint(13, Y), ETerrainRamp::PlusX, 1, 2);
    }
    TestEqual(TEXT("Up a ramp the charge goes the whole way"), FBossLungeMath::ComputeSafeDistance(Ramped.Arena(), LowStart, FVector::ForwardVector, 800.0f, Radius), 800.0f);
    TestEqual(TEXT("Half-way up the ramp the ground is half a step up"), Ramped.Arena().GetGroundZAt(FVector(1250.0, 1000.0, 0.0)), 50.0, 0.01);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainArenaPlacementTest,
    "GrantMoney.Terrain.Arena.TotemsAndPropsNeedLevelGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainArenaPlacementTest::RunTest(const FString& Parameters)
{
    // 10 x 10: columns 0..4 low, 5..9 one step up.
    constexpr int32 Size = 10;
    TerrainWorldTest::FTerrainArena Terrain;
    Terrain.Init(Size);
    Terrain.RaiseFromColumn(5, Size, 1);
    const FSpawnArena& Arena = Terrain.Arena();

    // Totems: the outer ring is off (footprint), and so are the two columns along the cliff.
    TArray<FVector> Positions;
    ARewardTotemSpawner::GatherCandidatePositions(Arena, 120.0f, Positions);
    TestEqual(TEXT("8 rows of 6 columns are left for totems"), Positions.Num(), 48);

    int32 OnHighGround = 0;
    for (const FVector& Position : Positions)
    {
        TestTrue(TEXT("A totem candidate is on level ground"), Arena.IsLevelGround(Position));
        TestEqual(TEXT("and at the height of the ground there"), Position.Z, Arena.GetGroundZAt(Position), 0.01);
        OnHighGround += Position.Z > 50.0 ? 1 : 0;
    }
    TestEqual(TEXT("Half of them are up on the plateau"), OnHighGround, 24);

    // Props: a footprint must sit on one flat height.
    float Height = -1.0f;
    FEnvironmentPlacement OnLow;
    OnLow.CellX = 1;
    OnLow.CellY = 1;
    OnLow.FootprintCells = 2;
    TestTrue(TEXT("A prop fits on the low ground"), FEnvironmentTerrainFit::GetFootprintHeight(*Terrain.Field, OnLow, Height));
    TestEqual(TEXT("at height 0"), Height, 0.0f);

    FEnvironmentPlacement OnHigh = OnLow;
    OnHigh.CellX = 6;
    TestTrue(TEXT("A prop fits on the plateau"), FEnvironmentTerrainFit::GetFootprintHeight(*Terrain.Field, OnHigh, Height));
    TestEqual(TEXT("at the plateau's height"), Height, 100.0f);

    FEnvironmentPlacement AcrossCliff = OnLow;
    AcrossCliff.CellX = 4;
    TestFalse(TEXT("A prop never straddles a cliff"), FEnvironmentTerrainFit::GetFootprintHeight(*Terrain.Field, AcrossCliff, Height));

    Terrain.Field->SetCellRamp(FIntPoint(2, 2), ETerrainRamp::PlusX, 0, 1);
    TestFalse(TEXT("A prop never stands on a ramp"), FEnvironmentTerrainFit::GetFootprintHeight(*Terrain.Field, OnLow, Height));

    FEnvironmentPlacement OffMap = OnLow;
    OffMap.CellX = 40;
    TestFalse(TEXT("A prop never stands off the map"), FEnvironmentTerrainFit::GetFootprintHeight(*Terrain.Field, OffMap, Height));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTerrainCameraArmTest,
    "GrantMoney.Terrain.Camera.ArmShortensInsteadOfEnteringAHill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTerrainCameraArmTest::RunTest(const FString& Parameters)
{
    // The pivot is 150 above flat ground; the arm goes back (-X) and up at 25 degrees.
    const FVector Pivot(0.0, 0.0, 150.0);
    const FVector ArmDirection = FRotator(25.0, 180.0, 0.0).Vector();

    auto FlatGround = [](const FVector&) { return 0.0; };
    TestEqual(TEXT("Over flat ground the arm keeps its full length"),
        AMapCameraPawn::ComputeTerrainArmLength(Pivot, ArmDirection, 450.0f, 150.0f, 60.0f, FlatGround), 450.0f);

    // A 500 cm plateau starting 250 cm behind the pivot: the far end of the arm would be inside it.
    auto Plateau = [](const FVector& Location) { return Location.X < -250.0 ? 500.0 : 0.0; };
    const float Shortened = AMapCameraPawn::ComputeTerrainArmLength(Pivot, ArmDirection, 450.0f, 150.0f, 60.0f, Plateau);
    TestTrue(TEXT("A hill behind the player shortens the arm"), Shortened < 450.0f);
    TestTrue(TEXT("The camera stops before the hill"), (Pivot + ArmDirection * Shortened).X >= -250.0);
    TestTrue(TEXT("but not below the minimum length"), Shortened >= 150.0f);

    // A hill right behind the pivot cannot push the arm below its minimum.
    auto Wall = [](const FVector& Location) { return Location.X < -10.0 ? 900.0 : 0.0; };
    TestEqual(TEXT("The arm is never shorter than the minimum"), AMapCameraPawn::ComputeTerrainArmLength(Pivot, ArmDirection, 450.0f, 150.0f, 60.0f, Wall), 150.0f);
    TestEqual(TEXT("A desired length below the minimum is kept as it is"), AMapCameraPawn::ComputeTerrainArmLength(Pivot, ArmDirection, 100.0f, 150.0f, 60.0f, Wall), 100.0f);

    // A low hill the arm passes well above does nothing.
    auto LowHill = [](const FVector& Location) { return Location.X < -250.0 ? 100.0 : 0.0; };
    TestEqual(TEXT("A hill below the arm does not shorten it"), AMapCameraPawn::ComputeTerrainArmLength(Pivot, ArmDirection, 450.0f, 150.0f, 60.0f, LowHill), 450.0f);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
