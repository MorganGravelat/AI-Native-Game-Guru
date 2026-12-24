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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerLocomotionFullStatesTest,
    "GrantMoney.Movement.Locomotion.EveryStateHasItsPoseAndItsPriority",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerLocomotionFullStatesTest::RunTest(const FString& Parameters)
{
    // Every slot filled (SCRUM-X7).
    FPlayerAnimationSlots All;
    All.bJog = All.bJump = All.bFall = All.bLand = All.bDash = All.bHurt = All.bDeath = true;

    FPlayerLocomotionInput Standing;
    TestTrue(TEXT("Standing still: idle"), FPlayerLocomotion::SelectPose(Standing, All) == EPlayerLocomotionPose::Idle);

    FPlayerLocomotionInput Running = Standing;
    Running.GroundSpeed = 400.0f;
    TestTrue(TEXT("Moving on the ground: jog"), FPlayerLocomotion::SelectPose(Running, All) == EPlayerLocomotionPose::Jog);

    FPlayerLocomotionInput Rising = Running;
    Rising.bOnGround = false;
    Rising.VerticalSpeed = 600.0f;
    TestTrue(TEXT("In the air going up: jump"), FPlayerLocomotion::SelectPose(Rising, All) == EPlayerLocomotionPose::Jump);

    FPlayerLocomotionInput Apex = Rising;
    Apex.VerticalSpeed = 0.0f;
    TestTrue(TEXT("At the very top it is still the jump"), FPlayerLocomotion::SelectPose(Apex, All) == EPlayerLocomotionPose::Jump);

    FPlayerLocomotionInput Falling = Rising;
    Falling.VerticalSpeed = -600.0f;
    TestTrue(TEXT("In the air going down: fall"), FPlayerLocomotion::SelectPose(Falling, All) == EPlayerLocomotionPose::Fall);

    FPlayerLocomotionInput Landing = Running;
    Landing.bLanding = true;
    TestTrue(TEXT("Just touched down: land, even while moving"), FPlayerLocomotion::SelectPose(Landing, All) == EPlayerLocomotionPose::Land);

    FPlayerLocomotionInput Hurt = Running;
    Hurt.bHurt = true;
    TestTrue(TEXT("Just hit: hurt"), FPlayerLocomotion::SelectPose(Hurt, All) == EPlayerLocomotionPose::Hurt);

    FPlayerLocomotionInput Dashing = Running;
    Dashing.bDashing = true;
    Dashing.GroundSpeed = 2500.0f;
    TestTrue(TEXT("Dashing: dash"), FPlayerLocomotion::SelectPose(Dashing, All) == EPlayerLocomotionPose::Dash);

    FPlayerLocomotionInput Dead = Standing;
    Dead.bDead = true;
    TestTrue(TEXT("Dead: death"), FPlayerLocomotion::SelectPose(Dead, All) == EPlayerLocomotionPose::Death);

    // Priorities when several things are true at once.
    FPlayerLocomotionInput Everything = Falling;
    Everything.bDashing = true;
    Everything.bHurt = true;
    Everything.bLanding = true;
    Everything.bDead = true;
    TestTrue(TEXT("Death beats everything"), FPlayerLocomotion::SelectPose(Everything, All) == EPlayerLocomotionPose::Death);
    Everything.bDead = false;
    TestTrue(TEXT("then the dash (an air dash shows the dash)"), FPlayerLocomotion::SelectPose(Everything, All) == EPlayerLocomotionPose::Dash);
    Everything.bDashing = false;
    TestTrue(TEXT("then the air pose (a hit in mid-air does not hide the fall)"), FPlayerLocomotion::SelectPose(Everything, All) == EPlayerLocomotionPose::Fall);
    Everything.bOnGround = true;
    TestTrue(TEXT("then hurt, on the ground"), FPlayerLocomotion::SelectPose(Everything, All) == EPlayerLocomotionPose::Hurt);
    Everything.bHurt = false;
    TestTrue(TEXT("then the landing"), FPlayerLocomotion::SelectPose(Everything, All) == EPlayerLocomotionPose::Land);
    Everything.bLanding = false;
    TestTrue(TEXT("then jog"), FPlayerLocomotion::SelectPose(Everything, All) == EPlayerLocomotionPose::Jog);

    // A landing flag while still in the air (it is set on touchdown, but be safe) never shows the landing.
    FPlayerLocomotionInput AirLanding = Falling;
    AirLanding.bLanding = true;
    TestTrue(TEXT("Landing only shows on the ground"), FPlayerLocomotion::SelectPose(AirLanding, All) == EPlayerLocomotionPose::Fall);

    // Which poses repeat.
    TestTrue(TEXT("Idle loops"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Idle));
    TestTrue(TEXT("Jog loops"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Jog));
    TestTrue(TEXT("Fall loops"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Fall));
    TestFalse(TEXT("Jump plays once"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Jump));
    TestFalse(TEXT("Land plays once"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Land));
    TestFalse(TEXT("Dash plays once"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Dash));
    TestFalse(TEXT("Hurt plays once"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Hurt));
    TestFalse(TEXT("Death plays once"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Death));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerLocomotionFallbackTest,
    "GrantMoney.Movement.Locomotion.EmptySlotsFallBackGracefully",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerLocomotionFallbackTest::RunTest(const FString& Parameters)
{
    FPlayerLocomotionInput Running;
    Running.GroundSpeed = 400.0f;

    FPlayerLocomotionInput Rising = Running;
    Rising.bOnGround = false;
    Rising.VerticalSpeed = 500.0f;

    FPlayerLocomotionInput Falling = Rising;
    Falling.VerticalSpeed = -500.0f;

    // Only idle and jog (the Module 3 character): everything is idle or jog, as it always was.
    const FPlayerAnimationSlots IdleJog;
    FPlayerLocomotionInput Busy = Falling;
    Busy.bDashing = true;
    Busy.bHurt = true;
    Busy.bDead = true;
    TestTrue(TEXT("No extra slots, moving: jog whatever else is happening"), FPlayerLocomotion::SelectPose(Busy, IdleJog) == EPlayerLocomotionPose::Jog);
    Busy.GroundSpeed = 0.0f;
    TestTrue(TEXT("No extra slots, not moving: idle"), FPlayerLocomotion::SelectPose(Busy, IdleJog) == EPlayerLocomotionPose::Idle);

    // One air animation covers the whole jump, whichever slot it is in.
    FPlayerAnimationSlots JumpOnly;
    JumpOnly.bJump = true;
    TestTrue(TEXT("Jump only, rising: jump"), FPlayerLocomotion::SelectPose(Rising, JumpOnly) == EPlayerLocomotionPose::Jump);
    TestTrue(TEXT("Jump only, falling: still the jump (SCRUM-X1 behaviour)"), FPlayerLocomotion::SelectPose(Falling, JumpOnly) == EPlayerLocomotionPose::Jump);

    FPlayerAnimationSlots FallOnly;
    FallOnly.bFall = true;
    TestTrue(TEXT("Fall only, falling: fall"), FPlayerLocomotion::SelectPose(Falling, FallOnly) == EPlayerLocomotionPose::Fall);
    TestTrue(TEXT("Fall only, rising: the fall stands in"), FPlayerLocomotion::SelectPose(Rising, FallOnly) == EPlayerLocomotionPose::Fall);

    // No jog animation: idle is the last resort.
    FPlayerAnimationSlots NoJog;
    NoJog.bJog = false;
    TestTrue(TEXT("No jog animation: idle while moving"), FPlayerLocomotion::SelectPose(Running, NoJog) == EPlayerLocomotionPose::Idle);

    // Each missing slot on its own falls through to the ground logic.
    FPlayerLocomotionInput Landing = Running;
    Landing.bLanding = true;
    TestTrue(TEXT("No land animation: jog"), FPlayerLocomotion::SelectPose(Landing, IdleJog) == EPlayerLocomotionPose::Jog);

    FPlayerLocomotionInput Dead;
    Dead.bDead = true;
    TestTrue(TEXT("No death animation: idle"), FPlayerLocomotion::SelectPose(Dead, IdleJog) == EPlayerLocomotionPose::Idle);

    // A dead player is never shown flinching.
    FPlayerAnimationSlots HurtOnly;
    HurtOnly.bHurt = true;
    Dead.bHurt = true;
    TestTrue(TEXT("Dead and hurt with no death animation: idle, not hurt"), FPlayerLocomotion::SelectPose(Dead, HurtOnly) == EPlayerLocomotionPose::Idle);

    // The SCRUM-X1 form gives the same answers as the full one.
    TestTrue(TEXT("Old form, airborne with a jump animation"), FPlayerLocomotion::SelectPose(false, true, 0.0f, 5.0f, false, true) == EPlayerLocomotionPose::Jump);
    TestTrue(TEXT("Old form, dashing with a dash animation"), FPlayerLocomotion::SelectPose(true, false, 2500.0f, 5.0f, true, false) == EPlayerLocomotionPose::Dash);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerFallAndLandRulesTest,
    "GrantMoney.Movement.PlayerLocomotion.LongFallsAndLandingsShowOnlyWhenTheyFit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerFallAndLandRulesTest::RunTest(const FString& Parameters)
{
    FPlayerAnimationSlots Slots;
    Slots.bJump = Slots.bFall = Slots.bLand = true;
    FPlayerLocomotionInput Air;
    Air.bOnGround = false;
    Air.FallPoseMinSpeed = 1000.0f;

    Air.VerticalSpeed = 500.0f;
    TestTrue(TEXT("Going up: jump"), FPlayerLocomotion::SelectPose(Air, Slots) == EPlayerLocomotionPose::Jump);
    Air.VerticalSpeed = -880.0f;
    TestTrue(TEXT("Coming down from a normal jump: still jump"), FPlayerLocomotion::SelectPose(Air, Slots) == EPlayerLocomotionPose::Jump);
    Air.VerticalSpeed = -1100.0f;
    TestTrue(TEXT("A long drop: fall"), FPlayerLocomotion::SelectPose(Air, Slots) == EPlayerLocomotionPose::Fall);
    Slots.bJump = false;
    Air.VerticalSpeed = -500.0f;
    TestTrue(TEXT("Without a jump animation fall stands in"), FPlayerLocomotion::SelectPose(Air, Slots) == EPlayerLocomotionPose::Fall);

    FPlayerLandingSettings Landing;
    Landing.LandSeconds = 0.55f;
    TestTrue(TEXT("Untouched settings: every landing, all of it"), Landing.IsShown(0.5f, 10.0f, true));
    Landing.MovingLandSeconds = 0.18f;
    Landing.MinFallSpeed = 500.0f;
    TestTrue(TEXT("Standing: the whole landing"), Landing.IsShown(0.5f, 885.0f, false));
    TestTrue(TEXT("Moving: a short dip"), Landing.IsShown(0.1f, 885.0f, true) && !Landing.IsShown(0.2f, 885.0f, true));
    TestFalse(TEXT("A small step: nothing"), Landing.IsShown(0.0f, 300.0f, false));
    TestFalse(TEXT("Over when it is over"), Landing.IsShown(0.55f, 2000.0f, false));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
