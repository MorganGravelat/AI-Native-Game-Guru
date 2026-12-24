#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EnemyProjectile.h"
#include "Tests/EnemyRosterTestScene.h"

// The straight enemy shot (the Archer's arrow, SCRUM-X3) in a real (test) world, stepped by hand.

namespace ProjectileTest
{
    AEnemyProjectile* Fire(RosterTest::FScene& Scene, AActor* Owner, const FVector& Start, const FVector& Direction, float Speed = 800.0f, float Damage = 10.0f, float Lifetime = 3.0f)
    {
        FActorSpawnParameters Params;
        Params.Owner = Owner;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AEnemyProjectile* Projectile = Scene.World()->SpawnActor<AEnemyProjectile>(AEnemyProjectile::StaticClass(), FTransform(Direction.Rotation(), Start), Params);
        if (Projectile)
        {
            // Stepped by hand below, so the world's own tick must not move it a second time.
            Projectile->SetActorTickEnabled(false);
            Projectile->Launch(Direction, Speed, Damage, Lifetime);
        }
        return Projectile;
    }

    // Steps the projectile until it ends or Seconds have passed.
    void Fly(AEnemyProjectile* Projectile, float Seconds)
    {
        for (float Elapsed = 0.0f; Elapsed < Seconds && Projectile->GetEndReason() == EEnemyProjectileEnd::Flying; Elapsed += RosterTest::Step)
        {
            Projectile->Advance(RosterTest::Step);
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyProjectileHitsTargetTest,
    "GrantMoney.Enemies.EnemyProjectile.HitsTheFirstTargetOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyProjectileHitsTargetTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Start(500.0, 1000.0, 90.0);
    AActor* Victim = Scene.AddVictim(FVector(1100.0, 1000.0, 90.0));
    AActor* Behind = Scene.AddVictim(FVector(1300.0, 1000.0, 90.0));

    AEnemyProjectile* Arrow = ProjectileTest::Fire(Scene, nullptr, Start, FVector(1.0, 0.0, 0.0));
    if (!TestNotNull(TEXT("Arrow spawned"), Arrow))
    {
        return false;
    }

    // It travels in a straight line at its speed.
    Arrow->Advance(0.25f);
    TestTrue(TEXT("200 cm after a quarter second at 800 cm/s"), Arrow->GetActorLocation().Equals(Start + FVector(200.0, 0.0, 0.0), 0.5));
    TestEqual(TEXT("Nobody hit yet"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);

    ProjectileTest::Fly(Arrow, 2.0f);
    TestTrue(TEXT("It hit a target"), Arrow->GetEndReason() == EEnemyProjectileEnd::HitTarget);
    TestTrue(TEXT("And was removed"), Arrow->IsActorBeingDestroyed());
    TestEqual(TEXT("The first victim took the damage"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 90.0f);
    TestEqual(TEXT("The one behind was not reached"), RosterTest::FScene::HealthOf(Behind)->GetHealth(), 100.0f);

    // A spent arrow does nothing more.
    Arrow->Advance(1.0f);
    TestEqual(TEXT("No second hit"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 90.0f);

    // A miss: fired past the victims.
    AEnemyProjectile* Miss = ProjectileTest::Fire(Scene, nullptr, Start, FVector(0.0, 1.0, 0.0), 800.0f, 10.0f, 1.0f);
    ProjectileTest::Fly(Miss, 3.0f);
    TestTrue(TEXT("A miss expires with its lifetime"), Miss->GetEndReason() == EEnemyProjectileEnd::Expired);
    TestTrue(TEXT("It flew for about its lifetime (800 cm)"), FMath::IsNearlyEqual(Miss->GetActorLocation().Y, Start.Y + 800.0, 20.0));
    TestTrue(TEXT("Removed"), Miss->IsActorBeingDestroyed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyProjectileBlockedTest,
    "GrantMoney.Enemies.EnemyProjectile.BlockedByWallsNotByEnemies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyProjectileBlockedTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Start(500.0, 1000.0, 90.0);

    // Lane 1 (Y = 1000): a wall between the archer and the victim.
    AActor* Sheltered = Scene.AddVictim(FVector(1300.0, 1000.0, 90.0));
    Scene.AddBox(FVector(900.0, 900.0, 0.0), FVector(950.0, 1100.0, 300.0));

    AEnemyProjectile* Arrow = ProjectileTest::Fire(Scene, nullptr, Start, FVector(1.0, 0.0, 0.0));
    ProjectileTest::Fly(Arrow, 3.0f);
    TestTrue(TEXT("The wall stops the arrow"), Arrow->GetEndReason() == EEnemyProjectileEnd::Blocked);
    TestTrue(TEXT("It stopped at the wall"), Arrow->GetActorLocation().X < 900.0 && Arrow->GetActorLocation().X > 850.0);
    TestEqual(TEXT("The victim behind the wall is safe"), RosterTest::FScene::HealthOf(Sheltered)->GetHealth(), 100.0f);

    // Lane 2 (Y = 2000): another enemy stands between the archer and the victim.
    const FVector Start2(500.0, 2000.0, 90.0);
    AEnemyBase* Shooter = Scene.SpawnEnemy<AEnemyBase>(Start2);
    AEnemyBase* InTheWay = Scene.SpawnEnemy<AEnemyBase>(FVector(900.0, 2000.0, 90.0));
    Shooter->SetActorTickEnabled(false);
    InTheWay->SetActorTickEnabled(false);
    AActor* Exposed = Scene.AddVictim(FVector(1300.0, 2000.0, 90.0));

    AEnemyProjectile* Through = ProjectileTest::Fire(Scene, Shooter, Start2, FVector(1.0, 0.0, 0.0));
    ProjectileTest::Fly(Through, 3.0f);
    TestTrue(TEXT("The arrow reached the victim"), Through->GetEndReason() == EEnemyProjectileEnd::HitTarget);
    TestEqual(TEXT("The enemy in the way was not hurt"), InTheWay->GetHealth()->GetHealth(), InTheWay->GetHealth()->GetMaxHealth());
    TestEqual(TEXT("Nor the shooter"), Shooter->GetHealth()->GetHealth(), Shooter->GetHealth()->GetMaxHealth());
    TestEqual(TEXT("The victim took the hit"), RosterTest::FScene::HealthOf(Exposed)->GetHealth(), 90.0f);

    // An arrow in flight disappears with the enemy that fired it.
    AEnemyProjectile* Orphan = ProjectileTest::Fire(Scene, Shooter, Start2, FVector(0.0, 1.0, 0.0));
    Orphan->Advance(0.1f);
    TestTrue(TEXT("Flying while its owner lives"), Orphan->GetEndReason() == EEnemyProjectileEnd::Flying);
    Shooter->GetHealth()->ApplyDamage(10000.0f);
    Orphan->Advance(0.1f);
    TestTrue(TEXT("Cancelled when its owner dies"), Orphan->GetEndReason() == EEnemyProjectileEnd::Cancelled);
    TestTrue(TEXT("Removed"), Orphan->IsActorBeingDestroyed());
    return true;
}

#endif
