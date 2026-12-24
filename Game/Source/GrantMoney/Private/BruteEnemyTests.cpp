#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BruteEnemy.h"
#include "NiagaraComponent.h"
#include "ContactDamageComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GrantMoneyPlayerCharacter.h"
#include "SteppedAnimInstance.h"
#include "GroundTelegraphAttack.h"
#include "StarterWeaponComponent.h"
#include "Tests/EnemyRosterTestScene.h"

// The Brute's leap and slam (SCRUM-X3). The leap is stepped by hand through AdvanceLeap, which is what
// the brute's Tick calls.

namespace BruteTest
{
    constexpr float Frame = 0.05f;

    // Steps the leap until it reaches Phase (or 10 s have passed). Returns true if it got there.
    bool AdvanceUntil(ABruteEnemy* Brute, EBruteLeapPhase Phase)
    {
        for (int32 Index = 0; Index < 200 && Brute->GetLeapState().Phase != Phase; ++Index)
        {
            Brute->AdvanceLeap(Frame);
        }
        return Brute->GetLeapState().Phase == Phase;
    }

    ABruteEnemy* SpawnBrute(RosterTest::FScene& Scene, const FVector& Location, AActor* Target)
    {
        ABruteEnemy* Brute = Scene.SpawnEnemy<ABruteEnemy>(Location, Target);
        if (Brute)
        {
            Brute->SetActorTickEnabled(false);

            // One hand tick so it has picked up its target.
            Brute->Tick(0.01f);
            Brute->ConsumeMovementInputVector();
        }
        return Brute;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBruteEnemyLeapTest,
    "GrantMoney.Enemies.BruteEnemy.LeapsToAFixedSpotAndSlamsWithoutDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBruteEnemyLeapTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector BruteSpot(800.0, 1500.0, 70.0);
    const FVector VictimSpot(1600.0, 1500.0, 88.0);
    AActor* Victim = Scene.AddVictim(VictimSpot);
    ABruteEnemy* Brute = BruteTest::SpawnBrute(Scene, BruteSpot, Victim);
    if (!TestNotNull(TEXT("Brute spawned"), Brute))
    {
        return false;
    }

    const ABruteEnemy* Defaults = GetDefault<ABruteEnemy>();
    TestEqual(TEXT("The slam does no damage by default"), Defaults->SlamDamage, 0.0f);
    TestTrue(TEXT("It throws other enemies by default, as the boss does"), Defaults->bSlamKnocksBackEnemies);
    TestTrue(TEXT("A dash can dodge it by default"), Defaults->bSlamDodgeableByDash);
    TestTrue(TEXT("Tougher than a slime"), Brute->GetHealth()->GetMaxHealth() > 100.0f);

    // The first-leap delay: it walks first.
    TestTrue(TEXT("Idle at first"), Brute->GetLeapState().IsIdle());
    Brute->AdvanceLeap(0.5f);
    TestTrue(TEXT("Still idle during the first-leap delay"), Brute->GetLeapState().IsIdle());
    TestNull(TEXT("No circle yet"), Brute->GetActiveTelegraph());

    // Windup: stands still, and the landing circle is already on the ground.
    TestTrue(TEXT("Winds up once the delay is over"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Windup));
    AGroundTelegraphAttack* Circle = Brute->GetActiveTelegraph();
    if (!TestNotNull(TEXT("The landing circle appears with the windup"), Circle))
    {
        return false;
    }
    Circle->SetActorTickEnabled(false);

    // 800 cm apart; it lands short by both radii (60 + 34) plus the stand-off (20).
    const FVector ExpectedLanding(1600.0 - 114.0, 1500.0, 0.0);
    TestTrue(FString::Printf(TEXT("The circle is just short of the target (%s)"), *Circle->GetGroundPoint().ToCompactString()), Circle->GetGroundPoint().Equals(ExpectedLanding, 1.0));
    TestEqual(TEXT("Slam radius"), Circle->Radius, Brute->SlamRadius);
    TestEqual(TEXT("The circle fills over the windup plus the flight"), Circle->FuseSeconds, Brute->LeapWindupSeconds + Brute->GetLeapState().AirSeconds, 0.001f);
    TestFalse(TEXT("The circle waits for the brute"), Circle->bDetonateWhenFull);

    Brute->Tick(BruteTest::Frame);
    TestTrue(TEXT("No walking during the windup"), Brute->ConsumeMovementInputVector().IsNearlyZero());
    // (The movement component settles a spawned character a couple of cm above the floor, hence the tolerance.)
    TestTrue(FString::Printf(TEXT("It has not left the ground (%s)"), *Brute->GetActorLocation().ToString()), FMath::IsNearlyEqual(Brute->GetActorLocation().Z, BruteSpot.Z, 5.0));

    // The target moves after the windup started: the circle goes after it, but slower than a player runs.
    Victim->SetActorLocation(VictimSpot + FVector(0.0, 600.0, 0.0));

    TestTrue(TEXT("Takes off"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Airborne));
    const float AirSeconds = Brute->GetLeapState().AirSeconds;
    for (float Elapsed = 0.0f; Elapsed < AirSeconds * 0.5f - 0.001f; Elapsed += 0.01f)
    {
        Brute->AdvanceLeap(0.01f);
    }
    TestTrue(TEXT("Still in the air at half time"), Brute->GetLeapState().IsAirborne());
    TestTrue(FString::Printf(TEXT("High above the ground mid-leap (Z %.0f)"), Brute->GetActorLocation().Z), Brute->GetActorLocation().Z > BruteSpot.Z + Brute->LeapApexHeight * 0.9);
    TestTrue(TEXT("About halfway across"), FMath::IsNearlyEqual(Brute->GetActorLocation().X, (BruteSpot.X + ExpectedLanding.X) * 0.5, 80.0));
    const FVector MidLeap = Circle->GetGroundPoint();
    TestTrue(FString::Printf(TEXT("The circle follows (Y %.0f)"), MidLeap.Y), MidLeap.Y > 1600.0);
    TestTrue(TEXT("at no more than 60% of running speed"), FVector::Dist2D(MidLeap, ExpectedLanding) <= 360.0 * (Brute->LeapWindupSeconds + AirSeconds) + 1.0);
    TestEqual(TEXT("Nobody is hurt or thrown before it lands"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);
    TestFalse(TEXT("The circle has not gone off"), Circle->HasDetonated());

    TestTrue(TEXT("Lands"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Recover));
    TestTrue(TEXT("Exactly where the circle is by then"), Brute->GetActorLocation().Equals(Circle->GetGroundPoint() + FVector(0.0, 0.0, 70.0), 1.0));
    TestTrue(TEXT("which is further than it was in mid-leap"), Circle->GetGroundPoint().Y > MidLeap.Y);
    TestTrue(TEXT("The circle went off on landing"), Circle->HasDetonated());
    TestNotNull(TEXT("Has its landing effect"), Brute->SlamEffect.Get());
    TestEqual(TEXT("One puff of dust and stones on landing"), Brute->GetSlamEffectsPlayed(), 1);
    TestTrue(FString::Printf(TEXT("On the ground where it hit (%s)"), *Brute->GetLastSlamEffectLocation().ToCompactString()), Brute->GetLastSlamEffectLocation().Equals(Circle->GetGroundPoint(), 1.0));
    // Headless runs have no graphics, so Unreal spawns no particles there; with graphics it is at that spot.
    if (const UNiagaraComponent* Effect = Brute->GetLastSlamEffect())
    {
        TestTrue(TEXT("The effect is at that spot"), Effect->GetComponentLocation().Equals(Circle->GetGroundPoint(), 1.0));
    }
    TestNull(TEXT("The brute has let go of the circle"), Brute->GetActiveTelegraph());
    TestEqual(TEXT("The slam still does no damage"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f);

    // Recovery, then the cooldown: no immediate second leap even with the target in range.
    Victim->SetActorLocation(Brute->GetActorLocation() + FVector(0.0, 700.0, 18.0));
    Brute->Tick(BruteTest::Frame);
    TestTrue(TEXT("Stands still while recovering"), Brute->ConsumeMovementInputVector().IsNearlyZero());
    TestTrue(TEXT("Recovers"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Idle));
    Brute->AdvanceLeap(Brute->LeapCooldownSeconds * 0.5f);
    TestTrue(TEXT("Walks during the cooldown instead of leaping again"), Brute->GetLeapState().IsIdle());
    Brute->Tick(BruteTest::Frame);
    TestFalse(TEXT("And it does walk"), Brute->ConsumeMovementInputVector().IsNearlyZero());
    TestTrue(TEXT("Leaps again after the cooldown"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Windup));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBruteEnemySlamTest,
    "GrantMoney.Enemies.BruteEnemy.SlamThrowsThePlayerAndStaysOnTheMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBruteEnemySlamTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // A real player, standing still on the floor.
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AGrantMoneyPlayerCharacter* Player = Scene.World()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(FVector(1600.0, 1500.0, 100.0)), Params);
    if (!TestNotNull(TEXT("Player spawned"), Player))
    {
        return false;
    }
    Player->GetCharacterMovement()->bRunPhysicsWithNoController = true;
    Player->GetCharacterMovement()->SetDefaultMovementMode();
    Player->GetStarterWeapon()->TargetRange = 0.0f;
    Scene.Tick(0.5f);
    const float HealthBefore = Player->GetHealth()->GetHealth();

    ABruteEnemy* Brute = BruteTest::SpawnBrute(Scene, FVector(800.0, 1500.0, 70.0), Player);
    if (!TestNotNull(TEXT("Brute spawned"), Brute))
    {
        return false;
    }

    // Another enemy near the landing spot: not hurt, and not moved unless the option is on.
    AEnemyBase* Bystander = Scene.SpawnEnemy<AEnemyBase>(FVector(1500.0, 1650.0, 90.0));
    Bystander->SetActorTickEnabled(false);

    TestTrue(TEXT("Winds up"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Windup));
    AGroundTelegraphAttack* Circle = Brute->GetActiveTelegraph();
    if (!TestNotNull(TEXT("Landing circle"), Circle))
    {
        return false;
    }
    Circle->SetActorTickEnabled(false);

    // While it is winding up or in the air its touch does not hurt.
    TestTrue(TEXT("Lands"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Recover));
    TestTrue(TEXT("The slam went off"), Circle->HasDetonated());
    TestEqual(TEXT("It threw the player and the enemy next to them"), Circle->GetKnockedBackCount(), 2);
    TestEqual(TEXT("It damaged nobody"), Circle->GetDamagedCount(), 0);

    Scene.WorldWrapper.TickTestWorld(RosterTest::Step);
    const FVector Velocity = Player->GetCharacterMovement()->Velocity;
    TestTrue(FString::Printf(TEXT("The player is thrown away from the landing spot (velocity X %.0f)"), Velocity.X), Velocity.X > 800.0);
    TestTrue(TEXT("And up"), Velocity.Z > 300.0);
    TestEqual(TEXT("The player's health is untouched"), Player->GetHealth()->GetHealth(), HealthBefore);
    TestEqual(TEXT("The other enemy is not hurt"), Bystander->GetHealth()->GetHealth(), Bystander->GetHealth()->GetMaxHealth());

    // Landing never leaves the map: a target standing off the playable area (X ends at 2950).
    AActor* OffMap = Scene.AddVictim(FVector(3300.0, 2500.0, 88.0));
    ABruteEnemy* EdgeBrute = BruteTest::SpawnBrute(Scene, FVector(2600.0, 2500.0, 70.0), OffMap);
    TestTrue(TEXT("The edge brute winds up"), BruteTest::AdvanceUntil(EdgeBrute, EBruteLeapPhase::Windup));
    if (AGroundTelegraphAttack* EdgeCircle = EdgeBrute->GetActiveTelegraph())
    {
        EdgeCircle->SetActorTickEnabled(false);
        const FVector Landing = EdgeCircle->GetGroundPoint();
        TestTrue(FString::Printf(TEXT("The landing spot is on the map (X %.0f)"), Landing.X), Scene.Arena.IsFootprintPlayable(Landing, 60.0f));
        TestTrue(TEXT("And still toward the target"), Landing.X > 2600.0);
    }
    else
    {
        AddError(TEXT("The edge brute made no landing circle."));
    }

    // Killed in mid-leap: the circle goes with it and never lands.
    TestTrue(TEXT("The edge brute takes off"), BruteTest::AdvanceUntil(EdgeBrute, EBruteLeapPhase::Airborne));
    AGroundTelegraphAttack* Doomed = EdgeBrute->GetActiveTelegraph();
    EdgeBrute->GetHealth()->ApplyDamage(10000.0f);
    TestTrue(TEXT("A brute killed in the air takes its circle with it"), Doomed && Doomed->IsActorBeingDestroyed());
    TestFalse(TEXT("And it never went off"), Doomed && Doomed->HasDetonated());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBruteEnemyShoveEnemiesTest,
    "GrantMoney.Enemies.BruteEnemy.ShovesOtherEnemies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBruteEnemyShoveEnemiesTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AActor* Victim = Scene.AddVictim(FVector(1600.0, 1500.0, 88.0));
    ABruteEnemy* Brute = BruteTest::SpawnBrute(Scene, FVector(800.0, 1500.0, 70.0), Victim);
    AEnemyBase* Bystander = Scene.SpawnEnemy<AEnemyBase>(FVector(1500.0, 1650.0, 90.0));
    if (!TestNotNull(TEXT("Brute spawned"), Brute) || !TestNotNull(TEXT("Bystander spawned"), Bystander))
    {
        return false;
    }
    Bystander->SetActorTickEnabled(false);
    Brute->bSlamKnocksBackEnemies = true;
    Brute->SlamDamage = 12.0f;

    TestTrue(TEXT("Winds up"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Windup));
    AGroundTelegraphAttack* Circle = Brute->GetActiveTelegraph();
    if (!TestNotNull(TEXT("Landing circle"), Circle))
    {
        return false;
    }
    Circle->SetActorTickEnabled(false);
    TestTrue(TEXT("Lands"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Recover));

    // Victim (a plain actor, cannot be thrown) is damaged because SlamDamage was set; the enemy is thrown
    // but never damaged; the brute itself is neither.
    TestEqual(TEXT("With SlamDamage set, the target in the circle is hurt"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 88.0f);
    TestEqual(TEXT("The other enemy was shoved"), Circle->GetKnockedBackCount(), 1);
    TestEqual(TEXT("But not hurt"), Bystander->GetHealth()->GetHealth(), Bystander->GetHealth()->GetMaxHealth());
    TestEqual(TEXT("The brute does not hurt itself"), Brute->GetHealth()->GetHealth(), Brute->GetHealth()->GetMaxHealth());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBruteEnemyPlayerKnockbackTest,
    "GrantMoney.Enemies.BruteEnemy.PlayerKnockbackIsReducedAndRefusedMidLeap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBruteEnemyPlayerKnockbackTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AActor* Victim = Scene.AddVictim(FVector(1600.0, 1500.0, 88.0));
    ABruteEnemy* Brute = BruteTest::SpawnBrute(Scene, FVector(800.0, 1500.0, 70.0), Victim);
    if (!TestNotNull(TEXT("Brute spawned"), Brute))
    {
        return false;
    }

    // SCRUM-X4: player attacks (the shockwave, the dash strike) shove enemies through ApplyKnockback.
    // The brute is heavy: it takes less than half of the launch.
    TestEqual(TEXT("Heavy"), Brute->KnockbackScale, 0.4f);
    TestTrue(TEXT("Walking: it can be shoved"), Brute->ApplyKnockback(FVector(1000.0, 0.0, 500.0)));
    TestTrue(TEXT("...by its knockback scale"), Brute->GetCharacterMovement()->PendingLaunchVelocity.Equals(FVector(400.0, 0.0, 200.0), 0.5));
    Brute->GetCharacterMovement()->PendingLaunchVelocity = FVector::ZeroVector;

    // Once the leap has started nothing knocks it out of it: not winding up, not in the air.
    TestTrue(TEXT("Winds up"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Windup));
    TestFalse(TEXT("Winding up: the shove is refused"), Brute->ApplyKnockback(FVector(1000.0, 0.0, 500.0)));

    TestTrue(TEXT("Takes off"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Airborne));
    TestFalse(TEXT("In the air: the shove is refused"), Brute->ApplyKnockback(FVector(1000.0, 0.0, 500.0)));
    TestTrue(TEXT("Nothing was queued"), Brute->GetCharacterMovement()->PendingLaunchVelocity.IsNearlyZero());
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBruteEnemyOgreSlamTest,
    "GrantMoney.Enemies.BruteEnemy.IsAnOgreWhoseBellyFlopFitsTheLeap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBruteEnemyOgreSlamTest::RunTest(const FString& Parameters)
{
    const ABruteEnemy* Defaults = GetDefault<ABruteEnemy>();
    const USkeletalMesh* Model = Defaults->GetMesh()->GetSkeletalMeshAsset();
    if (!TestNotNull(TEXT("The ogre model is there"), Model))
    {
        return false;
    }
    for (const UAnimSequenceBase* Animation : { Defaults->IdleAnimation.Get(), Defaults->WalkAnimation.Get(), Defaults->RunAnimation.Get(), Defaults->SlamAnimation.Get() })
    {
        if (TestNotNull(TEXT("Every animation is there"), Animation))
        {
            TestTrue(FString::Printf(TEXT("%s fits the model"), *Animation->GetName()), Animation->GetSkeleton() == Model->GetSkeleton());
        }
    }
    if (!Defaults->SlamAnimation)
    {
        return false;
    }
    TestTrue(TEXT("Take-off, then impact, then the end"), Defaults->SlamTakeoffSeconds < Defaults->SlamImpactSeconds && Defaults->SlamImpactSeconds < Defaults->SlamAnimation->GetPlayLength());
    TestTrue(TEXT("Further and higher than before"), Defaults->LeapMaxRange >= 1500.0f && Defaults->LeapApexHeight >= 600.0f);

    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }
    AActor* Victim = Scene.AddVictim(FVector(2000.0, 1500.0, 88.0));
    ABruteEnemy* Brute = BruteTest::SpawnBrute(Scene, FVector(800.0, 1500.0, 70.0), Victim);
    if (!TestNotNull(TEXT("Brute spawned"), Brute))
    {
        return false;
    }

    auto AnimTime = [Brute]()
    {
        const USteppedAnimInstance* Instance = Cast<USteppedAnimInstance>(Brute->GetMesh()->GetAnimInstance());
        return Instance ? Instance->GetCurrentTime() : -1.0f;
    };
    // As a frame does it: the leap, the animation's time, and the pose (which is when the engine applies the time).
    auto Step = [Brute](float Seconds)
    {
        Brute->AdvanceLeap(Seconds);
        Brute->GetMesh()->TickAnimation(Seconds, false);
        Brute->GetMesh()->RefreshBoneTransforms();
    };
    // Steps until the phase changes and returns the animation time of the last frame before the change.
    auto StepThrough = [Brute, &Step, &AnimTime](EBruteLeapPhase Phase)
    {
        float Last = AnimTime();
        for (int32 Frame = 0; Frame < 500 && Brute->GetLeapState().Phase == Phase; ++Frame)
        {
            Last = AnimTime();
            Step(0.02f);
        }
        return Last;
    };

    TestTrue(TEXT("Winds up"), BruteTest::AdvanceUntil(Brute, EBruteLeapPhase::Windup));
    if (AGroundTelegraphAttack* Circle = Brute->GetActiveTelegraph())
    {
        Circle->SetActorTickEnabled(false);
    }
    TestTrue(TEXT("Playing the body slam"), Brute->GetPlayingAnimation() == Brute->SlamAnimation);
    TestTrue(TEXT("with the stepped retro look"), Brute->GetMesh()->GetAnimInstance() && Brute->GetMesh()->GetAnimInstance()->IsA<USteppedAnimInstance>());

    const float BeforeTakeoff = StepThrough(EBruteLeapPhase::Windup);
    TestEqual(TEXT("The crouch ends as it leaves the ground"), BeforeTakeoff, Brute->SlamTakeoffSeconds, 0.06f);
    const float BeforeImpact = StepThrough(EBruteLeapPhase::Airborne);
    TestEqual(TEXT("The flight ends as it hits the ground, whatever the length of the leap"), BeforeImpact, Brute->SlamImpactSeconds, 0.06f);
    const float BeforeWalking = StepThrough(EBruteLeapPhase::Recover);
    TestTrue(FString::Printf(TEXT("Up on its feet when it walks again (%.2f of %.2f s)"), BeforeWalking, Brute->SlamAnimation->GetPlayLength()), BeforeWalking >= Brute->SlamAnimation->GetPlayLength() - 0.06f);
    return true;
}

#endif
