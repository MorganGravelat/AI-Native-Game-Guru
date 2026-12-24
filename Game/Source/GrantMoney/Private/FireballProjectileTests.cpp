#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FireballProjectile.h"
#include "Tests/EnemyRosterTestScene.h"

// The dark wizard's fireball (SCRUM-X13). How a shot flies and what it hits is in EnemyProjectileTests.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFireballProjectileLookTest,
    "GrantMoney.Enemies.FireballProjectile.IsAFlameThatFliesHeadFirst",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFireballProjectileLookTest::RunTest(const FString& Parameters)
{
    const AFireballProjectile* Defaults = GetDefault<AFireballProjectile>();
    TestNotNull(TEXT("The flame model is there"), Defaults->GetFlameMesh()->GetStaticMesh().Get());
    TestEqual(TEXT("The flame itself collides with nothing"), Defaults->GetFlameMesh()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);

    // The model's head is on +Y: it has to stay on the flight's forward, however far the flame has spun.
    for (const float Seconds : { 0.0f, 0.13f, 0.4f, 1.7f })
    {
        const FTransform Pose = Defaults->ComputeFlamePose(Seconds);
        TestTrue(FString::Printf(TEXT("Head first at %.2f s"), Seconds), Pose.TransformVectorNoScale(FVector::YAxisVector).Equals(FVector::ForwardVector, 0.001));
        const double Size = Pose.GetScale3D().X;
        TestTrue(TEXT("It flickers only a little"), FMath::Abs(Size - Defaults->FlameScale) <= Defaults->FlameScale * Defaults->FlickerAmount + 0.001);
    }
    TestFalse(TEXT("It spins"), Defaults->ComputeFlamePose(0.2f).GetRotation().Equals(Defaults->ComputeFlamePose(0.0f).GetRotation(), 0.01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFireballProjectileHitTest,
    "GrantMoney.Enemies.FireballProjectile.HurtsLikeAnyEnemyShot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFireballProjectileHitTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AActor* Victim = Scene.AddVictim(FVector(1100.0, 1000.0, 90.0));
    AFireballProjectile* Fireball = Scene.World()->SpawnActor<AFireballProjectile>(FVector(500.0, 1000.0, 90.0), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Fireball spawned"), Fireball))
    {
        return false;
    }

    Fireball->SetActorTickEnabled(false);
    Fireball->Launch(FVector::ForwardVector, 800.0f, 10.0f, 3.0f);
    for (int32 Frame = 0; Frame < 200 && Fireball->GetEndReason() == EEnemyProjectileEnd::Flying; ++Frame)
    {
        Fireball->Tick(RosterTest::Step);
    }

    TestTrue(TEXT("It hit"), Fireball->GetEndReason() == EEnemyProjectileEnd::HitTarget);
    TestEqual(TEXT("for its damage, once"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 90.0f);
    return true;
}

#endif
