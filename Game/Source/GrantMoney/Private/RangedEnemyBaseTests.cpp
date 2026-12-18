#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArcherEnemy.h"
#include "EnemyEmergenceComponent.h"
#include "Tests/EnemyRosterTestScene.h"

// The behaviour the Spitter and Archer share (SCRUM-X3): keep a preferred distance, aim, fire. Tested
// through the Archer, the simplest concrete ranged enemy. The enemy's Tick is called by hand (as in
// EnemyBaseTests) and the walking input it queues is read back.

namespace RangedTest
{
    // An archer with easy numbers: likes 600..1000 cm, aims for 0.5 s, 2 s between shots, no first-shot delay.
    AArcherEnemy* SpawnArcher(RosterTest::FScene& Scene, const FVector& Location, AActor* Target)
    {
        AArcherEnemy* Archer = Scene.SpawnEnemy<AArcherEnemy>(Location, Target);
        if (Archer)
        {
            Archer->SetActorTickEnabled(false);
            Archer->PreferredRangeMin = 600.0f;
            Archer->PreferredRangeMax = 1000.0f;
            Archer->RangeHysteresis = 80.0f;
            Archer->AttackRange = 1200.0f;
            Archer->AimSeconds = 0.5f;
            Archer->ShotCooldownSeconds = 2.0f;
        }
        return Archer;
    }

    // One hand-driven tick. Returns the walking input it asked for and clears it.
    FVector TickOnce(AArcherEnemy* Archer, float DeltaSeconds = 0.1f)
    {
        Archer->Tick(DeltaSeconds);
        return Archer->ConsumeMovementInputVector();
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRangedEnemyKeepsRangeTest,
    "GrantMoney.Enemies.RangedEnemyBase.ApproachHoldRetreat",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRangedEnemyKeepsRangeTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector ArcherSpot(1500.0, 1500.0, 76.0);
    AActor* Victim = Scene.AddVictim(ArcherSpot + FVector(1400.0, 0.0, 12.0));
    AArcherEnemy* Archer = RangedTest::SpawnArcher(Scene, ArcherSpot, Victim);
    if (!TestNotNull(TEXT("Archer spawned"), Archer))
    {
        return false;
    }

    // Too far (1400 cm, also outside attack range): walks toward the target.
    FVector Input = RangedTest::TickOnce(Archer);
    TestTrue(TEXT("Approaches from far away"), Archer->GetRangeMove() == ERangeMove::Approach);
    TestTrue(TEXT("Walking toward the target (+X)"), Input.X > 0.9);
    TestFalse(TEXT("Not aiming out of range"), Archer->GetShotState().bAiming);

    // Inside the band: stands still. (It may start aiming; either way it does not walk.)
    Victim->SetActorLocation(ArcherSpot + FVector(800.0, 0.0, 12.0));
    Input = RangedTest::TickOnce(Archer);
    TestTrue(TEXT("Holds inside its preferred range"), Archer->GetRangeMove() == ERangeMove::Hold);
    TestTrue(TEXT("No walking while holding"), Input.IsNearlyZero());

    // Let a whole shot play out (first-shot delay, aim, fire) so an aim does not mask the retreat below.
    RangedTest::TickOnce(Archer, 0.7f);
    TestTrue(TEXT("It aims from its holding position"), Archer->GetShotState().bAiming);
    RangedTest::TickOnce(Archer, 0.6f);
    TestEqual(TEXT("And fires"), Archer->GetShotsFired(), 1);

    // Too close: backs away, slower than it walks.
    Victim->SetActorLocation(ArcherSpot + FVector(300.0, 0.0, 12.0));
    Input = RangedTest::TickOnce(Archer);
    TestTrue(TEXT("Retreats when the target is too close"), Archer->GetRangeMove() == ERangeMove::Retreat);
    TestTrue(TEXT("Walking away from the target (-X)"), Input.X < -0.9);
    TestEqual(TEXT("At the retreat speed"), Archer->GetCharacterMovement()->MaxWalkSpeed, Archer->MoveSpeed * Archer->RetreatSpeedScale, 0.01f);

    // With its back to the edge of the map it stands its ground instead of leaving the map.
    const FVector EdgeSpot(2940.0, 1500.0, 76.0);
    Archer->SetActorLocation(EdgeSpot);
    Victim->SetActorLocation(EdgeSpot + FVector(-300.0, 0.0, 12.0));
    Input = RangedTest::TickOnce(Archer);
    TestTrue(TEXT("Still wants to retreat"), Archer->GetRangeMove() == ERangeMove::Retreat);
    TestTrue(TEXT("But does not walk off the map"), Input.IsNearlyZero());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRangedEnemyAimFireTest,
    "GrantMoney.Enemies.RangedEnemyBase.AimsThenFiresOnACooldown",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRangedEnemyAimFireTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector ArcherSpot(1500.0, 1500.0, 76.0);
    AActor* Victim = Scene.AddVictim(ArcherSpot + FVector(0.0, 800.0, 12.0));
    AArcherEnemy* Archer = RangedTest::SpawnArcher(Scene, ArcherSpot, Victim);
    if (!TestNotNull(TEXT("Archer spawned"), Archer))
    {
        return false;
    }

    // Nothing happens while it is still coming out of the ground.
    Archer->GetEmergence()->Duration = 1.0f;
    Archer->BeginEmergence();
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        RangedTest::TickOnce(Archer);
    }
    TestFalse(TEXT("No aiming while emerging"), Archer->GetShotState().bAiming);
    TestEqual(TEXT("No shots while emerging"), Archer->GetShotsFired(), 0);

