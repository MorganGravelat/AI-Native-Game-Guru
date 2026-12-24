#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DashComponent.h"
#include "GrantMoneyPlayerCharacter.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "SlideComponent.h"
#include "SlideProjectSettings.h"
#include "StarterWeaponComponent.h"
#include "Tests/EnemyRosterTestScene.h"

// The slide on the real player character, on a real floor, in a ticking test world.

namespace SlideTest
{
    constexpr float Frame = 1.0f / 60.0f;

    struct FSlideScene : RosterTest::FScene
    {
        AGrantMoneyPlayerCharacter* Player = nullptr;
        UCharacterMovementComponent* Movement = nullptr;

        bool Setup(FAutomationTestBase& Test, const FVector& Location)
        {
            if (!Create(Test))
            {
                return false;
            }

            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(Location), Params);
            if (!Test.TestNotNull(TEXT("Player spawned"), Player))
            {
                return false;
            }

            Movement = Player->GetCharacterMovement();
            Movement->bRunPhysicsWithNoController = true;
            Movement->SetMovementMode(MOVE_Falling);
            Player->GetStarterWeapon()->TargetRange = 0.0f;

            // The code's own numbers, whatever the project settings have been tuned to.
            Player->GetSlide()->SetSettingsOverride(FSlideSettings());
            return Test.TestTrue(TEXT("Standing on the ground"), TickUntil([this]() { return Movement->IsMovingOnGround(); }, 2.0f));
        }

        void TickFrames(int32 Count)
        {
            for (int32 Index = 0; Index < Count; ++Index)
            {
                WorldWrapper.TickTestWorld(Frame);
            }
        }

        bool TickUntil(TFunctionRef<bool()> Done, float Seconds)
        {
            for (float Elapsed = 0.0f; Elapsed < Seconds && !Done(); Elapsed += Frame)
            {
                WorldWrapper.TickTestWorld(Frame);
            }
            return Done();
        }

        double Speed() const { return Movement->Velocity.Size2D(); }

