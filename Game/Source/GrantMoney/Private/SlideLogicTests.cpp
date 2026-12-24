#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "PlayerMovementLogic.h"
#include "SlideLogic.h"

// The slide's rules with plain numbers: what changes its speed, and when it starts, ends and carries over.

namespace SlideLogicTest
{
    constexpr float Frame = 1.0f / 60.0f;

    // Slides for Seconds from Start and returns the velocity at the end.
    FVector Run(const FSlideSettings& Settings, FVector Velocity, const FVector& Normal, const FVector& Input, float Seconds)
    {
        for (float Elapsed = 0.0f; Elapsed < Seconds - UE_KINDA_SMALL_NUMBER; Elapsed += Frame)
        {
            Velocity = FSlideMath::ComputeVelocity(Settings, Velocity, Normal, Input, Frame);
        }
        return Velocity;
    }

    // The normal of ground that falls away toward +X at Degrees.
    FVector SlopeDownX(float Degrees)
    {
        const double Angle = FMath::DegreesToRadians(Degrees);
        return FVector(FMath::Sin(Angle), 0.0, FMath::Cos(Angle));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideTerrainTest,
    "GrantMoney.Movement.Slide.SlopesChangeTheSpeed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideTerrainTest::RunTest(const FString& Parameters)
{
    using namespace SlideLogicTest;
    const FSlideSettings Settings;
    const FVector Start(700.0, 0.0, 0.0);

    const double Flat = Run(Settings, Start, FVector::UpVector, FVector::ZeroVector, 1.0f).X;
    const double Down = Run(Settings, Start, SlopeDownX(20.0f), FVector::ZeroVector, 1.0f).X;
    const double Up = Run(Settings, Start, SlopeDownX(-20.0f), FVector::ZeroVector, 1.0f).X;

    TestTrue(TEXT("Flat ground: slows down, gradually"), Flat < 600.0 && Flat > 300.0);
    TestTrue(TEXT("Downhill: speeds up"), Down > 900.0);
    TestTrue(TEXT("Uphill: slows faster than on the flat"), Up < Flat - 200.0);
    TestTrue(TEXT("A faster entry goes further"), Run(Settings, Start * 2.0, FVector::UpVector, FVector::ZeroVector, 1.0f).X > Flat + 600.0);

    TestTrue(TEXT("A long slope stops at the limit"), Run(Settings, Start, SlopeDownX(30.0f), FVector::ZeroVector, 30.0f).Size() <= Settings.MaxSpeed + 0.1);
    TestTrue(TEXT("A fast slide wears down sooner than a slow one"),
        1800.0 - Run(Settings, FVector(1800.0, 0.0, 0.0), FVector::UpVector, FVector::ZeroVector, 1.0f).X > 1.5 * (700.0 - Flat));

    // The starting push.
    TestEqual(TEXT("A running start gets the whole push"), FSlideMath::ComputeStartSpeed(Settings, 600.0f, 600.0f), 600.0f + Settings.StartBoost);
    TestEqual(TEXT("A slow start gets it too"), FSlideMath::ComputeStartSpeed(Settings, 400.0f, 600.0f), 400.0f + Settings.StartBoost);
    TestEqual(TEXT("It does not stack on a fast one"), FSlideMath::ComputeStartSpeed(Settings, 2000.0f, 600.0f), 2000.0f);
    TestTrue(TEXT("Friction never reverses a slide"), Run(Settings, Start, FVector::UpVector, FVector::ZeroVector, 10.0f).Size() < 1.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideSteeringTest,
    "GrantMoney.Movement.Slide.SharpTurnsCostMoreThanGentleOnes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideSteeringTest::RunTest(const FString& Parameters)
{
    using namespace SlideLogicTest;
    const FSlideSettings Settings;
    const FVector Start(1000.0, 0.0, 0.0);

    const FVector None = Run(Settings, Start, FVector::UpVector, FVector::ZeroVector, 0.25f);
    const FVector Ahead = Run(Settings, Start, FVector::UpVector, FVector::ForwardVector, 0.25f);
    const FVector Gentle = Run(Settings, Start, FVector::UpVector, FVector(1.0, 0.4, 0.0), 0.25f);
    const FVector Sharp = Run(Settings, Start, FVector::UpVector, FVector(0.0, 1.0, 0.0), 0.25f);
    const FVector Back = Run(Settings, Start, FVector::UpVector, FVector(-1.0, 0.0, 0.0), 0.25f);

    TestEqual(TEXT("Pointing along the slide costs nothing"), Ahead.Size(), None.Size(), 0.1);
    TestTrue(TEXT("It steers toward the input"), Gentle.Y > 0.0 && Sharp.Y > Gentle.Y);
    TestTrue(TEXT("A sharp turn costs more than a gentle one"), Sharp.Size() < Gentle.Size() - 50.0);
    TestTrue(TEXT("Pulling straight back costs the most"), Back.Size() < Sharp.Size());
    TestTrue(TEXT("Turning is limited: no right angle in a quarter of a second"), Sharp.Rotation().Yaw < 45.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideStateRulesTest,
    "GrantMoney.Movement.Slide.StartsEndsAndCarriesThroughHops",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideStateRulesTest::RunTest(const FString& Parameters)
{
    const FSlideSettings Settings;
    constexpr float Dt = 0.02f;
    constexpr bool bHeld = true;
    constexpr bool bAllowed = true;
    constexpr bool bGround = true;

    FSlideState State;
    State.Advance(Settings, Dt, bHeld, bAllowed, bGround, 100.0f);
    TestFalse(TEXT("Too slow to start"), State.bSliding);
    State.Advance(Settings, Dt, bHeld, bAllowed, bGround, 600.0f);
    TestTrue(TEXT("Starts at running speed"), State.bSliding);

    // It runs out while the key stays down, and does not flicker back on as the player runs again.
    State.Advance(Settings, Dt, bHeld, bAllowed, bGround, 100.0f);
    TestFalse(TEXT("Out of speed"), State.bSliding);
    State.Advance(Settings, Dt, bHeld, bAllowed, bGround, 600.0f);
    TestFalse(TEXT("Needs a new press"), State.bSliding);
    State.Advance(Settings, Dt, !bHeld, bAllowed, bGround, 600.0f);
    State.Advance(Settings, Dt, bHeld, bAllowed, bGround, 600.0f);
    TestTrue(TEXT("Pressed again"), State.bSliding);

    // Jump out, land with the key held.
    State.Advance(Settings, Dt, bHeld, bAllowed, !bGround, 900.0f);
    TestTrue(TEXT("In the air it carries the speed"), !State.bSliding && State.bCarryingMomentum);
    State.Advance(Settings, Dt, bHeld, bAllowed, bGround, 900.0f);
    TestTrue(TEXT("Landing with the key held slides on"), State.bSliding);

    // Jump out, let go, and hop: the speed lasts through quick hops and is gone after a pause.
    State.Advance(Settings, Dt, !bHeld, bAllowed, !bGround, 900.0f);
    State.Advance(Settings, Dt, !bHeld, bAllowed, bGround, 900.0f);
    TestTrue(TEXT("Just landed: still carrying"), State.bCarryingMomentum);
    State.Advance(Settings, Dt, !bHeld, bAllowed, !bGround, 900.0f);
    TestTrue(TEXT("Next hop: still carrying"), State.bCarryingMomentum);
    State.Advance(Settings, Settings.LandingGraceSeconds + Dt, !bHeld, bAllowed, bGround, 900.0f);
    TestFalse(TEXT("Stayed on the ground: it is gone"), State.bCarryingMomentum);

    // Something else takes over the movement.
    State.Advance(Settings, Dt, bHeld, bAllowed, bGround, 900.0f);
    State.Advance(Settings, Dt, bHeld, !bAllowed, bGround, 900.0f);
    TestFalse(TEXT("Not while dashing or dead"), State.bSliding || State.bCarryingMomentum);

    // An ordinary jump never carries anything.
    FSlideState Plain;
    Plain.Advance(Settings, Dt, !bHeld, bAllowed, !bGround, 600.0f);
    Plain.Advance(Settings, Dt, !bHeld, bAllowed, bGround, 600.0f);
    TestFalse(TEXT("No slide, nothing carried"), Plain.bCarryingMomentum);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlidePoseTest,
    "GrantMoney.Movement.Slide.PoseNeverJogs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlidePoseTest::RunTest(const FString& Parameters)
{
    FPlayerLocomotionInput Input;
    Input.GroundSpeed = 900.0f;
    Input.bSliding = true;
    FPlayerAnimationSlots Slots;

    TestTrue(TEXT("Without a slide animation: the idle pose"), FPlayerLocomotion::SelectPose(Input, Slots) == EPlayerLocomotionPose::Idle);
    Slots.bSlide = true;
    TestTrue(TEXT("With one: the slide"), FPlayerLocomotion::SelectPose(Input, Slots) == EPlayerLocomotionPose::Slide);
    TestFalse(TEXT("It drops down once and holds"), FPlayerLocomotion::IsLoopingPose(EPlayerLocomotionPose::Slide));
    Input.bSliding = false;
    TestTrue(TEXT("Running still jogs"), FPlayerLocomotion::SelectPose(Input, Slots) == EPlayerLocomotionPose::Jog);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
