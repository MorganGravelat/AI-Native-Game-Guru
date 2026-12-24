#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "PortalLogic.h"
#include "TerrainHeightField.h"
#include "Tests/BossTestTypes.h"

// The portal's pure rules (SCRUM-X5): how the charge fills and drains, where a portal may stand, and the
// words the HUD uses to point at it.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalChargeFillTest,
    "GrantMoney.Portal.Charge.FillsOnlyWhileOccupiedAndOpensOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalChargeFillTest::RunTest(const FString& Parameters)
{
    FPortalCharge Charge;
    Charge.ChargeSeconds = 20.0f;
    Charge.DrainPerSecond = 0.02f;

    TestEqual(TEXT("Starts empty"), Charge.GetProgress(), 0.0f);
    TestFalse(TEXT("and closed"), Charge.IsOpen());
    TestEqual(TEXT("A full charge away"), Charge.GetSecondsToFull(), 20.0f);

    // Nobody in the zone: an empty portal stays empty (never below zero).
    TestFalse(TEXT("Draining an empty portal does not open it"), Charge.Advance(5.0f, false));
    TestEqual(TEXT("Still empty"), Charge.GetProgress(), 0.0f);

    // Five seconds in the zone is a quarter.
    TestFalse(TEXT("A quarter charge is not open"), Charge.Advance(5.0f, true));
    TestEqual(TEXT("5 of 20 seconds"), Charge.GetProgress(), 0.25f, 1.e-4f);
    TestEqual(TEXT("15 seconds to go"), Charge.GetSecondsToFull(), 15.0f, 1.e-3f);

    // Negative and zero time change nothing.
    Charge.Advance(0.0f, true);
    Charge.Advance(-3.0f, true);
    TestEqual(TEXT("No time, no change"), Charge.GetProgress(), 0.25f, 1.e-4f);

    // The step that reaches 100% reports the opening, once.
    TestFalse(TEXT("Not yet"), Charge.Advance(14.0f, true));
    TestTrue(TEXT("The step that fills it opens it"), Charge.Advance(5.0f, true));
    TestTrue(TEXT("Open"), Charge.IsOpen());
    TestEqual(TEXT("Clamped at full"), Charge.GetProgress(), 1.0f);
    TestEqual(TEXT("Nothing left to charge"), Charge.GetSecondsToFull(), 0.0f);
    TestFalse(TEXT("It opens only once"), Charge.Advance(5.0f, true));

    // Open is for good: leaving the zone no longer drains it.
    Charge.Advance(60.0f, false);
    TestTrue(TEXT("Still open after leaving"), Charge.IsOpen());
    TestEqual(TEXT("and still full"), Charge.GetProgress(), 1.0f);
    TestFalse(TEXT("Setting the charge cannot close it"), Charge.SetProgress(0.2f));
    TestTrue(TEXT("Still open"), Charge.IsOpen());

    Charge.Reset();
    TestFalse(TEXT("Reset closes it"), Charge.IsOpen());
    TestEqual(TEXT("and empties it"), Charge.GetProgress(), 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalChargeDrainTest,
    "GrantMoney.Portal.Charge.DrainsVerySlowlyOutsideTheZone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalChargeDrainTest::RunTest(const FString& Parameters)
{
    FPortalCharge Charge;
    Charge.ChargeSeconds = 20.0f;
    Charge.DrainPerSecond = 0.02f;

    // Half charged, then ten seconds away: 2% a second = 20% of a full bar lost.
    Charge.Advance(10.0f, true);
    TestEqual(TEXT("Half charged"), Charge.GetProgress(), 0.5f, 1.e-4f);
    Charge.Advance(10.0f, false);
    TestEqual(TEXT("Ten seconds out costs a fifth of the bar"), Charge.GetProgress(), 0.3f, 1.e-4f);

    // The same ten seconds in the zone would have added half a bar: draining is far slower than filling.
    const float FillPerSecond = 1.0f / Charge.ChargeSeconds;
    TestTrue(TEXT("Filling is faster than draining"), FillPerSecond > Charge.DrainPerSecond * 2.0f);

    // It never goes below empty.
    Charge.Advance(1000.0f, false);
    TestEqual(TEXT("Drains to empty and stops"), Charge.GetProgress(), 0.0f);

    // No drain at all.
    Charge.DrainPerSecond = 0.0f;
    Charge.Advance(4.0f, true);
    Charge.Advance(100.0f, false);
    TestEqual(TEXT("With no drain the charge is kept"), Charge.GetProgress(), 0.2f, 1.e-4f);

    // Setting the charge directly clamps, and 1 opens.
    TestFalse(TEXT("90% is not open"), Charge.SetProgress(0.9f));
    TestEqual(TEXT("Set to 90%"), Charge.GetProgress(), 0.9f, 1.e-4f);
    Charge.SetProgress(-4.0f);
    TestEqual(TEXT("Clamped at 0"), Charge.GetProgress(), 0.0f);
    TestTrue(TEXT("Anything at or above 1 opens it"), Charge.SetProgress(7.0f));
    TestEqual(TEXT("Clamped at 1"), Charge.GetProgress(), 1.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalPlacementTest,
    "GrantMoney.Portal.Placement.PicksReachableLevelGroundInTheRing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalPlacementTest::RunTest(const FString& Parameters)
{
    // A flat 30 x 30 map with a second, separate 5 x 5 island the player cannot reach.
    BossTest::FTestArena Map;
    Map.Init(FIntPoint(0, 0), FIntPoint(29, 29));
    for (int32 X = 40; X <= 44; ++X)
    {
        for (int32 Y = 40; Y <= 44; ++Y)
        {
            Map.Valid[X][Y] = 1;
            Map.Ground[X][Y] = 1;
        }
    }

    const FVector Origin(1500.0, 1500.0, 0.0);
    TArray<FVector> Candidates;
    FPortalPlacement::GatherCandidates(Map.Arena, Origin, 350.0f, Candidates);
    TestTrue(TEXT("The map has room for a portal"), Candidates.Num() > 100);

    bool bAllOnMainMap = true;
    bool bAllFit = true;
    for (const FVector& Candidate : Candidates)
    {
        bAllOnMainMap &= Candidate.X < 3000.0 && Candidate.Y < 3000.0;
        bAllFit &= Map.Arena.IsFootprintPlayable(Candidate, 350.0f);
    }
    TestTrue(TEXT("Nothing on the island the player cannot walk to"), bAllOnMainMap);
    TestTrue(TEXT("The whole charging zone fits on the map everywhere"), bAllFit);

    // With the origin off the map reachability cannot be checked, so the island counts too.
    TArray<FVector> Unchecked;
    FPortalPlacement::GatherCandidates(Map.Arena, FVector(9000.0, 9000.0, 0.0), 100.0f, Unchecked);
    TestTrue(TEXT("An off-map origin skips the reachability check"), Unchecked.ContainsByPredicate([](const FVector& Position) { return Position.X > 3000.0; }));

    // Every roll picks a spot inside the ring.
    bool bAllInRing = true;
    TSet<FIntPoint> Picked;
    for (int32 Roll = 0; Roll <= 20; ++Roll)
    {
        FVector Position;
        if (!FPortalPlacement::Choose(Candidates, Origin, 700.0f, 1300.0f, Roll / 20.0f, Position))
        {
            AddError(TEXT("A candidate should have been chosen"));
            return false;
        }

        const float Distance = static_cast<float>(FVector::Dist2D(Origin, Position));
        bAllInRing &= Distance >= 700.0f && Distance <= 1300.0f;
        Picked.Add(FIntPoint(FMath::RoundToInt32(Position.X), FMath::RoundToInt32(Position.Y)));
    }
    TestTrue(TEXT("Every pick is a moderate walk away"), bAllInRing);
    TestTrue(TEXT("Different rolls give different spots"), Picked.Num() > 5);

    // No candidate in the ring: the nearest to the ring is used, so a portal always appears.
    FVector Fallback;
    TestTrue(TEXT("A ring the map cannot satisfy still gives a spot"), FPortalPlacement::Choose(Candidates, Origin, 9000.0f, 9500.0f, 0.5f, Fallback));
    float Farthest = 0.0f;
    for (const FVector& Candidate : Candidates)
    {
        Farthest = FMath::Max(Farthest, static_cast<float>(FVector::Dist2D(Origin, Candidate)));
    }
    TestEqual(TEXT("It is the candidate closest to the ring"), static_cast<float>(FVector::Dist2D(Origin, Fallback)), Farthest, 1.0f);

    FVector Unused;
    TestFalse(TEXT("No candidates, no portal"), FPortalPlacement::Choose(TArray<FVector>(), Origin, 700.0f, 1300.0f, 0.5f, Unused));

    TestEqual(TEXT("Inside the ring"), FPortalPlacement::DistanceOutsideRing(900.0f, 700.0f, 1300.0f), 0.0f);
    TestEqual(TEXT("Too close"), FPortalPlacement::DistanceOutsideRing(500.0f, 700.0f, 1300.0f), 200.0f);
    TestEqual(TEXT("Too far"), FPortalPlacement::DistanceOutsideRing(1500.0f, 700.0f, 1300.0f), 200.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalPlacementTerrainTest,
    "GrantMoney.Portal.Placement.AvoidsCliffsRampsAndUnreachablePlateaus",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalPlacementTerrainTest::RunTest(const FString& Parameters)
{
    constexpr int32 Size = FGrantMoneyMapData::MapSize;
    BossTest::FTestArena Map;
    Map.Init(FIntPoint(0, 0), FIntPoint(29, 29));

    TArray<uint8> Mask;
    Mask.Init(0, Size * Size);
    for (int32 X = 0; X <= 29; ++X)
    {
        for (int32 Y = 0; Y <= 29; ++Y)
        {
            Mask[X * Size + Y] = 1;
        }
    }

    // A plateau three steps high in one corner (too tall to jump, no ramp) and a one-step terrace elsewhere.
    TSharedPtr<FTerrainHeightField> Terrain = MakeShared<FTerrainHeightField>();
    Terrain->InitFlat(Size, Size, Mask, 100.0f);
    for (int32 X = 20; X <= 29; ++X)
    {
        for (int32 Y = 20; Y <= 29; ++Y)
        {
            Terrain->SetCellHeight(FIntPoint(X, Y), 3);
        }
    }
    for (int32 X = 0; X <= 8; ++X)
    {
        for (int32 Y = 20; Y <= 29; ++Y)
        {
            Terrain->SetCellHeight(FIntPoint(X, Y), 1);
        }
    }
    Map.Arena.Terrain = Terrain;

    TArray<FVector> Candidates;
    FPortalPlacement::GatherCandidates(Map.Arena, FVector(500.0, 500.0, 0.0), 100.0f, Candidates);
    TestTrue(TEXT("There are spots"), Candidates.Num() > 0);

    bool bNoneOnPlateau = true;
    bool bAllLevel = true;
    bool bSomeOnTerrace = false;
    for (const FVector& Candidate : Candidates)
    {
        bNoneOnPlateau &= !(Candidate.X >= 2000.0 && Candidate.Y >= 2000.0);
        bAllLevel &= Map.Arena.IsLevelGround(Candidate);
        bSomeOnTerrace |= Candidate.X <= 700.0 && Candidate.Y >= 2100.0 && FMath::IsNearlyEqual(Candidate.Z, 100.0, 0.5);
    }
    TestTrue(TEXT("The plateau the player cannot climb is never chosen"), bNoneOnPlateau);
    TestTrue(TEXT("Every spot is level ground: no cliff edge next to it"), bAllLevel);
    TestTrue(TEXT("A terrace one jump high is fine, and the portal stands on its surface"), bSomeOnTerrace);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalHintTest,
    "GrantMoney.Portal.Hint.DescribesWhereThePortalIs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalHintTest::RunTest(const FString& Parameters)
{
    // Camera looking along +X: +X is ahead (screen up), +Y is to the right.
    TestEqual(TEXT("Ahead"), FPortalHint::DescribeDirection(FVector(100.0, 0.0, 0.0), 0.0f), FString(TEXT("ahead")));
    TestEqual(TEXT("Right"), FPortalHint::DescribeDirection(FVector(0.0, 100.0, 0.0), 0.0f), FString(TEXT("right")));
    TestEqual(TEXT("Behind"), FPortalHint::DescribeDirection(FVector(-100.0, 0.0, 0.0), 0.0f), FString(TEXT("behind")));
    TestEqual(TEXT("Left"), FPortalHint::DescribeDirection(FVector(0.0, -100.0, 0.0), 0.0f), FString(TEXT("left")));
    TestEqual(TEXT("Diagonal"), FPortalHint::DescribeDirection(FVector(100.0, 100.0, 0.0), 0.0f), FString(TEXT("ahead-right")));
    TestEqual(TEXT("Other diagonal"), FPortalHint::DescribeDirection(FVector(-100.0, -100.0, 0.0), 0.0f), FString(TEXT("behind-left")));

    // Turning the camera turns the answer with it: the same portal is now ahead.
    TestEqual(TEXT("Camera turned to face it"), FPortalHint::DescribeDirection(FVector(0.0, 100.0, 0.0), 90.0f), FString(TEXT("ahead")));
    TestEqual(TEXT("Camera turned away"), FPortalHint::DescribeDirection(FVector(0.0, 100.0, 0.0), -90.0f), FString(TEXT("behind")));
    TestEqual(TEXT("Height does not matter"), FPortalHint::DescribeDirection(FVector(100.0, 0.0, 900.0), 0.0f), FString(TEXT("ahead")));
    TestEqual(TEXT("Standing on it"), FPortalHint::DescribeDirection(FVector::ZeroVector, 0.0f), FString(TEXT("here")));

    TestEqual(TEXT("Away from the zone: how far and which way"), FPortalHint::FormatStatus(0.624f, false, false, 3400.0f, TEXT("ahead-right")), FString(TEXT("PORTAL 62%  -  34 m ahead-right")));
    TestEqual(TEXT("In the zone: charging"), FPortalHint::FormatStatus(0.624f, false, true, 100.0f, TEXT("here")), FString(TEXT("PORTAL 62%  -  charging")));
    TestEqual(TEXT("Never reads 100% before it is open"), FPortalHint::FormatStatus(0.999f, false, true, 0.0f, TEXT("here")), FString(TEXT("PORTAL 99%  -  charging")));
    TestEqual(TEXT("Open, in the zone"), FPortalHint::FormatStatus(1.0f, true, true, 200.0f, TEXT("ahead")), FString(TEXT("PORTAL OPEN  -  step into the vortex")));
    TestEqual(TEXT("Open, away from it"), FPortalHint::FormatStatus(1.0f, true, false, 1250.0f, TEXT("left")), FString(TEXT("PORTAL OPEN  -  13 m left")));
    return true;
}

#endif
