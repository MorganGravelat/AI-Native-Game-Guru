#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimSequenceBase.h"
#include "AnimationStyleSettings.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "SteppedAnimInstance.h"
#include "Tests/AutomationCommon.h"

// The retro stepped animation and its transitions (SCRUM-X13), on the real main character.

namespace SteppedAnimTest
{
    constexpr float Frame = 1.0f / 60.0f;

    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        USkeletalMeshComponent* Mesh = nullptr;

        bool Create(FAutomationTestBase& Test)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Player/SK_MainCharacter.SK_MainCharacter"));
            if (!Test.TestNotNull(TEXT("The main character is there"), Model))
            {
                return false;
            }

            AActor* Actor = WorldWrapper.GetTestWorld()->SpawnActor<AActor>();
            Mesh = NewObject<USkeletalMeshComponent>(Actor);
            Actor->SetRootComponent(Mesh);
            Mesh->SetSkeletalMesh(Model);
            Mesh->RegisterComponent();
            Mesh->SetComponentTickEnabled(false);
            return true;
        }

        UAnimSequenceBase* Clip(const TCHAR* Name) const
        {
            return LoadObject<UAnimSequenceBase>(nullptr, *FString::Printf(TEXT("/Game/Characters/Player/Animations/%s.%s"), Name, Name));
        }

        // One frame of animation, by hand.
        void Step()
        {
            Mesh->TickAnimation(Frame, false);
            Mesh->RefreshBoneTransforms();
        }

        FVector Bone(FName Name) const { return Mesh->GetBoneLocation(Name, EBoneSpaces::ComponentSpace); }
    };

    // How many times the picture changes in one second of running.
    int32 CountPoses(FScene& Scene)
    {
        FVector Last = Scene.Bone(TEXT("LeftFoot"));
        int32 Changes = 0;
        for (int32 Index = 0; Index < 60; ++Index)
        {
            Scene.Step();
            const FVector Now = Scene.Bone(TEXT("LeftFoot"));
            Changes += Now.Equals(Last, 0.01) ? 0 : 1;
            Last = Now;
        }
        return Changes;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSteppedPoseClockTest,
    "GrantMoney.Visual.SteppedAnimation.ClockKeepsItsRateAtAnyFrameRate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSteppedPoseClockTest::RunTest(const FString& Parameters)
{
    for (const int32 FramesPerSecond : { 30, 60, 144 })
    {
        FSteppedPoseClock Clock;
        int32 Poses = 0;
        for (int32 Frame = 0; Frame < FramesPerSecond * 10; ++Frame)
        {
            Poses += Clock.Advance(1.0f / FramesPerSecond, 12.0f) ? 1 : 0;
        }
        TestTrue(FString::Printf(TEXT("12 poses a second at %d frames a second (%d in 10 s)"), FramesPerSecond, Poses), FMath::Abs(Poses - 120) <= 1);
    }

    FSteppedPoseClock Smooth;
    TestTrue(TEXT("Switched off: every frame"), Smooth.Advance(0.001f, 0.0f) && Smooth.Advance(0.001f, 0.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSteppedPosesTest,
    "GrantMoney.Visual.SteppedAnimation.HoldsPosesButKeepsTheTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSteppedPosesTest::RunTest(const FString& Parameters)
{
    SteppedAnimTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    UAnimationStyleSettings* Style = GetMutableDefault<UAnimationStyleSettings>();
    const TGuardValue<bool> KeepStepped(Style->bSteppedPoses, true);
    const TGuardValue<float> KeepRate(Style->PosesPerSecond, 12.0f);
    const TGuardValue<float> KeepAttackRate(Style->AttackPosesPerSecond, 10.0f);

    UAnimSequenceBase* Run = Scene.Clip(TEXT("A_Player_Run"));
    UAnimSequenceBase* Slide = Scene.Clip(TEXT("A_Player_Slide"));
    USteppedAnimInstance* Instance = USteppedAnimInstance::Play(Scene.Mesh, Run, true, 1.0f, false, 0.0f);
    if (!TestNotNull(TEXT("It plays"), Instance))
    {
        return false;
    }

    Scene.Step();
    const int32 Stepped = SteppedAnimTest::CountPoses(Scene);
    TestTrue(FString::Printf(TEXT("About 12 poses in a second (%d)"), Stepped), Stepped >= 11 && Stepped <= 13);

    USteppedAnimInstance::Play(Scene.Mesh, Run, true, 1.0f, true, 0.0f);
    Scene.Step();
    const int32 Attack = SteppedAnimTest::CountPoses(Scene);
    TestTrue(FString::Printf(TEXT("About 10 for an attack (%d)"), Attack), Attack >= 9 && Attack <= 11);

    Style->bSteppedPoses = false;
    const int32 Smooth = SteppedAnimTest::CountPoses(Scene);
    TestTrue(FString::Printf(TEXT("Switched off: smooth (%d)"), Smooth), Smooth >= 50);
    Style->bSteppedPoses = true;

    // The animation's own time is not stepped.
    Instance = USteppedAnimInstance::Play(Scene.Mesh, Slide, false, 1.0f, false, 0.0f);
    for (int32 Index = 0; Index < 30; ++Index)
    {
        Scene.Step();
    }
    TestEqual(TEXT("Half a second in after half a second"), Instance->GetCurrentTime(), 0.5f, 0.02f);

    // A throw's pose is shown at once, not at the next step.
    const FVector Before = Scene.Bone(TEXT("Hips"));
    Instance->ShowPoseAt(0.0f);
    Scene.Step();
    TestTrue(TEXT("ShowPoseAt does not wait"), Scene.Bone(TEXT("Hips")).Z > Before.Z + 20.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSteppedBlendTest,
    "GrantMoney.Visual.SteppedAnimation.ComesUpOutOfASlideWithoutASnap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSteppedBlendTest::RunTest(const FString& Parameters)
{
    SteppedAnimTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    UAnimSequenceBase* Idle = Scene.Clip(TEXT("A_Player_Idle"));
    USteppedAnimInstance::Play(Scene.Mesh, Idle, true, 1.0f, false, 0.0f);
    Scene.Step();
    const double StandingHeight = Scene.Bone(TEXT("Hips")).Z;

    USteppedAnimInstance::Play(Scene.Mesh, Scene.Clip(TEXT("A_Player_Slide")), false, 1.0f, false, 0.0f);
    for (int32 Index = 0; Index < 60; ++Index)
    {
        Scene.Step();
    }
    const double SlideHeight = Scene.Bone(TEXT("Hips")).Z;
    const double Rise = StandingHeight - SlideHeight;
    TestTrue(FString::Printf(TEXT("The slide is low (%.0f against %.0f)"), SlideHeight, StandingHeight), Rise > 30.0);

    // Up over 0.3 s = 18 frames, and never more than a small part of the way in one of them.
    USteppedAnimInstance::Play(Scene.Mesh, Idle, true, 1.0f, false, 0.3f);
    double Last = SlideHeight;
    double BiggestJump = 0.0;
    for (int32 Index = 0; Index < 20; ++Index)
    {
        Scene.Step();
        const double Now = Scene.Bone(TEXT("Hips")).Z;
        BiggestJump = FMath::Max(BiggestJump, FMath::Abs(Now - Last));
        Last = Now;
    }
    TestTrue(FString::Printf(TEXT("No snap (biggest step %.1f of %.1f cm)"), BiggestJump, Rise), BiggestJump < Rise * 0.15);
    TestTrue(TEXT("and he ends up standing"), FMath::Abs(Last - StandingHeight) < 1.0);

    // Interrupted half-way: the next blend starts from what is on screen.
    USteppedAnimInstance::Play(Scene.Mesh, Scene.Clip(TEXT("A_Player_Slide")), false, 1.0f, false, 0.0f)->ShowPoseAt(1.0f);
    Scene.Step();
    USteppedAnimInstance::Play(Scene.Mesh, Idle, true, 1.0f, false, 0.3f);
    for (int32 Index = 0; Index < 9; ++Index)
    {
        Scene.Step();
    }
    const double HalfWay = Scene.Bone(TEXT("Hips")).Z;
    USteppedAnimInstance::Play(Scene.Mesh, Scene.Clip(TEXT("A_Player_Run")), true, 1.0f, false, 0.3f);
    Scene.Step();
    TestTrue(TEXT("An interrupted blend does not snap either"), FMath::Abs(Scene.Bone(TEXT("Hips")).Z - HalfWay) < Rise * 0.15);
    return true;
}

#endif
