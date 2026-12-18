#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DashComponent.h"
#include "GrantMoneyPlayerCharacter.h"
#include "GroundTelegraphAttack.h"
#include "RunController.h"
#include "StarterWeaponComponent.h"
#include "Tests/EnemyRosterTestScene.h"

// The red circle that fills up and then lands (SCRUM-X3), in a real (test) world.

namespace TelegraphTest
{
    AGroundTelegraphAttack* SpawnTelegraph(RosterTest::FScene& Scene, AActor* Owner, const FVector& GroundPoint)
    {
        FActorSpawnParameters Params;
        Params.Owner = Owner;
        return Scene.World()->SpawnActor<AGroundTelegraphAttack>(AGroundTelegraphAttack::StaticClass(), FTransform(GroundPoint), Params);
    }

    // A real player character standing still at Location, set up as in the dash tests (no controller in a
    // test world, so the movement component is told to simulate anyway).
    AGrantMoneyPlayerCharacter* SpawnPlayer(RosterTest::FScene& Scene, const FVector& Location)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AGrantMoneyPlayerCharacter* Player = Scene.World()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(Location), Params);
        if (Player)
        {
            Player->GetCharacterMovement()->bRunPhysicsWithNoController = true;
            Player->GetCharacterMovement()->SetDefaultMovementMode();
            Player->GetStarterWeapon()->TargetRange = 0.0f;
        }
        return Player;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGroundTelegraphDamagesInsideOnceTest,
    "GrantMoney.Enemies.GroundTelegraphAttack.DamagesOnlyInsideAndOnlyOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGroundTelegraphDamagesInsideOnceTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Centre(1000.0, 1000.0, 0.0);
    AActor* Inside = Scene.AddVictim(Centre + FVector(100.0, 0.0, 88.0));
    AActor* Outside = Scene.AddVictim(Centre + FVector(400.0, 0.0, 88.0));
    AEnemyBase* Bystander = Scene.SpawnEnemy<AEnemyBase>(Centre + FVector(-80.0, 0.0, 90.0));
    Bystander->SetActorTickEnabled(false);

    AGroundTelegraphAttack* Telegraph = TelegraphTest::SpawnTelegraph(Scene, nullptr, Centre);
    if (!TestNotNull(TEXT("Telegraph spawned"), Telegraph))
    {
        return false;
    }

    Telegraph->Radius = 170.0f;
    Telegraph->FuseSeconds = 1.0f;
    Telegraph->Damage = 15.0f;
    Telegraph->ImpactFlashSeconds = 0.2f;
    Telegraph->Begin(Centre);

    Telegraph->Advance(0.5f);
    TestEqual(TEXT("Half full at half the fuse"), Telegraph->GetFillAlpha(), 0.5f, 0.001f);
    TestFalse(TEXT("Not landed yet"), Telegraph->HasDetonated());
    TestEqual(TEXT("Nobody is hurt while it fills"), RosterTest::FScene::HealthOf(Inside)->GetHealth(), 100.0f);

    Telegraph->Advance(0.5f);
    TestTrue(TEXT("Landed when full"), Telegraph->HasDetonated());
    TestEqual(TEXT("The victim inside takes the damage"), RosterTest::FScene::HealthOf(Inside)->GetHealth(), 85.0f);
    TestEqual(TEXT("The victim outside takes none"), RosterTest::FScene::HealthOf(Outside)->GetHealth(), 100.0f);
    TestEqual(TEXT("An enemy inside the circle is not hurt"), Bystander->GetHealth()->GetHealth(), Bystander->GetHealth()->GetMaxHealth());
    TestEqual(TEXT("Exactly one target was damaged"), Telegraph->GetDamagedCount(), 1);

    // Still on screen (the impact flash) but spent.
    Telegraph->Advance(0.1f);
    TestEqual(TEXT("No second hit during the flash"), RosterTest::FScene::HealthOf(Inside)->GetHealth(), 85.0f);
    TestEqual(TEXT("Detonate again does nothing"), Telegraph->Detonate(), 0);
    TestEqual(TEXT("Still one hit"), RosterTest::FScene::HealthOf(Inside)->GetHealth(), 85.0f);

    Telegraph->Advance(0.2f);
    TestTrue(TEXT("Removed after the flash"), Telegraph->IsActorBeingDestroyed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGroundTelegraphMovingOutTest,
    "GrantMoney.Enemies.GroundTelegraphAttack.MovingOutAvoidsIt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGroundTelegraphMovingOutTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Centre(1000.0, 1000.0, 0.0);
    AActor* Victim = Scene.AddVictim(Centre + FVector(0.0, 0.0, 88.0));

    AGroundTelegraphAttack* Telegraph = TelegraphTest::SpawnTelegraph(Scene, nullptr, Centre);
    Telegraph->Radius = 170.0f;
    Telegraph->FuseSeconds = 1.0f;
    Telegraph->Begin(Centre);

    // Ticked by the world this time, to show the fuse really runs on world time.
    Scene.Tick(0.6f);
    TestFalse(TEXT("Still filling after 0.6 s"), Telegraph->HasDetonated());

    // The victim walks out before it lands.
    Victim->SetActorLocation(Centre + FVector(260.0, 0.0, 88.0));
    Scene.Tick(0.6f);
    TestTrue(TEXT("It landed"), Telegraph->HasDetonated() || Telegraph->IsActorBeingDestroyed());
    TestEqual(TEXT("A victim that left the circle is unharmed"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGroundTelegraphCancelTest,
    "GrantMoney.Enemies.GroundTelegraphAttack.CancelledWhenOwnerDiesOrRunEnds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGroundTelegraphCancelTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Centre(1000.0, 1000.0, 0.0);
    AActor* Victim = Scene.AddVictim(Centre + FVector(0.0, 0.0, 88.0));

    // Owner dies while the circle fills.
    AEnemyBase* Owner = Scene.SpawnEnemy<AEnemyBase>(FVector(300.0, 300.0, 90.0));
    Owner->SetActorTickEnabled(false);
    AGroundTelegraphAttack* Telegraph = TelegraphTest::SpawnTelegraph(Scene, Owner, Centre);
    Telegraph->FuseSeconds = 1.0f;
    Telegraph->Begin(Centre);
    Telegraph->Advance(0.5f);

    Owner->GetHealth()->ApplyDamage(10000.0f);
    Telegraph->Advance(0.6f);
    TestTrue(TEXT("The circle goes when its owner dies"), Telegraph->IsActorBeingDestroyed());
    TestFalse(TEXT("And never lands"), Telegraph->HasDetonated());
    TestEqual(TEXT("The victim is unharmed"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);

    // With bCancelIfOwnerDies off the attack still lands.
    AEnemyBase* SecondOwner = Scene.SpawnEnemy<AEnemyBase>(FVector(300.0, 500.0, 90.0));
    SecondOwner->SetActorTickEnabled(false);
    AGroundTelegraphAttack* Stubborn = TelegraphTest::SpawnTelegraph(Scene, SecondOwner, Centre);
    Stubborn->FuseSeconds = 1.0f;
    Stubborn->Damage = 15.0f;
    Stubborn->bCancelIfOwnerDies = false;
    Stubborn->Begin(Centre);
    SecondOwner->GetHealth()->ApplyDamage(10000.0f);
    Stubborn->Advance(1.1f);
    TestTrue(TEXT("It lands anyway when told to outlive its owner"), Stubborn->HasDetonated());
    TestEqual(TEXT("And hurts"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 85.0f);

    // The run ends while a circle fills.
    ARunController* Run = Scene.World()->SpawnActor<ARunController>();
    Run->StartDelaySeconds = 0.0f;
    Run->StartRun();
    Run->AdvanceRun(1.0f);

    AGroundTelegraphAttack* Late = TelegraphTest::SpawnTelegraph(Scene, nullptr, Centre);
    Late->FuseSeconds = 1.0f;
    Late->Begin(Centre);
    Late->Advance(0.5f);
    TestFalse(TEXT("Fine while the run is active"), Late->IsActorBeingDestroyed());

    TestTrue(TEXT("The run is lost"), Run->RequestLoss());
    Late->Advance(0.6f);
    TestTrue(TEXT("The circle goes when the run is over"), Late->IsActorBeingDestroyed());
    TestEqual(TEXT("No damage after the run ended"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 85.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGroundTelegraphKnockbackTest,
    "GrantMoney.Enemies.GroundTelegraphAttack.KnockbackThrowsThePlayerWithoutDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGroundTelegraphKnockbackTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Centre(1000.0, 1000.0, 0.0);
    AGrantMoneyPlayerCharacter* Player = TelegraphTest::SpawnPlayer(Scene, Centre + FVector(120.0, 0.0, 100.0));
    if (!TestNotNull(TEXT("Player spawned"), Player))
    {
        return false;
    }

    // Let it settle on the floor.
    Scene.Tick(0.5f);
    const float HealthBefore = Player->GetHealth()->GetHealth();

    auto MakeSlam = [&Scene, &Centre]()
    {
        AGroundTelegraphAttack* Slam = TelegraphTest::SpawnTelegraph(Scene, nullptr, Centre);
        Slam->Radius = 320.0f;
        Slam->FuseSeconds = 0.5f;
        Slam->Damage = 0.0f;
        Slam->KnockbackSpeed = 1100.0f;
        Slam->KnockbackUpSpeed = 550.0f;
        Slam->bDetonateWhenFull = false;
        Slam->Begin(Centre);
        return Slam;
    };

    // Owner-triggered: a full circle waits for Detonate.
    AGroundTelegraphAttack* Slam = MakeSlam();
    Slam->Advance(2.0f);
    TestFalse(TEXT("A slam circle does not go off by itself"), Slam->HasDetonated());

    // A dash that grants immunity dodges the throw.
    TestTrue(TEXT("Dash"), Player->GetDash()->RequestDash(FVector(0.0, 1.0, 0.0)));
    TestTrue(TEXT("Immune while dashing"), Player->GetDash()->IsDashInvulnerable());
    TestEqual(TEXT("Nobody is thrown"), Slam->Detonate(), 0);
    TestTrue(TEXT("Still dashing"), Player->GetDash()->IsDashing());

    // Back in the circle, standing: thrown away from the centre and up, with no damage.
    Player->GetDash()->CancelDash();
    Player->GetDash()->ResetDash();
    Player->SetActorLocation(Centre + FVector(120.0, 0.0, Player->GetActorLocation().Z));
    Player->GetCharacterMovement()->Velocity = FVector::ZeroVector;

    Slam = MakeSlam();
    TestEqual(TEXT("The player is thrown"), Slam->Detonate(), 1);
    TestEqual(TEXT("One knockback"), Slam->GetKnockedBackCount(), 1);
    TestEqual(TEXT("No damage dealt"), Slam->GetDamagedCount(), 0);

    Scene.WorldWrapper.TickTestWorld(RosterTest::Step);
    const FVector Velocity = Player->GetCharacterMovement()->Velocity;
    TestTrue(FString::Printf(TEXT("Thrown away from the centre (velocity X %.0f)"), Velocity.X), Velocity.X > 900.0);
    TestTrue(TEXT("And upward"), Velocity.Z > 400.0);
    TestEqual(TEXT("Health is untouched: the slam only moves"), Player->GetHealth()->GetHealth(), HealthBefore);
    return true;
}

#endif
