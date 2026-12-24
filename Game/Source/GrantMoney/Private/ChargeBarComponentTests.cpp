#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ChargeBarComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"

// The world progress bar (SCRUM-X5): two strips whose fill follows the progress it is given.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FChargeBarComponentTest,
    "GrantMoney.Portal.ChargeBar.FillFollowsProgress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FChargeBarComponentTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    AActor* Owner = WorldWrapper.GetTestWorld()->SpawnActor<AActor>();
    USceneComponent* Root = NewObject<USceneComponent>(Owner, TEXT("Root"));
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    UChargeBarComponent* Bar = NewObject<UChargeBarComponent>(Owner, TEXT("Bar"));
    Bar->BarLength = 200.0f;
    Bar->SetupAttachment(Root);
    Bar->RegisterComponent();

    // Registering builds the two strips, attached to the bar.
    TArray<USceneComponent*> Children;
    Bar->GetChildrenComponents(false, Children);
    if (!TestEqual(TEXT("A background strip and a fill strip"), Children.Num(), 2))
    {
        return false;
    }

    const UStaticMeshComponent* Background = Cast<UStaticMeshComponent>(Children[0]);
    const UStaticMeshComponent* Fill = Cast<UStaticMeshComponent>(Children[1]);
    if (!TestNotNull(TEXT("Background"), Background) || !TestNotNull(TEXT("Fill"), Fill))
    {
        return false;
    }

    TestTrue(TEXT("Both use an engine mesh"), Background->GetStaticMesh() != nullptr && Fill->GetStaticMesh() != nullptr);
    TestTrue(TEXT("Neither collides"), Background->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Fill->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TestEqual(TEXT("The background is the bar's full length"), static_cast<float>(Background->GetRelativeScale3D().Y), 2.0f, 0.001f);

    // Empty: the background shows, the fill does not.
    TestEqual(TEXT("Starts empty"), Bar->GetProgress(), 0.0f);
    TestTrue(TEXT("The background is visible"), Background->IsVisible());
    TestFalse(TEXT("An empty fill is hidden"), Fill->IsVisible());

    // 40%: the fill is 80 of 200 cm long and starts at the bar's left end.
    Bar->SetProgress(0.4f);
    TestEqual(TEXT("Filled length"), Bar->GetFilledLength(), 80.0f);
    TestTrue(TEXT("The fill is visible"), Fill->IsVisible());
    TestEqual(TEXT("The fill strip is that long"), static_cast<float>(Fill->GetRelativeScale3D().Y), 0.8f, 0.001f);
    TestEqual(TEXT("and sits against the left end"), static_cast<float>(Fill->GetRelativeLocation().Y), -100.0f + 40.0f, 0.001f);

    // Clamped at both ends.
    Bar->SetProgress(3.0f);
    TestEqual(TEXT("Clamped at full"), Bar->GetProgress(), 1.0f);
    TestEqual(TEXT("A full fill is centred"), static_cast<float>(Fill->GetRelativeLocation().Y), 0.0f, 0.001f);
    Bar->SetProgress(-1.0f);
    TestEqual(TEXT("Clamped at empty"), Bar->GetProgress(), 0.0f);

    // Hidden means both strips, whatever the progress.
    Bar->SetProgress(0.5f);
    Bar->SetBarVisible(false);
    TestFalse(TEXT("Hidden"), Bar->IsBarVisible());
    TestTrue(TEXT("Both strips are hidden"), !Background->IsVisible() && !Fill->IsVisible());
    Bar->SetBarVisible(true);
    TestTrue(TEXT("Shown again with its fill"), Background->IsVisible() && Fill->IsVisible());

    // Facing the camera without a player is a safe no-op, and recolouring is accepted.
    Bar->FaceCamera();
    Bar->SetFillColor(FLinearColor::Green);
    TestTrue(TEXT("The new colour is remembered"), Bar->FillColor.Equals(FLinearColor::Green));
    return true;
}

#endif