        // Gives the player speed along +X and starts sliding.
        void StartSlide(double StartSpeed)
        {
            Player->SetSlideRequested(true);
            Player->Tick(0.0f);
            Movement->Velocity = FVector(StartSpeed, 0.0, 0.0);
            TickFrames(1);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideKeepsSpeedTest,
    "GrantMoney.Movement.SlideComponent.GlidesOnTheFlatAndLetsGoCleanly",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideKeepsSpeedTest::RunTest(const FString& Parameters)
{
    SlideTest::FSlideScene Scene;
    if (!Scene.Setup(*this, FVector(300.0, 1500.0, 100.0)))
    {
        return false;
    }

    const float Acceleration = Scene.Movement->MaxAcceleration;
    const float BrakingFactor = Scene.Movement->BrakingFrictionFactor;
    const float Braking = Scene.Movement->BrakingDecelerationWalking;

    Scene.StartSlide(900.0);
    TestTrue(TEXT("Sliding"), Scene.Player->GetSlide()->IsSliding());
    Scene.TickFrames(29);
    TestTrue(FString::Printf(TEXT("Half a second later it has lost only a little (%.0f)"), Scene.Speed()), Scene.Speed() > 700.0 && Scene.Speed() < 850.0);

    // Let go: everything is back to normal and the speed goes quickly.
    Scene.Player->SetSlideRequested(false);
    Scene.TickFrames(20);
    TestFalse(TEXT("No longer sliding"), Scene.Player->GetSlide()->IsSliding());
    TestTrue(TEXT("Normal braking stops the player"), Scene.Speed() < 100.0);
    TestEqual(TEXT("Acceleration restored"), Scene.Movement->MaxAcceleration, Acceleration);
    TestEqual(TEXT("Braking friction restored"), Scene.Movement->BrakingFrictionFactor, BrakingFactor);
    TestEqual(TEXT("Braking restored"), Scene.Movement->BrakingDecelerationWalking, Braking);

    // A slide that runs out by itself also hands control back.
    Scene.StartSlide(320.0);
    TestTrue(TEXT("Runs out"), Scene.TickUntil([&Scene]() { return !Scene.Player->GetSlide()->IsSliding(); }, 6.0f));
    TestEqual(TEXT("The player can run again"), Scene.Movement->MaxAcceleration, Acceleration);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideJumpChainTest,
    "GrantMoney.Movement.SlideComponent.JumpsCarryTheSpeed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideJumpChainTest::RunTest(const FString& Parameters)
{
    SlideTest::FSlideScene Scene;
    if (!Scene.Setup(*this, FVector(-600.0, 1500.0, 100.0)))
    {
        return false;
    }

    Scene.StartSlide(1300.0);
    TestTrue(TEXT("Jumps out of the slide"), Scene.Player->RequestJump());
    TestTrue(TEXT("In the air"), Scene.TickUntil([&Scene]() { return Scene.Movement->IsFalling(); }, 0.2f));
    const double AtTakeOff = Scene.Speed();
    TestTrue(TEXT("Lands"), Scene.TickUntil([&Scene]() { return Scene.Movement->IsMovingOnGround(); }, 2.0f));
    TestTrue(FString::Printf(TEXT("The jump kept the speed (%.0f -> %.0f)"), AtTakeOff, Scene.Speed()), Scene.Speed() > AtTakeOff - 30.0);
    Scene.TickFrames(2);
    TestTrue(TEXT("Key still held: sliding again at once"), Scene.Player->GetSlide()->IsSliding());

    // A timed hop without the key: jump just before landing.
    Scene.Player->SetSlideRequested(false);
    TestTrue(TEXT("Jumps again"), Scene.Player->RequestJump());
    Scene.TickFrames(3);
    const double BeforeHop = Scene.Speed();
    TestTrue(TEXT("Coming down"), Scene.TickUntil([&Scene]() { return Scene.Movement->Velocity.Z < -700.0; }, 2.0f));
    Scene.Player->RequestJump();
    TestTrue(TEXT("Hops straight back up"), Scene.TickUntil([&Scene]() { return Scene.Movement->Velocity.Z > 100.0; }, 0.5f));
    TestTrue(FString::Printf(TEXT("The hop kept the speed (%.0f -> %.0f)"), BeforeHop, Scene.Speed()), Scene.Speed() > BeforeHop * 0.95);

    // Landing without jumping on or sliding: back to an ordinary stop.
    TestTrue(TEXT("Lands for good"), Scene.TickUntil([&Scene]() { return Scene.Movement->IsMovingOnGround(); }, 2.0f));
    Scene.TickFrames(40);
    TestTrue(TEXT("Stops"), Scene.Speed() < 100.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideDownhillTest,
    "GrantMoney.Movement.SlideComponent.GainsSpeedDownARealSlope",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideDownhillTest::RunTest(const FString& Parameters)
{
    SlideTest::FSlideScene Scene;
    if (!Scene.Setup(*this, FVector(300.0, 300.0, 100.0)))
    {
        return false;
    }

    // A long 20 degree slope falling toward +X, well above the floor.
    AActor* Slope = Scene.AddBox(FVector(-3000.0, 1000.0, -50.0), FVector(3000.0, 2000.0, 50.0));
    Slope->SetActorLocationAndRotation(FVector(1500.0, 1500.0, 2000.0), FRotator(-20.0, 0.0, 0.0));

    const double StartX = 0.0;
    const double SurfaceZ = 2000.0 + (1500.0 - StartX) * FMath::Tan(FMath::DegreesToRadians(20.0)) + 50.0 / FMath::Cos(FMath::DegreesToRadians(20.0));
    Scene.Player->SetActorLocation(FVector(StartX, 1500.0, SurfaceZ + 110.0), false, nullptr, ETeleportType::TeleportPhysics);
    Scene.Movement->Velocity = FVector::ZeroVector;
    Scene.Movement->SetMovementMode(MOVE_Falling);
    if (!TestTrue(TEXT("Standing on the slope"), Scene.TickUntil([&Scene]() { return Scene.Movement->IsMovingOnGround(); }, 1.0f)))
    {
        return false;
    }

    Scene.StartSlide(600.0);
    Scene.TickFrames(59);
    TestTrue(TEXT("Still on the slope, sliding"), Scene.Player->GetSlide()->IsSliding() && Scene.Player->GetActorLocation().Z > 1200.0);
    TestTrue(FString::Printf(TEXT("Faster than it started (%.0f)"), Scene.Speed()), Scene.Speed() > 800.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideInterruptedTest,
    "GrantMoney.Movement.SlideComponent.DashAndKnockbackTakeOver",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideInterruptedTest::RunTest(const FString& Parameters)
{
    SlideTest::FSlideScene Scene;
    if (!Scene.Setup(*this, FVector(300.0, 1500.0, 100.0)))
    {
        return false;
    }

    const float Acceleration = Scene.Movement->MaxAcceleration;
    Scene.StartSlide(900.0);
    TestTrue(TEXT("Dashes out of the slide"), Scene.Player->RequestDash());
    Scene.TickFrames(3);
    TestTrue(TEXT("Dashing, not sliding"), Scene.Player->GetDash()->IsDashing() && !Scene.Player->GetSlide()->IsSliding());
    TestTrue(TEXT("Back in the slide after the dash"), Scene.TickUntil([&Scene]() { return Scene.Player->GetSlide()->IsSliding(); }, 1.0f));

    Scene.Player->SetSlideRequested(false);
    TestTrue(TEXT("Thrown"), Scene.Player->ApplyKnockback(FVector(-1000.0, 0.0, 500.0), true));
    TestFalse(TEXT("The throw ends the slide"), Scene.Player->GetSlide()->IsSliding());
    TestEqual(TEXT("and gives normal movement back"), Scene.Movement->MaxAcceleration, Acceleration);
    Scene.TickFrames(2);
    TestTrue(TEXT("It flies the way it was thrown"), Scene.Movement->Velocity.X < -800.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideSpeedUpTest,
    "GrantMoney.Movement.SlideComponent.StartsWithAPushAndCarriesTheDash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideSpeedUpTest::RunTest(const FString& Parameters)
{
    const double DashSpeed = GetDefault<AGrantMoneyPlayerCharacter>()->GetDash()->GetDashSpeed();
    const FSlideSettings Settings;
    {
        SlideTest::FSlideScene Scene;
        if (!Scene.Setup(*this, FVector(0.0, 1500.0, 100.0)))
        {
            return false;
        }

        // From a run: faster than running, at once. Pressing again straight away does not push again.
        Scene.StartSlide(600.0);
        TestTrue(FString::Printf(TEXT("Faster than running on flat ground (%.0f)"), Scene.Speed()), Scene.Speed() > 900.0);
        Scene.Player->SetSlideRequested(false);
        Scene.TickFrames(20);
        Scene.StartSlide(600.0);
        TestTrue(FString::Printf(TEXT("No second push so soon (%.0f)"), Scene.Speed()), Scene.Player->GetSlide()->IsSliding() && Scene.Speed() < 610.0);
    }
    {
        // Key held through the dash.
        SlideTest::FSlideScene Scene;
        if (!Scene.Setup(*this, FVector(-600.0, 1500.0, 100.0)))
        {
            return false;
        }
        Scene.StartSlide(600.0);
        TestTrue(TEXT("Dashes"), Scene.Player->RequestDash());
        Scene.TickFrames(2);
        TestTrue(TEXT("The dash ends"), Scene.TickUntil([&Scene]() { return !Scene.Player->GetDash()->IsDashing(); }, 1.0f));
        Scene.TickFrames(2);
        TestTrue(FString::Printf(TEXT("The slide goes on with the dash's speed (%.0f)"), Scene.Speed()), Scene.Player->GetSlide()->IsSliding() && Scene.Speed() > DashSpeed * Settings.DashCarry - 60.0);
        Scene.TickFrames(60);
        TestTrue(FString::Printf(TEXT("and wears down over time (%.0f)"), Scene.Speed()), Scene.Speed() < DashSpeed * Settings.DashCarry - 250.0 && Scene.Speed() > 1000.0);
    }
    {
        // Key pressed just after the dash, and not at all.
        SlideTest::FSlideScene Scene;
        if (!Scene.Setup(*this, FVector(-600.0, 1500.0, 100.0)))
        {
            return false;
        }
        Scene.Movement->Velocity = FVector(600.0, 0.0, 0.0);
        TestTrue(TEXT("Dashes"), Scene.Player->RequestDash());
        Scene.TickFrames(2);
        TestTrue(TEXT("The dash ends"), Scene.TickUntil([&Scene]() { return !Scene.Player->GetDash()->IsDashing(); }, 1.0f));
        TestTrue(FString::Printf(TEXT("Without a slide it ends at running speed, as before (%.0f)"), Scene.Speed()), Scene.Speed() < 610.0);
        Scene.Player->SetSlideRequested(true);
        Scene.TickFrames(3);
        TestTrue(FString::Printf(TEXT("A slide right after still gets the speed (%.0f)"), Scene.Speed()), Scene.Speed() > DashSpeed * Settings.DashCarry - 80.0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideSettingsPageTest,
    "GrantMoney.Movement.SlideComponent.ReadsTheProjectSettings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideSettingsPageTest::RunTest(const FString& Parameters)
{
    // Changed and put back in memory only: nothing is saved.
    USlideProjectSettings* Project = GetMutableDefault<USlideProjectSettings>();
    const float Before = Project->Slide.MaxSpeed;
    const USlideComponent* Slide = NewObject<USlideComponent>();
    Project->Slide.MaxSpeed = 1234.0f;
    TestEqual(TEXT("A change on the settings page applies at once"), Slide->GetSettings().MaxSpeed, 1234.0f);
    Project->Slide.MaxSpeed = Before;
    TestEqual(TEXT("It is listed under Game"), Project->GetCategoryName(), FName(TEXT("Game")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSlideKeysTest,
    "GrantMoney.Movement.SlideComponent.HasItsOwnKeys",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSlideKeysTest::RunTest(const FString& Parameters)
{
    const AGrantMoneyPlayerCharacter* Defaults = GetDefault<AGrantMoneyPlayerCharacter>();
    UInputAction* JumpAction = NewObject<UInputAction>();
    UInputAction* DashAction = NewObject<UInputAction>();
    UInputAction* SlideAction = NewObject<UInputAction>();
    const UInputMappingContext* Context = AGrantMoneyPlayerCharacter::BuildAbilityMappingContext(nullptr, JumpAction, Defaults->GetJumpKeys(), DashAction, Defaults->GetDashKeys(), SlideAction, Defaults->GetSlideKeys());

    bool bControlSlides = false;
    TSet<FKey> Keys;
    for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
    {
        bControlSlides |= Mapping.Action == SlideAction && Mapping.Key == EKeys::LeftControl;
        Keys.Add(Mapping.Key);
    }
    TestTrue(TEXT("Left Ctrl slides"), bControlSlides);
    TestEqual(TEXT("No key does two things"), Keys.Num(), Context->GetMappings().Num());
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
