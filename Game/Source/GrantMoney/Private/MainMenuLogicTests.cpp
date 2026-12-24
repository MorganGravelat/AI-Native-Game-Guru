#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GrantMoneyCampaign.h"
#include "GrantMoneyLevelDefinition.h"
#include "GrantMoneyLevelSelection.h"
#include "MainMenuLogic.h"

// The main menu's rules (SCRUM-X6) against synthetic data: when it shows, what its level list holds, when
// a choice needs the map loaded again, and what the hint lines say.

namespace MainMenuLogicTest
{
    FMainMenuStartContext FirstLoad()
    {
        FMainMenuStartContext Context;
        Context.bEnabledOnGameMode = true;
        Context.bSkipRequested = false;
        Context.bHasMenuCapablePlayer = true;
        Context.bHeadless = false;
        return Context;
    }

    FGrantMoneyLevelDefinition MakeLevel(FName Id, const TCHAR* DisplayName)
    {
        FGrantMoneyLevelDefinition Definition;
        Definition.Id = Id;
        Definition.DisplayName = FText::FromString(DisplayName);
        return Definition;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuShownOncePerSessionTest,
    "GrantMoney.Menu.Logic.ShownOnTheFirstLoadAndNotAgain",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuShownOncePerSessionTest::RunTest(const FString& Parameters)
{
    FMainMenuStartContext Context = MainMenuLogicTest::FirstLoad();
    TestTrue(TEXT("The first map load of a session shows the menu"), FMainMenuLogic::ShouldShowOnStart(Context));

    // The player presses Play. Every later load of the session (Restart, a portal) goes straight in.
    Context.Session.MarkDismissed();
    TestTrue(TEXT("Dismissing is remembered"), Context.Session.bDismissed);
    TestFalse(TEXT("A reload after the menu was dismissed does not show it again"), FMainMenuLogic::ShouldShowOnStart(Context));
    TestFalse(TEXT("And a second reload does not either"), FMainMenuLogic::ShouldShowOnStart(Context));

    // Going back to the menu is an explicit request, good for one showing.
    Context.Session.RequestMenu();
    TestTrue(TEXT("An explicit request shows it on the next load"), FMainMenuLogic::ShouldShowOnStart(Context));
    Context.Session.MarkDismissed();
    TestFalse(TEXT("Dismissing it again clears the request"), Context.Session.bRequested);
    TestFalse(TEXT("So the load after that is back to no menu"), FMainMenuLogic::ShouldShowOnStart(Context));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuSkipSwitchesTest,
    "GrantMoney.Menu.Logic.SkipSwitchesAndHeadlessRuns",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuSkipSwitchesTest::RunTest(const FString& Parameters)
{
    // The two development switches.
    FMainMenuStartContext Off = MainMenuLogicTest::FirstLoad();
    Off.bEnabledOnGameMode = false;
    TestFalse(TEXT("bShowMainMenuOnStart off: no menu"), FMainMenuLogic::ShouldShowOnStart(Off));

    FMainMenuStartContext Skip = MainMenuLogicTest::FirstLoad();
    Skip.bSkipRequested = true;
    TestFalse(TEXT("GrantMoney.SkipMainMenu 1: no menu"), FMainMenuLogic::ShouldShowOnStart(Skip));

    // GrantMoney.MainMenu is an explicit request and wins over both.
    Off.Session.RequestMenu();
    Skip.Session.RequestMenu();
    TestTrue(TEXT("A request beats the game mode switch"), FMainMenuLogic::ShouldShowOnStart(Off));
    TestTrue(TEXT("A request beats the skip variable"), FMainMenuLogic::ShouldShowOnStart(Skip));

    // Nothing beats "there is nobody to press Play".
    FMainMenuStartContext Headless = MainMenuLogicTest::FirstLoad();
    Headless.bHeadless = true;
    TestFalse(TEXT("A headless run or an automation test gets no menu"), FMainMenuLogic::ShouldShowOnStart(Headless));
    Headless.Session.RequestMenu();
    TestFalse(TEXT("Not even when asked for"), FMainMenuLogic::ShouldShowOnStart(Headless));

    FMainMenuStartContext NoPlayer = MainMenuLogicTest::FirstLoad();
    NoPlayer.bHasMenuCapablePlayer = false;
    TestFalse(TEXT("No local player who can see a menu: no menu"), FMainMenuLogic::ShouldShowOnStart(NoPlayer));

    // The console variable itself.
    const bool bWasSkipping = FMainMenuLogic::IsSkipRequested();
    FMainMenuLogic::SetSkipRequested(true);
    TestTrue(TEXT("The skip variable can be set"), FMainMenuLogic::IsSkipRequested());
    FMainMenuLogic::SetSkipRequested(false);
    TestFalse(TEXT("and cleared"), FMainMenuLogic::IsSkipRequested());
    FMainMenuLogic::SetSkipRequested(bWasSkipping);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuLevelEntriesTest,
    "GrantMoney.Menu.Logic.LevelListIsTheCampaignThenTheExperimentalLevels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuLevelEntriesTest::RunTest(const FString& Parameters)
{
    // The real definitions and the real campaign order.
    const TArray<FGrantMoneyLevelDefinition> Definitions = UGrantMoneyLevelSelection::MakeDefaultDefinitions();
    const TArray<FName> Order = UGrantMoneyCampaign::MakeDefaultLevelOrder();
    const TArray<FMainMenuLevelEntry> Entries = FMainMenuLogic::BuildLevelEntries(Definitions, Order);

    if (!TestEqual(TEXT("Four levels: three in the campaign and Highlands"), Entries.Num(), 4))
    {
        return false;
    }

    TestEqual(TEXT("First: Plains"), Entries[0].LevelId, UGrantMoneyLevelSelection::PlainsId);
    TestEqual(TEXT("Second: Desert"), Entries[1].LevelId, UGrantMoneyLevelSelection::DesertId);
    TestEqual(TEXT("Third: Hell"), Entries[2].LevelId, UGrantMoneyLevelSelection::HellId);
    TestEqual(TEXT("Last: Highlands"), Entries[3].LevelId, UGrantMoneyLevelSelection::HighlandsId);

    for (int32 Index = 0; Index < 3; ++Index)
    {
        TestTrue(TEXT("A campaign level starts the campaign there"), Entries[Index].bCampaign);
        TestFalse(TEXT("and is not experimental"), Entries[Index].bExperimental);
        TestEqual(TEXT("Numbered in campaign order"), Entries[Index].CampaignNumber, Index + 1);
    }

    TestFalse(TEXT("Highlands is played on its own"), Entries[3].bCampaign);
    TestTrue(TEXT("and is marked experimental"), Entries[3].bExperimental);
    TestEqual(TEXT("with no campaign number"), Entries[3].CampaignNumber, 0);

    // The labels use each definition's display name.
    const FGrantMoneyLevelDefinition* Plains = Definitions.FindByPredicate([](const FGrantMoneyLevelDefinition& D) { return D.Id == UGrantMoneyLevelSelection::PlainsId; });
    if (TestNotNull(TEXT("Plains is defined"), Plains))
    {
        TestEqual(TEXT("The entry carries the display name"), Entries[0].DisplayName.ToString(), Plains->DisplayName.ToString());
        TestEqual(TEXT("The label is 'Level 1:  <display name>'"), Entries[0].Label, FString::Printf(TEXT("Level 1:  %s"), *Plains->DisplayName.ToString()));
    }
    TestTrue(TEXT("The experimental label says so"), Entries[3].Label.Contains(TEXT("(experimental)")) && Entries[3].Label.StartsWith(Entries[3].DisplayName.ToString()));

    // Play is the campaign's first level.
    FMainMenuLevelEntry Play;
    TestTrue(TEXT("Play finds the campaign's first level"), FMainMenuLogic::FindPlayEntry(Entries, Play));
    TestEqual(TEXT("which is Plains"), Play.LevelId, UGrantMoneyLevelSelection::PlainsId);
    TestTrue(TEXT("as a campaign"), Play.bCampaign);

    // Synthetic data: order follows the campaign, not the definitions; unknown and repeated ids are
    // skipped; a level with no display name shows its id.
    TArray<FGrantMoneyLevelDefinition> Custom;
    Custom.Add(MainMenuLogicTest::MakeLevel(TEXT("Bonus"), TEXT("")));
    Custom.Add(MainMenuLogicTest::MakeLevel(TEXT("B"), TEXT("Second")));
    Custom.Add(MainMenuLogicTest::MakeLevel(TEXT("A"), TEXT("First")));
    const TArray<FMainMenuLevelEntry> CustomEntries = FMainMenuLogic::BuildLevelEntries(Custom, { FName(TEXT("A")), FName(TEXT("Missing")), FName(TEXT("B")), FName(TEXT("A")) });
    if (TestEqual(TEXT("Three entries from three definitions"), CustomEntries.Num(), 3))
    {
        TestEqual(TEXT("Campaign order wins"), CustomEntries[0].LevelId, FName(TEXT("A")));
        TestEqual(TEXT("A level keeps its place in the campaign even when one before it is missing"), CustomEntries[1].CampaignNumber, 3);
        TestEqual(TEXT("The level outside the campaign is last"), CustomEntries[2].LevelId, FName(TEXT("Bonus")));
        TestEqual(TEXT("and shows its id when it has no display name"), CustomEntries[2].DisplayName.ToString(), FString(TEXT("Bonus")));
    }

    // No campaign level at all: Play has nothing of its own to start.
    FMainMenuLevelEntry None;
    TestFalse(TEXT("With no campaign level Play reports that"), FMainMenuLogic::FindPlayEntry(FMainMenuLogic::BuildLevelEntries(Custom, TArray<FName>()), None));
    TestEqual(TEXT("and falls back to the first level there is"), None.LevelId, FName(TEXT("Bonus")));
    FMainMenuLevelEntry Empty;
    TestFalse(TEXT("An empty list gives nothing"), FMainMenuLogic::FindPlayEntry(TArray<FMainMenuLevelEntry>(), Empty));
    TestTrue(TEXT("and names no level"), Empty.LevelId.IsNone());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuNeedsTravelTest,
    "GrantMoney.Menu.Logic.OnlyADifferentLevelOrModeNeedsAReload",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuNeedsTravelTest::RunTest(const FString& Parameters)
{
    const FName Plains = UGrantMoneyLevelSelection::PlainsId;
    const FName Desert = UGrantMoneyLevelSelection::DesertId;
    const FName Highlands = UGrantMoneyLevelSelection::HighlandsId;

    TestFalse(TEXT("Play on the loaded campaign level starts where it is"), FMainMenuLogic::NeedsTravel(Plains, true, Plains, true));
    TestTrue(TEXT("Another campaign level needs a reload"), FMainMenuLogic::NeedsTravel(Plains, true, Desert, true));
    TestTrue(TEXT("Highlands needs a reload"), FMainMenuLogic::NeedsTravel(Plains, true, Highlands, false));
    TestTrue(TEXT("The same level in the other mode needs one too: the run was prepared for the mode it loaded in"), FMainMenuLogic::NeedsTravel(Plains, true, Plains, false));
    TestFalse(TEXT("Highlands chosen while Highlands is loaded on its own starts where it is"), FMainMenuLogic::NeedsTravel(Highlands, false, Highlands, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuHintTextTest,
    "GrantMoney.Menu.Logic.HintLinesNameTheKeyboardKeys",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuHintTextTest::RunTest(const FString& Parameters)
{
    const FString Hint = FMainMenuLogic::FormatControlsHint(
        { EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::Up, EKeys::Gamepad_LeftX },
        { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom },
        { EKeys::Gamepad_FaceButton_Right, EKeys::LeftShift },
        { EKeys::Escape },
        { EKeys::LeftControl });

    TestTrue(TEXT("Slide is named"), Hint.Contains(FString::Printf(TEXT("Slide: %s"), *EKeys::LeftControl.GetDisplayName().ToString())));
    TestTrue(TEXT("W, A, S and D in any mapping order read 'W A S D', without the extra keys"), Hint.Contains(TEXT("Move: W A S D    ")));
    TestTrue(TEXT("Jump names its keyboard key"), Hint.Contains(FString::Printf(TEXT("Jump: %s"), *EKeys::SpaceBar.GetDisplayName().ToString())));
    TestTrue(TEXT("Dash skips the gamepad key in front of its keyboard key"), Hint.Contains(FString::Printf(TEXT("Dash: %s"), *EKeys::LeftShift.GetDisplayName().ToString())));
    TestTrue(TEXT("Pause is there when its key is known"), Hint.Contains(FString::Printf(TEXT("Pause: %s"), *EKeys::Escape.GetDisplayName().ToString())));
    TestFalse(TEXT("No gamepad key is named"), Hint.Contains(TEXT("Gamepad")));

    // An action with no keyboard key is left out rather than shown empty.
    const FString NoPause = FMainMenuLogic::FormatControlsHint({ EKeys::W }, { EKeys::SpaceBar }, { EKeys::LeftShift }, {});
    TestFalse(TEXT("No pause key: no Pause entry"), NoPause.Contains(TEXT("Pause")));
    TestTrue(TEXT("The rest is still there"), NoPause.Contains(TEXT("Move: W    ")) && NoPause.Contains(TEXT("Jump:")) && NoPause.Contains(TEXT("Dash:")));
    TestTrue(TEXT("Other move keys are listed in mapping order"), FMainMenuLogic::FormatControlsHint({ EKeys::Up, EKeys::Down }, {}, {}, {}).StartsWith(FString::Printf(TEXT("Move: %s %s"), *EKeys::Up.GetDisplayName().ToString(), *EKeys::Down.GetDisplayName().ToString())));

    // Nothing known at all still says something useful.
    const FString Fallback = FMainMenuLogic::FormatControlsHint({}, {}, {}, {});
    TestTrue(TEXT("The fallback names move, jump and dash"), Fallback.Contains(TEXT("Move")) && Fallback.Contains(TEXT("Jump")) && Fallback.Contains(TEXT("Dash")));

    TestEqual(TEXT("The return hint names the first keyboard key"), FMainMenuLogic::FormatReturnHint({ EKeys::Gamepad_Special_Left, EKeys::M }), FString(TEXT("M  -  Main Menu")));
    TestTrue(TEXT("No keyboard key: no return hint"), FMainMenuLogic::FormatReturnHint({ EKeys::Gamepad_Special_Left }).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuSessionOnCampaignTest,
    "GrantMoney.Menu.Logic.SessionLivesOnTheCampaignAndOutlivesARestart",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuSessionOnCampaignTest::RunTest(const FString& Parameters)
{
    // The same free-standing subsystems the campaign tests use.
    UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
    UGrantMoneyLevelSelection* Selection = NewObject<UGrantMoneyLevelSelection>(GameInstance);
    UGrantMoneyCampaign* Campaign = NewObject<UGrantMoneyCampaign>(GameInstance);
    Campaign->SetLevelSelection(Selection);
    Campaign->SyncWithSelection();

    TestFalse(TEXT("A new session has not dismissed the menu"), Campaign->GetMenuSession().bDismissed);

    Campaign->GetMenuSession().MarkDismissed();

    // Everything that reloads the map during a session leaves the flag alone.
    Campaign->ResetRun();
    TestTrue(TEXT("Restart keeps the menu dismissed"), Campaign->GetMenuSession().bDismissed);
    Campaign->AdvanceToNextLevel(30.0f);
    TestTrue(TEXT("Going through a portal keeps it dismissed"), Campaign->GetMenuSession().bDismissed);
    Campaign->StartSingleLevel(UGrantMoneyLevelSelection::HighlandsId);
    TestTrue(TEXT("Choosing another level keeps it dismissed"), Campaign->GetMenuSession().bDismissed);
    Campaign->StartCampaign();
    TestTrue(TEXT("A new campaign keeps it dismissed"), Campaign->GetMenuSession().bDismissed);

    FMainMenuStartContext Context = MainMenuLogicTest::FirstLoad();
    Context.Session = Campaign->GetMenuSession();
    TestFalse(TEXT("So none of those loads shows the menu"), FMainMenuLogic::ShouldShowOnStart(Context));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
