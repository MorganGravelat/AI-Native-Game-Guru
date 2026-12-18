#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArcherEnemy.h"
#include "EnemyProjectile.h"
#include "Tests/EnemyRosterTestScene.h"

// The Archer (SCRUM-X3): its arrow. The range keeping and aim/fire loop are in RangedEnemyBaseTests.

namespace ArcherTest
{
    // Ticks the archer by hand until it has fired Shots arrows (or 10 s have passed).
    void TickUntilShots(AArcherEnemy* Archer, int32 Shots)
    {
        for (int32 Frame = 0; Frame < 200 && Archer->GetShotsFired() < Shots; ++Frame)
        {
            Archer->Tick(0.05f);
            Archer->ConsumeMovementInputVector();
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArcherEnemyArrowTest,
    "GrantMoney.Enemies.ArcherEnemy.FiresAStraightArrowThatHits",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArcherEnemyArrowTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector ArcherSpot(1000.0, 1500.0, 76.0);
    const FVector VictimSpot = ArcherSpot + FVector(800.0, 0.0, 12.0);
    AActor* Victim = Scene.AddVictim(VictimSpot);
    AArcherEnemy* Archer = Scene.SpawnEnemy<AArcherEnemy>(ArcherSpot, Victim);
    if (!TestNotNull(TEXT("Archer spawned"), Archer))
    {
        return false;
    }
    Archer->SetActorTickEnabled(false);

    const AArcherEnemy* Defaults = GetDefault<AArcherEnemy>();
    TestTrue(TEXT("Arrows are slower than the player's orbs, so they can be sidestepped"), Defaults->ArrowSpeed < 1000.0f);
    TestEqual(TEXT("No lead by default"), Defaults->ArrowLeadStrength, 0.0f);
    TestTrue(TEXT("It likes to stand inside its attack range"), Defaults->PreferredRangeMax < Defaults->AttackRange);

    ArcherTest::TickUntilShots(Archer, 1);
    AEnemyProjectile* Arrow = Archer->GetLastProjectile();
    if (!TestNotNull(TEXT("An arrow was fired"), Arrow))
    {
        return false;
    }

    Arrow->SetActorTickEnabled(false);
    TestEqual(TEXT("Arrow speed comes from the archer"), Arrow->GetSpeed(), Archer->ArrowSpeed);
    TestEqual(TEXT("Arrow damage comes from the archer"), Arrow->GetDamage(), Archer->ArrowDamage);
    TestTrue(FString::Printf(TEXT("Aimed straight at the target (%s from %s)"), *Arrow->GetDirection().ToString(), *Archer->GetActorLocation().ToString()), Arrow->GetDirection().Equals((VictimSpot - Archer->GetActorLocation()).GetSafeNormal(), 0.001));
    TestTrue(TEXT("Owned by the archer"), Arrow->GetOwner() == Archer);

    // The victim stands still: the arrow arrives and hurts once.
    for (int32 Frame = 0; Frame < 200 && Arrow->GetEndReason() == EEnemyProjectileEnd::Flying; ++Frame)
    {
        Arrow->Advance(RosterTest::Step);
    }
    TestTrue(TEXT("The arrow hit"), Arrow->GetEndReason() == EEnemyProjectileEnd::HitTarget);
    TestEqual(TEXT("For the arrow's damage"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f - Archer->ArrowDamage);

    // The next arrow is sidestepped: the victim moves across its path after it leaves.
    ArcherTest::TickUntilShots(Archer, 2);
    AEnemyProjectile* Second = Archer->GetLastProjectile();
    if (!TestNotNull(TEXT("A second arrow was fired"), Second) || !TestTrue(TEXT("It is a new arrow"), Second != Arrow))
    {
        return false;
    }

    Second->SetActorTickEnabled(false);
    Victim->SetActorLocation(VictimSpot + FVector(0.0, 150.0, 0.0));
    for (int32 Frame = 0; Frame < 400 && Second->GetEndReason() == EEnemyProjectileEnd::Flying; ++Frame)
    {
        Second->Advance(RosterTest::Step);
    }
    TestTrue(TEXT("A sidestepped arrow flies on until it expires"), Second->GetEndReason() == EEnemyProjectileEnd::Expired);
    TestEqual(TEXT("No damage from the miss"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f - Archer->ArrowDamage);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArcherEnemyLeadTest,
    "GrantMoney.Enemies.ArcherEnemy.OptionalLeadAim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArcherEnemyLeadTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector ArcherSpot(1000.0, 1500.0, 76.0);
    const FVector VictimSpot = ArcherSpot + FVector(800.0, 0.0, 0.0);
    AActor* Victim = Scene.AddVictim(VictimSpot);
    AArcherEnemy* Archer = Scene.SpawnEnemy<AArcherEnemy>(ArcherSpot, Victim);
    Archer->SetActorTickEnabled(false);
    Archer->Tick(0.01f);
    Archer->ConsumeMovementInputVector();

    RosterTest::FScene::SetVictimVelocity(Victim, FVector(0.0, 400.0, 0.0));

    TestTrue(TEXT("Default: aims at where the target is"), Archer->ComputeAimPoint(Victim).Equals(VictimSpot, 0.01));

    // 800 cm at 800 cm/s = 1 s of flight; the target covers 400 cm in that time.
    Archer->ArrowSpeed = 800.0f;
    Archer->ArrowLeadStrength = 1.0f;
    TestTrue(TEXT("Full lead: where the target will be"), Archer->ComputeAimPoint(Victim).Equals(VictimSpot + FVector(0.0, 400.0, 0.0), 0.5));

    Archer->ArrowLeadStrength = 0.5f;
    TestTrue(TEXT("Half lead: halfway there"), Archer->ComputeAimPoint(Victim).Equals(VictimSpot + FVector(0.0, 200.0, 0.0), 0.5));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArcherEnemyScaledArrowTest,
    "GrantMoney.Enemies.ArcherEnemy.ArrowDamageFollowsTheLevelDifficulty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArcherEnemyScaledArrowTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector ArcherSpot(1000.0, 1500.0, 76.0);
    AActor* Victim = Scene.AddVictim(ArcherSpot + FVector(800.0, 0.0, 12.0));
    AArcherEnemy* Archer = Scene.SpawnEnemy<AArcherEnemy>(ArcherSpot, Victim);
    if (!TestNotNull(TEXT("Archer spawned"), Archer))
    {
        return false;
    }
    Archer->SetActorTickEnabled(false);

    // The Desert's damage multiplier: the arrow carries it, the archer's own number is unchanged.
    Archer->ApplyDifficultyScaling(1.6f, 1.3f);
    ArcherTest::TickUntilShots(Archer, 1);
    AEnemyProjectile* Arrow = Archer->GetLastProjectile();
    if (!TestNotNull(TEXT("An arrow was fired"), Arrow))
    {
        return false;
    }

    TestEqual(TEXT("The arrow does 30% more"), Arrow->GetDamage(), Archer->ArrowDamage * 1.3f, 0.001f);
    TestEqual(TEXT("The archer's own number is the base"), Archer->ArrowDamage, GetDefault<AArcherEnemy>()->ArrowDamage);
    return true;
}

#endif
