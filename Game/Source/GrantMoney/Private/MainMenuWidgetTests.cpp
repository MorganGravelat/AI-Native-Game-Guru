#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Button.h"
#include "GrantMoneyCampaign.h"
#include "GrantMoneyLevelSelection.h"
#include "MainMenuLogic.h"
#include "MainMenuWidget.h"
#include "UObject/Package.h"

// The main menu widget (SCRUM-X6) built the way the HUD tests build theirs: as a plain object, initialised
// by hand. No viewport or Slate is needed to read what it holds or to press its buttons; how it looks is
// the developer's check in the Editor.

namespace MainMenuWidgetTest
{
    struct FMenu
    {
        UMainMenuWidget* Widget = nullptr;
        TArray<FMainMenuLevelEntry> Chosen;
        int32 QuitCount = 0;

        FMenu()
        {
            Widget = NewObject<UMainMenuWidget>(GetTransientPackage());

            // No sound in a test: the slot is covered by GrantMoney.Audio.DefaultSlotsPointAtRealAssets.
            Widget->ClickSound.Reset();
            Widget->Initialize();
            Widget->SetLevelEntries(FMainMenuLogic::BuildLevelEntries(UGrantMoneyLevelSelection::MakeDefaultDefinitions(), UGrantMoneyCampaign::MakeDefaultLevelOrder()));
            Widget->OnLevelChosen.AddLambda([this](const FMainMenuLevelEntry& Entry) { Chosen.Add(Entry); });
            Widget->OnQuitChosen.AddLambda([this]() { ++QuitCount; });
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuWidgetBuildsTest,
    "GrantMoney.Menu.Widget.BuildsItsTitleButtonsAndLevelListInCode",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuWidgetBuildsTest::RunTest(const FString& Parameters)
{
    MainMenuWidgetTest::FMenu Menu;
    UMainMenuWidget* Widget = Menu.Widget;

    TestEqual(TEXT("The title is the game's name"), Widget->GetTitleString(), FString(TEXT("Grant Money")));
    TestEqual(TEXT("and comes from the title property"), Widget->GetTitleString(), Widget->TitleText.ToString());
    TestFalse(TEXT("There is a version line"), Widget->GetVersionString().IsEmpty());
    TestNotNull(TEXT("Play button"), Widget->GetPlayButton());
    TestNotNull(TEXT("Level Select button"), Widget->GetLevelSelectButton());
    TestNotNull(TEXT("Quit button"), Widget->GetQuitButton());
    TestNotNull(TEXT("Back button"), Widget->GetBackButton());

    // One button per level, labelled from the definitions.
    const TArray<FMainMenuLevelEntry>& Entries = Widget->GetLevelEntries();
    TestEqual(TEXT("Four level buttons"), Widget->GetLevelButtonCount(), 4);
    TestEqual(TEXT("One per entry"), Widget->GetLevelButtonCount(), Entries.Num());
    for (int32 Index = 0; Index < Entries.Num(); ++Index)
    {
        TestEqual(TEXT("A level button reads its entry's label"), Widget->GetLevelButtonLabel(Index), Entries[Index].Label);
    }
    TestTrue(TEXT("The last one is the experimental Highlands"), Widget->GetLevelButtonLabel(3).Contains(TEXT("(experimental)")));

    // Setting the list again replaces the buttons instead of adding to them.
    Widget->SetLevelEntries(Entries);
    TestEqual(TEXT("Still four after a second SetLevelEntries"), Widget->GetLevelButtonCount(), 4);

    Widget->SetControlsHint(TEXT("Move: W A S D"));
    TestEqual(TEXT("The controls line shows what it was given"), Widget->GetControlsHintString(), FString(TEXT("Move: W A S D")));

    // Focus starts on Play, and on the first level while the list is open.
    TestTrue(TEXT("Default button: Play"), Widget->GetDefaultButton() == Widget->GetPlayButton());
    TestFalse(TEXT("The level list starts closed"), Widget->IsLevelSelectOpen());

    // The hint line used on the pause and result screens.
    UMainMenuHintWidget* Hint = NewObject<UMainMenuHintWidget>(GetTransientPackage());
    Hint->Initialize();
    Hint->SetHint(TEXT("M  -  Main Menu"));
    TestEqual(TEXT("The hint widget shows its line"), Hint->GetHintString(), FString(TEXT("M  -  Main Menu")));
    TestTrue(TEXT("and can never take the mouse"), Hint->GetVisibility() == ESlateVisibility::HitTestInvisible);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuWidgetButtonsTest,
    "GrantMoney.Menu.Widget.ButtonsReportTheRightChoice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuWidgetButtonsTest::RunTest(const FString& Parameters)
{
    MainMenuWidgetTest::FMenu Menu;
    UMainMenuWidget* Widget = Menu.Widget;

    // Play: the campaign from Grassy Plains.
    Widget->GetPlayButton()->OnClicked.Broadcast();
    if (TestEqual(TEXT("Play reports one choice"), Menu.Chosen.Num(), 1))
    {
        TestEqual(TEXT("Play is Plains"), Menu.Chosen[0].LevelId, UGrantMoneyLevelSelection::PlainsId);
        TestTrue(TEXT("as the campaign"), Menu.Chosen[0].bCampaign);
    }

    // Level Select opens the list, Back closes it, and neither chooses anything.
    Widget->GetLevelSelectButton()->OnClicked.Broadcast();
    TestTrue(TEXT("Level Select opens the list"), Widget->IsLevelSelectOpen());
    TestTrue(TEXT("Focus would start on the first level"), Widget->GetDefaultButton() == Widget->GetLevelButton(0));
    Widget->GetBackButton()->OnClicked.Broadcast();
    TestFalse(TEXT("Back closes it"), Widget->IsLevelSelectOpen());
    TestEqual(TEXT("Neither is a choice"), Menu.Chosen.Num(), 1);

    // Each level button reports its own level and mode.
    Widget->ShowLevelSelect();
    Widget->GetLevelButton(1)->OnClicked.Broadcast();
    Widget->GetLevelButton(2)->OnClicked.Broadcast();
    Widget->GetLevelButton(3)->OnClicked.Broadcast();
    if (TestEqual(TEXT("Three more choices"), Menu.Chosen.Num(), 4))
    {
        TestEqual(TEXT("Second button: Desert"), Menu.Chosen[1].LevelId, UGrantMoneyLevelSelection::DesertId);
        TestTrue(TEXT("starting the campaign there"), Menu.Chosen[1].bCampaign);
        TestEqual(TEXT("Third button: Hell"), Menu.Chosen[2].LevelId, UGrantMoneyLevelSelection::HellId);
        TestTrue(TEXT("starting the campaign there"), Menu.Chosen[2].bCampaign);
        TestEqual(TEXT("Fourth button: Highlands"), Menu.Chosen[3].LevelId, UGrantMoneyLevelSelection::HighlandsId);
        TestFalse(TEXT("on its own"), Menu.Chosen[3].bCampaign);
    }

    // A row that does not exist chooses nothing.
    Widget->ChooseLevel(99);
    Widget->ChooseLevel(-1);
    TestEqual(TEXT("An unknown row is ignored"), Menu.Chosen.Num(), 4);

    TestEqual(TEXT("Quit has not been pressed"), Menu.QuitCount, 0);
    Widget->GetQuitButton()->OnClicked.Broadcast();
    TestEqual(TEXT("Quit reports once"), Menu.QuitCount, 1);
    TestEqual(TEXT("and is not a level choice"), Menu.Chosen.Num(), 4);

    // With no level list at all (a world with no campaign) Play still reports: "play what is loaded".
    MainMenuWidgetTest::FMenu Bare;
    Bare.Widget->SetLevelEntries({});
    Bare.Widget->GetPlayButton()->OnClicked.Broadcast();
    if (TestEqual(TEXT("Play with no levels still reports"), Bare.Chosen.Num(), 1))
    {
        TestTrue(TEXT("naming no level"), Bare.Chosen[0].LevelId.IsNone());
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
