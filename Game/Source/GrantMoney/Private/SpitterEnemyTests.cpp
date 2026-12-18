#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GroundTelegraphAttack.h"
#include "SpitterEnemy.h"
#include "Tests/EnemyRosterTestScene.h"

// The Spitter (SCRUM-X3): where it aims, and the circle it leaves there.

namespace SpitterTest
{
    void TickUntilShots(ASpitterEnemy* Spitter, int32 Shots)
    {
        for (int32 Frame = 0; Frame < 400 && Spitter->GetShotsFired() < Shots; ++Frame)
        {
            Spitter->Tick(0.05f);
            Spitter->ConsumeMovementInputVector();
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpitterEnemyAimTest,
    "GrantMoney.Enemies.SpitterEnemy.LeadsAMovingTargetAndStaysOnTheMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSpitterEnemyAimTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector SpitterSpot(1000.0, 1500.0, 46.0);
    const FVector VictimSpot(1800.0, 1500.0, 88.0);
    AActor* Victim = Scene.AddVictim(VictimSpot);
    ASpitterEnemy* Spitter = Scene.SpawnEnemy<ASpitterEnemy>(SpitterSpot, Victim);
    if (!TestNotNull(TEXT("Spitter spawned"), Spitter))
    {
        return false;
    }
    Spitter->SetActorTickEnabled(false);

    // One tick so it has picked up its target.
    Spitter->Tick(0.01f);
    Spitter->ConsumeMovementInputVector();

    Spitter->SpitFuseSeconds = 1.5f;
    Spitter->SpitLeadStrength = 1.0f;
    Spitter->SpitMaxLeadDistance = 0.0f;

    // Standing still: the circle is under the target's feet, on the ground.
    FVector Aim = Spitter->ComputeSpitTarget(Victim);
    TestTrue(TEXT("A standing target is aimed at directly, on the ground"), Aim.Equals(FVector(1800.0, 1500.0, 0.0), 0.5));

    // Running sideways at 400 cm/s: it aims where the target will be when the shot lands (600 cm on).
    RosterTest::FScene::SetVictimVelocity(Victim, FVector(0.0, 400.0, 0.0));
    Aim = Spitter->ComputeSpitTarget(Victim);
    TestTrue(TEXT("Leads by velocity x fuse time"), Aim.Equals(FVector(1800.0, 2100.0, 0.0), 0.5));

    // Less lead strength, less lead.
    Spitter->SpitLeadStrength = 0.5f;
    Aim = Spitter->ComputeSpitTarget(Victim);
    TestTrue(TEXT("Half strength leads half as far"), Aim.Equals(FVector(1800.0, 1800.0, 0.0), 0.5));

    // A cap on the lead.
    Spitter->SpitLeadStrength = 1.0f;
    Spitter->SpitMaxLeadDistance = 250.0f;
    Aim = Spitter->ComputeSpitTarget(Victim);
    TestTrue(TEXT("The lead is capped"), Aim.Equals(FVector(1800.0, 1750.0, 0.0), 0.5));

    // Running toward the edge of the map (playable Y ends at 2950): the circle stays on the map.
    Spitter->SpitMaxLeadDistance = 0.0f;
    Victim->SetActorLocation(FVector(1800.0, 2700.0, 88.0));
    Aim = Spitter->ComputeSpitTarget(Victim);
    TestTrue(FString::Printf(TEXT("The circle is pulled back onto the map (Y %.0f)"), Aim.Y), Aim.Y > 2700.0 && Aim.Y < 2950.0);
    TestTrue(TEXT("Its centre area is playable"), Scene.Arena.IsFootprintPlayable(Aim, Spitter->SpitRadius * 0.5f));

    // A jumping target is still aimed at on the ground.
    RosterTest::FScene::SetVictimVelocity(Victim, FVector::ZeroVector);
    Victim->SetActorLocation(FVector(1800.0, 1500.0, 88.0 + 150.0));
    Aim = Spitter->ComputeSpitTarget(Victim);
    TestEqual(TEXT("The circle is on the ground, not in the air"), Aim.Z, 0.0, 0.5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpitterEnemySpitTest,
    "GrantMoney.Enemies.SpitterEnemy.SpitLandsOnceWhereItWasAimed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSpitterEnemySpitTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector SpitterSpot(1000.0, 1500.0, 46.0);
    const FVector VictimSpot(1800.0, 1500.0, 88.0);
    AActor* Victim = Scene.AddVictim(VictimSpot);
    ASpitterEnemy* Spitter = Scene.SpawnEnemy<ASpitterEnemy>(SpitterSpot, Victim);
    if (!TestNotNull(TEXT("Spitter spawned"), Spitter))
    {
        return false;
    }
    Spitter->SetActorTickEnabled(false);

    SpitterTest::TickUntilShots(Spitter, 1);
    AGroundTelegraphAttack* Circle = Spitter->GetLastTelegraph();
    if (!TestNotNull(TEXT("The shot left a circle on the ground"), Circle))
    {
        return false;
    }

    Circle->SetActorTickEnabled(false);
    TestTrue(TEXT("Under the standing target"), Circle->GetGroundPoint().Equals(FVector(1800.0, 1500.0, 0.0), 0.5));
    TestEqual(TEXT("Radius from the spitter"), Circle->Radius, Spitter->SpitRadius);
    TestEqual(TEXT("Fuse from the spitter"), Circle->FuseSeconds, Spitter->SpitFuseSeconds);
    TestEqual(TEXT("It appears the moment the shot is fired, empty"), Circle->GetFillAlpha(), 0.0f);
    TestEqual(TEXT("No damage yet"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);

    // The target stays put: hit once when the circle fills.
    Circle->Advance(Spitter->SpitFuseSeconds * 0.5f);
    TestEqual(TEXT("Half full"), Circle->GetFillAlpha(), 0.5f, 0.01f);
    Circle->Advance(Spitter->SpitFuseSeconds * 0.5f + 0.01f);
    TestTrue(TEXT("Landed"), Circle->HasDetonated());
    TestEqual(TEXT("The spit damage, once"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f - Spitter->SpitDamage);
    TestEqual(TEXT("The spitter is not hurt by its own shot"), Spitter->GetHealth()->GetHealth(), Spitter->GetHealth()->GetMaxHealth());

    // Second shot: this time the target steps out before it lands.
    SpitterTest::TickUntilShots(Spitter, 2);
    AGroundTelegraphAttack* Second = Spitter->GetLastTelegraph();
    if (!TestNotNull(TEXT("A second circle"), Second) || !TestTrue(TEXT("It is a new one"), Second != Circle))
    {
        return false;
    }

    Second->SetActorTickEnabled(false);
    Second->Advance(Spitter->SpitFuseSeconds * 0.5f);
    Victim->SetActorLocation(VictimSpot + FVector(0.0, Spitter->SpitRadius + 60.0, 0.0));
    Second->Advance(Spitter->SpitFuseSeconds);
    TestTrue(TEXT("The second shot landed"), Second->HasDetonated());
    TestEqual(TEXT("Stepping out of the circle avoids it"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f - Spitter->SpitDamage);

    // Killing the spitter removes a circle that has not landed yet.
    Victim->SetActorLocation(VictimSpot);
    SpitterTest::TickUntilShots(Spitter, 3);
    AGroundTelegraphAttack* Third = Spitter->GetLastTelegraph();
    if (!TestNotNull(TEXT("A third circle"), Third))
    {
        return false;
    }

    Third->SetActorTickEnabled(false);
    Spitter->GetHealth()->ApplyDamage(10000.0f);
    Third->Advance(Spitter->SpitFuseSeconds + 0.1f);
    TestFalse(TEXT("A dead spitter's shot never lands"), Third->HasDetonated());
    TestTrue(TEXT("Its circle is removed"), Third->IsActorBeingDestroyed());
    TestEqual(TEXT("No more damage"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f - Spitter->SpitDamage);
    return true;
}

#endif
