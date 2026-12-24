#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ContactDamageComponent.h"
#include "FlyerEnemy.h"
#include "Components/SkeletalMeshComponent.h"
#include "SteppedAnimInstance.h"
#include "StarterWeaponComponent.h"
#include "Tests/EnemyRosterTestScene.h"
#include "XpOrbPickup.h"

// The Flyer (SCRUM-X3): hovering, swooping, dying in one hit and dropping its orb on the ground.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlyerEnemyDefaultsTest,
    "GrantMoney.Enemies.FlyerEnemy.FastAndFragile",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFlyerEnemyDefaultsTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(FVector(1000.0, 1000.0, 200.0));
    if (!TestNotNull(TEXT("Flyer spawned"), Flyer))
    {
        return false;
    }

    TestTrue(TEXT("One starter-weapon orb kills it"), Flyer->GetHealth()->GetMaxHealth() <= GetDefault<UStarterWeaponComponent>()->Damage);
    TestTrue(TEXT("Faster than a brisk walk, slower than the player's 600 cm/s run"), Flyer->MoveSpeed > 400.0f && Flyer->MoveSpeed < 600.0f);
    TestEqual(TEXT("It never climbs"), Flyer->ClimbSpeed, 0.0f);
    TestTrue(TEXT("Its drops go to the ground"), Flyer->bDropPickupsOnGround);
    TestTrue(TEXT("Other pawns pass through it"), Flyer->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap);
    TestTrue(TEXT("It can be targeted like any enemy"), Flyer->CanBeTargeted());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlyerEnemyHoverTest,
    "GrantMoney.Enemies.FlyerEnemy.HoversThenSwoops",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFlyerEnemyHoverTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // Starts on the ground (where a spawner puts it), 20 m from a target that stands still.
    const FVector Start(500.0, 1500.0, 30.0);
    AActor* Victim = Scene.AddVictim(FVector(2500.0, 1500.0, 88.0));
    AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(Start, Victim);
    if (!TestNotNull(TEXT("Flyer spawned"), Flyer))
    {
        return false;
    }
    Flyer->BobAmplitude = 0.0f;

    // The world ticks it for real: movement component, flying mode and all.
    Scene.Tick(1.0f);
    const FVector Cruising = Flyer->GetActorLocation();
    TestTrue(TEXT("It is flying"), Flyer->GetCharacterMovement()->MovementMode == MOVE_Flying);
    TestTrue(FString::Printf(TEXT("It rose to its hover height (Z %.0f)"), Cruising.Z), FMath::IsNearlyEqual(Cruising.Z, Flyer->HoverHeight, 15.0));
    TestTrue(FString::Printf(TEXT("It closed in quickly (X %.0f)"), Cruising.X), Cruising.X > Start.X + 350.0);
    TestTrue(TEXT("In a straight line"), FMath::IsNearlyEqual(Cruising.Y, Start.Y, 5.0));
    TestEqual(TEXT("It is asking for the hover height here"), Flyer->ComputeDesiredZ(), static_cast<double>(Flyer->HoverHeight), 0.5);
    TestEqual(TEXT("No damage from a distance"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);

    // Passing overhead does not hurt: directly above the target but out of vertical reach.
    Flyer->SetActorTickEnabled(false);
    Flyer->SetActorLocation(FVector(2480.0, 1500.0, 88.0 + 200.0));
    Flyer->Tick(0.05f);
    TestTrue(TEXT("Within reach on the ground plane"), Flyer->GetContactDamage()->IsInReach(Victim));
    TestEqual(TEXT("But no contact damage from above"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);
    TestEqual(TEXT("This close it wants to be level with the target"), Flyer->ComputeDesiredZ(), 88.0, 0.5);

    // Left to fly again, it swoops down and hits.
    Flyer->SetActorLocation(FVector(2100.0, 1500.0, Flyer->HoverHeight));
    Flyer->SetActorTickEnabled(true);
    Scene.Tick(2.0f);
    TestTrue(FString::Printf(TEXT("It came down to the target's height (Z %.0f)"), Flyer->GetActorLocation().Z), FMath::Abs(Flyer->GetActorLocation().Z - 88.0) < 40.0);
    TestTrue(TEXT("And its touch hurt"), RosterTest::FScene::HealthOf(Victim)->GetHealth() < 100.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlyerEnemyDropsOnGroundTest,
    "GrantMoney.Enemies.FlyerEnemy.DropsLandOnTheGroundOnAFlatLevel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFlyerEnemyDropsOnGroundTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // High in the air over the flat floor (Z = 0). No map renderer in this world, so the floor is found
    // by tracing down, the same as on a hand-built level.
    const FVector DeathSpot(1200.0, 900.0, 400.0);
    AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(DeathSpot);
    if (!TestNotNull(TEXT("Flyer spawned"), Flyer))
    {
        return false;
    }
    Flyer->SetActorTickEnabled(false);
    Flyer->BonusPickupDrops.Reset();

    TestTrue(TEXT("The flyer dies"), Flyer->GetHealth()->ApplyDamage(1000.0f) > 0.0f);

    const TArray<AXpOrbPickup*> Orbs = Scene.ActorsOfClass<AXpOrbPickup>();
    if (!TestEqual(TEXT("Exactly one orb"), Orbs.Num(), 1))
    {
        return false;
    }

    const FVector OrbLocation = Orbs[0]->GetActorLocation();
    TestTrue(TEXT("Under where it died"), FMath::IsNearlyEqual(OrbLocation.X, DeathSpot.X, 0.1) && FMath::IsNearlyEqual(OrbLocation.Y, DeathSpot.Y, 0.1));
    TestEqual(TEXT("On the ground, not 4 m up"), OrbLocation.Z, static_cast<double>(Flyer->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), 1.0);
    TestEqual(TEXT("Worth the flyer's XP"), Orbs[0]->GetXpValue(), Flyer->XpOrbValue);

    // An ordinary enemy keeps the Module 3 rule on a flat level: the drop is exactly where it died.
    const FVector GroundDeath(600.0, 600.0, 250.0);
    AEnemyBase* Plain = Scene.SpawnEnemy<AEnemyBase>(GroundDeath);
    Plain->SetActorTickEnabled(false);
    Plain->bDropsXpOrb = true;
    Plain->GetHealth()->ApplyDamage(1000.0f);

    bool bFoundPlainOrb = false;
    for (const AXpOrbPickup* Orb : Scene.ActorsOfClass<AXpOrbPickup>())
    {
        bFoundPlainOrb |= Orb->GetActorLocation().Equals(GroundDeath, 0.1);
    }
    TestTrue(TEXT("Other enemies still drop exactly where they died"), bFoundPlainOrb);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlyerEnemyBatTest,
    "GrantMoney.Enemies.FlyerEnemy.IsABatThatFlapsInSteps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFlyerEnemyBatTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(FVector(1000.0, 1000.0, 200.0));
    if (!TestNotNull(TEXT("Flyer spawned"), Flyer))
    {
        return false;
    }

    USkeletalMeshComponent* Body = Flyer->GetMesh();
    TestNotNull(TEXT("Has the bat model"), Body->GetSkeletalMeshAsset());
    if (!TestNotNull(TEXT("Has the wing beat"), Flyer->FlyAnimation.Get()))
    {
        return false;
    }
    TestEqual(TEXT("One beat lasts about half a second"), Flyer->FlyAnimation->GetPlayLength(), 16.0f / 30.0f, 0.02f);

    USteppedAnimInstance* Animation = Cast<USteppedAnimInstance>(Body->GetAnimInstance());
    if (!TestNotNull(TEXT("Through the stepped player"), Animation))
    {
        return false;
    }
    TestTrue(TEXT("Playing the wing beat"), Animation->GetCurrentAsset() == Flyer->FlyAnimation);
    TestTrue(TEXT("On a loop"), Animation->IsLooping());
    TestTrue(TEXT("The model does not collide"), Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    return true;
}

#endif
