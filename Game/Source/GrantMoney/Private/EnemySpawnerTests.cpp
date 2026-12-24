#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ArcherEnemy.h"
#include "BruteEnemy.h"
#include "EnemyBase.h"
#include "EnemyEmergenceComponent.h"
#include "EnemySpawner.h"
#include "FlyerEnemy.h"
#include "SpitterEnemy.h"
#include "EnemyTuningSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "HealthComponent.h"
#include "StatsComponent.h"
#include "RunController.h"
#include "SlimeEnemy.h"
#include "Tests/AutomationCommon.h"

namespace SpawnerTest
{
    constexpr int32 N = FGrantMoneyMapData::MapSize;

    // A game world with play started, a synthetic map (playable cells MinCell..MaxCell), a ground slab
    // under it (a plain blocking box, standing in for the renderer's slabs), a frozen stand-in player and
    // a spawner that uses them. The spawner ignores the run state and uses a fixed random seed.
    // Nothing ticks unless a test steps the world, so enemies stay where they spawn.
    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        uint16 Ground[N][FGrantMoneyMapData::MaxMapSize];
        uint8 Valid[N][FGrantMoneyMapData::MaxMapSize];
        FSpawnArena Arena;
        ACharacter* Player = nullptr;
        AEnemySpawner* Spawner = nullptr;

        // GroundMargin makes the slab larger than the playable area, so only the map data keeps enemies off it.
        bool Create(FAutomationTestBase& Test, const FIntPoint& MinCell, const FIntPoint& MaxCell, const FVector& PlayerLocation, float GroundMargin = 0.0f)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            FMemory::Memzero(Ground, sizeof(Ground));
            FMemory::Memzero(Valid, sizeof(Valid));
            for (int32 X = MinCell.X; X <= MaxCell.X; ++X)
            {
                for (int32 Y = MinCell.Y; Y <= MaxCell.Y; ++Y)
                {
                    Valid[X][Y] = 1;
                    Ground[X][Y] = 1;
                }
            }

            Arena.Map.Ground = Ground;
            Arena.Map.Valid = Valid;
            Arena.Map.Width = N;
            Arena.Map.Height = N;

