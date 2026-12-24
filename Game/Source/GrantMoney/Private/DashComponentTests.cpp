#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DashComponent.h"
#include "Engine/World.h"
#include "EnemySpawnPlacement.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HealthComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "PlayerMovementLogic.h"
#include "RunController.h"
#include "StarterWeaponComponent.h"
#include "StatsComponent.h"
#include "Tests/AutomationCommon.h"

// The dash and the jump on a real player character in a ticking test world. The world is empty (no floor,
// no controller), so the movement component is told to simulate without a controller. What a dash or jump
// looks and feels like is checked in the Editor; these check the numbers.

namespace DashTest
{
    constexpr float Step = 1.0f / 60.0f;

    // A 20 x 20 block of playable cells at 100 cm per cell: playable X and Y from -50 to 1950.
    struct FSquareMap
    {
        static constexpr int32 Size = 20;
        uint16 Ground[FGrantMoneyMapData::MapSize][FGrantMoneyMapData::MaxMapSize] = {};
        uint8 Valid[FGrantMoneyMapData::MapSize][FGrantMoneyMapData::MaxMapSize] = {};
        FSpawnArena Arena;

        FSquareMap()
        {
            for (int32 X = 0; X < Size; ++X)
            {
                for (int32 Y = 0; Y < Size; ++Y)
                {
                    Ground[X][Y] = 1;
                    Valid[X][Y] = 1;
                }
            }

            Arena.Map.Ground = Ground;
            Arena.Map.Valid = Valid;
            Arena.Map.Width = Size;
            Arena.Map.Height = Size;
            Arena.CellSize = 100.0f;
        }
    };

    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        AGrantMoneyPlayerCharacter* Player = nullptr;
        UDashComponent* Dash = nullptr;
        UCharacterMovementComponent* Movement = nullptr;

