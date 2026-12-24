#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "PhysicsProp.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPhysicsPropMathTest,
    "GrantMoney.Environment.PhysicsProp.PushMath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPhysicsPropMathTest::RunTest(const FString& Parameters)
{
    const FVector Forward = FVector::ForwardVector;
    TestEqual(TEXT("From rest it needs the whole speed"), FPropPushMath::MissingSpeed(FVector::ZeroVector, Forward, 600.0f), 600.0f);
    TestEqual(TEXT("Rolling along it needs the rest"), FPropPushMath::MissingSpeed(FVector(400.0, 900.0, 0.0), Forward, 600.0f), 200.0f);
    TestEqual(TEXT("A faster one is not slowed down"), FPropPushMath::MissingSpeed(FVector(900.0, 0.0, 0.0), Forward, 600.0f), 0.0f);

    // The top of something standing moves the way it is pushed.
    const FVector Spin = FPropPushMath::ToppleSpin(Forward, 90.0f);
    TestTrue(TEXT("The top goes forward"), ((Spin ^ FVector::UpVector) | Forward) > 0.0);
    TestEqual(TEXT("at the given rate"), Spin.Size(), static_cast<double>(UE_HALF_PI), 0.001);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPhysicsPropWorldTest,
    "GrantMoney.Environment.PhysicsProp.BouldersRollAndPillarsFall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPhysicsPropWorldTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.0, 0.0, -50.0), FRotator::ZeroRotator);
    Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Floor->SetActorScale3D(FVector(100.0, 100.0, 1.0));

    auto Spawn = [World](const TCHAR* Path, const FTransform& Where, EEnvironmentMovement Movement)
    {
        APhysicsProp* Prop = World->SpawnActorDeferred<APhysicsProp>(APhysicsProp::StaticClass(), Where);
        Prop->Setup(LoadObject<UStaticMesh>(nullptr, Path), Movement);
        Prop->FinishSpawning(Where);
        return Prop;
    };

    // The real meshes, placed as the scenery places them.
    APhysicsProp* Boulder = Spawn(TEXT("/Game/Environment/Rocks/SM_Boulder03.SM_Boulder03"), FTransform(FVector(0.0, 0.0, 0.0)), EEnvironmentMovement::Push);
    APhysicsProp* Pillar = Spawn(TEXT("/Game/Environment/Ruins/SM_StoneWall01.SM_StoneWall01"), FTransform(FRotator(90.0, 0.0, 0.0), FVector(0.0, 1500.0, 350.0), FVector(1.4)), EEnvironmentMovement::KnockOver);
    TestTrue(TEXT("The pillar stands about 7 m tall"), FMath::IsNearlyEqual(Pillar->GetMesh()->Bounds.BoxExtent.Z, 350.0, 5.0));

    auto Run = [&WorldWrapper](float Seconds)
    {
        for (float Time = 0.0f; Time < Seconds; Time += 1.0f / 60.0f)
        {
            WorldWrapper.TickTestWorld(1.0f / 60.0f);
        }
    };

    const FVector BoulderStart = Boulder->GetActorLocation();
    Run(1.0f);
    TestTrue(TEXT("Untouched, the boulder stays"), FVector::Dist(Boulder->GetActorLocation(), BoulderStart) < 5.0);
    TestTrue(TEXT("and the pillar stands"), Pillar->GetMesh()->Bounds.BoxExtent.Z > 340.0);

    Pillar->Push(FVector::ForwardVector, 100.0f);
    TestFalse(TEXT("A gentle touch does not tip the pillar"), Pillar->IsKnockedOver());

    Boulder->Push(FVector::ForwardVector, 600.0f);
    Pillar->Push(FVector::ForwardVector, 600.0f);
    TestTrue(TEXT("Running into it does"), Pillar->IsKnockedOver());
    TestTrue(TEXT("While falling it passes through characters"), Pillar->GetMesh()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
    Run(6.0f);

    AddInfo(FString::Printf(TEXT("The boulder rolled %.0f cm; the pillar lies %.0f cm ahead, %.0f cm high."), Boulder->GetActorLocation().X - BoulderStart.X,
        Pillar->GetMesh()->Bounds.Origin.X, Pillar->GetMesh()->Bounds.BoxExtent.Z * 2.0));
    TestTrue(TEXT("The boulder rolled away"), Boulder->GetActorLocation().X - BoulderStart.X > 200.0);
    TestTrue(TEXT("The pillar lies down"), Pillar->GetMesh()->Bounds.BoxExtent.Z < 80.0);
    TestTrue(TEXT("on the side it was pushed to"), Pillar->GetMesh()->Bounds.Origin.X > 150.0);
    TestTrue(TEXT("and is solid again"), Pillar->GetMesh()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
