#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EnemySpawner.h"
#include "FlyerEnemy.h"
#include "GroundTelegraphAttack.h"
#include "HealthComponent.h"
#include "LevelTwistDirector.h"
#include "RunController.h"
#include "Tests/EnemyRosterTestScene.h"

// Level twists (SCRUM-X5): the Desert's Flyer swarms and Hell's fire eruptions, and the timer that
// decides when they happen.

namespace TwistTest
{
    FLevelTwistSettings Eruptions()
    {
        FLevelTwistSettings Settings;
        Settings.Type = EGrantMoneyLevelTwist::FireEruptions;
        Settings.FirstDelaySeconds = 2.0f;
        Settings.IntervalSeconds = 3.0f;
        Settings.Count = 3;
        Settings.Radius = 200.0f;
        Settings.ScatterRadius = 500.0f;
        Settings.FuseSeconds = 1.0f;
        Settings.Damage = 12.0f;
        return Settings;
    }

    FLevelTwistSettings Swarm(int32 Count)
    {
        FLevelTwistSettings Settings;
        Settings.Type = EGrantMoneyLevelTwist::FlyerSwarm;
        Settings.FirstDelaySeconds = 1.0f;
        Settings.IntervalSeconds = 5.0f;
        Settings.Count = Count;
        return Settings;
    }

