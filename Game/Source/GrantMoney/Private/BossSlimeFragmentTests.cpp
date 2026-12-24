#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSlimeFragment.h"
#include "CombatDamageSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "EnemyEmergenceComponent.h"
#include "GroundTelegraphAttack.h"
#include "StatsComponent.h"
#include "Tests/BossTestTypes.h"
#include "Tests/EnemyRosterTestScene.h"

// The boss's slam and split in a ticking test world with a floor: the attack from crouch to whole again, the
// pieces climbing back, the shared health, and every way it can be cut short.

namespace BossSlamTest
{
    constexpr float Frame = 0.02f;
    const FVector BossSpot(800.0, 1500.0, 90.0);
    const FVector VictimSpot(1600.0, 1500.0, 88.0);

    struct FSlamScene : RosterTest::FScene
    {
        ATestBossSlime* Boss = nullptr;
        AActor* Victim = nullptr;

        // A boss standing on the floor that is ready to slam at a victim 800 cm away, and never lunges.
        bool Setup(FAutomationTestBase& Test)
        {
            if (!Create(Test))
            {
                return false;
            }

            Victim = AddVictim(VictimSpot);
            Boss = SpawnEnemy<ATestBossSlime>(BossSpot, Victim);
            if (!Test.TestNotNull(TEXT("Boss spawned"), Boss))
            {
                return false;
            }

            Boss->TestTarget = Victim;
            Boss->LungeTriggerRange = 0.0f;
            Boss->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Boss->ReadySlam();
            return true;
        }

        // Ticks the world until Done is true, for at most Seconds. Returns whether it became true.
        bool TickUntil(TFunctionRef<bool()> Done, float Seconds)
        {
            for (float Elapsed = 0.0f; Elapsed < Seconds && !Done(); Elapsed += Frame)
            {
                WorldWrapper.TickTestWorld(Frame);
            }
            return Done();
        }

        bool TickToSplit()
        {
            return TickUntil([this]() { return Boss->GetSplitState().IsActive(); }, 5.0f);
        }

