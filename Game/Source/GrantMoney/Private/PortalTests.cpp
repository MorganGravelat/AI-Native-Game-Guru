#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ChargeBarComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnemySpawner.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyPlayerCharacter.h"
#include "Portal.h"
#include "Tests/AutomationCommon.h"
#include "Tests/PortalTestListener.h"

// The level portal in a ticking world (SCRUM-X5): it charges while the stand-in player is in its zone,
// drains slowly while they are out, opens at 100%, lets them through once and runs the swarm meanwhile.

namespace PortalTest
{
    const FVector InZone(200.0, 0.0, 100.0);
    const FVector OutOfZone(3000.0, 0.0, 100.0);
    const FVector AtCentre(20.0, 0.0, 100.0);

    // An empty game world with play started, a frozen stand-in player (a plain character), a spawner and a
    // portal at the origin that any character can charge in 2 seconds. Nothing spawns: the spawner has no
    // map, it is only there to be put in and out of swarm mode.
    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        ACharacter* Player = nullptr;
        AEnemySpawner* Spawner = nullptr;
        APortal* Portal = nullptr;
        UPortalTestListener* Listener = nullptr;

        bool Create(FAutomationTestBase& Test, TFunctionRef<void(APortal&)> Configure = [](APortal&) {})
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World()->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(OutOfZone), Params);
            Spawner = World()->SpawnActor<AEnemySpawner>();
            if (!Test.TestNotNull(TEXT("Player spawned"), Player) || !Test.TestNotNull(TEXT("Spawner spawned"), Spawner))
            {
                return false;
            }
            Player->GetCharacterMovement()->DisableMovement();

            // The swarm flag is what these tests watch; the spawn timer itself stays off (there is no map).
            Spawner->SetSpawningEnabled(false);

            const FTransform Transform(FVector::ZeroVector);
            Portal = World()->SpawnActorDeferred<APortal>(APortal::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if (!Test.TestNotNull(TEXT("Portal spawned"), Portal))
            {
                return false;
            }

            Portal->ActivatorClass = ACharacter::StaticClass();
            Portal->ChargeSeconds = 2.0f;
            Portal->DrainPerSecond = 0.02f;
            Portal->SetSpawner(Spawner);
            Configure(*Portal);
            Portal->FinishSpawning(Transform);

            Listener = NewObject<UPortalTestListener>();
            Portal->OnOpened.AddDynamic(Listener, &UPortalTestListener::OnOpened);
            Portal->OnEntered.AddDynamic(Listener, &UPortalTestListener::OnEntered);
            return true;
        }

        UWorld* World() const { return WorldWrapper.GetTestWorld(); }

        // Advances the whole world in small steps, so the portal ticks itself.
        void Step(float Seconds, float StepSeconds = 0.02f)
        {
            for (float Elapsed = 0.0f; Elapsed < Seconds - UE_KINDA_SMALL_NUMBER; Elapsed += StepSeconds)
            {
                WorldWrapper.TickTestWorld(StepSeconds);
            }
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalDefaultsTest,
    "GrantMoney.Portal.Actor.Defaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalDefaultsTest::RunTest(const FString& Parameters)
{
    const APortal* Portal = GetDefault<APortal>();
    TestTrue(TEXT("Only the player charges it"), Portal->ActivatorClass == AGrantMoneyPlayerCharacter::StaticClass());
    TestEqual(TEXT("Twenty seconds to charge"), Portal->ChargeSeconds, 20.0f);
    TestTrue(TEXT("The drain is slower than the fill"), Portal->DrainPerSecond > 0.0f && Portal->DrainPerSecond < 0.5f / Portal->ChargeSeconds);
    TestEqual(TEXT("2% of the bar per second"), Portal->DrainPerSecond, 0.02f);
    TestTrue(TEXT("The way in is inside the charging zone"), Portal->EnterRadius < Portal->ChargeRadius);
    TestTrue(TEXT("It swarms while it is up"), Portal->bSwarmWhileActive);
    TestTrue(TEXT("It has a beacon to be found by"), Portal->BeaconHeight > 1000.0f);
    TestTrue(TEXT("The vortex grows with the charge"), Portal->EmptyVortexScale < 1.0f && Portal->OpenVortexScale > 1.0f);
    TestTrue(TEXT("and spins faster"), Portal->SpinSpeedAtFull > Portal->SpinSpeedAtEmpty);
    TestFalse(TEXT("Charging and open are different colours"), Portal->ChargingColor.Equals(Portal->OpenColor));
    TestNull(TEXT("No Niagara system is needed"), Portal->VortexEffect.Get());
    TestNull(TEXT("No custom material is needed"), Portal->VortexMaterial.Get());
    TestTrue(TEXT("The sound slots are empty and safe"), Portal->ChargeSound.IsNull() && Portal->OpenSound.IsNull() && Portal->EnterSound.IsNull());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalChargingTest,
    "GrantMoney.Portal.Actor.ChargesInTheZoneAndDrainsSlowlyOutside",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalChargingTest::RunTest(const FString& Parameters)
{
    PortalTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    APortal* Portal = Scene.Portal;
    TestEqual(TEXT("A new portal is empty"), Portal->GetChargeProgress(), 0.0f);
    TestFalse(TEXT("and closed"), Portal->IsOpen());
    TestTrue(TEXT("Its bar is showing"), Portal->GetChargeBar()->IsBarVisible());

    // The swarm starts the moment the portal appears, before anyone stands in it.
    TestTrue(TEXT("The spawner is in swarm mode as soon as the portal exists"), Scene.Spawner->IsSwarmMode());

    // Nobody in the zone: nothing happens, however long.
    Scene.Step(1.0f);
    TestEqual(TEXT("No charge with the player away"), Portal->GetChargeProgress(), 0.0f);
    TestFalse(TEXT("Not occupied"), Portal->IsOccupied());
    TestNull(TEXT("Nobody found in the zone"), Portal->FindPawnWithin(Portal->ChargeRadius));

    // One second in the zone of a two-second charge: about half.
    Scene.Player->SetActorLocation(PortalTest::InZone);
    Scene.Step(1.0f);
    TestTrue(TEXT("Occupied"), Portal->IsOccupied());
    TestEqual(TEXT("Half charged after half the time"), Portal->GetChargeProgress(), 0.5f, 0.03f);
    TestEqual(TEXT("The bar follows the charge"), Portal->GetChargeBar()->GetProgress(), Portal->GetChargeProgress());
    TestFalse(TEXT("Not open yet"), Portal->IsOpen());
    TestEqual(TEXT("Nothing announced yet"), Scene.Listener->OpenedCount, 0);

    // Stepping out: the charge drains, but very slowly. Five seconds away costs about 10% of the bar,
    // where five seconds inside would have filled it two and a half times.
    const float BeforeLeaving = Portal->GetChargeProgress();
    Scene.Player->SetActorLocation(PortalTest::OutOfZone);
    Scene.Step(5.0f);
    TestFalse(TEXT("Not occupied after stepping out"), Portal->IsOccupied());
    TestEqual(TEXT("Five seconds out costs a tenth of the bar"), Portal->GetChargeProgress(), BeforeLeaving - 0.1f, 0.02f);
    TestTrue(TEXT("Most of the charge is kept"), Portal->GetChargeProgress() > 0.35f);
    TestTrue(TEXT("The swarm goes on while the player is away"), Scene.Spawner->IsSwarmMode());

    // Stepping back in carries on from where it was.
    const float BeforeReturning = Portal->GetChargeProgress();
    Scene.Player->SetActorLocation(PortalTest::InZone);
    Scene.Step(0.4f);
    TestEqual(TEXT("Charging resumes from what was left"), Portal->GetChargeProgress(), BeforeReturning + 0.2f, 0.03f);

    // Height does not matter: a player jumping in the zone still charges it.
    Scene.Player->SetActorLocation(PortalTest::InZone + FVector(0.0, 0.0, 400.0));
    TestNotNull(TEXT("A jumping player is still in the zone"), Portal->FindPawnWithin(Portal->ChargeRadius));

    // The edge of the zone is the charge radius, measured on the ground.
    Scene.Player->SetActorLocation(FVector(Portal->ChargeRadius - 5.0f, 0.0, 100.0));
    TestNotNull(TEXT("Just inside the edge"), Portal->FindPawnWithin(Portal->ChargeRadius));
    Scene.Player->SetActorLocation(FVector(Portal->ChargeRadius + 5.0f, 0.0, 100.0));
    TestNull(TEXT("Just outside the edge"), Portal->FindPawnWithin(Portal->ChargeRadius));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalOpenAndEnterTest,
    "GrantMoney.Portal.Actor.OpensAtFullChargeAndIsEnteredOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalOpenAndEnterTest::RunTest(const FString& Parameters)
{
    PortalTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    APortal* Portal = Scene.Portal;
    const float EmptyScale = Portal->GetVortexScale();
    const float EmptySpin = Portal->GetSpinSpeed();

    // Standing at the centre of a closed portal does nothing but charge it.
    Scene.Player->SetActorLocation(PortalTest::AtCentre);
    Scene.Step(1.0f);
    TestFalse(TEXT("A closed portal cannot be entered"), Portal->HasBeenEntered());
    TestEqual(TEXT("No entry event"), Scene.Listener->EnteredCount, 0);
    TestTrue(TEXT("The vortex has grown with the charge"), Portal->GetVortexScale() > EmptyScale + 0.1f);
    TestTrue(TEXT("and spins faster"), Portal->GetSpinSpeed() > EmptySpin);
    TestTrue(TEXT("It has been turning"), Portal->GetSpinAngle() > 0.0f);

    // Step to the edge of the zone to finish the charge, so opening and entering are seen apart.
    Scene.Player->SetActorLocation(PortalTest::InZone);
    Scene.Step(1.2f);
    TestTrue(TEXT("Open at full charge"), Portal->IsOpen());
    TestEqual(TEXT("Full"), Portal->GetChargeProgress(), 1.0f);
    TestEqual(TEXT("Opening was announced once"), Scene.Listener->OpenedCount, 1);
    TestEqual(TEXT("The open vortex is bigger than a full one"), Portal->GetVortexScale(), Portal->OpenVortexScale);
    TestFalse(TEXT("Open is not entered: the player is not in the centre"), Portal->HasBeenEntered());
    TestTrue(TEXT("The swarm goes on until the player leaves"), Scene.Spawner->IsSwarmMode());

    // An open portal stays open however long the player wanders off.
    Scene.Player->SetActorLocation(PortalTest::OutOfZone);
    Scene.Step(3.0f);
    TestTrue(TEXT("Still open after the player walked away"), Portal->IsOpen());
    TestEqual(TEXT("Still full"), Portal->GetChargeProgress(), 1.0f);
    TestEqual(TEXT("Still announced once"), Scene.Listener->OpenedCount, 1);

    // Walking into the centre goes through, once.
    Scene.Player->SetActorLocation(PortalTest::AtCentre);
    Scene.Step(0.1f);
    TestTrue(TEXT("Entered"), Portal->HasBeenEntered());
    TestEqual(TEXT("The entry event fired"), Scene.Listener->EnteredCount, 1);
    TestTrue(TEXT("for this portal"), Scene.Listener->LastPortal == Portal);
    TestTrue(TEXT("and this traveller"), Scene.Listener->LastTraveller == Scene.Player);
    TestFalse(TEXT("The swarm stops when the player goes through"), Scene.Spawner->IsSwarmMode());
    TestFalse(TEXT("The bar is put away"), Portal->GetChargeBar()->IsBarVisible());

    // Nothing more happens however long the player stands there.
    Scene.Step(1.0f);
    Portal->SetChargeProgress(0.0f);
    TestEqual(TEXT("The entry event fired exactly once"), Scene.Listener->EnteredCount, 1);
    TestTrue(TEXT("A used portal stays open"), Portal->IsOpen());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalDebugAndCleanupTest,
    "GrantMoney.Portal.Actor.SetChargeAndRemovalBehave",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalDebugAndCleanupTest::RunTest(const FString& Parameters)
{
    // GrantMoney.PortalCharge: the charge can be set directly, and 1 opens the portal.
    {
        PortalTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        Scene.Portal->SetChargeProgress(0.9f);
        TestEqual(TEXT("Set to 90%"), Scene.Portal->GetChargeProgress(), 0.9f);
        TestFalse(TEXT("90% is not open"), Scene.Portal->IsOpen());
        Scene.Portal->SetChargeProgress(1.0f);
        TestTrue(TEXT("100% opens it"), Scene.Portal->IsOpen());
        TestEqual(TEXT("and says so once"), Scene.Listener->OpenedCount, 1);

        // A portal that is removed takes its swarm with it.
        TestTrue(TEXT("Swarming"), Scene.Spawner->IsSwarmMode());
        Scene.Portal->Destroy();
        TestFalse(TEXT("Removing the portal ends the swarm"), Scene.Spawner->IsSwarmMode());
    }

    // A portal told not to swarm leaves the spawner alone.
    {
        PortalTest::FScene Scene;
        if (!Scene.Create(*this, [](APortal& Portal) { Portal.bSwarmWhileActive = false; }))
        {
            return false;
        }

        TestFalse(TEXT("No swarm when it is switched off"), Scene.Spawner->IsSwarmMode());
        Scene.Player->SetActorLocation(PortalTest::InZone);
        Scene.Step(0.5f);
        TestFalse(TEXT("Still none while charging"), Scene.Spawner->IsSwarmMode());
        TestTrue(TEXT("It still charges"), Scene.Portal->GetChargeProgress() > 0.2f);
    }

    // No drain at all, and a pawn class that cannot charge it.
    {
        PortalTest::FScene Scene;
        if (!Scene.Create(*this, [](APortal& Portal)
            {
                Portal.DrainPerSecond = 0.0f;
                Portal.ActivatorClass = AGrantMoneyPlayerCharacter::StaticClass();
            }))
        {
            return false;
        }

        // The stand-in is a plain character, not the player class: like an enemy standing in the zone.
        Scene.Player->SetActorLocation(PortalTest::InZone);
        Scene.Step(1.0f);
        TestEqual(TEXT("Only the activator class charges the portal"), Scene.Portal->GetChargeProgress(), 0.0f);

        Scene.Portal->SetChargeProgress(0.5f);
        Scene.Step(2.0f);
        TestEqual(TEXT("With no drain the charge is kept"), Scene.Portal->GetChargeProgress(), 0.5f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPortalVisualTest,
    "GrantMoney.Portal.Actor.VortexIsBuiltFromSpinningShapes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalVisualTest::RunTest(const FString& Parameters)
{
    PortalTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // The placeholder vortex: every shape has a mesh, and none of them can block or be hit.
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Scene.Portal);
    const int32 SpiralSpheres = APortal::MainSpiralArms * APortal::MainSpiralSpheresPerArm + APortal::CounterSpiralArms * APortal::CounterSpiralSpheresPerArm;
    TestTrue(TEXT("Two spirals of spheres plus the discs, the beacon and the bar"), Meshes.Num() >= SpiralSpheres + 5);

    int32 WithMesh = 0;
    int32 Colliding = 0;
    for (const UStaticMeshComponent* Mesh : Meshes)
    {
        WithMesh += Mesh->GetStaticMesh() ? 1 : 0;
        Colliding += Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision ? 1 : 0;
    }
    TestEqual(TEXT("Every shape has an engine mesh"), WithMesh, Meshes.Num());
    TestEqual(TEXT("The portal is visual only: nothing collides"), Colliding, 0);

    // The spirals turn while the world ticks, faster as the charge fills.
    const float AngleBefore = Scene.Portal->GetSpinAngle();
    Scene.Step(0.5f);
    const float SlowTurn = Scene.Portal->GetSpinAngle() - AngleBefore;
    TestEqual(TEXT("An empty portal turns at its slow speed"), SlowTurn, Scene.Portal->SpinSpeedAtEmpty * 0.5f, 3.0f);

    Scene.Portal->SetChargeProgress(0.95f);
    const float AngleMid = Scene.Portal->GetSpinAngle();
    Scene.Step(0.5f);
    TestTrue(TEXT("A nearly full portal turns much faster"), Scene.Portal->GetSpinAngle() - AngleMid > SlowTurn * 2.0f);
    return true;
}

#endif
