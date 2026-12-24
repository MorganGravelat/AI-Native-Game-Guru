#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSplit.h"
#include "EnemySpawnPlacement.h"
#include "Tests/BossTestTypes.h"

// The timing and the map math of the boss split. No world: synthetic numbers and a synthetic map.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSplitStateTest,
    "GrantMoney.Boss.Split.PhasesRunInOrderAndNeverStaySplit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSplitStateTest::RunTest(const FString& Parameters)
{
    FBossSplitSettings Settings;
    Settings.ScatterSeconds = 1.0f;
    Settings.LandedPauseSeconds = 0.5f;
    Settings.MaxCrawlSeconds = 3.0f;

    FBossSplitState State;
    TestFalse(TEXT("Whole at first"), State.IsActive());
    TestTrue(TEXT("Nothing happens while whole"), State.Advance(Settings, 10.0f, true) == EBossSplitEvent::None && !State.IsActive());

    State.Begin();
    TestTrue(TEXT("Being gathered means nothing in the air"), State.Advance(Settings, 0.5f, true) == EBossSplitEvent::None);
    TestTrue(TEXT("Lands"), State.Advance(Settings, 0.5f, true) == EBossSplitEvent::PiecesLanded);
    TestTrue(TEXT("Pauses"), State.Advance(Settings, 0.25f, true) == EBossSplitEvent::None);
    TestTrue(TEXT("Then crawls"), State.Advance(Settings, 0.25f, false) == EBossSplitEvent::CrawlStarted);
    TestTrue(TEXT("Keeps crawling while a piece is missing"), State.Advance(Settings, 1.0f, false) == EBossSplitEvent::None && State.IsActive());
    TestTrue(TEXT("Regroups once all are back"), State.Advance(Settings, 0.1f, true) == EBossSplitEvent::Regrouped);
    TestFalse(TEXT("Whole again"), State.IsActive());

    // A piece that never makes it back cannot keep the boss split.
    State.Begin();
    State.Advance(Settings, 1.0f, false);
    State.Advance(Settings, 0.5f, false);
    TestTrue(TEXT("Still waiting just before the limit"), State.Advance(Settings, 2.9f, false) == EBossSplitEvent::None);
    TestTrue(TEXT("Regroups at the limit"), State.Advance(Settings, 0.2f, false) == EBossSplitEvent::Regrouped);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSplitScatterTest,
    "GrantMoney.Boss.Split.PiecesLandWideApartAndOnTheMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSplitScatterTest::RunTest(const FString& Parameters)
{
    BossTest::FTestArena Map;
    Map.Init(FIntPoint(0, 0), FIntPoint(29, 29));

    const FVector Middle(1500.0, 1500.0, 0.0);
    const TArray<FVector> Open = FBossSplitMath::ComputeScatterPoints(Map.Arena, Middle, 45.0f, 4, 900.0f, 55.0f);
    if (!TestEqual(TEXT("Four pieces"), Open.Num(), 4))
    {
        return false;
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        TestEqual(TEXT("Full distance in the open"), FVector::Dist2D(Middle, Open[Index]), 900.0, 1.0);
        TestTrue(TEXT("Wide apart"), FVector::Dist2D(Open[Index], Open[(Index + 1) % 4]) > 1200.0);
    }

    // In a corner the pieces still land on the map, with a straight way back.
    const FVector Corner(150.0, 150.0, 0.0);
    for (const FVector& Point : FBossSplitMath::ComputeScatterPoints(Map.Arena, Corner, 45.0f, 4, 900.0f, 55.0f))
    {
        TestTrue(TEXT("On the map"), Point.Equals(Corner, 1.0) || Map.Arena.IsFootprintPlayable(Point, 55.0f));
        TestTrue(TEXT("Straight way back"), Map.Arena.IsSegmentPlayable(Point, Corner));
    }

    // Halfway along an edge, turning the pattern finds more room than one piece aimed straight off the map has.
    const FVector Edge(150.0, 1500.0, 0.0);
    double Least = 900.0;
    for (const FVector& Point : FBossSplitMath::ComputeScatterPoints(Map.Arena, Edge, 180.0f, 4, 900.0f, 55.0f))
    {
        Least = FMath::Min(Least, FVector::Dist2D(Edge, Point));
    }
    TestTrue(TEXT("The pattern turned away from the edge"), Least > 150.0);

    TestEqual(TEXT("No map: the plain ring"), FBossSplitMath::ComputeScatterPoints(FSpawnArena(), Middle, 0.0f, 4, 900.0f, 55.0f).Num(), 4);
    TestEqual(TEXT("No pieces asked for"), FBossSplitMath::ComputeScatterPoints(Map.Arena, Middle, 0.0f, 0, 900.0f, 55.0f).Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSplitGatheredTest,
    "GrantMoney.Boss.Split.AtTheFootOfTheCliffIsNotBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSplitGatheredTest::RunTest(const FString& Parameters)
{
    const FVector Rally(1000.0, 1000.0, 400.0);
    TestTrue(TEXT("Next to it"), FBossSplitMath::IsGathered(Rally, FVector(1080.0, 1000.0, 400.0), 130.0f, 90.0f));
    TestFalse(TEXT("Too far along the ground"), FBossSplitMath::IsGathered(Rally, FVector(1200.0, 1000.0, 400.0), 130.0f, 90.0f));
    TestFalse(TEXT("Right below, at the foot of the cliff"), FBossSplitMath::IsGathered(Rally, FVector(1080.0, 1000.0, 0.0), 130.0f, 90.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSplitWaypointTest,
    "GrantMoney.Boss.Split.WayBackGoesRoundGapsInTheMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSplitWaypointTest::RunTest(const FString& Parameters)
{
    // A 20 x 20 map cut by a gap along X = 10 that is open only at Y = 17..19.
    BossTest::FTestArena Map;
    Map.Init(FIntPoint(0, 0), FIntPoint(19, 19));
    for (int32 Y = 0; Y < 17; ++Y)
    {
        Map.Valid[10][Y] = 0;
        Map.Ground[10][Y] = 0;
    }

    constexpr float Radius = 40.0f;
    const FVector Goal(1500.0, 500.0, 0.0);
    FVector Waypoint;

    TestTrue(TEXT("Same side"), FBossSplitMath::FindWaypoint(Map.Arena, FVector(1300.0, 900.0, 0.0), Goal, Radius, Waypoint));
    TestTrue(TEXT("Straight there"), Waypoint.Equals(Goal, 0.1));

    // From the other side: following the waypoints reaches the goal without ever leaving the map.
    FVector Position(500.0, 500.0, 0.0);
    bool bArrived = false;
    for (int32 Leg = 0; Leg < 60 && !bArrived; ++Leg)
    {
        if (!TestTrue(TEXT("There is a way"), FBossSplitMath::FindWaypoint(Map.Arena, Position, Goal, Radius, Waypoint))
            || !TestTrue(TEXT("Each leg stays on the map"), Map.Arena.IsSegmentPlayable(Position, Waypoint)))
        {
            return false;
        }
        Position = Waypoint;
        bArrived = Position.Equals(Goal, 0.1);
    }
    TestTrue(TEXT("Arrives"), bArrived);

    // Close the gap completely: no way, so it falls back to heading straight for the goal.
    for (int32 Y = 17; Y < 20; ++Y)
    {
        Map.Valid[10][Y] = 0;
    }
    TestFalse(TEXT("Cut off"), FBossSplitMath::FindWaypoint(Map.Arena, FVector(500.0, 500.0, 0.0), Goal, Radius, Waypoint));
    TestTrue(TEXT("Still heads for the goal"), Waypoint.Equals(Goal, 0.1));

    TestTrue(TEXT("No map: straight"), FBossSplitMath::FindWaypoint(FSpawnArena(), FVector::ZeroVector, Goal, Radius, Waypoint));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
