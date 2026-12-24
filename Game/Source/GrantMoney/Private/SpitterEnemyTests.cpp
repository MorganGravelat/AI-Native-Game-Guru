#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GroundTelegraphAttack.h"
#include "SteppedAnimInstance.h"
#include "SpitterEnemy.h"
#include "Tests/EnemyRosterTestScene.h"

// The Spitter, now the Mole (SCRUM-X3, X13): where it aims, the circle it leaves there, and digging in and running.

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMoleBehaviourTest,
    "GrantMoney.Enemies.SpitterEnemy.MoleDigsInFiresAndRunsWhenReached",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMoleBehaviourTest::RunTest(const FString& Parameters)
{
    FMoleSettings S;
    S.PanicDistance = 750.0f;
    S.DigDistance = 1900.0f;
    S.FleeToDistance = 1400.0f;
    S.LeaveDistance = 2500.0f;
    S.DigSeconds = 0.8f;
    S.SurfaceSeconds = 0.9f;
    S.MaxFleeSeconds = 4.0f;
    using M = FMoleBehaviour;

    TestTrue(TEXT("Far away: walks in"), M::Next(EMoleState::Walking, 0.0f, 2200.0f, true, S) == EMoleState::Walking);
    TestTrue(TEXT("No target: keeps walking"), M::Next(EMoleState::Walking, 0.0f, 100.0f, false, S) == EMoleState::Walking);
    TestTrue(TEXT("Close enough: digs in"), M::Next(EMoleState::Walking, 0.0f, 1800.0f, true, S) == EMoleState::Digging);
    TestTrue(TEXT("Still digging"), M::Next(EMoleState::Digging, 0.5f, 1800.0f, true, S) == EMoleState::Digging);
    TestTrue(TEXT("Dug in"), M::Next(EMoleState::Digging, 0.8f, 1800.0f, true, S) == EMoleState::Burrowed);
    TestTrue(TEXT("Stays in the ground while the player is in range"), M::Next(EMoleState::Burrowed, 9.0f, 1000.0f, true, S) == EMoleState::Burrowed);
    TestTrue(TEXT("Player too close: comes out"), M::Next(EMoleState::Burrowed, 1.0f, 700.0f, true, S) == EMoleState::Surfacing);
    TestTrue(TEXT("Player out of range: comes out to follow"), M::Next(EMoleState::Burrowed, 1.0f, 2600.0f, true, S) == EMoleState::Surfacing);
    TestTrue(TEXT("Reached while digging: comes back out"), M::Next(EMoleState::Digging, 0.2f, 600.0f, true, S) == EMoleState::Surfacing);
    TestTrue(TEXT("The whole alert plays"), M::Next(EMoleState::Surfacing, 0.5f, 400.0f, true, S) == EMoleState::Surfacing);
    TestTrue(TEXT("Then runs from a close player"), M::Next(EMoleState::Surfacing, 0.9f, 400.0f, true, S) == EMoleState::Fleeing);
    TestTrue(TEXT("Or walks after a far one"), M::Next(EMoleState::Surfacing, 0.9f, 2600.0f, true, S) == EMoleState::Walking);
    TestTrue(TEXT("A player who walks up to a walking mole is run from"), M::Next(EMoleState::Walking, 0.0f, 500.0f, true, S) == EMoleState::Fleeing);
    TestTrue(TEXT("Keeps running"), M::Next(EMoleState::Fleeing, 1.0f, 1000.0f, true, S) == EMoleState::Fleeing);
    TestTrue(TEXT("Far enough: digs in again"), M::Next(EMoleState::Fleeing, 1.0f, 1400.0f, true, S) == EMoleState::Digging);
    TestTrue(TEXT("Ran long enough: digs in where it is"), M::Next(EMoleState::Fleeing, 4.0f, 1000.0f, true, S) == EMoleState::Digging);
    TestTrue(TEXT("But not with the player right on it"), M::Next(EMoleState::Fleeing, 4.0f, 500.0f, true, S) == EMoleState::Fleeing);

    TestEqual(TEXT("Standing on the ground while walking"), M::GetSinkAlpha(EMoleState::Walking, 1.0f, S, 0.35f), 0.0f);
    TestEqual(TEXT("The head goes in before the body sinks"), M::GetSinkAlpha(EMoleState::Digging, 0.2f, S, 0.35f), 0.0f);
    TestEqual(TEXT("Fully sunk at the end of the dig"), M::GetSinkAlpha(EMoleState::Digging, 0.8f, S, 0.35f), 1.0f);
    TestEqual(TEXT("Sunk while burrowed"), M::GetSinkAlpha(EMoleState::Burrowed, 0.0f, S, 0.35f), 1.0f);
    TestEqual(TEXT("Out of the ground once risen"), M::GetSinkAlpha(EMoleState::Surfacing, 0.35f, S, 0.35f), 0.0f);
    const float HalfRisen = M::GetSinkAlpha(EMoleState::Surfacing, 0.175f, S, 0.35f);
    TestTrue(TEXT("Half way up half way through the rise"), HalfRisen > 0.4f && HalfRisen < 0.6f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMoleActorTest,
    "GrantMoney.Enemies.SpitterEnemy.MoleFiresOnlyFromTheGroundAndRunsTwiceAsFast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMoleActorTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FVector MoleSpot(1000.0, 1500.0, 81.0);
    AActor* Victim = Scene.AddVictim(FVector(2300.0, 1500.0, 88.0));
    ASpitterEnemy* Mole = Scene.SpawnEnemy<ASpitterEnemy>(MoleSpot, Victim);
    if (!TestNotNull(TEXT("Mole spawned"), Mole))
    {
        return false;
    }
    Mole->SetActorTickEnabled(false);

    TestNotNull(TEXT("Has the mole model"), Mole->GetMesh()->GetSkeletalMeshAsset());
    TestTrue(TEXT("Has all its clips"), Mole->IdleAnimation && Mole->WalkAnimation && Mole->RunAnimation && Mole->DigAnimation && Mole->BurrowedAnimation && Mole->AlertAnimation);
    TestEqual(TEXT("Runs away twice as fast as it walks in"), Mole->FleeSpeed, Mole->MoveSpeed * 2.0f);
    TestEqual(TEXT("Shown at twice the model's size"), Mole->GetMesh()->GetRelativeScale3D().X, 2.0);
    // Unreal keeps a capsule at least as tall as it is wide, so 84 x 84 (the old one was 42 x 42).
    TestEqual(TEXT("With collision to match"), Mole->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), 84.0f);
    TestTrue(TEXT("Twice as tall"), Mole->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() >= 80.0f);

    auto Step = [&](float Seconds)
    {
        for (float T = 0.0f; T < Seconds - 0.001f; T += 0.05f)
        {
            Mole->Tick(0.05f);
            Mole->ConsumeMovementInputVector();
        }
    };

    // 1300 cm away: inside the dig distance, so it digs in at once and fires only once it is in.
    Step(0.05f);
    TestTrue(TEXT("Digs in"), Mole->GetMoleState() == EMoleState::Digging);
    TestTrue(TEXT("With the dig clip"), Mole->GetPlayingAnimation() == Mole->DigAnimation);
    TestTrue(TEXT("Stays where it is to dig"), Mole->GetWantedMoveSpeed() == 0.0f);
    TestTrue(TEXT("Through the stepped player"), Cast<USteppedAnimInstance>(Mole->GetMesh()->GetAnimInstance()) != nullptr);
    Step(Mole->DigSeconds * 0.9f);
    TestEqual(TEXT("No shot while digging"), Mole->GetShotsFired(), 0);
    Step(Mole->DigSeconds * 0.2f);
    TestTrue(TEXT("Burrowed"), Mole->GetMoleState() == EMoleState::Burrowed);
    TestTrue(TEXT("With the burrowed clip"), Mole->GetPlayingAnimation() == Mole->BurrowedAnimation);
    TestEqual(TEXT("Sunk into the ground"), Mole->GetSinkDepth(), Mole->BurrowDepth, 0.01f);
    TestEqual(TEXT("Leaning back"), Mole->GetBurrowTilt(), Mole->BurrowTiltPitch, 0.01f);
    {
        // The model faces its own +Y; that way now points up into the air by the lean, still toward the player.
        const FVector Nose = Mole->GetMesh()->GetComponentTransform().TransformVectorNoScale(FVector(0.0, 1.0, 0.0));
        const float NoseUp = FMath::RadiansToDegrees(FMath::Asin(static_cast<float>(Nose.Z)));
        TestEqual(TEXT("Nose (and barrel) raised by the lean"), NoseUp, Mole->BurrowTiltPitch, 0.5f);
        TestTrue(TEXT("Still facing the player"), Nose.X > 0.5);
    }

    SpitterTest::TickUntilShots(Mole, 1);
    TestEqual(TEXT("Fires from the ground"), Mole->GetShotsFired(), 1);
    AGroundTelegraphAttack* Circle = Mole->GetLastTelegraph();
    if (TestNotNull(TEXT("A circle"), Circle))
    {
        TestTrue(TEXT("Right under the player"), Circle->GetGroundPoint().Equals(FVector(2300.0, 1500.0, 0.0), 0.5));
    }

    // The player moves to one side: it turns toward them, at its turning speed.
    const float YawBefore = static_cast<float>(Mole->GetActorRotation().Yaw);
    Victim->SetActorLocation(FVector(1000.0, 2800.0, 88.0));
    Step(0.1f);
    const float Turned = FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore, static_cast<float>(Mole->GetActorRotation().Yaw)));
    TestTrue(FString::Printf(TEXT("Turns, but not at once (%.1f deg)"), Turned), Turned > 5.0f && Turned <= Mole->BurrowedTurnRate * 0.1f + 1.0f);
    Step(1.0f);
    TestEqual(TEXT("Then faces them"), static_cast<float>(Mole->GetActorRotation().Yaw), 90.0f, 1.0f);

    // The player runs up to it: it comes out, then runs away from them.
    Victim->SetActorLocation(FVector(1500.0, 1500.0, 88.0));
    Step(0.05f);
    TestTrue(TEXT("Comes out of the ground"), Mole->GetMoleState() == EMoleState::Surfacing);
    TestTrue(TEXT("With the alert clip"), Mole->GetPlayingAnimation() == Mole->AlertAnimation);
    Step(Mole->SurfaceSeconds);
    TestTrue(TEXT("Runs"), Mole->GetMoleState() == EMoleState::Fleeing);
    TestEqual(TEXT("Out of the ground"), Mole->GetSinkDepth(), 0.0f);
    TestEqual(TEXT("Level again"), Mole->GetBurrowTilt(), 0.0f);
    TestEqual(TEXT("At its running speed"), Mole->GetWantedMoveSpeed(), Mole->FleeSpeed);
    TestTrue(TEXT("Away from the player"), Mole->GetWantedMoveDirection().X < -0.9);

    // Out of the ground it never starts a new shot.
    const int32 Shots = Mole->GetShotsFired();
    Step(2.0f);
    TestEqual(TEXT("No shots while running"), Mole->GetShotsFired(), Shots);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMoleOnTopTest,
    "GrantMoney.Enemies.SpitterEnemy.CircleSitsOnWhatThePlayerStandsOn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMoleOnTopTest::RunTest(const FString& Parameters)
{
    RosterTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // A rock 150 cm high with the player standing on it, and a ceiling-like ledge high above them.
    Scene.AddBox(FVector(1650.0, 1350.0, 0.0), FVector(1950.0, 1650.0, 150.0));
    Scene.AddBox(FVector(1650.0, 1350.0, 600.0), FVector(1950.0, 1650.0, 640.0));
    AActor* Victim = Scene.AddVictim(FVector(1800.0, 1500.0, 150.0 + 88.0));
    ASpitterEnemy* Mole = Scene.SpawnEnemy<ASpitterEnemy>(FVector(600.0, 1500.0, 85.0), Victim);
    if (!TestNotNull(TEXT("Mole spawned"), Mole))
    {
        return false;
    }
    Mole->SetActorTickEnabled(false);
    Mole->Tick(0.01f);
    Mole->ConsumeMovementInputVector();

    // A moving player is aimed at where they are now: no lead.
    RosterTest::FScene::SetVictimVelocity(Victim, FVector(0.0, 400.0, 0.0));
    const FVector Aim = Mole->ComputeSpitTarget(Victim);
    TestTrue(FString::Printf(TEXT("On top of the rock, under the player, not under the ledge (%s)"), *Aim.ToCompactString()), Aim.Equals(FVector(1800.0, 1500.0, 150.0), 0.5));

    // Off the rock, it is the ground again.
    Victim->SetActorLocation(FVector(2300.0, 1500.0, 88.0));
    TestEqual(TEXT("Beside the rock, on the ground"), Mole->ComputeSpitTarget(Victim).Z, 0.0, 0.5);

    // A circle on the rock hits the player on it.
    Victim->SetActorLocation(FVector(1800.0, 1500.0, 150.0 + 88.0));
    RosterTest::FScene::SetVictimVelocity(Victim, FVector::ZeroVector);
    SpitterTest::TickUntilShots(Mole, 1);
    AGroundTelegraphAttack* Circle = Mole->GetLastTelegraph();
    if (!TestNotNull(TEXT("A circle"), Circle))
    {
        return false;
    }
    Circle->SetActorTickEnabled(false);
    TestEqual(TEXT("At the top of the rock"), Circle->GetGroundPoint().Z, 150.0, 0.5);
    Circle->Advance(Mole->SpitFuseSeconds + 0.01f);
    TestEqual(TEXT("The player on the rock is hit"), RosterTest::FScene::HealthOf(Victim)->GetHealth(), 100.0f - Mole->SpitDamage);
    return true;
}

#endif