    // A director that uses the scene's map and victim instead of the level's renderer and player.
    ALevelTwistDirector* SpawnDirector(RosterTest::FScene& Scene, AActor* Target, const FLevelTwistSettings& Settings, float DamageMultiplier = 1.0f)
    {
        ALevelTwistDirector* Director = Scene.World()->SpawnActor<ALevelTwistDirector>();
        if (Director)
        {
            Director->bRequireRun = false;
            Director->SetArenaOverride(Scene.Arena);
            Director->SetTargetOverride(Target);
            Director->SetRandomSeed(7);
            Director->Configure(Settings, DamageMultiplier);

            // Tests step the director by hand.
            Director->SetActorTickEnabled(false);
        }
        return Director;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelTwistTimerTest,
    "GrantMoney.Campaign.Twist.TimerFiresAfterTheDelayThenEveryInterval",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelTwistTimerTest::RunTest(const FString& Parameters)
{
    FLevelTwistTimer Timer;
    Timer.FirstDelaySeconds = 20.0f;
    Timer.IntervalSeconds = 9.0f;

    TestEqual(TEXT("The first one is the delay away"), Timer.GetSecondsToNext(), 20.0f);
    TestFalse(TEXT("Nothing before the delay"), Timer.Advance(19.5f));
    TestEqual(TEXT("Half a second to go"), Timer.GetSecondsToNext(), 0.5f, 0.001f);
    TestTrue(TEXT("Fires when the delay has passed"), Timer.Advance(0.6f));
    TestEqual(TEXT("Once"), Timer.GetFiredCount(), 1);

    // Then every interval.
    TestFalse(TEXT("Not again straight away"), Timer.Advance(8.0f));
    TestTrue(TEXT("Again one interval later"), Timer.Advance(1.5f));
    TestEqual(TEXT("Twice"), Timer.GetFiredCount(), 2);

    // A very long step is one twist, not a burst, and the next is a full interval later.
    TestTrue(TEXT("A long step fires"), Timer.Advance(1000.0f));
    TestEqual(TEXT("exactly once"), Timer.GetFiredCount(), 3);
    TestEqual(TEXT("The next one is a full interval away"), Timer.GetSecondsToNext(), 9.0f, 0.001f);
    TestFalse(TEXT("So no catch-up burst follows"), Timer.Advance(1.0f));

    // Negative time is ignored, and Reset starts over.
    Timer.Advance(-50.0f);
    TestEqual(TEXT("Time never runs backwards"), Timer.GetSecondsToNext(), 8.0f, 0.001f);
    Timer.Reset();
    TestEqual(TEXT("Reset: nothing fired"), Timer.GetFiredCount(), 0);
    TestEqual(TEXT("Reset: the delay again"), Timer.GetSecondsToNext(), 20.0f);

    // No delay fires on the first step.
    FLevelTwistTimer Immediate;
    Immediate.FirstDelaySeconds = 0.0f;
    Immediate.IntervalSeconds = 5.0f;
    TestTrue(TEXT("No delay: the first step fires"), Immediate.Advance(0.01f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelTwistEruptionPointsTest,
    "GrantMoney.Campaign.Twist.EruptionsAimAheadAndAroundThePlayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelTwistEruptionPointsTest::RunTest(const FString& Parameters)
{
    const FVector Player(1000.0, 1000.0, 88.0);
    const FVector Velocity(600.0, 0.0, 300.0);

    TArray<FVector> Points;
    ALevelTwistDirector::ComputeEruptionPoints(Player, Velocity, 1.0f, 4, 500.0f, 0.0f, Points);
    if (!TestEqual(TEXT("One point per circle"), Points.Num(), 4))
    {
        return false;
    }

    // The first is where the player will be: their position moved along their ground velocity.
    TestTrue(TEXT("The first circle leads the player"), Points[0].Equals(FVector(1600.0, 1000.0, 88.0), 0.01));

    // The rest are around the player, none further than the scatter radius, and not all on one ring.
    TSet<int32> Distances;
    for (int32 Index = 1; Index < Points.Num(); ++Index)
    {
        const float Distance = static_cast<float>(FVector::Dist2D(Player, Points[Index]));
        TestTrue(*FString::Printf(TEXT("Circle %d is within the scatter radius"), Index), Distance <= 500.0f + 0.1f && Distance >= 100.0f);
        Distances.Add(FMath::RoundToInt32(Distance));
    }
    TestTrue(TEXT("Near and far circles alternate"), Distances.Num() >= 2);
    TestFalse(TEXT("The circles are spread out, not stacked"), Points[1].Equals(Points[2], 50.0) || Points[2].Equals(Points[3], 50.0));

    // A standing player gets the first circle at their feet; no count gives no points.
    ALevelTwistDirector::ComputeEruptionPoints(Player, FVector::ZeroVector, 1.0f, 1, 500.0f, 0.0f, Points);
    TestTrue(TEXT("Standing still: the circle is on the player"), Points.Num() == 1 && Points[0].Equals(Player, 0.01));
    ALevelTwistDirector::ComputeEruptionPoints(Player, Velocity, 1.0f, 0, 500.0f, 0.0f, Points);
    TestEqual(TEXT("No circles asked for, none made"), Points.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelTwistFireEruptionsTest,
    "GrantMoney.Campaign.Twist.FireEruptionsTelegraphThenHurt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelTwistFireEruptionsTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // A victim in the middle of the 30 x 30 map, standing still.
    const FVector VictimSpot(1500.0, 1500.0, 88.0);
    AActor* Victim = Scene.AddVictim(VictimSpot);
    ALevelTwistDirector* Director = TwistTest::SpawnDirector(Scene, Victim, TwistTest::Eruptions(), 1.5f);
    if (!TestNotNull(TEXT("Director spawned"), Director))
    {
        return false;
    }

    // Nothing until the first delay has passed.
    Director->AdvanceTwist(1.9f);
    TestEqual(TEXT("No eruption before the delay"), Director->GetTriggerCount(), 0);
    TestEqual(TEXT("No telegraphs in the world"), Scene.ActorsOfClass<AGroundTelegraphAttack>().Num(), 0);

    Director->AdvanceTwist(0.2f);
    TestEqual(TEXT("The first eruption"), Director->GetTriggerCount(), 1);
    const TArray<TWeakObjectPtr<AGroundTelegraphAttack>> Eruptions = Director->GetLastEruptions();
    if (!TestEqual(TEXT("Three circles"), Eruptions.Num(), 3))
    {
        return false;
    }

    // Each circle is a telegraph with the level's numbers, on the ground, warning before it hurts.
    for (const TWeakObjectPtr<AGroundTelegraphAttack>& Weak : Eruptions)
    {
        const AGroundTelegraphAttack* Eruption = Weak.Get();
        if (!TestNotNull(TEXT("The circle exists"), Eruption))
        {
            return false;
        }

        TestTrue(TEXT("It has begun"), Eruption->HasBegun());
        TestFalse(TEXT("It has not landed yet: the player gets a warning"), Eruption->HasDetonated());
        TestEqual(TEXT("Its radius is the twist's"), Eruption->Radius, 200.0f);
        TestEqual(TEXT("Its fuse is the twist's"), Eruption->FuseSeconds, 1.0f);
        TestEqual(TEXT("Its damage carries the level's multiplier"), Eruption->Damage, 12.0f * 1.5f);
        TestEqual(TEXT("It lies on the ground"), static_cast<float>(Eruption->GetGroundPoint().Z), 0.0f, 0.5f);
        TestTrue(TEXT("It is on the map"), Scene.Arena.IsLocationPlayable(Eruption->GetGroundPoint()));
        TestTrue(TEXT("It is near the player"), FVector::Dist2D(Eruption->GetGroundPoint(), VictimSpot) <= 500.0 + 1.0);
    }

    // The first circle is under the standing victim. It fills, erupts and hurts once.
    TestTrue(TEXT("The first circle is on the player"), FVector::Dist2D(Eruptions[0]->GetGroundPoint(), VictimSpot) < 1.0);
    TestEqual(TEXT("Unhurt while it fills"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);
    Scene.Tick(1.3f);
    TestEqual(TEXT("Caught in the eruption: 12 x 1.5 damage"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f - 18.0f);

    // The next one comes an interval later, and the timer can be switched off.
    Director->AdvanceTwist(3.1f);
    TestEqual(TEXT("A second eruption after the interval"), Director->GetTriggerCount(), 2);

    Director->bTwistEnabled = false;
    Director->AdvanceTwist(10.0f);
    TestEqual(TEXT("Switched off: no more"), Director->GetTriggerCount(), 2);
    Director->bTwistEnabled = true;

    ALevelTwistDirector::SetTwistsGloballyEnabled(false);
    Director->AdvanceTwist(10.0f);
    TestFalse(TEXT("The global switch reads off"), ALevelTwistDirector::AreTwistsGloballyEnabled());
    TestEqual(TEXT("Globally off: no more"), Director->GetTriggerCount(), 2);
    ALevelTwistDirector::SetTwistsGloballyEnabled(true);

    // A target off the map gets no circles (nothing to warn about out there).
    Victim->SetActorLocation(FVector(9000.0, 9000.0, 88.0));
    TestEqual(TEXT("No circles off the map"), Director->TriggerNow(), 0);

    // A level with no twist does nothing at all.
    FLevelTwistSettings None;
    Director->Configure(None, 1.0f);
    TestFalse(TEXT("No twist, nothing allowed"), Director->IsTwistAllowed());
    TestEqual(TEXT("TriggerNow makes nothing"), Director->TriggerNow(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelTwistFlyerSwarmTest,
    "GrantMoney.Campaign.Twist.FlyerSwarmArrivesAllAtOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelTwistFlyerSwarmTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AActor* Victim = Scene.AddVictim(FVector(1500.0, 1500.0, 88.0));
    AEnemySpawner* Spawner = Scene.World()->SpawnActor<AEnemySpawner>();
    if (!TestNotNull(TEXT("Spawner spawned"), Spawner))
    {
        return false;
    }

    // The spawner only places the swarm here: its own timer is off and its cap is zero, which the swarm ignores.
    Spawner->SetArenaOverride(Scene.Arena);
    Spawner->SetCentreActor(Victim);
    Spawner->SetRandomSeed(11);
    Spawner->SetSpawningEnabled(false);
    Spawner->MinSpawnDistance = 400.0f;
    Spawner->MaxSpawnDistance = 900.0f;
    Spawner->MaxActiveEnemiesAtStart = 0;
    Spawner->MaxActiveEnemiesAtEnd = 0;
    Spawner->EnemyHealthMultiplier = 1.6f;

    ALevelTwistDirector* Director = TwistTest::SpawnDirector(Scene, Victim, TwistTest::Swarm(6));
    if (!TestNotNull(TEXT("Director spawned"), Director))
    {
        return false;
    }
    Director->SetSpawner(Spawner);

    Director->AdvanceTwist(0.5f);
    TestEqual(TEXT("No Flyers before the delay"), Scene.ActorsOfClass<AFlyerEnemy>().Num(), 0);

    Director->AdvanceTwist(0.6f);
    const TArray<AFlyerEnemy*> Flyers = Scene.ActorsOfClass<AFlyerEnemy>();
    TestEqual(TEXT("The swarm fired once"), Director->GetTriggerCount(), 1);
    TestEqual(TEXT("Six Flyers arrive together, whatever the spawner's cap"), Flyers.Num(), 6);

    for (const AFlyerEnemy* Flyer : Flyers)
    {
        const float Distance = static_cast<float>(FVector::Dist2D(Flyer->GetActorLocation(), Victim->GetActorLocation()));
        TestTrue(TEXT("Each Flyer starts in the spawner's ring around the player"), Distance >= 400.0f - 1.0f && Distance <= 900.0f + 1.0f);
        TestTrue(TEXT("Each Flyer has the level's difficulty"), Flyer->HasDifficultyScaling());
    }

    // The swarm does not count toward the spawner's own cap.
    TestEqual(TEXT("The swarm is extra: the spawner's own count is untouched"), Spawner->GetActiveEnemyCount(), 0);

    // No spawner, no swarm, no crash.
    Director->SetSpawner(nullptr);
    Spawner->Destroy();
    TestEqual(TEXT("Without a spawner nothing is made"), Director->TriggerNow(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelTwistRunStateTest,
    "GrantMoney.Campaign.Twist.OnlyRunsWhileTheLevelIsBeingPlayed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelTwistRunStateTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AActor* Victim = Scene.AddVictim(FVector(1500.0, 1500.0, 88.0));
    ARunController* Run = Scene.World()->SpawnActor<ARunController>();
    ALevelTwistDirector* Director = TwistTest::SpawnDirector(Scene, Victim, TwistTest::Eruptions());
    if (!TestNotNull(TEXT("Run"), Run) || !TestNotNull(TEXT("Director"), Director))
    {
        return false;
    }

    Run->StartDelaySeconds = 0.0f;
    Run->RunDurationSeconds = 10.0f;
    Run->bBossDefeatOpensPortal = true;
    Director->bRequireRun = true;
    Director->SetRunController(Run);

    TestFalse(TEXT("Not before the run starts"), Director->IsTwistAllowed());
    Director->AdvanceTwist(100.0f);
    TestEqual(TEXT("So nothing fires while Starting"), Director->GetTriggerCount(), 0);

    Run->StartRun();
    TestTrue(TEXT("During the survival phase"), Director->IsTwistAllowed());
    Run->AdvanceRun(10.0f);
    TestTrue(TEXT("During the boss fight"), Director->IsTwistAllowed());
    Run->RequestBossDefeated();
    TestTrue(TEXT("During the portal phase"), Run->GetState() == EGrantMoneyRunState::PortalPhase && Director->IsTwistAllowed());
    Run->RequestLevelComplete();
    TestFalse(TEXT("Not once the player is through the portal"), Director->IsTwistAllowed());

    const int32 Before = Director->GetTriggerCount();
    Director->AdvanceTwist(100.0f);
    TestEqual(TEXT("So nothing fires after the level is complete"), Director->GetTriggerCount(), Before);
    return true;
}

#endif