        bool Create(FAutomationTestBase& Test)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(FVector(1000.0, 1000.0, 500.0)), Params);
            if (!Test.TestNotNull(TEXT("Player spawned"), Player) || !Test.TestNotNull(TEXT("Player has a dash"), Player->GetDash()))
            {
                return false;
            }

            Dash = Player->GetDash();
            Movement = Player->GetCharacterMovement();

            // No controller in a test world, so the movement component must be told to simulate anyway and
            // given its starting mode by hand. There is no floor: the character is falling from the start.
            Movement->bRunPhysicsWithNoController = true;
            Movement->SetDefaultMovementMode();
            Player->GetStarterWeapon()->TargetRange = 0.0f;
            return true;
        }

        void Tick(float Seconds)
        {
            for (float Elapsed = 0.0f; Elapsed < Seconds - UE_KINDA_SMALL_NUMBER; Elapsed += Step)
            {
                WorldWrapper.TickTestWorld(Step);
            }
        }

        // Ticks until the dash in progress is over (or a second has passed).
        void FinishDash()
        {
            for (int32 Frame = 0; Frame < 60 && Dash->IsDashing(); ++Frame)
            {
                WorldWrapper.TickTestWorld(Step);
            }
        }

        void SetPaused(bool bPaused) const
        {
            World()->GetWorldSettings()->SetPauserPlayerState(bPaused ? World()->SpawnActor<APlayerState>() : nullptr);
        }

        UWorld* World() const { return WorldWrapper.GetTestWorld(); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashComponentTravelTest,
    "GrantMoney.Movement.DashComponent.TravelsItsDistanceThenCoolsDown",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashComponentTravelTest::RunTest(const FString& Parameters)
{
    DashTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // Let it start falling (there is no floor), so this is an air dash.
    Scene.Tick(0.1f);
    TestTrue(TEXT("Falling"), Scene.Movement->IsFalling());
    TestTrue(TEXT("Ready"), Scene.Dash->CanDash());
    TestEqual(TEXT("HUD fraction is full"), Scene.Dash->GetReadyFraction(), 1.0f);

    const FVector Start = Scene.Player->GetActorLocation();
    TestTrue(TEXT("The dash starts"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    TestTrue(TEXT("Dashing"), Scene.Dash->IsDashing());
    TestFalse(TEXT("No second dash while dashing"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));

    int32 Frames = 0;
    while (Scene.Dash->IsDashing() && Frames < 120)
    {
        Scene.WorldWrapper.TickTestWorld(DashTest::Step);
        ++Frames;
    }

    const FVector Moved = Scene.Player->GetActorLocation() - Start;
    TestTrue(TEXT("The dash ended on its own"), !Scene.Dash->IsDashing() && Frames < 120);
    TestEqual(TEXT("It lasted about its duration"), Frames * DashTest::Step, Scene.Dash->DashDurationSeconds, 2.0f * DashTest::Step);
    TestEqual(TEXT("It travelled its distance"), static_cast<float>(Moved.X), Scene.Dash->DashDistance, 15.0f);
    TestEqual(TEXT("In a straight line"), static_cast<float>(Moved.Y), 0.0f, 1.0f);
    TestEqual(TEXT("And flat: gravity waits for the dash to end"), static_cast<float>(Moved.Z), 0.0f, 12.0f);
    TestTrue(TEXT("It leaves the dash no faster than top speed"), Scene.Movement->Velocity.Size2D() <= Scene.Movement->GetMaxSpeed() + 1.0f);

    // Cooldown, then the charge is back. Still airborne, so the one air dash stays used.
    TestTrue(TEXT("Cooling down"), Scene.Dash->GetPhase() == EDashPhase::Cooldown);
    TestTrue(TEXT("HUD fraction dropped"), Scene.Dash->GetReadyFraction() < 0.2f);
    Scene.Tick(Scene.Dash->GetEffectiveCooldownSeconds() + 0.1f);
    TestEqual(TEXT("The charge is back"), Scene.Dash->GetCharges(), 1);
    TestTrue(TEXT("Ready"), Scene.Dash->GetPhase() == EDashPhase::Ready);
    TestFalse(TEXT("But only one air dash per airtime"), Scene.Dash->CanDash());

    // No input: the dash follows the facing direction.
    Scene.Dash->ResetDash();
    Scene.Player->SetActorRotation(FRotator(0.0, 90.0, 0.0));
    TestTrue(TEXT("A dash with no input starts"), Scene.Dash->RequestDash(FVector::ZeroVector));
    TestTrue(TEXT("Along the facing direction"), Scene.Dash->GetDashDirection().Equals(FVector(0.0, 1.0, 0.0), 0.001));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashComponentInvulnerabilityTest,
    "GrantMoney.Movement.DashComponent.InvulnerabilityFollowsTheDash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashComponentInvulnerabilityTest::RunTest(const FString& Parameters)
{
    DashTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    UHealthComponent* Health = Scene.Player->GetHealth();
    const float FullHealth = Health->GetHealth();

    TestTrue(TEXT("Dash"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    TestTrue(TEXT("Immune while dashing"), Health->IsInvulnerable() && Scene.Dash->IsDashInvulnerable());
    TestEqual(TEXT("Damage is ignored"), Health->ApplyDamage(25.0f), 0.0f);
    TestEqual(TEXT("Health untouched"), Health->GetHealth(), FullHealth);

    Scene.Tick(Scene.Dash->InvulnerabilitySeconds + 0.1f);
    TestFalse(TEXT("The immunity ends"), Health->IsInvulnerable());
    TestEqual(TEXT("Damage lands again"), Health->ApplyDamage(25.0f), 25.0f);

    // Another system's immunity is not cancelled by the dash ending.
    Health->AddInvulnerability(TEXT("Other"));
    Scene.Dash->ResetDash();
    Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0));
    Scene.Tick(Scene.Dash->InvulnerabilitySeconds + 0.1f);
    TestTrue(TEXT("The other source still protects"), Health->IsInvulnerable());
    Health->RemoveInvulnerability(TEXT("Other"));
    TestFalse(TEXT("Until it is removed too"), Health->IsInvulnerable());

    // Option off.
    Scene.Dash->bInvulnerableWhileDashing = false;
    Scene.Dash->ResetDash();
    TestTrue(TEXT("Dash without immunity"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    TestFalse(TEXT("Not immune"), Health->IsInvulnerable());
    TestEqual(TEXT("Damage lands mid-dash"), Health->ApplyDamage(10.0f), 10.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashComponentCooldownStatTest,
    "GrantMoney.Movement.DashComponent.CooldownUsesTheDashCooldownStat",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashComponentCooldownStatTest::RunTest(const FString& Parameters)
{
    DashTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    UStatsComponent* Stats = Scene.Player->GetStats();
    Scene.Dash->CooldownSeconds = 2.0f;
    Scene.Dash->MinCooldownSeconds = 0.25f;
    TestEqual(TEXT("No modifiers: the base cooldown"), Scene.Dash->GetEffectiveCooldownSeconds(), 2.0f);

    // One Quick Step pick.
    Stats->AddModifier(EGrantMoneyStat::DashCooldown, EGrantMoneyStatModifierOp::Multiplicative, -0.15f);
    TestEqual(TEXT("15% shorter"), Scene.Dash->GetEffectiveCooldownSeconds(), 1.7f, 0.001f);

    // Far more reduction than any stack allows: the floor holds.
    const FGrantMoneyStatModifierHandle Huge = Stats->AddModifier(EGrantMoneyStat::DashCooldown, EGrantMoneyStatModifierOp::Multiplicative, -5.0f);
    TestEqual(TEXT("Never below the minimum"), Scene.Dash->GetEffectiveCooldownSeconds(), 0.25f);
    Stats->RemoveModifier(Huge);

    // A base below the floor is a deliberate choice: it is kept as it is, and becomes the floor itself.
    Scene.Dash->CooldownSeconds = 0.1f;
    TestEqual(TEXT("A tiny base cooldown is not raised to the floor"), Scene.Dash->GetEffectiveCooldownSeconds(), 0.1f, 0.001f);

    // The settings the state machine runs on carry the effective number.
    Scene.Dash->CooldownSeconds = 2.0f;
    TestEqual(TEXT("Settings use the effective cooldown"), Scene.Dash->MakeSettings().CooldownSeconds, 1.7f, 0.001f);
    TestEqual(TEXT("Speed is distance over duration"), Scene.Dash->GetDashSpeed(), Scene.Dash->DashDistance / Scene.Dash->DashDurationSeconds, 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashComponentArenaTest,
    "GrantMoney.Movement.DashComponent.StaysInsideThePlayableArea",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashComponentArenaTest::RunTest(const FString& Parameters)
{
    DashTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const DashTest::FSquareMap Map;
    Scene.Dash->SetArenaOverride(Map.Arena);
    Scene.Dash->MaxAirDashes = -1;
    Scene.Dash->CooldownSeconds = 0.0f;

    // 150 cm from the east edge (playable up to X = 1950): the dash is cut short there.
    Scene.Player->SetActorLocation(FVector(1800.0, 1000.0, 500.0));
    TestTrue(TEXT("A dash toward the edge still starts"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    Scene.FinishDash();
    TestTrue(TEXT("A shortened dash ends at a standstill"), Scene.Movement->Velocity.Size2D() < 1.0);

    // And it does not drift over the edge afterwards.
    Scene.Tick(0.4f);
    const double EndX = Scene.Player->GetActorLocation().X;
    TestTrue(TEXT("It moved toward the edge"), EndX > 1850.0);
    TestTrue(TEXT("It stopped on the map"), EndX <= 1950.0 + 1.0);
    TestTrue(TEXT("The end point is playable"), Map.Arena.IsLocationPlayable(Scene.Player->GetActorLocation()));

    // Right at the edge: no room, so no dash and no charge spent.
    Scene.Player->SetActorLocation(FVector(1940.0, 1000.0, 500.0));
    TestFalse(TEXT("No room: the dash is refused"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    TestEqual(TEXT("The charge is kept"), Scene.Dash->GetCharges(), 1);

    // Away from the edge: the full distance.
    const double BeforeX = Scene.Player->GetActorLocation().X;
    TestTrue(TEXT("A dash back into the map starts"), Scene.Dash->RequestDash(FVector(-1.0, 0.0, 0.0)));
    Scene.FinishDash();
    TestEqual(TEXT("Full distance away from the edge"), static_cast<float>(BeforeX - Scene.Player->GetActorLocation().X), Scene.Dash->DashDistance, 15.0f);

    // One more frame so the (zero) cooldown hands the charge back.
    Scene.Tick(0.05f);

    // Already off the map: not trapped, the dash is allowed.
    Scene.Player->SetActorLocation(FVector(2500.0, 1000.0, 500.0));
    TestTrue(TEXT("A dasher outside the map can still dash"), Scene.Dash->RequestDash(FVector(-1.0, 0.0, 0.0)));
    Scene.Tick(0.4f);

    // Option off: the map is ignored.
    Scene.Dash->bKeepInsidePlayableArea = false;
    Scene.Player->SetActorLocation(FVector(1940.0, 1000.0, 500.0));
    TestTrue(TEXT("With the option off the edge does not matter"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDashComponentBlockedTest,
    "GrantMoney.Movement.DashComponent.BlockedWhilePausedDeadOrRunOver",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashComponentBlockedTest::RunTest(const FString& Parameters)
{
    {
        DashTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        TestFalse(TEXT("Not blocked in normal play"), Scene.Player->IsMovementAbilityBlocked());

        Scene.SetPaused(true);
        TestTrue(TEXT("Blocked while paused"), Scene.Player->IsMovementAbilityBlocked());
        TestFalse(TEXT("No dash while paused"), Scene.Player->RequestDash());
        TestFalse(TEXT("No dash through the component either"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
        TestFalse(TEXT("No jump while paused"), Scene.Player->RequestJump());
        TestFalse(TEXT("No knockback while paused"), Scene.Player->ApplyKnockback(FVector(0.0, 0.0, 500.0)));
        Scene.SetPaused(false);
        TestTrue(TEXT("Dash works again after unpausing"), Scene.Dash->CanDash());

        // Dead.
        Scene.Player->GetHealth()->ApplyDamage(100000.0f);
        TestTrue(TEXT("Dead"), Scene.Player->GetHealth()->IsDead());
        TestFalse(TEXT("No dash when dead"), Scene.Player->RequestDash());
        TestFalse(TEXT("No jump when dead"), Scene.Player->RequestJump());
    }

    {
        DashTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        // A finished run: the result screen normally pauses too, but the rule holds even without the pause.
        ARunController* Run = Scene.World()->SpawnActor<ARunController>();
        Run->StartDelaySeconds = 0.0f;
        Run->StartRun();
        Scene.Tick(0.05f);
        TestTrue(TEXT("Dash allowed during the run"), Scene.Dash->CanDash());
        TestTrue(TEXT("The run is lost"), Run->RequestLoss());
        TestTrue(TEXT("Blocked once the run is over"), Scene.Player->IsMovementAbilityBlocked());
        Scene.Dash->ResetDash();
        TestFalse(TEXT("No dash after the run"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
        TestFalse(TEXT("No jump after the run"), Scene.Player->RequestJump());
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerKnockbackTest,
    "GrantMoney.Movement.Player.KnockbackEndsTheDash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerKnockbackTest::RunTest(const FString& Parameters)
{
    DashTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Launch(-600.0, 0.0, 700.0);

    // A dash that grants immunity dodges the knockback.
    TestTrue(TEXT("Dash"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    TestFalse(TEXT("An immune dash ignores the knockback"), Scene.Player->ApplyKnockback(Launch));
    TestTrue(TEXT("Still dashing"), Scene.Dash->IsDashing());

    // Unless the caller insists.
    TestTrue(TEXT("A forced knockback goes through"), Scene.Player->ApplyKnockback(Launch, true));
    TestFalse(TEXT("The dash is over"), Scene.Dash->IsDashing());
    TestFalse(TEXT("So is its immunity"), Scene.Player->GetHealth()->IsInvulnerable());

    Scene.WorldWrapper.TickTestWorld(DashTest::Step);
    TestTrue(TEXT("Thrown backwards"), Scene.Movement->Velocity.X < -500.0);
    TestTrue(TEXT("And upwards"), Scene.Movement->Velocity.Z > 500.0);
    TestTrue(TEXT("Falling, so it comes back down"), Scene.Movement->IsFalling());

    // Without dash immunity a plain knockback interrupts the dash.
    Scene.Dash->bInvulnerableWhileDashing = false;
    Scene.Dash->ResetDash();
    TestTrue(TEXT("Dash without immunity"), Scene.Dash->RequestDash(FVector(1.0, 0.0, 0.0)));
    TestTrue(TEXT("Knockback lands"), Scene.Player->ApplyKnockback(Launch));
    TestFalse(TEXT("The dash is interrupted"), Scene.Dash->IsDashing());

    TestFalse(TEXT("A zero knockback does nothing"), Scene.Player->ApplyKnockback(FVector::ZeroVector));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerJumpTest,
    "GrantMoney.Movement.Player.JumpReachesItsHeight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerJumpTest::RunTest(const FString& Parameters)
{
    DashTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // BeginPlay pushed the tuning into the movement component.
    const float Gravity = Scene.Player->GetJumpGravity();
    TestEqual(TEXT("Gravity scale applied"), Scene.Movement->GravityScale, Scene.Player->JumpGravityScale);
    TestEqual(TEXT("Air control applied"), Scene.Movement->AirControl, Scene.Player->JumpAirControl);
    TestEqual(TEXT("Launch speed comes from the height"), Scene.Movement->JumpZVelocity, FJumpMath::ZVelocityForHeight(Scene.Player->JumpHeight, Gravity), 0.01f);
    TestTrue(TEXT("The default jump clears a 100 cm terrain step with room to spare"), FJumpMath::ClearsStep(Scene.Player->JumpHeight, 100.0f, 40.0f));
    TestTrue(TEXT("And stays under the 300 cm boundary wall"), Scene.Player->JumpHeight < 300.0f);
    TestTrue(TEXT("Air time is positive"), Scene.Player->GetJumpAirTime() > 0.0f);
    TestTrue(TEXT("Jump distance is positive"), Scene.Player->GetJumpDistance() > 0.0f);

    // There is no floor, so the character has only just "left the ground": the press lands inside the
    // coyote window, which also proves the engine accepts a coyote jump (CanJumpWhileFalling).
    TestTrue(TEXT("Falling from the start"), Scene.Movement->IsFalling());
    const double StartZ = Scene.Player->GetActorLocation().Z;
    TestTrue(TEXT("The jump is accepted"), Scene.Player->RequestJump());

    double PeakZ = StartZ;
    for (int32 Frame = 0; Frame < 120; ++Frame)
    {
        Scene.WorldWrapper.TickTestWorld(DashTest::Step);
        PeakZ = FMath::Max(PeakZ, Scene.Player->GetActorLocation().Z);
        if (Scene.Movement->Velocity.Z < 0.0)
        {
            break;
        }
    }

    TestEqual(TEXT("The jump peaks at JumpHeight"), static_cast<float>(PeakZ - StartZ), Scene.Player->JumpHeight, 12.0f);

    TestTrue(TEXT("It was a real jump: launched upwards"), PeakZ - StartZ > 100.0);

    // In the air, long after the ledge: a press does not jump again, it is only remembered briefly.
    Scene.Tick(0.3f);
    TestFalse(TEXT("No second jump in the air"), Scene.Player->RequestJump());

    // A new height takes effect once applied.
    Scene.Player->JumpHeight = 250.0f;
    Scene.Player->ApplyJumpSettings();
    TestEqual(TEXT("Retuned launch speed"), Scene.Movement->JumpZVelocity, FJumpMath::ZVelocityForHeight(250.0f, Gravity), 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerAbilityInputTest,
    "GrantMoney.Movement.Player.RuntimeMappingContextMapsTheKeys",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAbilityInputTest::RunTest(const FString& Parameters)
{
    const AGrantMoneyPlayerCharacter* Defaults = GetDefault<AGrantMoneyPlayerCharacter>();
    TestTrue(TEXT("Space jumps by default"), Defaults->GetJumpKeys().Contains(EKeys::SpaceBar));
    TestTrue(TEXT("Left Shift dashes by default"), Defaults->GetDashKeys().Contains(EKeys::LeftShift));

    UInputAction* JumpAction = NewObject<UInputAction>();
    UInputAction* DashAction = NewObject<UInputAction>();

    TArray<FKey> JumpKeys = Defaults->GetJumpKeys();
    JumpKeys.Add(FKey());
    const UInputMappingContext* Context = AGrantMoneyPlayerCharacter::BuildAbilityMappingContext(nullptr, JumpAction, JumpKeys, DashAction, Defaults->GetDashKeys());
    if (!TestNotNull(TEXT("Context built"), Context))
    {
        return false;
    }

    int32 JumpMappings = 0;
    int32 DashMappings = 0;
    bool bSpaceJumps = false;
    bool bShiftDashes = false;
    for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
    {
        JumpMappings += Mapping.Action == JumpAction ? 1 : 0;
        DashMappings += Mapping.Action == DashAction ? 1 : 0;
        bSpaceJumps |= Mapping.Action == JumpAction && Mapping.Key == EKeys::SpaceBar;
        bShiftDashes |= Mapping.Action == DashAction && Mapping.Key == EKeys::LeftShift;
    }

    TestEqual(TEXT("One mapping per valid jump key (the invalid key is skipped)"), JumpMappings, Defaults->GetJumpKeys().Num());
    TestEqual(TEXT("One mapping per dash key"), DashMappings, Defaults->GetDashKeys().Num());
    TestTrue(TEXT("Space is mapped to jump"), bSpaceJumps);
    TestTrue(TEXT("Left Shift is mapped to dash"), bShiftDashes);

    // A missing action maps nothing instead of crashing.
    const UInputMappingContext* Empty = AGrantMoneyPlayerCharacter::BuildAbilityMappingContext(nullptr, nullptr, JumpKeys, nullptr, Defaults->GetDashKeys());
    TestEqual(TEXT("No actions, no mappings"), Empty->GetMappings().Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
