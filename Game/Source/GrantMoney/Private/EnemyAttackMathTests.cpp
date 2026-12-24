#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSlimeEnemy.h"
#include "BruteEnemy.h"
#include "EnemyAttackMath.h"
#include "EnemySpawnPlacement.h"

// Pure logic behind the Module 4 enemies (SCRUM-X3): no world, synthetic numbers only.

namespace EnemyMathTest
{
    constexpr int32 N = FGrantMoneyMapData::MapSize;

    // A flat synthetic map whose playable cells are (0,0)..(MaxCell,MaxCell); cell (X, Y) is centred on
    // (X * 100, Y * 100). The arrays must outlive the arena.
    struct FTestMap
    {
        uint16 Ground[N][FGrantMoneyMapData::MaxMapSize];
        uint8 Valid[N][FGrantMoneyMapData::MaxMapSize];
        FSpawnArena Arena;

        explicit FTestMap(int32 MaxCell)
        {
            FMemory::Memzero(Ground, sizeof(Ground));
            FMemory::Memzero(Valid, sizeof(Valid));
            for (int32 X = 0; X <= MaxCell; ++X)
            {
                for (int32 Y = 0; Y <= MaxCell; ++Y)
                {
                    Valid[X][Y] = 1;
                    Ground[X][Y] = 1;
                }
            }

            Arena.Map.Ground = Ground;
            Arena.Map.Valid = Valid;
            Arena.Map.Width = N;
            Arena.Map.Height = N;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBruteLeapStateMachineTest,
    "GrantMoney.Enemies.BruteLeap.StateMachine",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBruteLeapStateMachineTest::RunTest(const FString& Parameters)
{
    FBruteLeapSettings Settings;
    Settings.WindupSeconds = 0.5f;
    Settings.RecoverSeconds = 0.4f;
    Settings.CooldownSeconds = 3.0f;

    FBruteLeapState State;
    State.Reset(1.0f);

    // The cooldown gates the first leap even when the target is in range.
    TestTrue(TEXT("No leap during the first-leap delay"), State.Advance(Settings, 0.6f, true) == EBruteLeapEvent::None);
    TestTrue(TEXT("Still idle"), State.IsIdle());

    // Out of range: the cooldown is over but nothing starts.
    TestTrue(TEXT("No leap without a target in range"), State.Advance(Settings, 0.6f, false) == EBruteLeapEvent::None);

    TestTrue(TEXT("The windup starts once it wants to leap"), State.Advance(Settings, 0.016f, true) == EBruteLeapEvent::WindupStarted);
    TestTrue(TEXT("Winding up"), State.Phase == EBruteLeapPhase::Windup);
    State.AirSeconds = 1.0f;

    TestTrue(TEXT("Nothing happens halfway through the windup"), State.Advance(Settings, 0.25f, false) == EBruteLeapEvent::None);
    TestEqual(TEXT("Windup is half done"), State.GetWindupAlpha(Settings), 0.5f, 0.001f);
    TestEqual(TEXT("Not in the air yet"), State.GetAirAlpha(), 0.0f);

    TestTrue(TEXT("Take-off at the end of the windup"), State.Advance(Settings, 0.25f, false) == EBruteLeapEvent::Launched);
    TestTrue(TEXT("Airborne"), State.IsAirborne());

    TestTrue(TEXT("Still flying"), State.Advance(Settings, 0.25f, false) == EBruteLeapEvent::None);
    TestEqual(TEXT("A quarter of the way"), State.GetAirAlpha(), 0.25f, 0.001f);

    TestTrue(TEXT("Lands when the air time is up"), State.Advance(Settings, 0.75f, false) == EBruteLeapEvent::Landed);
    TestTrue(TEXT("Recovering"), State.Phase == EBruteLeapPhase::Recover);
    TestTrue(TEXT("Lands only once"), State.Advance(Settings, 0.1f, true) == EBruteLeapEvent::None);

    TestTrue(TEXT("Recovered"), State.Advance(Settings, 0.3f, true) == EBruteLeapEvent::Recovered);
    TestTrue(TEXT("Idle again"), State.IsIdle());
    TestEqual(TEXT("The full cooldown starts after recovering"), State.CooldownRemaining, 3.0f);

    TestTrue(TEXT("No second leap during the cooldown"), State.Advance(Settings, 2.9f, true) == EBruteLeapEvent::None);
    TestTrue(TEXT("The next leap starts after the cooldown"), State.Advance(Settings, 0.2f, true) == EBruteLeapEvent::WindupStarted);

    State.Reset();
    TestTrue(TEXT("Reset goes back to idle"), State.IsIdle());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLeapMathArcTest,
    "GrantMoney.Enemies.LeapMath.AirTimeLandingAndArc",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLeapMathArcTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Distance over speed"), FLeapMath::ComputeAirSeconds(900.0f, 900.0f, 0.6f, 1.2f), 1.0f, 0.001f);
    TestEqual(TEXT("A short hop still takes the minimum"), FLeapMath::ComputeAirSeconds(90.0f, 900.0f, 0.6f, 1.2f), 0.6f);
    TestEqual(TEXT("A long leap takes no more than the maximum"), FLeapMath::ComputeAirSeconds(5000.0f, 900.0f, 0.6f, 1.2f), 1.2f);
    TestEqual(TEXT("Zero speed uses the maximum"), FLeapMath::ComputeAirSeconds(500.0f, 0.0f, 0.6f, 1.2f), 1.2f);

    // Landing: short of the target by the stand-off, on the line toward it, at the target's height.
    const FVector Start(100.0, 200.0, 70.0);
    const FVector Target(1100.0, 200.0, 0.0);
    FVector Landing = FLeapMath::ComputeLandingPoint(Start, Target, 150.0f, 2000.0f);
    TestTrue(TEXT("Stops the stand-off short"), Landing.Equals(FVector(950.0, 200.0, 0.0), 0.01));

    Landing = FLeapMath::ComputeLandingPoint(Start, Target, 150.0f, 400.0f);
    TestTrue(TEXT("Never further than the maximum distance"), Landing.Equals(FVector(500.0, 200.0, 0.0), 0.01));

    Landing = FLeapMath::ComputeLandingPoint(Start, FVector(180.0, 200.0, 0.0), 150.0f, 400.0f);
    TestTrue(TEXT("A target inside the stand-off means a hop on the spot"), Landing.Equals(FVector(100.0, 200.0, 0.0), 0.01));

    // Arc: both ends exact, the middle raised by the apex height, symmetrical.
    const FVector A(0.0, 0.0, 70.0);
    const FVector B(800.0, 0.0, 170.0);
    TestTrue(TEXT("Starts at the start"), FLeapMath::ComputeArcPosition(A, B, 350.0f, 0.0f).Equals(A, 0.01));
    TestTrue(TEXT("Ends at the end"), FLeapMath::ComputeArcPosition(A, B, 350.0f, 1.0f).Equals(B, 0.01));
    TestTrue(TEXT("Peaks the apex height above the midpoint"), FLeapMath::ComputeArcPosition(A, B, 350.0f, 0.5f).Equals(FVector(400.0, 0.0, 120.0 + 350.0), 0.01));

    const double RiseEarly = FLeapMath::ComputeArcPosition(A, B, 350.0f, 0.25f).Z - FMath::Lerp(A.Z, B.Z, 0.25);
    const double RiseLate = FLeapMath::ComputeArcPosition(A, B, 350.0f, 0.75f).Z - FMath::Lerp(A.Z, B.Z, 0.75);
    TestEqual(TEXT("The arc is symmetrical"), RiseEarly, RiseLate, 0.01);
    TestTrue(TEXT("Alpha is clamped"), FLeapMath::ComputeArcPosition(A, B, 350.0f, 3.0f).Equals(B, 0.01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLeapMathKnockbackTest,
    "GrantMoney.Enemies.LeapMath.KnockbackVector",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLeapMathKnockbackTest::RunTest(const FString& Parameters)
{
    const FVector Centre(500.0, 500.0, 0.0);

    // Away from the centre on the ground plane, whatever the height difference, plus the upward part.
    FVector Launch = FLeapMath::ComputeKnockbackVelocity(Centre, FVector(500.0, 700.0, 300.0), 1000.0f, 400.0f);
    TestTrue(TEXT("Thrown straight away from the centre and up"), Launch.Equals(FVector(0.0, 1000.0, 400.0), 0.01));

    Launch = FLeapMath::ComputeKnockbackVelocity(Centre, FVector(200.0, 100.0, 0.0), 1000.0f, 0.0f);
    TestEqual(TEXT("The horizontal speed is exact on a diagonal"), Launch.Size2D(), 1000.0, 0.01);
    TestTrue(TEXT("Away means away"), FVector::DotProduct(Launch, FVector(200.0, 100.0, 0.0) - Centre) > 0.0);

    // Standing exactly on the centre: the fallback direction decides.
    Launch = FLeapMath::ComputeKnockbackVelocity(Centre, Centre + FVector(0.0, 0.0, 90.0), 800.0f, 300.0f, FVector(0.0, -1.0, 0.0));
    TestTrue(TEXT("On the centre, thrown along the fallback"), Launch.Equals(FVector(0.0, -800.0, 300.0), 0.01));

    Launch = FLeapMath::ComputeKnockbackVelocity(Centre, Centre, 800.0f, 300.0f, FVector::ZeroVector);
    TestTrue(TEXT("With no fallback either, +X"), Launch.Equals(FVector(800.0, 0.0, 300.0), 0.01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FHoverMathTest,
    "GrantMoney.Enemies.HoverMath.HeightAndVerticalSpeed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHoverMathTest::RunTest(const FString& Parameters)
{
    const double GroundZ = 200.0;
    const float Hover = 170.0f;
    const double TargetZ = 290.0;

    TestEqual(TEXT("Far away it cruises at the hover height"), FHoverMath::ComputeDesiredZ(GroundZ, Hover, TargetZ, 2000.0f, 500.0f, 40.0f), 370.0, 0.01);
    TestEqual(TEXT("Exactly at the swoop range it has not started to dip"), FHoverMath::ComputeDesiredZ(GroundZ, Hover, TargetZ, 500.0f, 500.0f, 40.0f), 370.0, 0.01);
    TestEqual(TEXT("Three quarters of the range: halfway down"), FHoverMath::ComputeDesiredZ(GroundZ, Hover, TargetZ, 375.0f, 500.0f, 40.0f), 330.0, 0.01);
    TestEqual(TEXT("At half the range it is level with the target"), FHoverMath::ComputeDesiredZ(GroundZ, Hover, TargetZ, 250.0f, 500.0f, 40.0f), 290.0, 0.01);
    TestEqual(TEXT("And stays level closer in"), FHoverMath::ComputeDesiredZ(GroundZ, Hover, TargetZ, 20.0f, 500.0f, 40.0f), 290.0, 0.01);

    // The hover follows the ground: a hill under the flyer raises it by the same amount.
    TestEqual(TEXT("Follows the terrain"), FHoverMath::ComputeDesiredZ(GroundZ + 300.0, Hover, TargetZ, 2000.0f, 500.0f, 40.0f), 670.0, 0.01);

    // A target down in a pit never drags it into the ground.
    TestEqual(TEXT("Never below the minimum clearance"), FHoverMath::ComputeDesiredZ(GroundZ, Hover, -500.0, 10.0f, 500.0f, 40.0f), 240.0, 0.01);
    TestEqual(TEXT("No swoop range means no dip"), FHoverMath::ComputeDesiredZ(GroundZ, Hover, TargetZ, 10.0f, 0.0f, 40.0f), 370.0, 0.01);

    TestEqual(TEXT("Climbs in proportion to a small gap"), FHoverMath::ComputeVerticalSpeed(100.0, 120.0, 450.0f, 5.0f), 100.0f, 0.01f);
    TestEqual(TEXT("Never faster than the limit going up"), FHoverMath::ComputeVerticalSpeed(100.0, 900.0, 450.0f, 5.0f), 450.0f);
    TestEqual(TEXT("Nor going down"), FHoverMath::ComputeVerticalSpeed(900.0, 100.0, 450.0f, 5.0f), -450.0f);
    TestEqual(TEXT("At the right height it holds"), FHoverMath::ComputeVerticalSpeed(370.0, 370.0, 450.0f, 5.0f), 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLeadAimPredictTest,
    "GrantMoney.Enemies.LeadAim.PredictPosition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLeadAimPredictTest::RunTest(const FString& Parameters)
{
    const FVector Target(1000.0, 1000.0, 90.0);
    const FVector Velocity(600.0, 0.0, 0.0);

    TestTrue(TEXT("A standing target is aimed at directly"), FLeadAimMath::PredictPosition(Target, FVector::ZeroVector, 1.4f, 1.0f, 0.0f).Equals(Target, 0.01));
    TestTrue(TEXT("Full lead: velocity x time"), FLeadAimMath::PredictPosition(Target, Velocity, 1.5f, 1.0f, 0.0f).Equals(FVector(1900.0, 1000.0, 90.0), 0.01));
    TestTrue(TEXT("Half lead strength: half as far"), FLeadAimMath::PredictPosition(Target, Velocity, 1.5f, 0.5f, 0.0f).Equals(FVector(1450.0, 1000.0, 90.0), 0.01));
    TestTrue(TEXT("Zero strength: no lead"), FLeadAimMath::PredictPosition(Target, Velocity, 1.5f, 0.0f, 0.0f).Equals(Target, 0.01));
    TestTrue(TEXT("The lead is capped"), FLeadAimMath::PredictPosition(Target, Velocity, 1.5f, 1.0f, 300.0f).Equals(FVector(1300.0, 1000.0, 90.0), 0.01));

    // Jumping does not pull the aim off the ground plane.
    TestTrue(TEXT("Vertical speed is ignored"), FLeadAimMath::PredictPosition(Target, FVector(0.0, 300.0, 900.0), 1.0f, 1.0f, 0.0f).Equals(FVector(1000.0, 1300.0, 90.0), 0.01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLeadAimClampTest,
    "GrantMoney.Enemies.LeadAim.ClampToArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLeadAimClampTest::RunTest(const FString& Parameters)
{
    // Playable X and Y from -50 to 1950.
    EnemyMathTest::FTestMap Map(19);
    Map.Arena.MapToWorld = FTransform(FVector(0.0, 0.0, 250.0));

    const FVector Anchor(1500.0, 1000.0, 999.0);

    // A point well inside the map is kept, and put on the ground.
    FVector Result = FLeadAimMath::ClampToArena(Map.Arena, Anchor, FVector(1000.0, 1000.0, 999.0), 85.0f);
    TestTrue(TEXT("An on-map point is unchanged apart from its height"), Result.Equals(FVector(1000.0, 1000.0, 250.0), 0.01));

    // A point past the east edge is pulled back along the line to the anchor until the circle fits.
    Result = FLeadAimMath::ClampToArena(Map.Arena, Anchor, FVector(2600.0, 1000.0, 0.0), 85.0f);
    TestTrue(TEXT("The clamped circle is on the map"), Map.Arena.IsFootprintPlayable(Result, 85.0f));
    TestTrue(TEXT("It stayed on the line toward the anchor"), FMath::IsNearlyEqual(Result.Y, 1000.0, 0.01) && Result.X > 1500.0 && Result.X < 1950.0);
    TestTrue(TEXT("It was pulled back no further than needed (within one step)"), !Map.Arena.IsFootprintPlayable(Result + FVector(30.0, 0.0, 0.0), 85.0f));
    TestEqual(TEXT("On the ground"), Result.Z, 250.0, 0.01);

    // Nothing playable on the way: the anchor itself.
    Result = FLeadAimMath::ClampToArena(Map.Arena, FVector(3000.0, 3000.0, 0.0), FVector(4000.0, 3000.0, 0.0), 85.0f);
    TestTrue(TEXT("Falls back to the anchor"), FMath::IsNearlyEqual(Result.X, 3000.0, 0.01) && FMath::IsNearlyEqual(Result.Y, 3000.0, 0.01));

    // No map at all: the point is left alone.
    const FVector Desired(123.0, 456.0, 78.0);
    TestTrue(TEXT("An invalid arena changes nothing"), FLeadAimMath::ClampToArena(FSpawnArena(), Anchor, Desired, 85.0f).Equals(Desired, 0.01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGroundTelegraphStateTest,
    "GrantMoney.Enemies.GroundTelegraph.FillAndSingleDetonation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGroundTelegraphStateTest::RunTest(const FString& Parameters)
{
    FGroundTelegraphState State;
    State.Start(2.0f);
    TestEqual(TEXT("Empty when it appears"), State.GetFillAlpha(), 0.0f);

    TestFalse(TEXT("Nothing lands at half the fuse"), State.Advance(1.0f));
    TestEqual(TEXT("Half full"), State.GetFillAlpha(), 0.5f, 0.001f);
    TestFalse(TEXT("Not full yet"), State.IsFull());

    TestTrue(TEXT("Lands when the fuse runs out"), State.Advance(1.0f));
    TestEqual(TEXT("Full"), State.GetFillAlpha(), 1.0f);
    TestFalse(TEXT("Never lands a second time"), State.Advance(1.0f));
    TestFalse(TEXT("Nor on any later frame"), State.Advance(10.0f));
    TestFalse(TEXT("MarkDetonated reports it already happened"), State.MarkDetonated());

    // Owner-triggered: the fuse fills but never goes off by itself.
    State.Start(1.0f);
    TestFalse(TEXT("Does not land by itself when told not to"), State.Advance(5.0f, false));
    TestTrue(TEXT("Full and waiting"), State.IsFull() && !State.bDetonated);
    TestTrue(TEXT("The owner sets it off once"), State.MarkDetonated());
    TestFalse(TEXT("Only once"), State.MarkDetonated());

    // Who is caught: centre inside the radius on the ground plane, feet near the circle's height.
    const FVector Centre(1000.0, 1000.0, 100.0);
    TestTrue(TEXT("Standing in the middle"), FGroundTelegraphState::IsInside(Centre, 170.0f, FVector(1000.0, 1000.0, 190.0), 102.0, 220.0f, 120.0f));
    TestTrue(TEXT("Just inside the edge"), FGroundTelegraphState::IsInside(Centre, 170.0f, FVector(1169.0, 1000.0, 190.0), 102.0, 220.0f, 120.0f));
    TestFalse(TEXT("Just outside the edge"), FGroundTelegraphState::IsInside(Centre, 170.0f, FVector(1171.0, 1000.0, 190.0), 102.0, 220.0f, 120.0f));
    TestFalse(TEXT("Far above it (a high ledge)"), FGroundTelegraphState::IsInside(Centre, 170.0f, FVector(1000.0, 1000.0, 500.0), 412.0, 220.0f, 120.0f));
    TestTrue(TEXT("A normal jump does not clear it"), FGroundTelegraphState::IsInside(Centre, 170.0f, FVector(1000.0, 1000.0, 350.0), 260.0, 220.0f, 120.0f));
    TestFalse(TEXT("Far below it (under a cliff)"), FGroundTelegraphState::IsInside(Centre, 170.0f, FVector(1000.0, 1000.0, -200.0), -288.0, 220.0f, 120.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FKeepRangeDecideTest,
    "GrantMoney.Enemies.KeepRange.DecideWithHysteresis",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FKeepRangeDecideTest::RunTest(const FString& Parameters)
{
    const float Min = 600.0f;
    const float Max = 1000.0f;
    const float Margin = 80.0f;

    TestTrue(TEXT("Far away: approach"), FKeepRangeMath::Decide(1500.0f, Min, Max, ERangeMove::Hold, Margin) == ERangeMove::Approach);
    TestTrue(TEXT("An approach carries on just inside the band"), FKeepRangeMath::Decide(980.0f, Min, Max, ERangeMove::Approach, Margin) == ERangeMove::Approach);
    TestTrue(TEXT("And stops once it is the margin inside"), FKeepRangeMath::Decide(915.0f, Min, Max, ERangeMove::Approach, Margin) == ERangeMove::Hold);
    TestTrue(TEXT("Holding anywhere in the band stays holding"), FKeepRangeMath::Decide(980.0f, Min, Max, ERangeMove::Hold, Margin) == ERangeMove::Hold);
    TestTrue(TEXT("Holding at the near edge too"), FKeepRangeMath::Decide(610.0f, Min, Max, ERangeMove::Hold, Margin) == ERangeMove::Hold);

    TestTrue(TEXT("Too close: retreat"), FKeepRangeMath::Decide(400.0f, Min, Max, ERangeMove::Hold, Margin) == ERangeMove::Retreat);
    TestTrue(TEXT("A retreat carries on just inside the band"), FKeepRangeMath::Decide(640.0f, Min, Max, ERangeMove::Retreat, Margin) == ERangeMove::Retreat);
    TestTrue(TEXT("And stops once it is the margin clear"), FKeepRangeMath::Decide(690.0f, Min, Max, ERangeMove::Retreat, Margin) == ERangeMove::Hold);

    TestTrue(TEXT("A target that rushes an approaching enemy makes it retreat"), FKeepRangeMath::Decide(300.0f, Min, Max, ERangeMove::Approach, Margin) == ERangeMove::Retreat);
    TestTrue(TEXT("A target that runs from a retreating enemy makes it approach"), FKeepRangeMath::Decide(1400.0f, Min, Max, ERangeMove::Retreat, Margin) == ERangeMove::Approach);

    // A margin wider than the band cannot make the two rules fight.
    TestTrue(TEXT("An oversized margin is limited to half the band"), FKeepRangeMath::Decide(790.0f, Min, Max, ERangeMove::Approach, 5000.0f) == ERangeMove::Hold);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRangedShotStateTest,
    "GrantMoney.Enemies.RangedShot.AimThenFire",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRangedShotStateTest::RunTest(const FString& Parameters)
{
    FRangedShotSettings Settings;
    Settings.AimSeconds = 0.5f;
    Settings.CooldownSeconds = 2.0f;

    FRangedShotState State;
    State.Reset(1.0f);

    TestTrue(TEXT("Waits out the first-shot delay"), State.Advance(Settings, 0.9f, true) == ERangedShotEvent::None);
    TestTrue(TEXT("Does not aim at a target out of range"), State.Advance(Settings, 0.5f, false) == ERangedShotEvent::None);
    TestTrue(TEXT("Starts aiming when it can attack"), State.Advance(Settings, 0.016f, true) == ERangedShotEvent::AimStarted);
    TestTrue(TEXT("Aiming"), State.bAiming);

    TestTrue(TEXT("Still aiming"), State.Advance(Settings, 0.25f, true) == ERangedShotEvent::None);
    TestEqual(TEXT("Half aimed"), State.GetAimAlpha(Settings), 0.5f, 0.001f);

    // Once aiming, the shot follows even if the target has left the range.
    TestTrue(TEXT("Fires at the end of the aim"), State.Advance(Settings, 0.25f, false) == ERangedShotEvent::Fired);
    TestFalse(TEXT("No longer aiming"), State.bAiming);
    TestEqual(TEXT("Aim alpha is 0 between shots"), State.GetAimAlpha(Settings), 0.0f);

    TestTrue(TEXT("One shot per aim"), State.Advance(Settings, 0.1f, true) == ERangedShotEvent::None);
    TestTrue(TEXT("Cooldown before the next aim"), State.Advance(Settings, 1.8f, true) == ERangedShotEvent::None);
    TestTrue(TEXT("Aims again after the cooldown"), State.Advance(Settings, 0.2f, true) == ERangedShotEvent::AimStarted);

    State.Reset(0.5f);
    TestFalse(TEXT("Reset stops the aim"), State.bAiming);
    TestTrue(TEXT("And waits before trying again"), State.Advance(Settings, 0.4f, true) == ERangedShotEvent::None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FChasePointTest,
    "GrantMoney.Enemies.AttackMath.ChasingCirclesCanBeOutrunButNotIgnored",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FChasePointTest::RunTest(const FString& Parameters)
{
    const FVector Start(0.0, 0.0, 50.0);
    TestTrue(TEXT("Moves at the speed given and keeps its height"), FLeapMath::ChasePoint(Start, FVector(1000.0, 0.0, 900.0), 300.0f, 0.5f, 0.0f).Equals(FVector(150.0, 0.0, 50.0), 0.01));
    TestTrue(TEXT("Never past the target"), FLeapMath::ChasePoint(Start, FVector(100.0, 0.0, 0.0), 300.0f, 5.0f, 0.0f).Equals(FVector(100.0, 0.0, 50.0), 0.01));
    TestTrue(TEXT("Stops short"), FLeapMath::ChasePoint(Start, FVector(100.0, 0.0, 0.0), 300.0f, 5.0f, 40.0f).Equals(FVector(60.0, 0.0, 50.0), 0.01));
    TestTrue(TEXT("Stays put when it is closer than that"), FLeapMath::ChasePoint(Start, FVector(20.0, 0.0, 0.0), 300.0f, 5.0f, 40.0f).Equals(Start, 0.01));

    // A player with no upgrades who runs straight on, a third of a second after the circle appears, gets out.
    // One who walks at half speed does not.
    const ABruteEnemy* Brute = GetDefault<ABruteEnemy>();
    const ABossSlimeEnemy* Boss = GetDefault<ABossSlimeEnemy>();
    struct FCase
    {
        const TCHAR* Name;
        float ChaseSpeed;
        float ChaseSeconds;
        float LastSeconds;
        float Radius;
        float Gap;
    };
    const FCase Cases[] = {
        { TEXT("Brute slam"), Brute->SlamChaseSpeed, Brute->LeapWindupSeconds + Brute->LeapMinAirSeconds, 0.0f, Brute->SlamRadius, Brute->LeapStandOff + 94.0f },
        { TEXT("Boss slam"), Boss->SlamChaseSpeed, Boss->SlamWindupSeconds + Boss->SlamMinAirSeconds, 0.0f, Boss->SlamRadius, 144.0f },
        { TEXT("Sky fall"), Boss->SkyChaseSpeed, 4.0f, Boss->SkyBlackoutSeconds, Boss->SkyImpactRadius, 0.0f },
    };
    for (const FCase& Case : Cases)
    {
        auto GetsOut = [&Case](double PlayerSpeed)
        {
            constexpr float Step = 0.01f;
            constexpr float Reaction = 0.33f;
            FVector Circle(-Case.Gap, 0.0, 0.0);
            FVector Player = FVector::ZeroVector;
            for (float Time = 0.0f; Time < Case.ChaseSeconds + Case.LastSeconds; Time += Step)
            {
                Player.X += Time >= Reaction ? PlayerSpeed * Step : 0.0;
                if (Time < Case.ChaseSeconds)
                {
                    Circle = FLeapMath::ChasePoint(Circle, Player, 600.0f * Case.ChaseSpeed, Step, Case.Gap);
                }
            }
            return FVector::Dist2D(Circle, Player) > Case.Radius;
        };
        TestTrue(FString::Printf(TEXT("%s: running away works"), Case.Name), GetsOut(600.0));
        TestFalse(FString::Printf(TEXT("%s: strolling away does not"), Case.Name), GetsOut(300.0));
    }
    return true;
}

#endif
