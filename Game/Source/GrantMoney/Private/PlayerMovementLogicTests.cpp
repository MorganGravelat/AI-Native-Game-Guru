#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "PlayerMovementLogic.h"

// Jump arithmetic, coyote time / jump buffering and the animation pose choice, with synthetic numbers.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FJumpMathTest,
    "GrantMoney.Movement.JumpMath.HeightVelocityAndDistance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FJumpMathTest::RunTest(const FString& Parameters)
{
    // Default tuning: 160 cm under gravity 980 * 2.5.
    const float Gravity = 980.0f * 2.5f;
    const float Velocity = FJumpMath::ZVelocityForHeight(160.0f, Gravity);

    TestEqual(TEXT("Launch speed for 160 cm"), Velocity, 885.4f, 0.1f);
    TestEqual(TEXT("Height and launch speed are inverses"), FJumpMath::ApexHeight(Velocity, Gravity), 160.0f, 0.01f);
    TestEqual(TEXT("Air time"), FJumpMath::AirTime(Velocity, Gravity), 0.7228f, 0.001f);
    TestEqual(TEXT("Distance at 600 cm/s"), FJumpMath::HorizontalDistance(600.0f, Velocity, Gravity), 433.7f, 0.5f);

    TestEqual(TEXT("No height, no launch"), FJumpMath::ZVelocityForHeight(0.0f, Gravity), 0.0f);
    TestEqual(TEXT("No gravity, no launch"), FJumpMath::ZVelocityForHeight(160.0f, 0.0f), 0.0f);
    TestEqual(TEXT("No gravity, no air time"), FJumpMath::AirTime(500.0f, 0.0f), 0.0f);
    TestEqual(TEXT("Negative speed covers no distance"), FJumpMath::HorizontalDistance(-100.0f, Velocity, Gravity), 0.0f);

    TestTrue(TEXT("The default jump clears a 100 cm step with 50 cm to spare"), FJumpMath::ClearsStep(160.0f, 100.0f, 50.0f));
    TestFalse(TEXT("It does not clear two steps"), FJumpMath::ClearsStep(160.0f, 200.0f));
    TestTrue(TEXT("Exactly the step height counts"), FJumpMath::ClearsStep(100.0f, 100.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FJumpAssistCoyoteTest,
    "GrantMoney.Movement.JumpAssist.CoyoteTime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FJumpAssistCoyoteTest::RunTest(const FString& Parameters)
{
    FJumpAssistSettings Settings;
    Settings.CoyoteSeconds = 0.1f;
    Settings.BufferSeconds = 0.0f;

    FJumpAssistState State;
    TestTrue(TEXT("A press on the ground jumps"), State.Press(Settings, true));

    // Walk off a ledge without jumping.
    State = FJumpAssistState();
    State.Advance(Settings, 0.016f, true);
    State.Advance(Settings, 0.05f, false);
    TestTrue(TEXT("Inside the window"), State.IsCoyoteOpen(Settings, false));
    TestTrue(TEXT("A press just after the ledge still jumps"), State.Press(Settings, false));
    State.NotifyJumped();
    TestFalse(TEXT("Only one coyote jump"), State.Press(Settings, false));

    // Too late.
    State = FJumpAssistState();
    State.Advance(Settings, 0.016f, true);
    State.Advance(Settings, 0.2f, false);
    TestFalse(TEXT("Outside the window"), State.IsCoyoteOpen(Settings, false));
    TestFalse(TEXT("A late press does not jump"), State.Press(Settings, false));

    // A normal jump leaves no coyote jump behind.
    State = FJumpAssistState();
    State.Advance(Settings, 0.016f, true);
    State.NotifyJumped();
    State.Advance(Settings, 0.01f, false);
    TestFalse(TEXT("No coyote jump right after a real jump"), State.Press(Settings, false));

    // Landing restores it.
    State.Advance(Settings, 0.016f, true);
    State.Advance(Settings, 0.01f, false);
    TestTrue(TEXT("Landing resets the rule"), State.Press(Settings, false));

    // Switched off.
    Settings.CoyoteSeconds = 0.0f;
    State = FJumpAssistState();
    State.Advance(Settings, 0.0f, false);
    TestFalse(TEXT("0 turns coyote time off"), State.Press(Settings, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FJumpAssistBufferTest,
    "GrantMoney.Movement.JumpAssist.JumpBuffer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FJumpAssistBufferTest::RunTest(const FString& Parameters)
{
    FJumpAssistSettings Settings;
    Settings.CoyoteSeconds = 0.0f;
    Settings.BufferSeconds = 0.1f;

    // Pressed shortly before landing: jumps on touchdown, once.
    FJumpAssistState State;
    State.Advance(Settings, 1.0f, false);
    TestFalse(TEXT("A press in the air does not jump yet"), State.Press(Settings, false));
    TestTrue(TEXT("The press is remembered"), State.HasBufferedPress());
    TestFalse(TEXT("Still falling"), State.Advance(Settings, 0.05f, false));
    TestTrue(TEXT("Landing inside the buffer jumps"), State.Advance(Settings, 0.016f, true));
    TestFalse(TEXT("Only once"), State.Advance(Settings, 0.016f, true));

    // Pressed too early: forgotten before landing.
    State = FJumpAssistState();
    State.Advance(Settings, 1.0f, false);
    State.Press(Settings, false);
    TestFalse(TEXT("Buffer running out"), State.Advance(Settings, 0.2f, false));
    TestFalse(TEXT("The press has expired"), State.HasBufferedPress());
    TestFalse(TEXT("Landing later does not jump"), State.Advance(Settings, 0.016f, true));

    // Not allowed (for example mid-dash): the press waits, then fires once allowed.
    State = FJumpAssistState();
    TestFalse(TEXT("A press while not allowed only buffers"), State.Press(Settings, true, false));
    TestFalse(TEXT("Held back while not allowed"), State.Advance(Settings, 0.02f, true, false));
    TestTrue(TEXT("Fires as soon as it is allowed"), State.Advance(Settings, 0.02f, true, true));

    // Cleared explicitly.
    State.Press(Settings, false);
    State.ClearBuffer();
    TestFalse(TEXT("A cleared buffer never fires"), State.Advance(Settings, 0.0f, true));

    // Switched off.
    Settings.BufferSeconds = 0.0f;
    State = FJumpAssistState();
    State.Press(Settings, false);
    TestFalse(TEXT("0 turns buffering off"), State.Advance(Settings, 0.0f, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerLocomotionPoseTest,
    "GrantMoney.Movement.Locomotion.PoseSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerLocomotionPoseTest::RunTest(const FString& Parameters)
{
    const float Threshold = 5.0f;

    // Empty Jump/Dash slots: exactly the original idle/jog behaviour, whatever else is going on.
    TestTrue(TEXT("Standing: idle"), FPlayerLocomotion::SelectPose(false, false, 0.0f, Threshold, false, false) == EPlayerLocomotionPose::Idle);
    TestTrue(TEXT("Moving: jog"), FPlayerLocomotion::SelectPose(false, false, 300.0f, Threshold, false, false) == EPlayerLocomotionPose::Jog);
    TestTrue(TEXT("Airborne with no jump animation: jog"), FPlayerLocomotion::SelectPose(false, true, 300.0f, Threshold, false, false) == EPlayerLocomotionPose::Jog);
    TestTrue(TEXT("Dashing with no dash animation: jog"), FPlayerLocomotion::SelectPose(true, false, 2500.0f, Threshold, false, false) == EPlayerLocomotionPose::Jog);
    TestTrue(TEXT("Exactly at the threshold is still idle"), FPlayerLocomotion::SelectPose(false, false, Threshold, Threshold, true, true) == EPlayerLocomotionPose::Idle);

    // With the slots filled.
    TestTrue(TEXT("Airborne: jump"), FPlayerLocomotion::SelectPose(false, true, 0.0f, Threshold, true, true) == EPlayerLocomotionPose::Jump);
    TestTrue(TEXT("Dashing: dash"), FPlayerLocomotion::SelectPose(true, false, 2500.0f, Threshold, true, true) == EPlayerLocomotionPose::Dash);
    TestTrue(TEXT("An air dash shows the dash"), FPlayerLocomotion::SelectPose(true, true, 2500.0f, Threshold, true, true) == EPlayerLocomotionPose::Dash);
    TestTrue(TEXT("An air dash with only a jump animation shows the jump"), FPlayerLocomotion::SelectPose(true, true, 2500.0f, Threshold, false, true) == EPlayerLocomotionPose::Jump);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