            const FVector Low((MinCell.X - 0.5) * 100.0, (MinCell.Y - 0.5) * 100.0, 0.0);
            const FVector High((MaxCell.X + 0.5) * 100.0, (MaxCell.Y + 0.5) * 100.0, 0.0);
            AddBox(Low - FVector(GroundMargin, GroundMargin, 0.0), High + FVector(GroundMargin, GroundMargin, 0.0), -20.0, 0.0, true);

            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World()->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(PlayerLocation), Params);
            Spawner = World()->SpawnActor<AEnemySpawner>();
            if (!Test.TestNotNull(TEXT("Player spawned"), Player) || !Test.TestNotNull(TEXT("Spawner spawned"), Spawner))
            {
                return false;
            }

            Player->GetCharacterMovement()->DisableMovement();
            Spawner->bRequireActiveRun = false;
            Spawner->SetArenaOverride(Arena);
            Spawner->SetCentreActor(Player);
            Spawner->SetRandomSeed(2026);

            // These tests are about timing, placement and the cap with one enemy type, as in Module 3: an
            // empty roster means "only EnemyClass". The roster tests at the end of the file set their own.
            Spawner->SetRoster({});
            return true;
        }

        UWorld* World() const { return WorldWrapper.GetTestWorld(); }

        // A static box from corner Low to corner High (XY) spanning heights BottomZ..TopZ.
        // BlocksTraces: blocks everything (like the ground slabs). Otherwise it blocks only pawns, so the
        // ground trace passes through it and only the capsule check can reject a position.
        AActor* AddBox(const FVector& Low, const FVector& High, double BottomZ, double TopZ, bool bBlocksTraces)
        {
            AActor* Actor = World()->SpawnActor<AActor>();
            UBoxComponent* Box = NewObject<UBoxComponent>(Actor, TEXT("Box"));
            Box->SetBoxExtent(FVector((High.X - Low.X) * 0.5, (High.Y - Low.Y) * 0.5, (TopZ - BottomZ) * 0.5));
            Actor->SetRootComponent(Box);
            if (bBlocksTraces)
            {
                Box->SetCollisionProfileName(TEXT("BlockAll"));
            }
            else
            {
                Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Box->SetCollisionObjectType(ECC_WorldStatic);
                Box->SetCollisionResponseToAllChannels(ECR_Ignore);
                Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
            }
            Box->RegisterComponent();
            Box->SetWorldLocation(FVector((Low.X + High.X) * 0.5, (Low.Y + High.Y) * 0.5, (BottomZ + TopZ) * 0.5));
            return Actor;
        }

        TArray<AEnemyBase*> Enemies() const
        {
            TArray<AEnemyBase*> Result;
            for (TActorIterator<AEnemyBase> It(World()); It; ++It)
            {
                if (!It->IsActorBeingDestroyed())
                {
                    Result.Add(*It);
                }
            }
            return Result;
        }

        void SetPaused(bool bPaused)
        {
            World()->GetWorldSettings()->SetPauserPlayerState(bPaused ? World()->SpawnActor<APlayerState>() : nullptr);
        }
    };

    // The 20 x 20 cell map used by most tests, with the player in the middle.
    const FIntPoint MapMin(0, 0);
    const FIntPoint MapMax(19, 19);
    const FVector MapCentre(1000.0, 1000.0, 100.0);

    float GroundDistance(const AActor* A, const AActor* B)
    {
        return static_cast<float>(FVector::Dist2D(A->GetActorLocation(), B->GetActorLocation()));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerDefaultsTest,
    "GrantMoney.Run.EnemySpawner.Defaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerDefaultsTest::RunTest(const FString& Parameters)
{
    const AEnemySpawner* Defaults = GetDefault<AEnemySpawner>();
    TestTrue(TEXT("Spawns slimes by default"), Defaults->EnemyClass == ASlimeEnemy::StaticClass());
    TestTrue(TEXT("Minimum distance is below the maximum"), Defaults->MinSpawnDistance < Defaults->MaxSpawnDistance);
    TestTrue(TEXT("Spawning starts slower than it ends"), Defaults->SpawnIntervalAtStart > Defaults->SpawnIntervalAtEnd);
    TestTrue(TEXT("Batches start smaller than they end"), Defaults->BatchSizeAtStart < Defaults->BatchSizeAtEnd);
    TestTrue(TEXT("The cap starts lower than it ends"), Defaults->MaxActiveEnemiesAtStart < Defaults->MaxActiveEnemiesAtEnd);
    TestTrue(TEXT("Both ends of the ramp are at least one enemy"), Defaults->BatchSizeAtStart >= 1 && Defaults->BatchSizeAtEnd >= 1);
    TestTrue(TEXT("A positive ramp time"), Defaults->DifficultyRampSeconds > 0.0f);
    TestTrue(TEXT("Waits for the run by default"), Defaults->bRequireActiveRun);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerDifficultyRampTest,
    "GrantMoney.Run.EnemySpawner.DifficultyRampsOverTime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerDifficultyRampTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->SpawnIntervalAtStart = 4.0f;
    Spawner->SpawnIntervalAtEnd = 1.0f;
    Spawner->BatchSizeAtStart = 1;
    Spawner->BatchSizeAtEnd = 5;
    Spawner->MaxActiveEnemiesAtStart = 4;
    Spawner->MaxActiveEnemiesAtEnd = 20;
    Spawner->DifficultyRampSeconds = 100.0f;
    Spawner->bRequireActiveRun = false;

    // This test checks the ramp's raw Lerp math, so it pins the exponent to a straight line (the
    // SCRUM-37 default eases the ramp instead — see FEnemySpawnerDifficultyEasesByDefaultTest).
    Spawner->DifficultyCurveExponent = 1.0f;

    // With no run controller and no override, survival time is 0: the slow, small, low-cap start.
    TestEqual(TEXT("No run, no override: difficulty is 0"), Spawner->GetDifficultyAlpha(), 0.0f);
    TestEqual(TEXT("Slow interval at the start"), Spawner->GetCurrentSpawnInterval(), 4.0f);
    TestEqual(TEXT("Small batch at the start"), Spawner->GetCurrentBatchSize(), 1);
    TestEqual(TEXT("Low cap at the start"), Spawner->GetCurrentMaxActiveEnemies(), 4);

    // Halfway through the ramp: halfway between the two ends.
    Spawner->SetElapsedSecondsOverride(50.0f);
    TestEqual(TEXT("Halfway difficulty"), Spawner->GetDifficultyAlpha(), 0.5f, 0.001f);
    TestEqual(TEXT("Halfway interval"), Spawner->GetCurrentSpawnInterval(), 2.5f, 0.001f);
    TestEqual(TEXT("Halfway batch, rounded"), Spawner->GetCurrentBatchSize(), 3);
    TestEqual(TEXT("Halfway cap, rounded"), Spawner->GetCurrentMaxActiveEnemies(), 12);

    // Past the ramp: stays at the "AtEnd" values, never overshoots.
    Spawner->SetElapsedSecondsOverride(500.0f);
    TestEqual(TEXT("Difficulty caps at 1"), Spawner->GetDifficultyAlpha(), 1.0f);
    TestEqual(TEXT("Fast interval at the end"), Spawner->GetCurrentSpawnInterval(), 1.0f);
    TestEqual(TEXT("Large batch at the end"), Spawner->GetCurrentBatchSize(), 5);
    TestEqual(TEXT("High cap at the end"), Spawner->GetCurrentMaxActiveEnemies(), 20);

    // Spawning itself speeds up: the one due batch is small early and large late, even over the same time.
    Spawner->SetElapsedSecondsOverride(0.0f);
    Spawner->MinSpawnDistance = 100.0f;
    Spawner->MaxSpawnDistance = 800.0f;
    Spawner->AdvanceSpawning(4.0f);
    const int32 EarlyCount = Scene.Enemies().Num();
    TestEqual(TEXT("One small batch lands once the (long) early interval is reached"), EarlyCount, 1);

    Spawner->SetElapsedSecondsOverride(500.0f);
    Spawner->AdvanceSpawning(4.0f);
    const int32 LateCount = Scene.Enemies().Num() - EarlyCount;
    TestTrue(FString::Printf(TEXT("The same 4 s produces a bigger batch late (%d) than early (%d)"), LateCount, EarlyCount), LateCount > EarlyCount);

    // Going back to following the run controller.
    Spawner->SetElapsedSecondsOverride(-1.0f);
    TestEqual(TEXT("No run controller, override cleared: back to difficulty 0"), Spawner->GetDifficultyAlpha(), 0.0f);

    ARunController* Run = Scene.World()->SpawnActor<ARunController>();
    Run->StartDelaySeconds = 0.0f;
    Run->RunDurationSeconds = 100.0f;
    Spawner->SetRunController(Run);
    Run->StartRun();
    Run->AdvanceRun(50.0f);
    TestEqual(TEXT("Difficulty follows the run controller's elapsed time"), Spawner->GetDifficultyAlpha(), 0.5f, 0.001f);

    // The ramp is as long as the round timer, whatever the spawner's own number says.
    for (const float Round : { 180.0f, 210.0f, 600.0f })
    {
        Run->RunDurationSeconds = Round;
        TestEqual(TEXT("The ramp is the round"), Spawner->GetRampSeconds(), Round);
        Spawner->SetElapsedSecondsOverride(Round * 0.5f);
        TestEqual(TEXT("Half the round: half the difficulty"), Spawner->GetDifficultyAlpha(), 0.5f, 0.001f);
        Spawner->SetElapsedSecondsOverride(Round - 1.0f);
        TestTrue(TEXT("Still rising a second before the boss"), Spawner->GetDifficultyAlpha() < 1.0f);
        Spawner->SetElapsedSecondsOverride(Round);
        TestEqual(TEXT("At its hardest as the timer ends"), Spawner->GetDifficultyAlpha(), 1.0f);
    }

    Spawner->bMatchRoundTimer = false;
    TestEqual(TEXT("Switched off: the spawner's own ramp"), Spawner->GetRampSeconds(), 100.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerDifficultyEasesByDefaultTest,
    "GrantMoney.Run.EnemySpawner.DifficultyEasesInByDefault",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerDifficultyEasesByDefaultTest::RunTest(const FString& Parameters)
{
    // SCRUM-37: with no DifficultyCurve asset, the default exponent must noticeably ease the ramp in,
    // not rise in a straight line, so a run begins gently and saves its busiest pressure for the end.
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->bRequireActiveRun = false;
    Spawner->DifficultyRampSeconds = 100.0f;
    TestTrue(TEXT("Eased by default (exponent above 1)"), Spawner->DifficultyCurveExponent > 1.0f);

    Spawner->SetElapsedSecondsOverride(25.0f); // a quarter of the way through the ramp
    TestTrue(TEXT("Noticeably gentler than linear a quarter of the way in"), Spawner->GetDifficultyAlpha() < 0.25f);

    Spawner->SetElapsedSecondsOverride(50.0f); // halfway through the ramp
    TestTrue(TEXT("Still gentler than linear at the halfway point"), Spawner->GetDifficultyAlpha() < 0.5f);

    Spawner->SetElapsedSecondsOverride(100.0f); // the full ramp
    TestEqual(TEXT("Still reaches exactly 1 at the end, whatever the exponent"), Spawner->GetDifficultyAlpha(), 1.0f);

    // An exponent of 1 is a plain straight line (the pre-SCRUM-37 behaviour), still available if wanted.
    Spawner->DifficultyCurveExponent = 1.0f;
    Spawner->SetElapsedSecondsOverride(50.0f);
    TestEqual(TEXT("Exponent 1 is exactly linear"), Spawner->GetDifficultyAlpha(), 0.5f, 0.001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerRingAndCapTest,
    "GrantMoney.Run.EnemySpawner.RingAndCap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerRingAndCapTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 700.0f;
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 3;
    Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 7;

    FEnemySpawnBatchResult First = Spawner->SpawnBatch();
    TestEqual(TEXT("First batch spawns 3"), First.Spawned, 3);
    TestEqual(TEXT("Nothing skipped"), First.SkippedNoPosition + First.SkippedByCap, 0);
    TestEqual(TEXT("Second batch spawns 3"), Spawner->SpawnBatch().Spawned, 3);
    TestEqual(TEXT("Counts 6 active"), Spawner->GetActiveEnemyCount(), 6);

    const FEnemySpawnBatchResult Third = Spawner->SpawnBatch();
    TestEqual(TEXT("Third batch is cut to the one free slot"), Third.Spawned, 1);
    TestEqual(TEXT("Two were skipped by the cap"), Third.SkippedByCap, 2);
    TestEqual(TEXT("At the cap"), Spawner->GetActiveEnemyCount(), 7);

    const FEnemySpawnBatchResult Fourth = Spawner->SpawnBatch();
    TestEqual(TEXT("A full spawner spawns nothing"), Fourth.Spawned, 0);
    TestEqual(TEXT("All skipped by the cap"), Fourth.SkippedByCap, 3);
    TestEqual(TEXT("Never above the cap"), Scene.Enemies().Num(), 7);

    // Every enemy is inside the ring, on the ground, facing the player's side of the map.
    for (const AEnemyBase* Enemy : Scene.Enemies())
    {
        const float Distance = SpawnerTest::GroundDistance(Enemy, Scene.Player);
        TestTrue(*FString::Printf(TEXT("%s is %.0f cm away, inside 300..700"), *Enemy->GetName(), Distance), Distance >= 299.0f && Distance <= 701.0f);
        TestTrue(TEXT("Standing on the ground, capsule bottom just above it"),
            FMath::IsNearlyEqual(static_cast<float>(Enemy->GetActorLocation().Z), Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + Spawner->GroundClearance, 0.5f));
    }

    // Bad distances are repaired: a maximum below the minimum means exactly the minimum.
    Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 100;
    Spawner->MinSpawnDistance = 600.0f;
    Spawner->MaxSpawnDistance = 100.0f;
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 4;
    TArray<AEnemyBase*> Before = Scene.Enemies();
    TestEqual(TEXT("Batch with inverted distances still spawns"), Spawner->SpawnBatch().Spawned, 4);
    for (const AEnemyBase* Enemy : Scene.Enemies())
    {
        if (!Before.Contains(Enemy))
        {
            TestEqual(TEXT("Inverted distances: exactly the minimum"), SpawnerTest::GroundDistance(Enemy, Scene.Player), 600.0f, 1.0f);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerReplacementTest,
    "GrantMoney.Run.EnemySpawner.ReplacesDeadEnemies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerReplacementTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 700.0f;
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 5;
    Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 5;

    TestEqual(TEXT("Filled to the cap"), Spawner->SpawnBatch().Spawned, 5);
    TestEqual(TEXT("No room"), Spawner->SpawnBatch().Spawned, 0);

    TArray<AEnemyBase*> Enemies = Scene.Enemies();
    if (!TestEqual(TEXT("Five enemies"), Enemies.Num(), 5))
    {
        return false;
    }

    // One dies and is removed at once (the slime default); one dies but stays in the world for a while.
    Enemies[0]->GetHealth()->ApplyDamage(1000.0f);
    Enemies[1]->DeathCleanupDelay = 5.0f;
    Enemies[1]->GetHealth()->ApplyDamage(1000.0f);
    TestFalse(TEXT("The second corpse is still in the world"), Enemies[1]->IsActorBeingDestroyed());
    TestEqual(TEXT("Both slots are free as soon as the enemies are dead"), Spawner->GetActiveEnemyCount(), 3);

    // The next batch replaces exactly the missing two; the third attempt hits the cap.
    const FEnemySpawnBatchResult Refill = Spawner->SpawnBatch();
    TestEqual(TEXT("Two replacements"), Refill.Spawned, 2);
    TestEqual(TEXT("The rest skipped by the cap"), Refill.SkippedByCap, 3);
    TestEqual(TEXT("Back to the cap"), Spawner->GetActiveEnemyCount(), 5);

    // An enemy removed without dying frees its slot too.
    Enemies[2]->Destroy();
    TestEqual(TEXT("A destroyed enemy frees its slot"), Spawner->GetActiveEnemyCount(), 4);
    TestEqual(TEXT("And is replaced"), Spawner->SpawnBatch().Spawned, 1);
    TestEqual(TEXT("At the cap again"), Spawner->GetActiveEnemyCount(), 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerNoPositionTest,
    "GrantMoney.Run.EnemySpawner.SkipsWhenNoValidPosition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerNoPositionTest::RunTest(const FString& Parameters)
{
    {
        // The whole map is 3 x 3 cells, so nothing 900 cm from the player can be on it.
        SpawnerTest::FScene Scene;
        if (!Scene.Create(*this, FIntPoint(0, 0), FIntPoint(2, 2), FVector(100.0, 100.0, 100.0)))
        {
            return false;
        }

        AEnemySpawner* Spawner = Scene.Spawner;
        Spawner->MinSpawnDistance = 900.0f;
        Spawner->MaxSpawnDistance = 1500.0f;
        Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 3;
        Spawner->MaxPlacementAttempts = 5;

        const FEnemySpawnBatchResult Result = Spawner->SpawnBatch();
        TestEqual(TEXT("Nothing spawned"), Result.Spawned, 0);
        TestEqual(TEXT("Every enemy skipped for lack of a position"), Result.SkippedNoPosition, 3);
        TestEqual(TEXT("Retries are bounded: 5 attempts for each of 3 enemies"), Spawner->GetPlacementAttemptCount(), 15);
        TestEqual(TEXT("No enemies in the world"), Scene.Enemies().Num(), 0);
        TestEqual(TEXT("No active enemies"), Spawner->GetActiveEnemyCount(), 0);

        // Skipped spawns do not use up the cap, and a later valid situation spawns normally.
        Spawner->MinSpawnDistance = 50.0f;
        Spawner->MaxSpawnDistance = 150.0f;
        Spawner->MaxPlacementAttempts = 30;
        TestTrue(TEXT("Spawns once a valid ring exists"), Spawner->SpawnBatch().Spawned > 0);
    }

    {
        // No player: nothing to spawn around, and no crash.
        SpawnerTest::FScene Lonely;
        if (!Lonely.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
        {
            return false;
        }
        Lonely.Player->Destroy();
        TestEqual(TEXT("No player, no spawns"), Lonely.Spawner->SpawnBatch().Spawned, 0);
    }

    {
        // No arena: also nothing.
        SpawnerTest::FScene NoMap;
        if (!NoMap.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
        {
            return false;
        }
        NoMap.Spawner->SetArenaOverride(FSpawnArena());
        TestEqual(TEXT("No map, no spawns"), NoMap.Spawner->SpawnBatch().Spawned, 0);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerMapEdgeTest,
    "GrantMoney.Run.EnemySpawner.StaysOnPlayableCellsAtMapEdges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerMapEdgeTest::RunTest(const FString& Parameters)
{
    // Players standing in two corners and at an edge. The ground slab extends 2000 cm past the playable
    // cells, so only the map data stops an enemy from spawning off the map.
    const FVector PlayerLocations[] = { FVector(100.0, 100.0, 100.0), FVector(1900.0, 1900.0, 100.0), FVector(0.0, 1000.0, 100.0) };

    for (const FVector& PlayerLocation : PlayerLocations)
    {
        SpawnerTest::FScene Scene;
        if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, PlayerLocation, 2000.0f))
        {
            return false;
        }

        AEnemySpawner* Spawner = Scene.Spawner;
        Spawner->MinSpawnDistance = 150.0f;
        Spawner->MaxSpawnDistance = 600.0f;
        Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 20;
        Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 200;

        int32 Spawned = 0;
        for (int32 Batch = 0; Batch < 3; ++Batch)
        {
            Spawned += Spawner->SpawnBatch().Spawned;
        }

        TestTrue(FString::Printf(TEXT("Enemies spawn with the player at %s"), *PlayerLocation.ToString()), Spawned > 20);

        for (const AEnemyBase* Enemy : Scene.Enemies())
        {
            float Radius = 0.0f;
            float HalfHeight = 0.0f;
            Enemy->GetCapsuleComponent()->GetScaledCapsuleSize(Radius, HalfHeight);
            if (!Scene.Arena.IsFootprintPlayable(Enemy->GetActorLocation(), Radius))
            {
                AddError(FString::Printf(TEXT("%s spawned at %s, whose footprint is not on playable cells"), *Enemy->GetName(), *Enemy->GetActorLocation().ToString()));
            }
        }
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerObstacleTest,
    "GrantMoney.Run.EnemySpawner.RejectsBlockedAndRaisedGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerObstacleTest::RunTest(const FString& Parameters)
{
    auto Configure = [](AEnemySpawner* Spawner)
    {
        Spawner->MinSpawnDistance = 300.0f;
        Spawner->MaxSpawnDistance = 700.0f;
        Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 20;
        Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 100;
    };

    // 1. A pawn-blocking prop over the east half (X >= 1000). The ground trace passes through it, so
    //    only the capsule clearance check can keep enemies out of it.
    {
        SpawnerTest::FScene Scene;
        if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
        {
            return false;
        }

        Scene.AddBox(FVector(1000.0, -50.0, 0.0), FVector(1950.0, 1950.0, 0.0), 0.0, 200.0, false);
        Configure(Scene.Spawner);
        TestTrue(TEXT("Still spawns on the free half"), Scene.Spawner->SpawnBatch().Spawned > 5);

        for (const AEnemyBase* Enemy : Scene.Enemies())
        {
            TestTrue(*FString::Printf(TEXT("Enemy at X=%.0f is clear of the prop"), Enemy->GetActorLocation().X), Enemy->GetActorLocation().X < 1000.0 - 30.0);
        }
    }

    // 2. A raised floor over the east half, 60 cm above the tile height. The trace finds it, and it is too far from the tile height.
    {
        SpawnerTest::FScene Scene;
        if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
        {
            return false;
        }

        Scene.AddBox(FVector(1000.0, -50.0, 0.0), FVector(1950.0, 1950.0, 0.0), -100.0, 60.0, true);
        Configure(Scene.Spawner);
        TestTrue(TEXT("Still spawns on the normal half"), Scene.Spawner->SpawnBatch().Spawned > 5);

        for (const AEnemyBase* Enemy : Scene.Enemies())
        {
            TestTrue(*FString::Printf(TEXT("Enemy at X=%.0f is not on the raised floor"), Enemy->GetActorLocation().X), Enemy->GetActorLocation().X < 1000.0);
        }
    }

    // 3. No ground under the map at all: nothing can spawn.
    {
        SpawnerTest::FScene Scene;
        if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
        {
            return false;
        }

        TArray<AActor*> Boxes;
        for (TActorIterator<AActor> It(Scene.World()); It; ++It)
        {
            if (It->FindComponentByClass<UBoxComponent>())
            {
                Boxes.Add(*It);
            }
        }

        for (AActor* Box : Boxes)
        {
            Box->Destroy();
        }

        Configure(Scene.Spawner);
        TestEqual(TEXT("No ground, no spawns"), Scene.Spawner->SpawnBatch().Spawned, 0);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerRunGatingTest,
    "GrantMoney.Run.EnemySpawner.FollowsRunStateAndPause",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerRunGatingTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 700.0f;
    Spawner->SpawnIntervalAtStart = Spawner->SpawnIntervalAtEnd = 2.0f;
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 3;
    Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 100;
    Spawner->bRequireActiveRun = true;

    // No run controller: idle.
    Spawner->AdvanceSpawning(10.0f);
    TestEqual(TEXT("Nothing spawns without a run controller"), Scene.Enemies().Num(), 0);

    ARunController* Run = Scene.World()->SpawnActor<ARunController>();
    Run->RunDurationSeconds = 10.0f;
    Run->StartDelaySeconds = 0.0f;
    Spawner->SetRunController(Run);

    Spawner->AdvanceSpawning(10.0f);
    TestEqual(TEXT("Nothing spawns while the run is Starting"), Scene.Enemies().Num(), 0);

    Run->StartRun();
    Spawner->AdvanceSpawning(1.9f);
    TestEqual(TEXT("Nothing before the first interval is up"), Scene.Enemies().Num(), 0);
    Spawner->AdvanceSpawning(0.2f);
    TestEqual(TEXT("The first batch spawns when the interval is up"), Scene.Enemies().Num(), 3);
    Spawner->AdvanceSpawning(1.0f);
    TestEqual(TEXT("Nothing between batches"), Scene.Enemies().Num(), 3);
    Spawner->AdvanceSpawning(1.1f);
    TestEqual(TEXT("The second batch"), Scene.Enemies().Num(), 6);

    // A long frame produces one batch, not a burst of catch-up batches.
    Spawner->AdvanceSpawning(30.0f);
    TestEqual(TEXT("One batch for a long frame"), Scene.Enemies().Num(), 9);

    // Pausing the game freezes spawning, even if the spawner is ticked anyway.
    Scene.SetPaused(true);
    Spawner->Tick(30.0f);
    Spawner->Tick(30.0f);
    TestEqual(TEXT("Nothing spawns while paused"), Scene.Enemies().Num(), 9);
    Scene.SetPaused(false);
    Spawner->Tick(2.1f);
    TestEqual(TEXT("Spawning resumes after the pause"), Scene.Enemies().Num(), 12);

    // BossPhase: normal spawning stops.
    Run->AdvanceRun(100.0f);
    TestTrue(TEXT("BossPhase"), Run->GetState() == EGrantMoneyRunState::BossPhase);
    Spawner->AdvanceSpawning(100.0f);
    Spawner->AdvanceSpawning(100.0f);
    TestEqual(TEXT("No normal spawning in BossPhase"), Scene.Enemies().Num(), 12);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerEmergenceTest,
    "GrantMoney.Run.EnemySpawner.SlimeEmerges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerEmergenceTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 700.0f;

    AEnemyBase* Enemy = Spawner->TrySpawnEnemy();
    if (!TestNotNull(TEXT("A slime spawned"), Enemy) || !TestTrue(TEXT("It is a slime"), Enemy->IsA<ASlimeEnemy>()))
    {
        return false;
    }

    UStaticMeshComponent* Mesh = Enemy->FindComponentByClass<UStaticMeshComponent>();
    if (!TestNotNull(TEXT("The slime has its placeholder mesh"), Mesh))
    {
        return false;
    }

    const float HalfHeight = Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    auto MeshBottomAboveGround = [&]() -> float
    {
        Mesh->UpdateBounds();
        return static_cast<float>(Mesh->Bounds.Origin.Z - Mesh->Bounds.BoxExtent.Z);
    };

    // Just spawned: flat, near the ground, and inactive.
    TestTrue(TEXT("Emerging"), Enemy->IsEmerging());
    TestFalse(TEXT("Not targetable while emerging"), Enemy->CanBeTargeted());
    TestTrue(TEXT("The collision capsule is already in place"), Enemy->GetCapsuleComponent()->IsCollisionEnabled());
    TestTrue(TEXT("The visual starts flattened"), Mesh->GetRelativeScale3D().Z < 0.1);
    TestEqual(TEXT("Mesh bottom is at the ground when flat"), MeshBottomAboveGround(), 2.0f, 1.0f);

    // Partway through: still emerging, still on the ground, taller.
    const double FlatHeight = Mesh->GetRelativeScale3D().Z;
    UEnemyEmergenceComponent* Emergence = Enemy->GetEmergence();
    Emergence->AdvanceEmergence(Emergence->Duration * 0.5f);
    TestTrue(TEXT("Still emerging halfway"), Enemy->IsEmerging());
    TestFalse(TEXT("Still not targetable halfway"), Enemy->CanBeTargeted());
    TestTrue(TEXT("Taller halfway"), Mesh->GetRelativeScale3D().Z > FlatHeight);
    TestEqual(TEXT("Mesh bottom stays at the ground"), MeshBottomAboveGround(), 2.0f, 1.0f);

    // Done: normal shape, and the enemy is live.
    Emergence->AdvanceEmergence(Emergence->Duration);
    TestFalse(TEXT("No longer emerging"), Enemy->IsEmerging());
    TestTrue(TEXT("Targetable after emerging"), Enemy->CanBeTargeted());
    TestTrue(TEXT("Normal scale"), Mesh->GetRelativeScale3D().Equals(FVector(0.6), 0.001));
    TestEqual(TEXT("Mesh bottom at the ground at the end"), MeshBottomAboveGround(), 2.0f, 1.0f);
    TestTrue(TEXT("Capsule centre is one half-height above the ground"), FMath::IsNearlyEqual(static_cast<float>(Enemy->GetActorLocation().Z), HalfHeight + Spawner->GroundClearance, 0.5f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerDefaultRosterTest,
    "GrantMoney.Run.EnemySpawner.DefaultRosterPhasesIn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerDefaultRosterTest::RunTest(const FString& Parameters)
{
    // The class defaults: slimes first (through EnemyClass), then the four new types, each later than the last.
    const AEnemySpawner* Defaults = GetDefault<AEnemySpawner>();
    const TArray<FEnemyRosterEntry>& Roster = Defaults->Roster;
    if (!TestEqual(TEXT("Five roster entries by default"), Roster.Num(), 5))
    {
        return false;
    }

    TestTrue(TEXT("The first entry has no class of its own"), Roster[0].EnemyClass == nullptr);
    TestTrue(TEXT("So it spawns the spawner's EnemyClass (the slime)"), Defaults->ResolveEntryClass(Roster[0]) == ASlimeEnemy::StaticClass());
    TestEqual(TEXT("Slimes from the very start"), Roster[0].StartSeconds, 0.0f);
    TestTrue(TEXT("Then flyers, in packs"), Roster[1].EnemyClass == AFlyerEnemy::StaticClass() && Roster[1].PackSize > 1);
    TestTrue(TEXT("Then archers"), Roster[2].EnemyClass == AArcherEnemy::StaticClass());
    TestTrue(TEXT("Then spitters"), Roster[3].EnemyClass == ASpitterEnemy::StaticClass());
    TestTrue(TEXT("Brutes last"), Roster[4].EnemyClass == ABruteEnemy::StaticClass());
    for (int32 Index = 1; Index < Roster.Num(); ++Index)
    {
        TestTrue(FString::Printf(TEXT("Entry %d starts later than entry %d"), Index, Index - 1), Roster[Index].StartSeconds > Roster[Index - 1].StartSeconds);
        TestTrue(FString::Printf(TEXT("Entry %d is rarer than the slime"), Index), Roster[Index].Weight < Roster[0].Weight);
        TestTrue(FString::Printf(TEXT("Entry %d has a cap of its own"), Index), Roster[Index].MaxAlive > 0);
    }
    TestTrue(TEXT("Everything is in before the default 180 s run ends"), Roster.Last().StartSeconds < 180.0f);

    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(39, 39), FVector(2000.0, 2000.0, 100.0)))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->SetRoster(AEnemySpawner::MakeDefaultRoster());
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 1800.0f;
    Spawner->MaxActiveEnemiesAtStart = 120;
    Spawner->MaxActiveEnemiesAtEnd = 120;

    // Start of the run: only slimes, however many batches.
    Spawner->SetElapsedSecondsOverride(0.0f);
    for (int32 Batch = 0; Batch < 20; ++Batch)
    {
        Spawner->SpawnBatch();
    }
    const TArray<AEnemyBase*> Early = Scene.Enemies();
    TestTrue(TEXT("Enemies spawned at the start"), Early.Num() >= 10);
    for (const AEnemyBase* Enemy : Early)
    {
        TestTrue(TEXT("Only slimes at the start of the run"), Enemy->GetClass() == ASlimeEnemy::StaticClass());
    }

    // Clear the field, then the end of the run: the whole roster shows up, each type within its cap.
    for (AEnemyBase* Enemy : Early)
    {
        Enemy->Destroy();
    }

    Spawner->SetElapsedSecondsOverride(170.0f);
    for (int32 Batch = 0; Batch < 30; ++Batch)
    {
        Spawner->SpawnBatch();
    }

    TMap<UClass*, int32> Counts;
    for (const AEnemyBase* Enemy : Scene.Enemies())
    {
        ++Counts.FindOrAdd(Enemy->GetClass());
    }

    TestTrue(TEXT("Slimes still spawn late"), Counts.FindRef(ASlimeEnemy::StaticClass()) > 0);
    for (int32 Index = 1; Index < Roster.Num(); ++Index)
    {
        // The Blueprint from Project Settings > Enemy Tuning is what spawns for a C++ entry.
        const int32 Count = Counts.FindRef(UEnemyTuningSettings::Resolve(Roster[Index].EnemyClass).Get());
        TestTrue(FString::Printf(TEXT("%s appears late in the run (%d)"), *Roster[Index].EnemyClass->GetName(), Count), Count > 0);
        TestTrue(FString::Printf(TEXT("%s stays within its cap of %d (%d)"), *Roster[Index].EnemyClass->GetName(), Roster[Index].MaxAlive, Count), Count <= Roster[Index].MaxAlive);
        TestEqual(TEXT("The spawner's own count agrees"), Spawner->GetActiveEnemyCountOfClass(Roster[Index].EnemyClass), Count);
    }
    TestTrue(TEXT("Slimes are still the bulk of the crowd"), Counts.FindRef(ASlimeEnemy::StaticClass()) > Scene.Enemies().Num() / 2);
    TestTrue(TEXT("The overall cap still holds"), Scene.Enemies().Num() <= 120);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerRosterPackTest,
    "GrantMoney.Run.EnemySpawner.SetRosterAndPacks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerRosterPackTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(39, 39), FVector(2000.0, 2000.0, 100.0)))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 600.0f;
    Spawner->MaxSpawnDistance = 1200.0f;
    Spawner->BatchSizeAtStart = 1;
    Spawner->MaxActiveEnemiesAtStart = 20;
    Spawner->PackSpreadRadius = 250.0f;

    // An empty roster (what the scene sets) is the Module 3 behaviour: EnemyClass only.
    FEnemySpawnBatchResult Result = Spawner->SpawnBatch();
    TestEqual(TEXT("Empty roster: one enemy for a batch of one"), Result.Spawned, 1);
    TestTrue(TEXT("Empty roster: it is the spawner's EnemyClass"), Scene.Enemies().Num() == 1 && Scene.Enemies()[0]->GetClass() == Spawner->EnemyClass.Get());
    Scene.Enemies()[0]->Destroy();

    // A per-level roster: nothing but flyers, four at a time, at most six alive.
    TArray<FEnemyRosterEntry> FlyersOnly;
    FlyersOnly.Emplace(AFlyerEnemy::StaticClass(), 1.0f, 0.0f, 6, 4);
    Spawner->SetRoster(FlyersOnly);

    Result = Spawner->SpawnBatch();
    TestEqual(TEXT("One batch slot brings the whole pack"), Result.Spawned, 4);
    TestEqual(TEXT("The pack's extra members are counted as requested"), Result.Requested, 4);
    TestEqual(TEXT("The counts add up"), Result.Requested, Result.Spawned + Result.SkippedNoPosition + Result.SkippedByCap);

    TArray<AEnemyBase*> Pack = Scene.Enemies();
    TestEqual(TEXT("Four enemies in the world"), Pack.Num(), 4);
    for (const AEnemyBase* Member : Pack)
    {
        TestTrue(TEXT("All flyers"), Member->IsA<AFlyerEnemy>());
        TestTrue(TEXT("Each one emerges like any spawned enemy"), Member->IsEmerging());
    }

    // The pack arrives together: everyone within the spread radius of the first.
    for (int32 Index = 1; Index < Pack.Num(); ++Index)
    {
        bool bNearSomeone = false;
        for (int32 Other = 0; Other < Pack.Num(); ++Other)
        {
            bNearSomeone |= Other != Index && SpawnerTest::GroundDistance(Pack[Index], Pack[Other]) <= Spawner->PackSpreadRadius + 1.0f;
        }
        TestTrue(TEXT("Pack members spawn close together"), bNearSomeone);
    }

    // MaxAlive (6) cuts the next pack to two, and after that the entry is unavailable.
    Result = Spawner->SpawnBatch();
    TestEqual(TEXT("The second pack is cut down to the type's cap"), Result.Spawned, 2);
    TestEqual(TEXT("Six flyers alive"), Spawner->GetActiveEnemyCountOfClass(AFlyerEnemy::StaticClass()), 6);

    Result = Spawner->SpawnBatch();
    TestEqual(TEXT("At the cap nothing more of that type spawns"), Result.Spawned, 0);
    TestEqual(TEXT("Still six"), Scene.Enemies().Num(), 6);

    // An entry with no class uses EnemyClass, so the slime Blueprint on BP_EnemySpawner stays the basic enemy.
    for (AEnemyBase* Enemy : Scene.Enemies())
    {
        Enemy->Destroy();
    }
    TArray<FEnemyRosterEntry> BasicOnly;
    BasicOnly.Emplace(nullptr, 1.0f, 0.0f, 0, 1);
    Spawner->SetRoster(BasicOnly);
    Spawner->EnemyClass = ABruteEnemy::StaticClass();
    Spawner->SpawnBatch();
    TestTrue(TEXT("A classless entry spawns whatever EnemyClass is"), Scene.Enemies().Num() == 1 && Scene.Enemies()[0]->IsA<ABruteEnemy>());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerSwarmAndSwitchTest,
    "GrantMoney.Run.EnemySpawner.SwarmModeAndOnOffSwitch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerSwarmAndSwitchTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(39, 39), FVector(2000.0, 2000.0, 100.0)))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 1500.0f;
    Spawner->SpawnIntervalAtStart = 4.0f;
    Spawner->SpawnIntervalAtEnd = 1.0f;
    Spawner->BatchSizeAtStart = 1;
    Spawner->BatchSizeAtEnd = 4;
    Spawner->MaxActiveEnemiesAtStart = 5;
    Spawner->MaxActiveEnemiesAtEnd = 30;
    Spawner->SwarmIntervalScale = 0.5f;

    // The on/off switch (GrantMoney.SpawnerEnabled): the timer does nothing while off.
    Spawner->SetSpawningEnabled(false);
    TestFalse(TEXT("Switched off: spawning is not allowed"), Spawner->IsSpawningAllowed());
    Spawner->AdvanceSpawning(10.0f);
    TestEqual(TEXT("Switched off: nothing spawns"), Scene.Enemies().Num(), 0);

    // SpawnEnemyOfClass (GrantMoney.SpawnEnemy) still works, and its enemies do not use up the cap.
    AEnemyBase* Manual = Spawner->SpawnEnemyOfClass(AArcherEnemy::StaticClass(), 500.0f, 700.0f);
    if (TestNotNull(TEXT("A hand-spawned archer"), Manual))
    {
        TestTrue(TEXT("It is an archer"), Manual->IsA<AArcherEnemy>());
        TestTrue(TEXT("At the distance asked for"), FEnemySpawnPlacement::IsInRing(Scene.Player->GetActorLocation(), Manual->GetActorLocation(), 500.0f, 700.0f));
        TestTrue(TEXT("It emerges"), Manual->IsEmerging());
    }
    TestEqual(TEXT("Hand-spawned enemies are not counted toward the cap"), Spawner->GetActiveEnemyCount(), 0);

    Spawner->SetSpawningEnabled(true);
    TestTrue(TEXT("Switched back on"), Spawner->IsSpawningAllowed());

    // Now a spawner that waits for a run, with no run in the level: idle, at the start-of-run values.
    Spawner->bRequireActiveRun = true;
    TestFalse(TEXT("No active run: no spawning"), Spawner->IsSpawningAllowed());
    TestEqual(TEXT("Start-of-run interval"), Spawner->GetCurrentSpawnInterval(), 4.0f);

    // Swarm mode: full pressure whatever the run is doing, with the whole roster unlocked.
    TArray<FEnemyRosterEntry> LateRoster;
    LateRoster.Emplace(ASpitterEnemy::StaticClass(), 1.0f, 9999.0f, 0, 1);
    Spawner->SetRoster(LateRoster);
    Spawner->SpawnBatch();
    TestEqual(TEXT("A locked roster entry does not spawn outside swarm mode"), Spawner->GetActiveEnemyCount(), 0);

    Spawner->SetSwarmMode(true);
    TestTrue(TEXT("Swarm mode is on"), Spawner->IsSwarmMode());
    TestTrue(TEXT("Swarm mode spawns without an active run"), Spawner->IsSpawningAllowed());
    TestEqual(TEXT("Difficulty is forced to the maximum"), Spawner->GetDifficultyAlpha(), 1.0f);
    TestEqual(TEXT("End-of-run interval, scaled"), Spawner->GetCurrentSpawnInterval(), 0.5f, 0.001f);
    TestEqual(TEXT("End-of-run batch"), Spawner->GetCurrentBatchSize(), 4);
    TestEqual(TEXT("End-of-run cap"), Spawner->GetCurrentMaxActiveEnemies(), 30);

    Spawner->AdvanceSpawning(0.5f);
    TestTrue(TEXT("The swarm spawns on its fast timer, and unlocks every roster entry"), Spawner->GetActiveEnemyCountOfClass(ASpitterEnemy::StaticClass()) > 0);

    Spawner->SetSpawningEnabled(false);
    TestFalse(TEXT("The off switch beats swarm mode"), Spawner->IsSpawningAllowed());
    Spawner->SetSpawningEnabled(true);

    Spawner->SetSwarmMode(false);
    TestFalse(TEXT("Back to waiting for the run"), Spawner->IsSpawningAllowed());
    TestEqual(TEXT("And to the run's own difficulty"), Spawner->GetDifficultyAlpha(), 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerClassByNameTest,
    "GrantMoney.Run.EnemySpawner.FindEnemyClassByName",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerClassByNameTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Slime"), AEnemySpawner::FindEnemyClassByName(TEXT("Slime")) == ASlimeEnemy::StaticClass());
    TestTrue(TEXT("Brute"), AEnemySpawner::FindEnemyClassByName(TEXT("Brute")) == ABruteEnemy::StaticClass());
    TestTrue(TEXT("Flyer"), AEnemySpawner::FindEnemyClassByName(TEXT("Flyer")) == AFlyerEnemy::StaticClass());
    TestTrue(TEXT("Spitter"), AEnemySpawner::FindEnemyClassByName(TEXT("Spitter")) == ASpitterEnemy::StaticClass());
    TestTrue(TEXT("Mole is the Spitter"), AEnemySpawner::FindEnemyClassByName(TEXT("Mole")) == ASpitterEnemy::StaticClass());
    TestTrue(TEXT("Archer"), AEnemySpawner::FindEnemyClassByName(TEXT("Archer")) == AArcherEnemy::StaticClass());
    TestTrue(TEXT("Case and spaces do not matter"), AEnemySpawner::FindEnemyClassByName(TEXT("  bRuTe ")) == ABruteEnemy::StaticClass());
    TestTrue(TEXT("Unknown names give nothing"), AEnemySpawner::FindEnemyClassByName(TEXT("Dragon")) == nullptr);
    TestTrue(TEXT("An empty name gives nothing"), AEnemySpawner::FindEnemyClassByName(FString()) == nullptr);

    // "Slime" can be redirected to the spawner's own basic enemy (a Blueprint child in the real level).
    TestTrue(TEXT("Slime uses the class passed in"), AEnemySpawner::FindEnemyClassByName(TEXT("slime"), ABruteEnemy::StaticClass()) == ABruteEnemy::StaticClass());
    TestTrue(TEXT("Other names ignore it"), AEnemySpawner::FindEnemyClassByName(TEXT("Flyer"), ABruteEnemy::StaticClass()) == AFlyerEnemy::StaticClass());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerLevelScalingTest,
    "GrantMoney.Run.EnemySpawner.LevelDifficultyIsAppliedToEverySpawn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerLevelScalingTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, SpawnerTest::MapMax, SpawnerTest::MapCentre))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 300.0f;
    Spawner->MaxSpawnDistance = 700.0f;

    const AEnemySpawner* Defaults = GetDefault<AEnemySpawner>();
    TestEqual(TEXT("Health is not scaled by default"), Defaults->EnemyHealthMultiplier, 1.0f);
    TestEqual(TEXT("Damage is not scaled by default"), Defaults->EnemyDamageMultiplier, 1.0f);
    TestFalse(TEXT("The clear-path rule is off by default"), Defaults->bRequireClearPathToPlayer);

    // Module 3: an enemy from an unscaled spawner is exactly its class.
    AEnemyBase* Plain = Spawner->TrySpawnEnemy();
    if (!TestNotNull(TEXT("A plain enemy spawned"), Plain))
    {
        return false;
    }
    const float BaseHealth = Plain->GetHealth()->GetMaxHealth();
    const float BaseDamage = Plain->GetStats()->GetStat(EGrantMoneyStat::ContactDamage);
    TestEqual(TEXT("Its attacks are unscaled"), Plain->GetAttackDamageScale(), 1.0f);

    // A later level: every way the spawner makes an enemy goes through the same scaling.
    Spawner->EnemyHealthMultiplier = 2.4f;
    Spawner->EnemyDamageMultiplier = 1.7f;

    AEnemyBase* FromTimer = Spawner->TrySpawnEnemy();
    AEnemyBase* FromCommand = Spawner->SpawnEnemyOfClass(ASlimeEnemy::StaticClass(), 300.0f, 700.0f);
    const FEnemySpawnBatchResult Batch = Spawner->SpawnBatch();
    if (!TestNotNull(TEXT("A roster spawn"), FromTimer) || !TestNotNull(TEXT("A direct spawn"), FromCommand) || !TestTrue(TEXT("A batch spawned"), Batch.Spawned > 0))
    {
        return false;
    }

    int32 Scaled = 0;
    for (const AEnemyBase* Enemy : Scene.Enemies())
    {
        if (Enemy == Plain)
        {
            continue;
        }

        ++Scaled;
        TestEqual(TEXT("Health x2.4"), Enemy->GetHealth()->GetMaxHealth(), BaseHealth * 2.4f, 0.01f);
        TestEqual(TEXT("At full health"), Enemy->GetHealth()->GetHealth(), BaseHealth * 2.4f, 0.01f);
        TestEqual(TEXT("Touch damage x1.7"), Enemy->GetStats()->GetStat(EGrantMoneyStat::ContactDamage), BaseDamage * 1.7f, 0.01f);
        TestEqual(TEXT("Attack damage x1.7"), Enemy->GetAttackDamageScale(), 1.7f);
    }
    TestTrue(TEXT("Every later enemy was scaled"), Scaled >= 3);
    TestEqual(TEXT("The earlier enemy is unchanged"), Plain->GetHealth()->GetMaxHealth(), BaseHealth);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerClearPathTest,
    "GrantMoney.Run.EnemySpawner.ClearPathRuleKeepsSpawnsOnThePlayersSideOfAGap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerClearPathTest::RunTest(const FString& Parameters)
{
    // A 30 x 20 map with the player on the left half.
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, FIntPoint(0, 0), FIntPoint(29, 19), FVector(700.0, 1000.0, 100.0), 500.0f))
    {
        return false;
    }

    // A gap three cells wide splits the map in two (columns 14..16). The ground slab is still there, so
    // only the map data says "this is not part of the level", as with the gaps between Hell's arenas.
    for (int32 X = 14; X <= 16; ++X)
    {
        for (int32 Y = 0; Y <= 19; ++Y)
        {
            Scene.Valid[X][Y] = 0;
        }
    }
    Scene.Spawner->SetArenaOverride(Scene.Arena);

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 400.0f;
    Spawner->MaxSpawnDistance = 1900.0f;
    Spawner->MaxActiveEnemiesAtStart = 200;
    Spawner->MaxActiveEnemiesAtEnd = 200;
    Spawner->MaxPlacementAttempts = 24;

    // Without the rule enemies appear on both sides.
    int32 FarSide = 0;
    for (int32 Index = 0; Index < 40; ++Index)
    {
        if (const AEnemyBase* Enemy = Spawner->TrySpawnEnemy())
        {
            FarSide += Enemy->GetActorLocation().X > 1650.0 ? 1 : 0;
        }
    }
    TestTrue(TEXT("Without the rule some enemies spawn across the gap"), FarSide > 0);

    for (AEnemyBase* Enemy : Scene.Enemies())
    {
        Enemy->Destroy();
    }

    // With it, every enemy has a straight line to the player that stays on the map.
    Spawner->bRequireClearPathToPlayer = true;
    int32 Spawned = 0;
    for (int32 Index = 0; Index < 40; ++Index)
    {
        if (const AEnemyBase* Enemy = Spawner->TrySpawnEnemy())
        {
            ++Spawned;
            TestTrue(TEXT("Spawned on the player's side of the gap"), Enemy->GetActorLocation().X < 1350.0);
            TestTrue(TEXT("With a clear line to the player"), Scene.Arena.IsSegmentPlayable(Enemy->GetActorLocation(), Scene.Player->GetActorLocation()));
        }
    }
    TestTrue(TEXT("Enemies still spawn"), Spawned >= 20);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerCrowdSizeTest,
    "GrantMoney.Run.EnemySpawner.BlueprintSpawnerHasTheBigCrowds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerCrowdSizeTest::RunTest(const FString& Parameters)
{
    // The level uses this Blueprint. A number saved in it would win over the one in the code.
    const UClass* Blueprint = LoadClass<AEnemySpawner>(nullptr, TEXT("/Game/Blueprints/BP_EnemySpawner.BP_EnemySpawner_C"));
    if (!TestNotNull(TEXT("BP_EnemySpawner"), Blueprint))
    {
        return false;
    }

    const AEnemySpawner* Used = Blueprint->GetDefaultObject<AEnemySpawner>();
    const AEnemySpawner* Code = GetDefault<AEnemySpawner>();
    TestEqual(TEXT("Cap at the start"), Used->MaxActiveEnemiesAtStart, Code->MaxActiveEnemiesAtStart);
    TestEqual(TEXT("Cap at the end"), Used->MaxActiveEnemiesAtEnd, Code->MaxActiveEnemiesAtEnd);
    TestEqual(TEXT("Batch at the start"), Used->BatchSizeAtStart, Code->BatchSizeAtStart);
    TestEqual(TEXT("Batch at the end"), Used->BatchSizeAtEnd, Code->BatchSizeAtEnd);
    TestEqual(TEXT("Interval at the start"), Used->SpawnIntervalAtStart, Code->SpawnIntervalAtStart);
    TestEqual(TEXT("Interval at the end"), Used->SpawnIntervalAtEnd, Code->SpawnIntervalAtEnd);
    TestEqual(TEXT("Curve"), Used->DifficultyCurveExponent, Code->DifficultyCurveExponent);
    TestEqual(TEXT("Left-behind distance"), Used->LeftBehindDistance, Code->LeftBehindDistance);
    TestTrue(TEXT("Random order"), Used->bRandomEnemyOrder);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerLeftBehindTest,
    "GrantMoney.Run.EnemySpawner.LeftBehindEnemiesReappearNearThePlayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerLeftBehindTest::RunTest(const FString& Parameters)
{
    // 60 x 60 m. The player starts in one corner and is then moved far away.
    SpawnerTest::FScene Scene;
    const FVector Start(1500.0, 1500.0, 100.0);
    const FVector FarAway(4400.0, 4400.0, 100.0);
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(59, 59), Start))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 500.0f;
    Spawner->MaxSpawnDistance = 1200.0f;
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 40;
    Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 40;
    Spawner->ReturnSecondsMin = Spawner->ReturnSecondsMax = 0.0f;
    TArray<FEnemyRosterEntry> Roster;
    Roster.Emplace(nullptr, 1.0f, 0.0f);
    Roster.Emplace(AFlyerEnemy::StaticClass(), 1.0f, 0.0f);
    Roster.Emplace(ABruteEnemy::StaticClass(), 1.0f, 0.0f);
    Spawner->SetRoster(Roster);
    Spawner->SpawnBatch();
    const TArray<AEnemyBase*> Enemies = Scene.Enemies();
    if (!TestTrue(TEXT("A crowd"), Enemies.Num() >= 30))
    {
        return false;
    }

    TMap<AEnemyBase*, float> HealthBefore;
    for (AEnemyBase* Enemy : Enemies)
    {
        Enemy->GetEmergence()->AdvanceEmergence(5.0f);
        Enemy->GetHealth()->ApplyDamage(7.0f);
        HealthBefore.Add(Enemy, Enemy->GetHealth()->GetHealth());
    }

    Spawner->AdvanceLeftBehind(1.0f);
    for (const AEnemyBase* Enemy : Enemies)
    {
        TestFalse(TEXT("Close to the player: nobody sinks"), Enemy->IsEmerging());
    }

    Scene.Player->SetActorLocation(FarAway);
    const float Distance = Spawner->LeftBehindDistance;
    Spawner->LeftBehindDistance = 0.0f;
    Spawner->AdvanceLeftBehind(1.0f);
    TestFalse(TEXT("Distance 0 switches it off"), Enemies[0]->IsEmerging());
    Spawner->LeftBehindDistance = Distance;

    Spawner->AdvanceLeftBehind(1.0f);
    for (AEnemyBase* Enemy : Enemies)
    {
        TestTrue(TEXT("Left behind: sinking, and cannot be hit"), Enemy->IsEmerging() && !Enemy->CanBeTargeted() && !Enemy->IsSunk());
        Enemy->GetEmergence()->AdvanceEmergence(5.0f);
        TestTrue(TEXT("Gone into the ground"), Enemy->IsSunk());
    }

    // A few at a time, and all of them before long.
    auto CountSunk = [&Enemies]()
    {
        int32 Sunk = 0;
        for (const AEnemyBase* Enemy : Enemies)
        {
            Sunk += Enemy->IsSunk() ? 1 : 0;
        }
        return Sunk;
    };
    Spawner->AdvanceLeftBehind(1.0f);
    TestTrue(TEXT("Not all in one frame"), CountSunk() >= Enemies.Num() - 6);
    for (int32 Check = 0; Check < 20 && CountSunk() > 0; ++Check)
    {
        Spawner->AdvanceLeftBehind(1.0f);
    }
    TestEqual(TEXT("All came up again"), CountSunk(), 0);
    TestEqual(TEXT("The same enemies, none lost or added"), Scene.Enemies().Num(), Enemies.Num());

    for (AEnemyBase* Enemy : Enemies)
    {
        TestTrue(TEXT("In the normal spawn ring, never on top of the player"), FEnemySpawnPlacement::IsInRing(FarAway, Enemy->GetActorLocation(), 500.0f, 1200.0f));
        TestTrue(TEXT("Rising, and seen again"), Enemy->IsEmerging() && !Enemy->IsHidden());
        Enemy->GetEmergence()->AdvanceEmergence(5.0f);
        TestTrue(TEXT("Back in the fight"), Enemy->CanBeTargeted());
        TestEqual(TEXT("as hurt as before"), Enemy->GetHealth()->GetHealth(), HealthBefore[Enemy]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerReappearAheadTest,
    "GrantMoney.Run.EnemySpawner.SomeReappearAheadOfThePlayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerReappearAheadTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    const FVector Middle(3000.0, 3000.0, 100.0);
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(59, 59), Middle))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 600.0f;
    Spawner->MaxSpawnDistance = 1500.0f;
    AEnemyBase* Enemy = Spawner->TrySpawnEnemy();
    if (!TestNotNull(TEXT("One slime"), Enemy))
    {
        return false;
    }

    // Nothing here ticks, so no time passes: the wait underground is tested on its own.
    Spawner->ReturnSecondsMin = Spawner->ReturnSecondsMax = 0.0f;
    Spawner->AheadGapSeconds = 0.0f;

    // The slime is left behind over and over while the player moves along +Y. Returns how often it came up ahead,
    // beyond the normal spawn ring.
    auto CountAhead = [&](float Chance, double Speed, int32 Times)
    {
        Scene.Player->GetCharacterMovement()->Velocity = FVector(0.0, Speed, 0.0);
        for (int32 Index = 0; Index < 12; ++Index)
        {
            Spawner->AdvanceLeftBehind(1.0f);
        }
        Spawner->ReappearAheadChance = Chance;
        int32 Ahead = 0;
        for (int32 Index = 0; Index < Times; ++Index)
        {
            Enemy->GetEmergence()->AdvanceEmergence(5.0f);
            Enemy->SetActorLocation(FVector(200.0, 200.0, 100.0));
            Spawner->AdvanceLeftBehind(1.0f);
            Enemy->GetEmergence()->AdvanceEmergence(5.0f);
            Spawner->AdvanceLeftBehind(1.0f);
            const FVector Offset = Enemy->GetActorLocation() - Middle;
            const bool bInFront = Offset.GetSafeNormal2D().Y >= FMath::Cos(FMath::DegreesToRadians(Spawner->ReappearAheadAngle + 0.5));
            Ahead += bInFront && Offset.Size2D() > Spawner->MaxSpawnDistance - 1.0f ? 1 : 0;
        }
        return Ahead;
    };

    TestEqual(TEXT("Fast, chance 1: always ahead, and further out"), CountAhead(1.0f, 1600.0, 40), 40);
    const int32 Sometimes = CountAhead(GetDefault<AEnemySpawner>()->ReappearAheadChance, 1600.0, 200);
    TestTrue(FString::Printf(TEXT("Fast, by default: sometimes (%d of 200)"), Sometimes), Sometimes > 40 && Sometimes < 100);
    TestEqual(TEXT("At running speed: never, whatever the chance"), CountAhead(1.0f, 600.0, 40), 0);
    Spawner->AheadGapSeconds = 1000.0f;
    TestEqual(TEXT("They are spaced out in time"), CountAhead(1.0f, 1600.0, 40), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerFullCrowdTest,
    "GrantMoney.Run.EnemySpawner.FullCrowdKeepsUpWithARunningPlayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerFullCrowdTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(59, 59), FVector(3000.0, 1200.0, 100.0)))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->SetElapsedSecondsOverride(10000.0f);
    TArray<FEnemyRosterEntry> Roster;
    Roster.Emplace(nullptr, 10.0f, 0.0f);
    Roster.Emplace(AFlyerEnemy::StaticClass(), 2.0f, 0.0f, 18, 3);
    Roster.Emplace(ABruteEnemy::StaticClass(), 1.5f, 0.0f, 6);
    Spawner->SetRoster(Roster);

    // 40 seconds at 60 frames a second, the player running in a circle at 600 cm/s. The spawner and the
    // enemies tick for real; the second half, with the crowd complete, is timed.
    constexpr float Step = 1.0f / 60.0f;
    constexpr double Radius = 1800.0;
    double WorstMs = 0.0;
    double TotalMs = 0.0;
    int32 Measured = 0;
    for (int32 Frame = 0; Frame < 2400; ++Frame)
    {
        const double Angle = Frame * Step * 600.0 / Radius;
        Scene.Player->SetActorLocation(FVector(3000.0 + Radius * FMath::Sin(Angle), 3000.0 - Radius * FMath::Cos(Angle), 100.0));
        for (AEnemyBase* Enemy : Scene.Enemies())
        {
            if (!Enemy->GetTarget())
            {
                Enemy->SetTargetOverride(Scene.Player);
            }
        }

        const double Before = FPlatformTime::Seconds();
        Scene.WorldWrapper.TickTestWorld(Step);
        const double Ms = (FPlatformTime::Seconds() - Before) * 1000.0;
        if (Frame >= 1200)
        {
            TotalMs += Ms;
            WorstMs = FMath::Max(WorstMs, Ms);
            ++Measured;
        }
    }

    int32 Near = 0;
    for (const AEnemyBase* Enemy : Scene.Enemies())
    {
        Near += SpawnerTest::GroundDistance(Enemy, Scene.Player) <= Spawner->GetLeftBehindDistance() ? 1 : 0;
    }
    const int32 Alive = Spawner->GetActiveEnemyCount();
    TestEqual(TEXT("The crowd is at its cap"), Alive, Spawner->GetCurrentMaxActiveEnemies());
    TestTrue(FString::Printf(TEXT("Most are around the player (%d of %d)"), Near, Alive), Near * 3 >= Alive * 2);
    AddInfo(FString::Printf(TEXT("%d enemies, %d of them near: %.1f ms a frame on average, %.1f ms at worst (game code only, no drawing)."),
        Alive, Near, TotalMs / Measured, WorstMs));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerBreatherTest,
    "GrantMoney.Run.EnemySpawner.ManyQuickKillsEarnABreather",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerBreatherTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(39, 39), FVector(2000.0, 2000.0, 100.0)))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->MinSpawnDistance = 400.0f;
    Spawner->MaxSpawnDistance = 1500.0f;
    Spawner->SpawnIntervalAtStart = Spawner->SpawnIntervalAtEnd = 1.0f;
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 40;
    Spawner->MaxActiveEnemiesAtStart = Spawner->MaxActiveEnemiesAtEnd = 40;
    Spawner->SpawnBatch();
    Spawner->BatchSizeAtStart = Spawner->BatchSizeAtEnd = 5;

    auto Kill = [&Scene](int32 Count)
    {
        TArray<AEnemyBase*> Enemies = Scene.Enemies();
        for (int32 Index = 0; Index < FMath::Min(Count, Enemies.Num()); ++Index)
        {
            Enemies[Index]->Destroy();
        }
    };

    // One kill now and then is replaced as usual.
    for (int32 Second = 0; Second < 10; ++Second)
    {
        Kill(1);
        Spawner->AdvanceSpawning(1.0f);
    }
    TestFalse(TEXT("A few kills: no breather"), Spawner->IsBreather());
    const int32 Before = Spawner->GetActiveEnemyCount();
    TestTrue(FString::Printf(TEXT("and the crowd is refilled (%d)"), Before), Before >= 35);

    // Half of them at once.
    Kill(20);
    Spawner->AdvanceSpawning(0.1f);
    TestTrue(TEXT("Many at once: a breather"), Spawner->IsBreather());
    const int32 After = Spawner->GetActiveEnemyCount();
    for (int32 Tick = 0; Tick < 48; ++Tick)
    {
        Spawner->AdvanceSpawning(0.1f);
    }
    TestEqual(TEXT("Nothing comes for nearly five seconds"), Spawner->GetActiveEnemyCount(), After);
    for (int32 Tick = 0; Tick < 25; ++Tick)
    {
        Spawner->AdvanceSpawning(0.1f);
    }
    TestTrue(TEXT("Then they start coming again"), !Spawner->IsBreather() && Spawner->GetActiveEnemyCount() > After);

    // The portal's swarm does not stop for anything.
    Spawner->SetSwarmMode(true);
    Kill(25);
    Spawner->AdvanceSpawning(0.1f);
    TestFalse(TEXT("No breather in swarm mode"), Spawner->IsBreather());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemySpawnerReturnDelayTest,
    "GrantMoney.Run.EnemySpawner.LeftBehindStaysAwayForAWhileAndLongClimbsCount",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemySpawnerReturnDelayTest::RunTest(const FString& Parameters)
{
    SpawnerTest::FScene Scene;
    if (!Scene.Create(*this, SpawnerTest::MapMin, FIntPoint(59, 59), FVector(4000.0, 3000.0, 100.0)))
    {
        return false;
    }

    AEnemySpawner* Spawner = Scene.Spawner;
    Spawner->SetActorTickEnabled(false);
    Spawner->ReturnSecondsMin = Spawner->ReturnSecondsMax = 4.0f;
    AEnemyBase* Enemy = Spawner->TrySpawnEnemy();
    if (!TestNotNull(TEXT("A slime"), Enemy))
    {
        return false;
    }
    Enemy->SetTargetOverride(Scene.Player);
    Enemy->GetEmergence()->AdvanceEmergence(5.0f);

    // Ticks the world and asks the spawner to look every 0.2 s. Returns the seconds until Done.
    auto SecondsUntil = [&](TFunctionRef<bool()> Done, float Limit)
    {
        float Elapsed = 0.0f;
        while (Elapsed < Limit && !Done())
        {
            Scene.WorldWrapper.TickTestWorld(0.05f);
            Spawner->AdvanceLeftBehind(0.05f);
            Elapsed += 0.05f;
        }
        return Elapsed;
    };

    // Another enemy stands on its back.
    AEnemyBase* Rider = Spawner->SpawnEnemyOfClass(ASlimeEnemy::StaticClass(), 500.0f, 1500.0f);
    if (!TestNotNull(TEXT("A second slime"), Rider))
    {
        return false;
    }
    Rider->SetTargetOverride(Scene.Player);
    Rider->GetEmergence()->AdvanceEmergence(5.0f);
    Rider->MoveSpeed = 0.0f;
    Rider->ClimbSpeed = 0.0f;

    Enemy->MoveSpeed = 0.0f;
    Enemy->SetActorLocation(FVector(300.0, 300.0, 40.0));
    Rider->SetActorLocation(Enemy->GetActorLocation() + FVector(0.0, 0.0, 2.0 * Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0));
    SecondsUntil([Enemy]() { return Enemy->IsSunk(); }, 3.0f);
    SecondsUntil([Enemy]() { return Enemy->IsHidden(); }, 1.0f);
    TestTrue(TEXT("Nobody bumps into it while it is away"), Enemy->IsHidden() && !Enemy->GetActorEnableCollision());
    TestTrue(TEXT("Left behind: underground, and out of sight"), Enemy->IsSunk());
    const float Away = SecondsUntil([Enemy]() { return !Enemy->IsSunk(); }, 10.0f);
    TestTrue(FString::Printf(TEXT("until about four seconds after it began to sink (%.1f s more)"), Away), Away > 2.8f && Away < 4.2f);
    TestTrue(TEXT("Solid again"), Enemy->GetActorEnableCollision() && !Enemy->IsHidden());
    TestTrue(FString::Printf(TEXT("The one that stood on it was not carried along (%s)"), *Rider->GetActorLocation().ToCompactString()), FVector::Dist2D(Rider->GetActorLocation(), FVector(300.0, 300.0, 0.0)) < 200.0);
    Rider->Destroy();
    Enemy->MoveSpeed = 250.0f;
    TestTrue(TEXT("It can walk again afterwards"), SecondsUntil([Enemy]() { return Enemy->GetCharacterMovement()->IsMovingOnGround() && !Enemy->IsEmerging(); }, 3.0f) < 3.0f);

    // A wall across the whole map, 12 m high, with the player on top: the slime starts to climb and gives up.
    Scene.AddBox(FVector(3500.0, -50.0, 0.0), FVector(5950.0, 5950.0, 0.0), 0.0, 1200.0, true);
    Scene.Player->SetActorLocation(FVector(4000.0, 3000.0, 1300.0));
    Enemy->SetActorLocation(FVector(3440.0, 3000.0, 40.0));
    TestTrue(TEXT("It climbs"), SecondsUntil([Enemy]() { return Enemy->IsClimbing(); }, 3.0f) < 3.0f);
    const float Climbed = SecondsUntil([Enemy]() { return Enemy->IsEmerging(); }, 8.0f);
    TestTrue(FString::Printf(TEXT("for about three seconds, then sinks (%.1f s)"), Climbed), Climbed > 2.5f && Climbed < 4.0f);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
