#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "StaticCharacterMotion.h"

// The procedural motion of an unrigged player model (SCRUM-X7), as plain numbers. How it looks on a real
// model is the developer's check.

namespace StaticMotionTest
{
    FStaticCharacterMotionInput Walking(float Speed)
    {
        FStaticCharacterMotionInput Input;
        Input.bOnGround = true;
        Input.GroundSpeed = Speed;
        return Input;
    }

    // Height times width times depth: the model's bulk.
    double Volume(const FVector& Scale)
    {
        return Scale.X * Scale.Y * Scale.Z;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStaticMotionRestAndWalkTest,
    "GrantMoney.Visual.StaticMotion.StandsStillAndBobsWhileWalking",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FStaticMotionRestAndWalkTest::RunTest(const FString& Parameters)
{
    const FStaticCharacterMotionSettings Settings;
    const FStaticCharacterPose Rest;

    // Standing still is the rest pose at every point of the step.
    for (const float Phase : { 0.0f, UE_HALF_PI, UE_PI, 3.0f * UE_HALF_PI })
    {
        TestTrue(TEXT("Standing still: no bob, no squash, no lean"), FStaticCharacterMotion::ComputeTargetPose(Settings, StaticMotionTest::Walking(0.0f), Phase).Equals(Rest));
    }

    // Full speed, top of the step: up by the bob height, taller by the walk squash, leaning forward.
    const FStaticCharacterPose Top = FStaticCharacterMotion::ComputeTargetPose(Settings, StaticMotionTest::Walking(Settings.ReferenceSpeed), UE_HALF_PI);
    TestEqual(TEXT("Top of the step: lifted by the bob height"), Top.ZOffset, Settings.BobHeight, 1.e-3f);
    TestEqual(TEXT("Top of the step: taller"), static_cast<float>(Top.Scale.Z), 1.0f + Settings.WalkSquash, 1.e-4f);
    TestEqual(TEXT("and thinner by half as much"), static_cast<float>(Top.Scale.X), 1.0f - Settings.WalkSquash * 0.5f, 1.e-4f);
    TestEqual(TEXT("Leaning forward at full speed"), Top.LeanDegrees, Settings.LeanDegrees, 1.e-3f);

    // Bottom of the step: flatter and wider, and never below the ground.
    const FStaticCharacterPose Bottom = FStaticCharacterMotion::ComputeTargetPose(Settings, StaticMotionTest::Walking(Settings.ReferenceSpeed), 3.0f * UE_HALF_PI);
    TestEqual(TEXT("Bottom of the step: on the ground, not under it"), Bottom.ZOffset, 0.0f, 1.e-3f);
    TestEqual(TEXT("Bottom of the step: flatter"), static_cast<float>(Bottom.Scale.Z), 1.0f - Settings.WalkSquash, 1.e-4f);
    TestTrue(TEXT("and wider"), Bottom.Scale.X > 1.0);

    // Half speed is half of everything; faster than the reference speed is not more than everything.
    const FStaticCharacterPose Half = FStaticCharacterMotion::ComputeTargetPose(Settings, StaticMotionTest::Walking(Settings.ReferenceSpeed * 0.5f), UE_HALF_PI);
    TestEqual(TEXT("Half speed: half the bob"), Half.ZOffset, Settings.BobHeight * 0.5f, 1.e-3f);
    TestEqual(TEXT("Half speed: half the lean"), Half.LeanDegrees, Settings.LeanDegrees * 0.5f, 1.e-3f);
    const FStaticCharacterPose Fast = FStaticCharacterMotion::ComputeTargetPose(Settings, StaticMotionTest::Walking(Settings.ReferenceSpeed * 3.0f), UE_HALF_PI);
    TestTrue(TEXT("Past the reference speed nothing grows further"), Fast.Equals(Top));

    // The squish keeps roughly the same bulk, like the slime's.
    TestTrue(TEXT("A 6% swing changes the bulk by under 1%"), FMath::Abs(StaticMotionTest::Volume(Top.Scale) - 1.0) < 0.01);
    TestTrue(TEXT("SwingScale(0) is no change"), FStaticCharacterMotion::SwingScale(0.0f).Equals(FVector::OneVector));
    TestTrue(TEXT("An absurd squash still leaves some height"), FStaticCharacterMotion::SwingScale(-5.0f).Z > 0.0);

    // Switched off: a statue.
    FStaticCharacterMotionSettings Off;
    Off.bEnabled = false;
    TestTrue(TEXT("Disabled: rest pose even at full speed"), FStaticCharacterMotion::ComputeTargetPose(Off, StaticMotionTest::Walking(Off.ReferenceSpeed), UE_HALF_PI).Equals(Rest));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStaticMotionJumpDashDeathTest,
    "GrantMoney.Visual.StaticMotion.StretchesInTheAirSquashesOnLandingLeansIntoADash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FStaticMotionJumpDashDeathTest::RunTest(const FString& Parameters)
{
    const FStaticCharacterMotionSettings Settings;

    // Rising: taller, and not bobbing.
    FStaticCharacterMotionInput Rising;
    Rising.bOnGround = false;
    Rising.VerticalSpeed = Settings.StretchReferenceSpeed;
    const FStaticCharacterPose Up = FStaticCharacterMotion::ComputeTargetPose(Settings, Rising, UE_HALF_PI);
    TestEqual(TEXT("Rising at full speed: stretched by the jump stretch"), static_cast<float>(Up.Scale.Z), 1.0f + Settings.JumpStretch, 1.e-4f);
    TestEqual(TEXT("No step bob in the air"), Up.ZOffset, 0.0f, 1.e-3f);

    // The top of the jump: almost at rest.
    FStaticCharacterMotionInput Apex = Rising;
    Apex.VerticalSpeed = 0.0f;
    TestEqual(TEXT("At the top of the jump: no stretch"), static_cast<float>(FStaticCharacterMotion::ComputeTargetPose(Settings, Apex, 0.0f).Scale.Z), 1.0f, 1.e-4f);

    // Falling: the (smaller) fall stretch.
    FStaticCharacterMotionInput Falling = Rising;
    Falling.VerticalSpeed = -Settings.StretchReferenceSpeed;
    TestEqual(TEXT("Falling at full speed: stretched by the fall stretch"), static_cast<float>(FStaticCharacterMotion::ComputeTargetPose(Settings, Falling, 0.0f).Scale.Z), 1.0f + Settings.FallStretch, 1.e-4f);

    // Landing: flat at the moment of touchdown, fading out.
    FStaticCharacterMotionInput Landed;
    Landed.LandAlpha = 1.0f;
    const FStaticCharacterPose Touchdown = FStaticCharacterMotion::ComputeTargetPose(Settings, Landed, 0.0f);
    TestEqual(TEXT("Touchdown: flatter by the land squash"), static_cast<float>(Touchdown.Scale.Z), 1.0f - Settings.LandSquash, 1.e-4f);
    TestTrue(TEXT("and wider"), Touchdown.Scale.X > 1.0);
    Landed.LandAlpha = 0.5f;
    TestEqual(TEXT("Half way through the landing: half the squash"), static_cast<float>(FStaticCharacterMotion::ComputeTargetPose(Settings, Landed, 0.0f).Scale.Z), 1.0f - Settings.LandSquash * 0.5f, 1.e-4f);
    Landed.LandAlpha = 0.0f;
    TestEqual(TEXT("After the landing: back to rest"), static_cast<float>(FStaticCharacterMotion::ComputeTargetPose(Settings, Landed, 0.0f).Scale.Z), 1.0f, 1.e-4f);

    // Dash: longer front to back, thinner, leaning in. It wins over the air and the ground.
    FStaticCharacterMotionInput Dashing = Rising;
    Dashing.bDashing = true;
    const FStaticCharacterPose Dash = FStaticCharacterMotion::ComputeTargetPose(Settings, Dashing, UE_HALF_PI);
    TestEqual(TEXT("Dashing: longer along the direction of travel"), static_cast<float>(Dash.Scale.X), 1.0f + Settings.DashStretch, 1.e-4f);
    TestTrue(TEXT("and lower and narrower"), Dash.Scale.Z < 1.0 && Dash.Scale.Y < 1.0);
    TestEqual(TEXT("Leaning into the dash"), Dash.LeanDegrees, Settings.DashLeanDegrees, 1.e-3f);

    // Death: flat, and it wins over everything.
    FStaticCharacterMotionInput Dead = Dashing;
    Dead.bDead = true;
    const FStaticCharacterPose Flat = FStaticCharacterMotion::ComputeTargetPose(Settings, Dead, UE_HALF_PI);
    TestEqual(TEXT("Dead: flat"), static_cast<float>(Flat.Scale.Z), 1.0f - Settings.DeathSquash, 1.e-4f);
    TestEqual(TEXT("with no lean"), Flat.LeanDegrees, 0.0f, 1.e-3f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStaticMotionAdvanceTest,
    "GrantMoney.Visual.StaticMotion.AdvanceStepsWithSpeedAndEasesBetweenPoses",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FStaticMotionAdvanceTest::RunTest(const FString& Parameters)
{
    FStaticCharacterMotionSettings Settings;
    Settings.BobFrequency = 2.0f;

    // The step phase follows the walk: full speed for a quarter of a step period is a quarter turn.
    FStaticCharacterMotionState State;
    FStaticCharacterMotion::Advance(State, Settings, StaticMotionTest::Walking(Settings.ReferenceSpeed), 0.125f);
    TestEqual(TEXT("A quarter period at full speed is a quarter turn"), State.Phase, UE_HALF_PI, 1.e-3f);

    // Standing, in the air or dashing, the phase waits.
    const float Before = State.Phase;
    FStaticCharacterMotion::Advance(State, Settings, StaticMotionTest::Walking(0.0f), 1.0f);
    TestEqual(TEXT("Standing still does not step"), State.Phase, Before, 1.e-4f);
    FStaticCharacterMotionInput Air;
    Air.bOnGround = false;
    Air.GroundSpeed = Settings.ReferenceSpeed;
    FStaticCharacterMotion::Advance(State, Settings, Air, 1.0f);
    TestEqual(TEXT("Nor does being in the air"), State.Phase, Before, 1.e-4f);

    // Half speed steps half as often.
    FStaticCharacterMotionState Slow;
    FStaticCharacterMotion::Advance(Slow, Settings, StaticMotionTest::Walking(Settings.ReferenceSpeed * 0.5f), 0.125f);
    TestEqual(TEXT("Half speed: half the turn"), Slow.Phase, UE_HALF_PI * 0.5f, 1.e-3f);

    // The phase wraps instead of growing for ever.
    FStaticCharacterMotionState Long;
    for (int32 Step = 0; Step < 1000; ++Step)
    {
        FStaticCharacterMotion::Advance(Long, Settings, StaticMotionTest::Walking(Settings.ReferenceSpeed), 0.05f);
    }
    TestTrue(TEXT("The phase stays inside one turn"), Long.Phase >= 0.0f && Long.Phase < UE_TWO_PI + 1.e-3f);

    // The pose eases: a dash does not snap the model to its stretched shape in one frame, but gets there.
    FStaticCharacterMotionInput Dashing;
    Dashing.bDashing = true;
    FStaticCharacterMotionState Easing;
    FStaticCharacterMotion::Advance(Easing, Settings, Dashing, 1.0f / 60.0f);
    TestTrue(TEXT("After one frame the stretch has started"), Easing.Pose.Scale.X > 1.0);
    TestTrue(TEXT("but is not complete"), Easing.Pose.Scale.X < 1.0 + Settings.DashStretch - 0.01);
    for (int32 Frame = 0; Frame < 120; ++Frame)
    {
        FStaticCharacterMotion::Advance(Easing, Settings, Dashing, 1.0f / 60.0f);
    }
    TestTrue(TEXT("After two seconds it has arrived"), Easing.Pose.Equals(FStaticCharacterMotion::ComputeTargetPose(Settings, Dashing, Easing.Phase), 1.e-2f));

    // Blend speed 0 snaps.
    Settings.BlendSpeed = 0.0f;
    FStaticCharacterMotionState Snap;
    FStaticCharacterMotion::Advance(Snap, Settings, Dashing, 1.0f / 60.0f);
    TestEqual(TEXT("No blend: there in one frame"), static_cast<float>(Snap.Pose.Scale.X), 1.0f + Settings.DashStretch, 1.e-4f);

    // Switched off mid-motion: back to rest.
    Settings.bEnabled = false;
    FStaticCharacterMotion::Advance(Snap, Settings, Dashing, 1.0f / 60.0f);
    TestTrue(TEXT("Disabled: rest pose"), Snap.Pose.Equals(FStaticCharacterPose()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStaticMotionFitAndAlignTest,
    "GrantMoney.Visual.StaticMotion.FitsAModelToAHeightAndStandsItOnTheGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FStaticMotionFitAndAlignTest::RunTest(const FString& Parameters)
{
    // The classic import mistakes: a model 1.8 cm tall (exported in metres) and one 18 000 cm tall.
    TestEqual(TEXT("A 1.8 cm model fitted to 180 cm is scaled by 100"), FStaticCharacterMotion::ComputeFitScale(1.8f, 180.0f), 100.0f, 1.e-3f);
    TestEqual(TEXT("An 18 000 cm model fitted to 180 cm is scaled by 0.01"), FStaticCharacterMotion::ComputeFitScale(18000.0f, 180.0f), 0.01f, 1.e-6f);
    TestEqual(TEXT("Fitting switched off (0) changes nothing"), FStaticCharacterMotion::ComputeFitScale(250.0f, 0.0f), 1.0f);
    TestEqual(TEXT("A model with no height is left alone"), FStaticCharacterMotion::ComputeFitScale(0.0f, 180.0f), 1.0f);

    // A model whose origin is at its centre and off to one side: 100 wide, 200 tall, centred on (30, -20, 40).
    const FBox Bounds(FVector(-20.0, -70.0, -60.0), FVector(80.0, 30.0, 140.0));

    const FVector Planted = FStaticCharacterMotion::ComputeAlignedLocation(Bounds, true, true, FVector::ZeroVector);
    TestEqual(TEXT("The lowest point is put on the ground"), static_cast<float>(Planted.Z + Bounds.Min.Z), 0.0f, 1.e-3f);
    TestEqual(TEXT("Centred on the player in X"), static_cast<float>(Planted.X + Bounds.GetCenter().X), 0.0f, 1.e-3f);
    TestEqual(TEXT("and in Y"), static_cast<float>(Planted.Y + Bounds.GetCenter().Y), 0.0f, 1.e-3f);

    // The asset's offset is added on top, and each kind of alignment can be left out.
    const FVector Offset(5.0, 0.0, -3.0);
    TestTrue(TEXT("The offset is added after aligning"), FStaticCharacterMotion::ComputeAlignedLocation(Bounds, true, true, Offset).Equals(Planted + Offset));
    TestTrue(TEXT("No alignment: just the offset"), FStaticCharacterMotion::ComputeAlignedLocation(Bounds, false, false, Offset).Equals(Offset));
    const FVector BottomOnly = FStaticCharacterMotion::ComputeAlignedLocation(Bounds, true, false, FVector::ZeroVector);
    TestTrue(TEXT("Bottom only: X and Y untouched"), BottomOnly.X == 0.0 && BottomOnly.Y == 0.0 && FMath::IsNearlyEqual(BottomOnly.Z, 60.0));

    // A model with no bounds at all cannot be aligned.
    TestTrue(TEXT("Empty bounds: just the offset"), FStaticCharacterMotion::ComputeAlignedLocation(FBox(ForceInit), true, true, Offset).Equals(Offset));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
