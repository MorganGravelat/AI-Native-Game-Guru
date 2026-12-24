#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnemyRouting.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/EmergenceTestTypes.h"

namespace EnemyRoutingTest
{
    constexpr float Step = 1.0f / 60.0f;

    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        UWorld* World = nullptr;
        AActor* Target = nullptr;

        // Flat ground at Z = 0 and a target on it at X = 800.
        bool Create(FAutomationTestBase& Test, const FVector& GroundExtent = FVector(3000.0, 3000.0, 10.0))
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            World = WorldWrapper.GetTestWorld();
            AddBox(FVector(0.0, 0.0, -GroundExtent.Z), GroundExtent);

            Target = World->SpawnActor<AActor>();
            USceneComponent* Root = NewObject<USceneComponent>(Target, TEXT("Root"));
            Target->SetRootComponent(Root);
            Root->RegisterComponent();
            Root->SetWorldLocation(FVector(800.0, 0.0, 100.0));
            return true;
        }

        void AddBox(const FVector& Center, const FVector& Extent)
        {
            AActor* Actor = World->SpawnActor<AActor>();
            UBoxComponent* Box = NewObject<UBoxComponent>(Actor, TEXT("Box"));
            Box->SetBoxExtent(Extent);
            Actor->SetRootComponent(Box);
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Box->SetWorldLocation(Center);
        }

        // A tree trunk: 60 cm round, 6 m tall.
        void AddTree(const FVector2D& Position)
        {
            AActor* Actor = World->SpawnActor<AActor>();
            UCapsuleComponent* Trunk = NewObject<UCapsuleComponent>(Actor, TEXT("Trunk"));
            Trunk->SetCapsuleSize(30.0f, 300.0f);
            Actor->SetRootComponent(Trunk);
            Trunk->SetCollisionProfileName(TEXT("BlockAll"));
            Trunk->RegisterComponent();
            Trunk->SetWorldLocation(FVector(Position.X, Position.Y, 290.0));
        }

        AChaseTestEnemy* AddChaser(const FVector& Location)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AChaseTestEnemy* Chaser = World->SpawnActor<AChaseTestEnemy>(AChaseTestEnemy::StaticClass(), FTransform(Location), Params);
            Chaser->ChaseTarget = Target;
            return Chaser;
        }

        // A standard enemy standing against a face at X = 150.
        FEnemyRouteQuery MakeQuery() const
        {
            FEnemyRouteQuery Query;
            Query.World = World;
            Query.Start = FVector(110.0, 0.0, 90.0);
            Query.Goal = FVector(800.0, 0.0, 90.0);
            Query.ImpactPoint = FVector(150.0, 0.0, 90.0);
            Query.ImpactNormal = FVector(-1.0, 0.0, 0.0);
            return Query;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRoutingPlanTest,
    "GrantMoney.Enemies.Routing.TakesTheQuickerWay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRoutingPlanTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("No extra time on the straight line"), FEnemyRouting::ComputeDetourSeconds(FVector::ZeroVector, FVector(100.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0), 200.0f), 0.0f);
    TestEqual(TEXT("300 + 500 instead of 400 at 200 cm/s"), FEnemyRouting::ComputeDetourSeconds(FVector::ZeroVector, FVector(0.0, 300.0, 50.0), FVector(400.0, 0.0, 0.0), 200.0f), 2.0f, 0.001f);

    struct FCase
    {
        const TCHAR* Name;
        FVector Center;
        FVector Extent;
        bool bGoAround;
    };
    const FCase Cases[] =
    {
        { TEXT("Tall narrow pillar"), FVector(180.0, 0.0, 300.0), FVector(30.0, 50.0, 300.0), true },
        { TEXT("Low wide ledge: hopping over is quicker"), FVector(180.0, 0.0, 10.0), FVector(30.0, 300.0, 10.0), false },
        { TEXT("Wall wider than the limit"), FVector(180.0, 0.0, 300.0), FVector(30.0, 1000.0, 300.0), false },
        { TEXT("Wall that ends close on one side"), FVector(180.0, 850.0, 300.0), FVector(30.0, 1000.0, 300.0), true },
    };

    for (const FCase& Case : Cases)
    {
        EnemyRoutingTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }
        Scene.AddBox(Case.Center, Case.Extent);

        FEnemyRouteQuery Query = Scene.MakeQuery();
        Query.ImpactPoint.Z = FMath::Min(90.0, Case.Center.Z + Case.Extent.Z);
        const FEnemyRoute Route = FEnemyRouting::Plan(Query);
        TestEqual(Case.Name, Route.bGoAround, Case.bGoAround);
        TestTrue(FString::Printf(TEXT("%s: %d checks, within the limit"), Case.Name, Route.Queries), Route.Queries <= FEnemyRouting::MaxQueries);
        if (Route.bGoAround)
        {
            TestTrue(FString::Printf(TEXT("%s: quicker than climbing"), Case.Name), Route.DetourSeconds < Route.ClimbSeconds);
        }
        if (Case.Center.Y > 0.0)
        {
            TestTrue(TEXT("It picks the side where the wall ends"), Route.Corner.Y < -150.0);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRoutingLedgeTest,
    "GrantMoney.Enemies.Routing.NeverWalksOffALedge",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRoutingLedgeTest::RunTest(const FString& Parameters)
{
    // A pillar as wide as the strip of ground it stands on: both corners are over the edge.
    EnemyRoutingTest::FScene Scene;
    if (!Scene.Create(*this, FVector(3000.0, 60.0, 10.0)))
    {
        return false;
    }
    Scene.AddBox(FVector(180.0, 0.0, 300.0), FVector(30.0, 60.0, 300.0));
    TestFalse(TEXT("No way around"), FEnemyRouting::Plan(Scene.MakeQuery()).bGoAround);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRoutingTreeTest,
    "GrantMoney.Enemies.Routing.WalksAroundATree",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRoutingTreeTest::RunTest(const FString& Parameters)
{
    // The same chase with routing on and off. Off is the old behaviour: straight up the tree.
    for (const bool bRouting : { true, false })
    {
        EnemyRoutingTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }
        Scene.AddTree(FVector2D(250.0, 0.0));
        AChaseTestEnemy* Chaser = Scene.AddChaser(FVector(0.0, 0.0, 100.0));
        if (!bRouting)
        {
            Chaser->MaxDetourDistance = 0.0f;
        }

        bool bClimbed = false;
        bool bWentAround = false;
        float ArrivalTime = -1.0f;
        for (float Time = 0.0f; Time < 6.0f; Time += EnemyRoutingTest::Step)
        {
            Scene.WorldWrapper.TickTestWorld(EnemyRoutingTest::Step);
            bClimbed |= Chaser->IsClimbing();
            bWentAround |= Chaser->IsGoingAround();
            if (ArrivalTime < 0.0f && Chaser->GetActorLocation().X > 600.0)
            {
                ArrivalTime = Time;
            }
        }

        TestEqual(TEXT("Goes around only with routing on"), bWentAround, bRouting);
        TestEqual(TEXT("Climbs the tree only with routing off"), bClimbed, !bRouting);
        if (bRouting)
        {
            // 600 cm at 200 cm/s is 3 s in a straight line.
            TestTrue(FString::Printf(TEXT("Past the tree with about a second lost (took %.2f s)"), ArrivalTime), ArrivalTime > 0.0f && ArrivalTime < 4.5f);
            TestFalse(TEXT("The detour is over"), Chaser->IsGoingAround());
        }
        else
        {
            TestTrue(TEXT("Still on the tree after 6 s"), ArrivalTime < 0.0f);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRoutingDeadEndTest,
    "GrantMoney.Enemies.Routing.ClimbsOutOfADeadEnd",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRoutingDeadEndTest::RunTest(const FString& Parameters)
{
    // A U of walls, open toward the enemy. It must never dither inside it forever.
    EnemyRoutingTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }
    Scene.AddBox(FVector(320.0, 0.0, 100.0), FVector(20.0, 200.0, 100.0));
    Scene.AddBox(FVector(200.0, 180.0, 100.0), FVector(100.0, 20.0, 100.0));
    Scene.AddBox(FVector(200.0, -180.0, 100.0), FVector(100.0, 20.0, 100.0));
    AChaseTestEnemy* Chaser = Scene.AddChaser(FVector(0.0, 0.0, 100.0));

    for (float Time = 0.0f; Time < 12.0f; Time += EnemyRoutingTest::Step)
    {
        Scene.WorldWrapper.TickTestWorld(EnemyRoutingTest::Step);
    }
    TestTrue(TEXT("It got out and reached the target"), Chaser->GetActorLocation().X > 600.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRoutingCrowdTest,
    "GrantMoney.Enemies.Routing.CrowdGetsPastTreesCheaply",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRoutingCrowdTest::RunTest(const FString& Parameters)
{
    // Eighty enemies, as many as the boss's swarm, reach a row of trees together.
    EnemyRoutingTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }
    for (int32 Tree = 0; Tree < 10; ++Tree)
    {
        Scene.AddTree(FVector2D(200.0, -900.0 + Tree * 200.0));
    }

    TArray<AChaseTestEnemy*> Crowd;
    for (int32 Index = 0; Index < 80; ++Index)
    {
        Crowd.Add(Scene.AddChaser(FVector(-Index / 20 * 100.0, -950.0 + (Index % 20) * 100.0, 100.0)));
    }

    int32 MostNewRoutes = 0;
    int32 Routes = 0;
    TArray<bool> WasRouting;
    WasRouting.Init(false, Crowd.Num());
    for (float Time = 0.0f; Time < 10.0f; Time += EnemyRoutingTest::Step)
    {
        Scene.WorldWrapper.TickTestWorld(EnemyRoutingTest::Step);
        int32 NewRoutes = 0;
        for (int32 Index = 0; Index < Crowd.Num(); ++Index)
        {
            NewRoutes += Crowd[Index]->IsGoingAround() && !WasRouting[Index] ? 1 : 0;
            WasRouting[Index] = Crowd[Index]->IsGoingAround();
        }
        MostNewRoutes = FMath::Max(MostNewRoutes, NewRoutes);
        Routes += NewRoutes;
    }

    int32 Past = 0;
    for (const AChaseTestEnemy* Enemy : Crowd)
    {
        Past += Enemy->GetActorLocation().X > 230.0 ? 1 : 0;
    }
    TestTrue(TEXT("Some went around"), Routes > 0);
    TestTrue(TEXT("Never more plans in a frame than allowed"), MostNewRoutes <= AEnemyBase::MaxRoutePlansPerFrame);
    TestTrue(FString::Printf(TEXT("Nearly all are past the trees (%d of 80)"), Past), Past >= 72);

    // The price of one plan, for the log and the guide. Not a pass/fail limit: it depends on the computer.
    FEnemyRouteQuery Query = Scene.MakeQuery();
    Query.Start = FVector(132.0, 100.0, 90.0);
    Query.Goal = FVector(800.0, 100.0, 90.0);
    Query.ImpactPoint = FVector(170.0, 100.0, 90.0);
    constexpr int32 Repeats = 2000;
    int32 Queries = 0;
    const double Start = FPlatformTime::Seconds();
    for (int32 Index = 0; Index < Repeats; ++Index)
    {
        Queries += FEnemyRouting::Plan(Query).Queries;
    }
    const double Microseconds = (FPlatformTime::Seconds() - Start) * 1000000.0 / Repeats;
    AddInfo(FString::Printf(TEXT("One plan around a tree: %.1f microseconds, %d checks. Crowd: %d detours, at most %d in a frame, %d of 80 past."),
        Microseconds, Queries / Repeats, Routes, MostNewRoutes, Past));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
