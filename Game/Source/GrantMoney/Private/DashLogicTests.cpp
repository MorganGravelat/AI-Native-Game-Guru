#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DashLogic.h"

// The dash rules with synthetic numbers: no world, no character.

namespace DashLogicTest
{
    FDashSettings TestSettings()
    {
        FDashSettings Settings;
        Settings.Distance = 400.0f;
        Settings.DurationSeconds = 0.2f;
        Settings.CooldownSeconds = 1.0f;
        Settings.MaxCharges = 1;
        Settings.MaxAirDashes = 1;
        Settings.bInvulnerable = true;
        Settings.InvulnerabilitySeconds = 0.3f;
        return Settings;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashLogicCycleTest,
    "GrantMoney.Movement.DashLogic.ReadyDashingCooldownReady",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashLogicCycleTest::RunTest(const FString& Parameters)
{
    const FDashSettings Settings = DashLogicTest::TestSettings();
    FDashState State;

    TestTrue(TEXT("Starts ready"), State.Phase == EDashPhase::Ready);
    TestEqual(TEXT("Starts with a full charge"), State.GetCharges(Settings), 1);
    TestEqual(TEXT("Ready fraction is 1"), State.GetReadyFraction(Settings), 1.0f);
    TestEqual(TEXT("No cooldown remaining"), State.GetCooldownRemaining(Settings), 0.0f);

    TestTrue(TEXT("The dash starts"), State.TryStart(Settings, false));
    TestTrue(TEXT("Dashing"), State.IsDashing());
    TestEqual(TEXT("The charge is spent"), State.GetCharges(Settings), 0);
    TestEqual(TEXT("Full-length dash"), State.ActiveDashDuration, 0.2f);
    TestFalse(TEXT("Cannot start a second dash mid-dash"), State.TryStart(Settings, false));

    TestTrue(TEXT("Halfway: nothing changes"), State.Advance(Settings, 0.1f) == EDashEvent::None);
    TestTrue(TEXT("Still dashing"), State.IsDashing());
    TestTrue(TEXT("The dash ends when its time is up"), State.Advance(Settings, 0.1f) == EDashEvent::DashEnded);
    TestTrue(TEXT("Cooling down"), State.Phase == EDashPhase::Cooldown);
    TestFalse(TEXT("Cannot dash during the cooldown"), State.CanStart(Settings, false));

    // The cooldown counts only once the dash is over.
    TestEqual(TEXT("The whole cooldown is still ahead"), State.GetCooldownRemaining(Settings), 1.0f);
    TestTrue(TEXT("Quarter of the cooldown"), State.Advance(Settings, 0.25f) == EDashEvent::None);
    TestEqual(TEXT("Ready fraction follows the cooldown"), State.GetReadyFraction(Settings), 0.25f);
    TestEqual(TEXT("Remaining follows too"), State.GetCooldownRemaining(Settings), 0.75f);
    TestTrue(TEXT("The charge comes back"), State.Advance(Settings, 0.75f) == EDashEvent::ChargeRestored);
    TestTrue(TEXT("Ready again"), State.Phase == EDashPhase::Ready);
    TestTrue(TEXT("Can dash again"), State.CanStart(Settings, false));

    // Nothing more happens while full.
    TestTrue(TEXT("Idle while full"), State.Advance(Settings, 5.0f) == EDashEvent::None);
    TestEqual(TEXT("Never more than the maximum"), State.GetCharges(Settings), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashLogicChargesTest,
    "GrantMoney.Movement.DashLogic.StoredChargesRechargeOneAtATime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashLogicChargesTest::RunTest(const FString& Parameters)
{
    FDashSettings Settings = DashLogicTest::TestSettings();
    Settings.MaxCharges = 2;
    FDashState State;

    TestEqual(TEXT("Two charges stored"), State.GetCharges(Settings), 2);
    TestTrue(TEXT("First dash"), State.TryStart(Settings, false));
    TestTrue(TEXT("First dash ends straight back to Ready: a charge is left"), State.Advance(Settings, 0.2f) == EDashEvent::DashEnded && State.Phase == EDashPhase::Ready);
    TestEqual(TEXT("With several charges the bar stays full while one is stored"), State.GetReadyFraction(Settings), 1.0f);

    TestTrue(TEXT("Second dash, no cooldown needed"), State.TryStart(Settings, false));
    TestTrue(TEXT("Second dash ends into the cooldown"), State.Advance(Settings, 0.2f) == EDashEvent::DashEnded && State.Phase == EDashPhase::Cooldown);
    TestEqual(TEXT("Empty"), State.GetCharges(Settings), 0);

    TestTrue(TEXT("One charge back after one cooldown"), State.Advance(Settings, 1.0f) == EDashEvent::ChargeRestored);
    TestEqual(TEXT("One charge"), State.GetCharges(Settings), 1);
    TestTrue(TEXT("Ready with one"), State.Phase == EDashPhase::Ready);
    TestTrue(TEXT("Second charge after another cooldown"), State.Advance(Settings, 1.0f) == EDashEvent::ChargeRestored);
    TestEqual(TEXT("Full"), State.GetCharges(Settings), 2);

    // Lowering MaxCharges later never leaves more charges than the new maximum.
    Settings.MaxCharges = 1;
    TestEqual(TEXT("Clamped to the new maximum"), State.GetCharges(Settings), 1);

    // A zero cooldown gives the charge back on the next update.
    Settings.CooldownSeconds = 0.0f;
    TestTrue(TEXT("Dash with no cooldown"), State.TryStart(Settings, false));
    State.Advance(Settings, 0.2f);
    TestTrue(TEXT("Back at once"), State.Advance(Settings, 0.0f) == EDashEvent::ChargeRestored);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashLogicAirDashTest,
    "GrantMoney.Movement.DashLogic.AirDashLimitResetsOnLanding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashLogicAirDashTest::RunTest(const FString& Parameters)
{
    FDashSettings Settings = DashLogicTest::TestSettings();
    Settings.CooldownSeconds = 0.0f;
    FDashState State;

    TestTrue(TEXT("One air dash is allowed"), State.TryStart(Settings, true));
    State.Advance(Settings, 0.2f);
    State.Advance(Settings, 0.0f);
    TestTrue(TEXT("The charge is back"), State.GetCharges(Settings) == 1);
    TestFalse(TEXT("A second air dash is refused while still airborne"), State.TryStart(Settings, true));
    TestTrue(TEXT("The same state could dash on the ground"), State.CanStart(Settings, false));

    State.NotifyGrounded();
    TestTrue(TEXT("After landing the air dash is back"), State.TryStart(Settings, true));
    State.Advance(Settings, 0.2f);
    State.Advance(Settings, 0.0f);

    // Ground dashes never use the air allowance.
    State.NotifyGrounded();
    TestTrue(TEXT("Ground dash"), State.TryStart(Settings, false));
    State.Advance(Settings, 0.2f);
    State.Advance(Settings, 0.0f);
    TestTrue(TEXT("The air dash is still available after a ground dash"), State.CanStart(Settings, true));

    Settings.MaxAirDashes = 0;
    TestFalse(TEXT("0 turns air dashing off"), State.CanStart(Settings, true));
    TestTrue(TEXT("Ground dashing is unaffected"), State.CanStart(Settings, false));

    Settings.MaxAirDashes = -1;
    State.AirDashesUsed = 50;
    TestTrue(TEXT("Negative means unlimited"), State.CanStart(Settings, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashLogicInvulnerabilityTest,
    "GrantMoney.Movement.DashLogic.InvulnerabilityWindowAndInterrupt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashLogicInvulnerabilityTest::RunTest(const FString& Parameters)
{
    FDashSettings Settings = DashLogicTest::TestSettings();
    FDashState State;

    TestFalse(TEXT("Not immune before dashing"), State.IsInvulnerable());
    State.TryStart(Settings, false);
    TestTrue(TEXT("Immune from the first moment"), State.IsInvulnerable());

    // The window (0.3 s) outlasts the dash (0.2 s).
    State.Advance(Settings, 0.2f);
    TestFalse(TEXT("The dash is over"), State.IsDashing());
    TestTrue(TEXT("Still immune just after it"), State.IsInvulnerable());
    State.Advance(Settings, 0.11f);
    TestFalse(TEXT("Immunity ends on its own timer"), State.IsInvulnerable());

    // Switched off: no immunity at all.
    State.Reset();
    Settings.bInvulnerable = false;
    State.TryStart(Settings, false);
    TestFalse(TEXT("No immunity when the option is off"), State.IsInvulnerable());

    // Interrupting ends the dash and the immunity, and the charge stays spent.
    State.Reset();
    Settings.bInvulnerable = true;
    State.TryStart(Settings, false);
    TestTrue(TEXT("Interrupt ends a dash in progress"), State.Interrupt(Settings));
    TestFalse(TEXT("Not dashing"), State.IsDashing());
    TestFalse(TEXT("Not immune"), State.IsInvulnerable());
    TestTrue(TEXT("Cooling down"), State.Phase == EDashPhase::Cooldown);
    TestFalse(TEXT("Nothing to interrupt the second time"), State.Interrupt(Settings));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashLogicLimitsAndMathTest,
    "GrantMoney.Movement.DashLogic.DurationLimitAndMath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashLogicLimitsAndMathTest::RunTest(const FString& Parameters)
{
    const FDashSettings Settings = DashLogicTest::TestSettings();
    FDashState State;

    // No room at all: the dash is refused and nothing is spent.
    TestFalse(TEXT("A zero limit refuses the dash"), State.TryStart(Settings, false, 0.0f));
    TestEqual(TEXT("The charge is kept"), State.GetCharges(Settings), 1);

    // Some room: a shorter dash.
    TestTrue(TEXT("A limited dash starts"), State.TryStart(Settings, false, 0.05f));
    TestEqual(TEXT("It lasts only as long as the limit"), State.ActiveDashDuration, 0.05f);
    TestTrue(TEXT("And ends on the limit"), State.Advance(Settings, 0.05f) == EDashEvent::DashEnded);

    // A limit longer than the dash changes nothing.
    State.Reset();
    State.TryStart(Settings, false, 10.0f);
    TestEqual(TEXT("Never longer than the dash itself"), State.ActiveDashDuration, 0.2f);

    // Broken settings never start a dash.
    FDashSettings Broken = Settings;
    Broken.Distance = 0.0f;
    State.Reset();
    TestFalse(TEXT("No distance, no dash"), State.TryStart(Broken, false));

    TestEqual(TEXT("Speed is distance over time"), FDashMath::ComputeSpeed(450.0f, 0.18f), 2500.0f, 0.01f);
    TestEqual(TEXT("No duration, no speed"), FDashMath::ComputeSpeed(450.0f, 0.0f), 0.0f);

    const FVector Facing(0.0, 1.0, 0.0);
    TestTrue(TEXT("Input wins over facing"), FDashMath::ResolveDirection(FVector(2.0, 0.0, 0.0), Facing).Equals(FVector(1.0, 0.0, 0.0)));
    TestTrue(TEXT("No input: facing"), FDashMath::ResolveDirection(FVector::ZeroVector, Facing).Equals(Facing));
    TestTrue(TEXT("Vertical input is flattened away, so facing is used"), FDashMath::ResolveDirection(FVector(0.0, 0.0, 1.0), Facing).Equals(Facing));
    TestTrue(TEXT("The result is flat and unit length"), FDashMath::ResolveDirection(FVector(3.0, 4.0, 9.0), Facing).Equals(FVector(0.6, 0.8, 0.0)));

    TestEqual(TEXT("A cooldown above the floor is kept"), FDashMath::ClampCooldown(1.2f, 0.25f), 1.2f);
    TestEqual(TEXT("The floor holds"), FDashMath::ClampCooldown(0.05f, 0.25f), 0.25f);
    TestEqual(TEXT("Never negative"), FDashMath::ClampCooldown(-1.0f, -1.0f), 0.0f);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
