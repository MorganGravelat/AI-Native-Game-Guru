#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArcherEnemy.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnemySpawner.h"
#include "Engine/SkeletalMesh.h"
#include "FireballProjectile.h"
#include "SteppedAnimInstance.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArcherEnemyWizardLookTest,
    "GrantMoney.Enemies.ArcherEnemy.IsTheDarkWizardWithEveryAnimation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArcherEnemyWizardLookTest::RunTest(const FString& Parameters)
{
    const AArcherEnemy* Wizard = GetDefault<AArcherEnemy>();
    const USkeletalMesh* Body = Wizard->GetMesh()->GetSkeletalMeshAsset();
    if (!TestNotNull(TEXT("The wizard model is there"), Body))
    {
        return false;
    }

    TestTrue(TEXT("It has the hand the flame hangs from"), Wizard->GetMesh()->GetBoneIndex(TEXT("RightHand")) != INDEX_NONE || Body->GetRefSkeleton().FindBoneIndex(TEXT("RightHand")) != INDEX_NONE);
    for (const UAnimSequenceBase* Animation : { Wizard->IdleAnimation.Get(), Wizard->WalkAnimation.Get(), Wizard->RunAnimation.Get(), Wizard->CastAnimation.Get(), Wizard->DeathAnimation.Get() })
    {
        if (TestNotNull(TEXT("Every animation is there"), Animation))
        {
            TestTrue(FString::Printf(TEXT("%s fits the model"), *Animation->GetName()), Animation->GetSkeleton() == Body->GetSkeleton());
        }
    }

    TestTrue(TEXT("The throw is inside the cast"), Wizard->CastAnimation && Wizard->CastReleaseSeconds < Wizard->CastAnimation->GetPlayLength());
    TestTrue(TEXT("The body stays for the whole fall"), Wizard->DeathAnimation && Wizard->DeathCleanupDelay >= Wizard->DeathAnimation->GetPlayLength());
    TestTrue(TEXT("It throws fireballs"), Wizard->ProjectileClass.Get() == AFireballProjectile::StaticClass());
    TestTrue(TEXT("The debug command knows both names"), AEnemySpawner::FindEnemyClassByName(TEXT("wizard")) == AEnemySpawner::FindEnemyClassByName(TEXT("Archer")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArcherEnemyPoseTest,
    "GrantMoney.Enemies.ArcherEnemy.PoseFollowsWhatItDoes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArcherEnemyPoseTest::RunTest(const FString& Parameters)
{
    const AArcherEnemy* Defaults = GetDefault<AArcherEnemy>();
    TestTrue(TEXT("Standing"), Defaults->SelectPose(false, -1.0f, 0.0f) == EWizardPose::Idle);
    TestTrue(TEXT("At its normal speed it walks"), Defaults->SelectPose(false, -1.0f, Defaults->MoveSpeed) == EWizardPose::Walk);
    TestTrue(TEXT("Faster, it runs"), Defaults->SelectPose(false, -1.0f, 400.0f) == EWizardPose::Run);
    TestTrue(TEXT("Aiming is the wind-up"), Defaults->SelectPose(true, -1.0f, 0.0f) == EWizardPose::Cast);
    TestTrue(TEXT("Just after the throw it follows through, even when it moves"), Defaults->SelectPose(false, 0.1f, 200.0f) == EWizardPose::Cast);
    TestTrue(TEXT("Then it walks on"), Defaults->SelectPose(false, 0.6f, 200.0f) == EWizardPose::Walk);
    TestTrue(TEXT("Standing, it finishes the gesture"), Defaults->SelectPose(false, 0.6f, 0.0f) == EWizardPose::Cast);
    TestTrue(TEXT("and then stands"), Defaults->SelectPose(false, 5.0f, 0.0f) == EWizardPose::Idle);

    // In a world: the flame grows in the hand while it aims and is gone once the fireball has left.
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector Spot(1000.0, 1500.0, 76.0);
    AActor* Victim = Scene.AddVictim(Spot + FVector(800.0, 0.0, 12.0));
    AArcherEnemy* Wizard = Scene.SpawnEnemy<AArcherEnemy>(Spot, Victim);
    if (!TestNotNull(TEXT("Wizard spawned"), Wizard))
    {
        return false;
    }
    Wizard->SetActorTickEnabled(false);
    TestFalse(TEXT("No flame before the first aim"), Wizard->GetHandFlame()->IsVisible());

    for (int32 Frame = 0; Frame < 200 && !Wizard->GetShotState().bAiming; ++Frame)
    {
        Wizard->Tick(0.05f);
        Wizard->ConsumeMovementInputVector();
    }
    Wizard->Tick(0.05f);
    const double EarlySize = Wizard->GetHandFlame()->GetRelativeScale3D().X;
    TestTrue(TEXT("Winding up"), Wizard->GetPose() == EWizardPose::Cast && Wizard->GetHandFlame()->IsVisible());
    Wizard->Tick(0.2f);
    TestTrue(TEXT("The flame grows"), Wizard->GetHandFlame()->GetRelativeScale3D().X > EarlySize);

    ArcherTest::TickUntilShots(Wizard, 1);
    TestTrue(TEXT("A fireball left"), Wizard->GetLastProjectile() && Wizard->GetLastProjectile()->IsA<AFireballProjectile>());
    TestFalse(TEXT("and the hand is empty"), Wizard->GetHandFlame()->IsVisible());
    TestTrue(TEXT("Following through"), Wizard->GetPose() == EWizardPose::Cast);
    const USteppedAnimInstance* Animation = Cast<USteppedAnimInstance>(Wizard->GetMesh()->GetAnimInstance());
    if (TestNotNull(TEXT("It has the stepped retro look"), Animation))
    {
        TestEqual(TEXT("The hand lets go exactly when the fireball leaves"), Animation->GetCurrentTime(), Wizard->CastReleaseSeconds, 0.001f);
    }

    RosterTest::FScene::HealthOf(Wizard)->ApplyDamage(1000.0f, nullptr);
    TestTrue(TEXT("Killed, it falls"), Wizard->GetPose() == EWizardPose::Death);
    TestFalse(TEXT("and is not removed at once"), Wizard->IsActorBeingDestroyed());
    return true;
}

#endif
