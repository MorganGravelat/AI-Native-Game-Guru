#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Button.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "StatsComponent.h"
#include "Tests/AutomationCommon.h"
#include "TotemOfferComponent.h"
#include "TotemOfferWidget.h"
#include "UObject/Package.h"

// The totem menu (SCRUM-X10) as a plain object, like the main menu's tests: what it says and what its
// buttons do. How it looks is the developer's check.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferWidgetTest,
    "GrantMoney.Rewards.TotemOfferWidget.ShowsTheCardsAndItsButtonsWork",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferWidgetTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    AActor* Owner = WorldWrapper.GetTestWorld()->SpawnActor<AActor>();
    UStatsComponent* Stats = NewObject<UStatsComponent>(Owner);
    Stats->RegisterComponent();
    UTotemOfferComponent* Offers = NewObject<UTotemOfferComponent>(Owner);
    Offers->RegisterComponent();
    FTotemOfferSettings Settings;
    Settings.RefreshesPerRun = 1;
    Offers->SetSettingsOverride(Settings);
    Offers->SetRandomSeed(7);

    UTotemOfferWidget* Widget = NewObject<UTotemOfferWidget>(GetTransientPackage());
    Widget->ClickSound.Reset();
    Widget->Initialize();
    TestTrue(TEXT("It can take the keyboard"), Widget->IsFocusable());

    Offers->BeginOffer();
    Widget->SetOfferComponent(Offers);

    auto CheckCards = [this, Widget, Offers]()
    {
        TestEqual(TEXT("One card per offer"), Widget->GetCardCount(), Offers->GetOffers().Num());
        for (int32 Index = 0; Index < Offers->GetOffers().Num(); ++Index)
        {
            const FTotemOffer& Offer = Offers->GetOffers()[Index];
            const FString Text = Widget->GetCardText(Index);
            TestTrue(TEXT("The card names its rarity"), Text.Contains(FTotemOfferMath::GetRarityName(Offer.Rarity).ToString()));
            TestTrue(TEXT("its powerup"), Text.Contains(Offer.Powerup.DisplayName.ToString()));
            TestTrue(TEXT("and its strength"), Text.Contains(FTotemOfferMath::FormatGain(Offer)));
        }
    };
    CheckCards();

    TestEqual(TEXT("The refresh button counts"), Widget->GetRefreshLabel(), FString(TEXT("REFRESH (1)")));
    Widget->GetRefreshButton()->OnClicked.Broadcast();
    CheckCards();
    TestEqual(TEXT("One used"), Widget->GetRefreshLabel(), FString(TEXT("REFRESH (0)")));
    TestFalse(TEXT("and the button is off"), Widget->GetRefreshButton()->GetIsEnabled());

    const FName Second = Offers->GetOffers()[1].Powerup.Id;
    const float Magnitude = Offers->GetOffers()[1].Magnitude;
    Widget->GetCardButton(1)->OnClicked.Broadcast();
    TestFalse(TEXT("Clicking a card answers the offer"), Offers->IsOfferActive());
    TestEqual(TEXT("with that card"), Offers->GetTotal(Second), Magnitude);

    Offers->BeginOffer();
    Widget->SetOfferComponent(Offers);
    CheckCards();
    Widget->GetSkipButton()->OnClicked.Broadcast();
    TestFalse(TEXT("Skip closes it"), Offers->IsOfferActive());
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