        bool TickToCrawl()
        {
            return TickUntil([this]() { return Boss->GetSplitState().Phase == EBossSplitPhase::Crawling; }, 7.0f);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSlamWholeAttackTest,
    "GrantMoney.Boss.Slam.SlamsSplitsAndGrowsBackTogether",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSlamWholeAttackTest::RunTest(const FString& Parameters)
{
    BossSlamTest::FSlamScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }
    ATestBossSlime* Boss = Scene.Boss;

    TestTrue(TEXT("Winds up"), Scene.TickUntil([Boss]() { return Boss->GetSlamState().Phase == EBruteLeapPhase::Windup; }, 1.0f));
    AGroundTelegraphAttack* Circle = Boss->GetActiveTelegraph();
    if (!TestNotNull(TEXT("A landing circle"), Circle))
    {
        return false;
    }
    TestTrue(TEXT("The circle throws enemies too"), Circle->bKnockbackEnemies);
    TestFalse(TEXT("No climbing during the slam"), Boss->ExposedCanClimbNow());

    // The circle goes after a player who walks away, at 60% of running speed.
    const FVector CircleBefore = Circle->GetGroundPoint();
    const FVector VictimBefore = Scene.Victim->GetActorLocation();
    Scene.Victim->SetActorLocation(VictimBefore + FVector(0.0, 900.0, 0.0));
    float Followed = 0.0f;
    Scene.TickUntil([&Followed]() { Followed += 1.0f; return Followed > 25.0f; }, 1.0f);
    const double Moved = FVector::Dist2D(CircleBefore, Circle->GetGroundPoint());
    TestTrue(FString::Printf(TEXT("It follows (%.0f cm)"), Moved), Moved > 100.0 && Moved < 250.0);
    Scene.Victim->SetActorLocation(VictimBefore);

    TestTrue(TEXT("Splits when it lands"), Scene.TickToSplit());
    const FVector Rally = Boss->GetRallyPoint();
    TestEqual(TEXT("Eight pieces"), Boss->GetFragments().Num(), 8);
    TestTrue(TEXT("The boss is out of sight"), Boss->IsHidden());
    TestFalse(TEXT("And cannot be targeted"), Boss->CanBeTargeted());
    TestFalse(TEXT("And does not block anything"), Boss->GetActorEnableCollision());

    TestTrue(TEXT("The pieces start back"), Scene.TickToCrawl());
    const TArray<ABossSlimeFragment*> Pieces = Boss->GetFragments();
    for (const ABossSlimeFragment* Piece : Pieces)
    {
        TestTrue(TEXT("From wide apart"), FVector::Dist2D(Piece->GetActorLocation(), Rally) > 700.0);
        TestTrue(TEXT("Smaller than the boss"), Piece->GetCapsuleComponent()->GetScaledCapsuleRadius() < Boss->GetCapsuleComponent()->GetScaledCapsuleRadius());
        TestTrue(TEXT("Weapons can aim at it"), Piece->CanBeTargeted());
    }

    TestTrue(TEXT("All back well before the time limit"), Scene.TickUntil([Boss]() { return !Boss->GetSplitState().IsActive(); }, 3.0f));
    TestTrue(TEXT("Growing out of the pieces"), Boss->IsEmerging());
    TestFalse(TEXT("Visible again"), Boss->IsHidden());
    TestTrue(TEXT("Solid again"), Boss->GetActorEnableCollision());

    TestTrue(TEXT("Whole, recovered and fighting on"), Scene.TickUntil([Boss]() { return !Boss->IsEmerging() && !Boss->IsSlamming(); }, 3.0f));
    TestEqual(TEXT("No pieces left"), Scene.ActorsOfClass<ABossSlimeFragment>().Num(), 0);
    TestTrue(TEXT("The next slam has to wait"), Boss->GetSlamState().CooldownRemaining > 10.0f);
    TestTrue(TEXT("It re-formed where it slammed down"), FVector::Dist2D(Boss->GetActorLocation(), Rally) < 60.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSlamThrowsEnemiesTest,
    "GrantMoney.Boss.Slam.ThrowsTheCrowdEvenOffAWall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSlamThrowsEnemiesTest::RunTest(const FString& Parameters)
{
    BossSlamTest::FSlamScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }

    // One slime in the circle, one in the circle that cannot be shoved, one far outside.
    AEnemyBase* Near = Scene.SpawnEnemy<ASlimeEnemy>(FVector(1500.0, 1700.0, 30.0));
    AEnemyBase* Heavy = Scene.SpawnEnemy<ASlimeEnemy>(FVector(1500.0, 1300.0, 30.0));
    AEnemyBase* Far = Scene.SpawnEnemy<ASlimeEnemy>(FVector(1500.0, 2700.0, 30.0));
    for (AEnemyBase* Enemy : { Near, Heavy, Far })
    {
        Enemy->SetActorTickEnabled(false);
    }
    Heavy->KnockbackScale = 0.0f;

    TestTrue(TEXT("Winds up"), Scene.TickUntil([&Scene]() { return Scene.Boss->GetActiveTelegraph() != nullptr; }, 1.0f));
    TWeakObjectPtr<AGroundTelegraphAttack> Circle = Scene.Boss->GetActiveTelegraph();
    TestTrue(TEXT("Lands"), Scene.TickToSplit());
    TestEqual(TEXT("Exactly the one slime that can be shoved was thrown (not the pieces)"), Circle.IsValid() ? Circle->GetKnockedBackCount() : -1, 1);
    TestEqual(TEXT("The player's side is hurt by the slam"), RosterTest::FScene::HealthOf(Scene.Victim)->GetHealth(), 100.0f - Scene.Boss->SlamDamage);
    TestTrue(TEXT("By a real amount"), Scene.Boss->SlamDamage > 0.0f);
    TestEqual(TEXT("Enemies are never hurt"), Near->GetHealth()->GetHealth(), Near->GetHealth()->GetMaxHealth());

    Scene.Tick(0.2f);
    TestTrue(TEXT("It flies away from the landing spot"), FVector::Dist2D(Near->GetActorLocation(), Scene.Boss->GetRallyPoint()) > FVector::Dist2D(FVector(1500.0, 1700.0, 0.0), Scene.Boss->GetRallyPoint()) + 50.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossFragmentClimbsBackTest,
    "GrantMoney.Boss.Slam.APieceBelowACliffClimbsBackQuickly",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossFragmentClimbsBackTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // A 600 cm high plateau from X = 1500 on, with the rally point on top of it.
    constexpr double Top = 600.0;
    Scene.AddBox(FVector(1500.0, 0.0, 0.0), FVector(2900.0, 2900.0, Top));
    const FVector Rally(2000.0, 1500.0, Top);

    AActor* Victim = Scene.AddVictim(FVector(300.0, 300.0, 88.0));
    ABossSlimeFragment* Piece = Scene.SpawnEnemy<ABossSlimeFragment>(FVector(1000.0, 1500.0, 30.0), Victim);
    if (!TestNotNull(TEXT("Piece spawned"), Piece))
    {
        return false;
    }
    Piece->BeginCrawl(Rally);

    const auto IsBack = [Piece, &Rally]() { return FBossSplitMath::IsGathered(Rally, Piece->GetFeetLocation(), 130.0f, 90.0f); };
    const auto TickUntilBack = [&Scene, &IsBack](float Limit)
    {
        float Elapsed = 0.0f;
        for (; Elapsed < Limit && !IsBack(); Elapsed += RosterTest::Step)
        {
            Scene.WorldWrapper.TickTestWorld(RosterTest::Step);
        }
        return Elapsed;
    };

    const float Seconds = TickUntilBack(6.0f);
    TestTrue(TEXT("Up the cliff and back"), IsBack());
    TestTrue(FString::Printf(TEXT("Quickly (took %.2f s)"), Seconds), Seconds < 3.0f);
    TestEqual(TEXT("By climbing: a cliff it can climb is no reason to leap"), Piece->GetLeaps(), 0);

    // Thrown off the cliff, it comes back again.
    TestTrue(TEXT("It can be knocked away"), Piece->ApplyKnockback(FVector(-1800.0, 0.0, 600.0)));
    bool bFell = false;
    for (float Elapsed = 0.0f; Elapsed < 2.0f && !bFell; Elapsed += RosterTest::Step)
    {
        Scene.WorldWrapper.TickTestWorld(RosterTest::Step);
        bFell = Piece->GetFeetLocation().Z < Top - 100.0;
    }
    TestTrue(TEXT("Over the edge"), bFell);
    TickUntilBack(6.0f);
    TestTrue(TEXT("And back once more"), IsBack());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossFragmentHurtsOnTheWayTest,
    "GrantMoney.Boss.Slam.PiecesHurtThePlayerOnlyWhileRunningBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossFragmentHurtsOnTheWayTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // The victim stands right on the way back.
    AActor* Victim = Scene.AddVictim(FVector(1000.0, 1500.0, 88.0));
    AActor* HighVictim = Scene.AddVictim(FVector(1000.0, 800.0, 700.0));
    ABossSlimeFragment* Piece = Scene.SpawnEnemy<ABossSlimeFragment>(FVector(950.0, 1500.0, 30.0), Victim);
    ABossSlimeFragment* Below = Scene.SpawnEnemy<ABossSlimeFragment>(FVector(950.0, 800.0, 30.0), HighVictim);
    if (!TestNotNull(TEXT("Pieces spawned"), Piece) || !TestNotNull(TEXT("Pieces spawned"), Below))
    {
        return false;
    }

    Scene.Tick(0.3f);
    TestEqual(TEXT("Sitting where it landed it does no harm"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);

    Piece->BeginCrawl(FVector(1700.0, 1500.0, 0.0));
    Below->BeginCrawl(FVector(1700.0, 800.0, 0.0));
    Scene.Tick(0.3f);
    TestTrue(TEXT("Running back through the player hurts"), RosterTest::FScene::HealthOf(Victim)->GetHealth() < 100.0f);
    TestEqual(TEXT("Passing far below does not"), RosterTest::FScene::HealthOf(HighVictim)->GetHealth(), 100.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossFragmentSharedHealthTest,
    "GrantMoney.Boss.Slam.HittingAPieceHurtsTheBossAndCanKillIt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossFragmentSharedHealthTest::RunTest(const FString& Parameters)
{
    BossSlamTest::FSlamScene Scene;
    if (!Scene.Setup(*this) || !TestTrue(TEXT("Splits"), Scene.TickToCrawl()))
    {
        return false;
    }

    ATestBossSlime* Boss = Scene.Boss;
    UHealthComponent* Health = Boss->GetHealth();
    const float Before = Health->GetHealth();
    ABossSlimeFragment* Piece = Boss->GetFragments()[0];

    const FCombatDamageResult Hit = UCombatDamageSubsystem::DealDamage(nullptr, Piece, 25.0f, nullptr);
    TestEqual(TEXT("The boss loses the health"), Health->GetHealth(), Before - 25.0f);
    TestTrue(TEXT("The hit counts (damage numbers)"), Hit.bApplied);
    TestFalse(TEXT("The piece lives on"), Piece->IsActorBeingDestroyed());

    UCombatDamageSubsystem::DealDamage(nullptr, Piece, 1000000.0f, nullptr);
    TestTrue(TEXT("A piece can deliver the killing blow"), Health->IsDead());
    TestEqual(TEXT("Every piece goes with the boss"), Scene.ActorsOfClass<ABossSlimeFragment>().Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSlamInterruptedTest,
    "GrantMoney.Boss.Slam.CutShortLeavesNothingBehind",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSlamInterruptedTest::RunTest(const FString& Parameters)
{
    {
        // Killed in the air: the circle never goes off.
        BossSlamTest::FSlamScene Scene;
        if (!Scene.Setup(*this))
        {
            return false;
        }
        ATestBossSlime* Boss = Scene.Boss;
        TestTrue(TEXT("Takes off"), Scene.TickUntil([Boss]() { return Boss->GetSlamState().IsAirborne(); }, 3.0f));
        Boss->GetHealth()->ApplyDamage(1000000.0f);
        TestEqual(TEXT("No circle left"), Scene.ActorsOfClass<AGroundTelegraphAttack>().Num(), 0);
        TestEqual(TEXT("No pieces"), Scene.ActorsOfClass<ABossSlimeFragment>().Num(), 0);
    }
    {
        // Removed while split (a forced portal does this).
        BossSlamTest::FSlamScene Scene;
        if (!Scene.Setup(*this))
        {
            return false;
        }
        TestTrue(TEXT("Splits"), Scene.TickToSplit());
        Scene.Boss->Destroy();
        TestEqual(TEXT("The pieces go too"), Scene.ActorsOfClass<ABossSlimeFragment>().Num(), 0);
    }
    {
        // The pieces are removed from outside (GrantMoney.ClearEnemies): the boss just comes back.
        BossSlamTest::FSlamScene Scene;
        if (!Scene.Setup(*this))
        {
            return false;
        }
        TestTrue(TEXT("Crawling"), Scene.TickToCrawl());
        for (ABossSlimeFragment* Piece : Scene.Boss->GetFragments())
        {
            Piece->Destroy();
        }
        Scene.Tick(0.1f);
        TestFalse(TEXT("Not stuck in pieces"), Scene.Boss->GetSplitState().IsActive());
        TestFalse(TEXT("Visible again"), Scene.Boss->IsHidden());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSlamTakesTurnsTest,
    "GrantMoney.Boss.Slam.WaitsForTheLungeComboAndTheCooldown",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSlamTakesTurnsTest::RunTest(const FString& Parameters)
{
    BossSlamTest::FSlamScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }

    ATestBossSlime* Boss = Scene.Boss;
    Boss->SetActorTickEnabled(false);
    Boss->GetCharacterMovement()->SetComponentTickEnabled(false);
    Boss->LungeTriggerRange = 1000.0f;

    // The lunge got there first: the slam waits, however ready it is.
    Boss->AdvanceLunge(0.05f);
    if (!TestTrue(TEXT("Lunge winding up"), Boss->GetLungeState().IsWindingUp()))
    {
        return false;
    }
    Boss->AdvanceSlam(0.05f);
    TestFalse(TEXT("No slam during a lunge"), Boss->IsSlamming());

    // A fresh boss does not open with a slam.
    ATestBossSlime* Fresh = Scene.SpawnEnemy<ATestBossSlime>(FVector(800.0, 500.0, 90.0), Scene.Victim);
    TestTrue(TEXT("The first slam is delayed"), Fresh && Fresh->GetSlamState().CooldownRemaining >= 5.0f);

    // Without pieces it is a plain slam.
    Boss->LungeTriggerRange = 0.0f;
    Fresh->TestTarget = Scene.Victim;
    Fresh->LungeTriggerRange = 0.0f;
    Fresh->FragmentCount = 0;
    Fresh->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Fresh->ReadySlam();
    TestTrue(TEXT("Slams"), Scene.TickUntil([Fresh]() { return Fresh->GetSlamState().Phase == EBruteLeapPhase::Recover; }, 5.0f));
    TestFalse(TEXT("Stays in one piece"), Fresh->GetSplitState().IsActive() || Fresh->IsHidden());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossBlueprintNumbersTest,
    "GrantMoney.Boss.Slam.TheBlueprintBossHasTheNewNumbers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossBlueprintNumbersTest::RunTest(const FString& Parameters)
{
    // The boss in the game is this Blueprint. A number saved in it would win over the one in the code.
    const UClass* Blueprint = LoadClass<ABossSlimeEnemy>(nullptr, TEXT("/Game/Characters/Slime/Boss/BP_BossSlime.BP_BossSlime_C"));
    if (!TestNotNull(TEXT("BP_BossSlime"), Blueprint))
    {
        return false;
    }

    const ABossSlimeEnemy* Used = Blueprint->GetDefaultObject<ABossSlimeEnemy>();
    AddInfo(FString::Printf(TEXT("BP_BossSlime: health %.0f, %d pieces, slam radius %.0f, chase %.2f / %.2f, capsule %.0f."), Used->BossMaxHealth, Used->FragmentCount,
        Used->SlamRadius, Used->SlamChaseSpeed, Used->SkyChaseSpeed, Used->GetCapsuleComponent()->GetScaledCapsuleRadius()));
    TestTrue(FString::Printf(TEXT("Enough health for a ten-minute build-up (%.0f)"), Used->BossMaxHealth), Used->BossMaxHealth >= 15000.0f);
    TestEqual(TEXT("Eight pieces"), Used->FragmentCount, 8);
    TestTrue(TEXT("Both circles follow, slower than the player runs"), Used->SlamChaseSpeed > 0.0f && Used->SlamChaseSpeed < 1.0f && Used->SkyChaseSpeed > 0.0f && Used->SkyChaseSpeed < 1.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossFragmentLeapsWhenStuckTest,
    "GrantMoney.Boss.Slam.APieceHeldUpByAPropLeapsBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossFragmentLeapsWhenStuckTest::RunTest(const FString& Parameters)
{
    // The rule on its own: moving keeps it going, standing still for a whole window does not.
    FBossFragmentProgress Progress;
    Progress.Reset(FVector::ZeroVector);
    bool bStuck = false;
    for (int32 Frame = 1; Frame <= 30; ++Frame)
    {
        bStuck |= Progress.Advance(0.02f, FVector(Frame * 10.0, 0.0, 0.0));
    }
    TestFalse(TEXT("Moving 500 cm/s is not stuck"), bStuck);
    for (int32 Frame = 1; Frame <= 30 && !bStuck; ++Frame)
    {
        bStuck = Progress.Advance(0.02f, FVector(300.0, Frame * 0.5, 0.0));
    }
    TestTrue(TEXT("Pushing into something is"), bStuck);

    // In a world: a wall across the whole map that may not be climbed, like a pushable boulder.
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AActor* Wall = Scene.AddBox(FVector(1400.0, -1000.0, 0.0), FVector(1500.0, 4000.0, 400.0));
    Wall->Tags.Add(AEnemyBase::NoClimbTag);
    const FVector Rally(2000.0, 1500.0, 0.0);

    AActor* Victim = Scene.AddVictim(FVector(300.0, 300.0, 88.0));
    ABossSlimeFragment* Piece = Scene.SpawnEnemy<ABossSlimeFragment>(FVector(1000.0, 1500.0, 30.0), Victim);
    if (!TestNotNull(TEXT("Piece spawned"), Piece))
    {
        return false;
    }
    Piece->BeginCrawl(Rally);

    float Elapsed = 0.0f;
    bool bBack = false;
    for (; Elapsed < 4.0f && !bBack; Elapsed += RosterTest::Step)
    {
        Scene.WorldWrapper.TickTestWorld(RosterTest::Step);
        bBack = Piece->GetPhase() == EBossFragmentPhase::Crawling && FBossSplitMath::IsGathered(Rally, Piece->GetFeetLocation(), 130.0f, 90.0f);
    }

    TestTrue(TEXT("Over the wall and back"), bBack);
    TestTrue(FString::Printf(TEXT("Quickly (took %.2f s)"), Elapsed), Elapsed < 2.0f);
    TestEqual(TEXT("With one leap"), Piece->GetLeaps(), 1);

    // Back, it stays put: standing at the rally point is not being stuck.
    for (int32 Frame = 0; Frame < 50; ++Frame)
    {
        Scene.WorldWrapper.TickTestWorld(RosterTest::Step);
    }
    TestEqual(TEXT("No more leaps once it is back"), Piece->GetLeaps(), 1);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