    Archer->GetEmergence()->AdvanceEmergence(2.0f);
    TestFalse(TEXT("Emerged"), Archer->IsEmerging());

    // The first-shot delay counts from when it is out (0.8 s on the Archer).
    RangedTest::TickOnce(Archer, 0.5f);
    TestFalse(TEXT("Waits out the first-shot delay"), Archer->GetShotState().bAiming);
    RangedTest::TickOnce(Archer, 0.4f);
    TestTrue(TEXT("Then starts aiming"), Archer->GetShotState().bAiming);
    TestEqual(TEXT("Aiming is not firing"), Archer->GetShotsFired(), 0);
    TestTrue(TEXT("It faces the target while aiming (+Y)"), Archer->GetActorForwardVector().Equals(FVector(0.0, 1.0, 0.0), 0.01));

    // It stands still for the whole aim, even if the target runs out of its preferred range.
    Victim->SetActorLocation(ArcherSpot + FVector(0.0, 1150.0, 12.0));
    const FVector Input = RangedTest::TickOnce(Archer, 0.25f);
    TestTrue(TEXT("No walking while aiming"), Input.IsNearlyZero());
    TestTrue(TEXT("Still aiming"), Archer->GetShotState().bAiming);

    RangedTest::TickOnce(Archer, 0.3f);
    TestEqual(TEXT("Fires when the aim is done"), Archer->GetShotsFired(), 1);
    TestFalse(TEXT("No longer aiming"), Archer->GetShotState().bAiming);

    // The cooldown (2 s) separates shots.
    Victim->SetActorLocation(ArcherSpot + FVector(0.0, 800.0, 12.0));
    RangedTest::TickOnce(Archer, 1.0f);
    RangedTest::TickOnce(Archer, 0.9f);
    TestEqual(TEXT("No second shot during the cooldown"), Archer->GetShotsFired(), 1);
    TestFalse(TEXT("Not aiming during the cooldown"), Archer->GetShotState().bAiming);
    RangedTest::TickOnce(Archer, 0.2f);
    TestTrue(TEXT("Aims again after the cooldown"), Archer->GetShotState().bAiming);
    RangedTest::TickOnce(Archer, 0.6f);
    TestEqual(TEXT("Second shot"), Archer->GetShotsFired(), 2);

    // Dead archers do not shoot.
    Archer->GetHealth()->ApplyDamage(10000.0f);
    TestFalse(TEXT("Death stops any aim"), Archer->GetShotState().bAiming);
    return true;
}

#endif
