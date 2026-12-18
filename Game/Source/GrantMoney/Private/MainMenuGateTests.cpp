#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GrantMoneyCampaign.h"
#include "GrantMoneyGameMode.h"
#include "GrantMoneyLevelSelection.h"
#include "MainMenuLogic.h"
#include "RunController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/MainMenuTestTypes.h"

// The main menu's hold on the run start (SCRUM-X6), with a real game mode and run controller in a test
// world. The map and the player are stood in for by ATestMainMenuGameMode; nothing here loads a map.

namespace MainMenuGateTest
{
    // GrantMoney.SkipMainMenu off for the length of a test, whatever the developer left it at.
    struct FScopedNoSkip
    {
        const bool bWasSkipping = FMainMenuLogic::IsSkipRequested();
        FScopedNoSkip() { FMainMenuLogic::SetSkipRequested(false); }
        ~FScopedNoSkip() { FMainMenuLogic::SetSkipRequested(bWasSkipping); }
    };

    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        ATestMainMenuGameMode* GameMode = nullptr;

        bool Create(FAutomationTestBase& Test)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            GameMode = World()->SpawnActor<ATestMainMenuGameMode>();
            return Test.TestNotNull(TEXT("Game mode spawned"), GameMode);
        }

        void Tick(float Seconds)
        {
            // In steps no longer than the game mode's 0.1 s poll, so its timer gets its turns.
            for (float Remaining = Seconds; Remaining > 0.0f; Remaining -= 0.05f)
            {
                WorldWrapper.TickTestWorld(0.05f);
            }
        }

        // Gives the game mode a free-standing campaign, so the test does not depend on what the test
        // world's own game instance holds. It is in the state the first map load of a session leaves it
        // in: the campaign on Grassy Plains, nothing selected.
        UGrantMoneyCampaign* AddCampaign()
        {
            UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
            Selection = NewObject<UGrantMoneyLevelSelection>(GameInstance);
            Campaign = NewObject<UGrantMoneyCampaign>(GameInstance);
            Campaign->SetLevelSelection(Selection);
            Campaign->SyncWithSelection();
            GameMode->SetMenuCampaignOverride(Campaign);
            return Campaign;
        }

        UGrantMoneyLevelSelection* Selection = nullptr;
        UGrantMoneyCampaign* Campaign = nullptr;

        ARunController* Run() const { return GameMode->GetRunController(); }
        UWorld* World() const { return WorldWrapper.GetTestWorld(); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuGateHoldsRunTest,
    "GrantMoney.Menu.GameMode.RunWaitsForTheMenuAndStartsWhenItIsDismissed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuGateHoldsRunTest::RunTest(const FString& Parameters)
{
    const MainMenuGateTest::FScopedNoSkip NoSkip;

    MainMenuGateTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // What HandleStartingNewPlayer does when the menu is to be shown: hold first, then prepare.
    Scene.GameMode->BeginMainMenuGate();
    TestTrue(TEXT("The game mode is holding the run"), Scene.GameMode->IsMainMenuBlocking());
    Scene.GameMode->ExposedPrepareRun();

    ARunController* Run = Scene.Run();
    if (!TestNotNull(TEXT("The run is prepared behind the menu"), Run))
    {
        return false;
    }

    Run->StartDelaySeconds = 0.0f;

    // The level is ready (the test game mode says so), yet nothing starts for as long as the menu is up:
    // far longer than the 10 s after which an unready level is given up on.
    Scene.Tick(12.0f);
    TestFalse(TEXT("The run has not been started"), Run->HasStarted());
    TestTrue(TEXT("It is still in Starting"), Run->GetState() == EGrantMoneyRunState::Starting);
    TestEqual(TEXT("The clock has not counted"), Run->GetElapsedSeconds(), 0.0f);
    TestFalse(TEXT("Normal spawning is not allowed yet"), Run->IsNormalSpawningAllowed());
    TestTrue(TEXT("Still holding"), Scene.GameMode->IsMainMenuBlocking());

    // Play on the level that is loaded: the menu goes and the run starts at once, with no reload.
    TestTrue(TEXT("Play starts the run here"), Scene.GameMode->ApplyMainMenuChoice(NAME_None, true) == EMainMenuStartResult::StartedHere);
    TestFalse(TEXT("No longer holding"), Scene.GameMode->IsMainMenuBlocking());
    TestTrue(TEXT("The run was started by the dismissal itself"), Run->HasStarted());
    TestTrue(TEXT("and is Active"), Run->GetState() == EGrantMoneyRunState::Active);

    Scene.Tick(1.0f);
    TestTrue(TEXT("The clock counts now"), Run->GetElapsedSeconds() > 0.5f);

    // The menu is gone: a second choice does nothing.
    TestTrue(TEXT("A choice with no menu up is refused"), Scene.GameMode->ApplyMainMenuChoice(NAME_None, true) == EMainMenuStartResult::Refused);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuGateWaitsForLevelTest,
    "GrantMoney.Menu.GameMode.DismissingBeforeTheLevelIsReadyStartsItWhenReady",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuGateWaitsForLevelTest::RunTest(const FString& Parameters)
{
    const MainMenuGateTest::FScopedNoSkip NoSkip;

    MainMenuGateTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // The map is still being built when the player presses Play.
    Scene.GameMode->bTestRunReady = false;
    Scene.GameMode->BeginMainMenuGate();
    Scene.GameMode->ExposedPrepareRun();

    ARunController* Run = Scene.Run();
    if (!TestNotNull(TEXT("Run"), Run))
    {
        return false;
    }

    Run->StartDelaySeconds = 0.0f;
    Scene.Tick(0.5f);

    TestTrue(TEXT("Dismissing is accepted"), Scene.GameMode->ApplyMainMenuChoice(NAME_None, true) == EMainMenuStartResult::StartedHere);
    TestFalse(TEXT("but the run waits for the level"), Run->HasStarted());

    Scene.Tick(0.5f);
    TestFalse(TEXT("and keeps waiting"), Run->HasStarted());

    Scene.GameMode->bTestRunReady = true;
    Scene.Tick(0.3f);
    TestTrue(TEXT("The run starts on the next poll once the level is ready"), Run->HasStarted());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuGateSkipTest,
    "GrantMoney.Menu.GameMode.SkipVariableReleasesAHeldRunAndTestsNeverGetAMenu",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuGateSkipTest::RunTest(const FString& Parameters)
{
    const MainMenuGateTest::FScopedNoSkip NoSkip;

    MainMenuGateTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // An automation test world never asks for a menu, so every other test starts its run as before.
    TestTrue(TEXT("The menu is on by default"), Scene.GameMode->bShowMainMenuOnStart);
    TestFalse(TEXT("but not for a test world"), Scene.GameMode->ShouldShowMainMenuFor(nullptr));

    // Without the hold the run starts as soon as the level is ready, exactly as before the menu existed.
    Scene.GameMode->ExposedPrepareRun();
    ARunController* Run = Scene.Run();
    if (!TestNotNull(TEXT("Run"), Run))
    {
        return false;
    }
    TestTrue(TEXT("No menu: the run starts with PrepareRun"), Run->HasStarted());

    // A second world, held, then GrantMoney.SkipMainMenu 1 typed while the menu is up.
    MainMenuGateTest::FScene Held;
    if (!Held.Create(*this))
    {
        return false;
    }

    Held.GameMode->BeginMainMenuGate();
    Held.GameMode->ExposedPrepareRun();
    Held.Tick(0.5f);
    TestFalse(TEXT("Held: not started"), Held.Run() && Held.Run()->HasStarted());

    FMainMenuLogic::SetSkipRequested(true);
    Held.Tick(0.3f);
    TestFalse(TEXT("Skip released the hold"), Held.GameMode->IsMainMenuBlocking());
    TestTrue(TEXT("and the run started"), Held.Run() && Held.Run()->HasStarted());

    // A third world: the menu was asked for (GrantMoney.MainMenu) while the variable was already 1. It
    // must stay up, or the command would show a menu that closes itself at once.
    MainMenuGateTest::FScene Requested;
    if (!Requested.Create(*this))
    {
        return false;
    }

    Requested.GameMode->BeginMainMenuGate();
    Requested.GameMode->ExposedPrepareRun();
    Requested.Tick(0.5f);
    TestTrue(TEXT("A menu shown while skip was already 1 stays up"), Requested.GameMode->IsMainMenuBlocking());

    // Setting it to 0 and to 1 again is a fresh "skip it now".
    FMainMenuLogic::SetSkipRequested(false);
    Requested.Tick(0.3f);
    TestTrue(TEXT("Still up with skip at 0"), Requested.GameMode->IsMainMenuBlocking());
    FMainMenuLogic::SetSkipRequested(true);
    Requested.Tick(0.3f);
    TestFalse(TEXT("Typed again, it closes the menu"), Requested.GameMode->IsMainMenuBlocking());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMainMenuGateLevelChoiceTest,
    "GrantMoney.Menu.GameMode.ChoosingAnotherLevelPointsTheCampaignAtItAndAsksForAReload",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMainMenuGateLevelChoiceTest::RunTest(const FString& Parameters)
{
    const MainMenuGateTest::FScopedNoSkip NoSkip;

    // Level Select -> Highlands: a level outside the campaign, played on its own.
    {
        MainMenuGateTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        UGrantMoneyCampaign* Campaign = Scene.AddCampaign();
        Scene.GameMode->BeginMainMenuGate();
        Scene.GameMode->ExposedPrepareRun();

        // A level nobody defined changes nothing and leaves the menu up.
        TestTrue(TEXT("An unknown level is refused"), Scene.GameMode->ApplyMainMenuChoice(TEXT("Nowhere"), false) == EMainMenuStartResult::Refused);
        TestTrue(TEXT("An unknown campaign level is refused"), Scene.GameMode->ApplyMainMenuChoice(TEXT("Nowhere"), true) == EMainMenuStartResult::Refused);
        TestFalse(TEXT("A refused choice does not dismiss the menu"), Campaign->GetMenuSession().bDismissed);
        TestTrue(TEXT("The campaign is still on Plains"), Campaign->IsCampaign() && Campaign->GetCurrentLevelId() == UGrantMoneyLevelSelection::PlainsId);

        TestTrue(TEXT("Highlands needs the map loaded again"), Scene.GameMode->ApplyMainMenuChoice(UGrantMoneyLevelSelection::HighlandsId, false) == EMainMenuStartResult::NeedsTravel);
        TestTrue(TEXT("The run is now Highlands on its own"), Campaign->IsSingleLevel() && Campaign->GetCurrentLevelId() == UGrantMoneyLevelSelection::HighlandsId);
        TestEqual(TEXT("and it is what the next load builds"), Scene.Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::HighlandsId);
        TestTrue(TEXT("The menu is dismissed for the session, so the reload goes straight into the run"), Campaign->GetMenuSession().bDismissed);

        // The world behind the menu is about to be replaced: its own run must never start.
        TestTrue(TEXT("This world stays held"), Scene.GameMode->IsMainMenuBlocking());
        Scene.Tick(1.0f);
        TestFalse(TEXT("and its run does not start"), Scene.Run() && Scene.Run()->HasStarted());
    }

    // Level Select -> Desert: the campaign, starting on its second level.
    {
        MainMenuGateTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        UGrantMoneyCampaign* Campaign = Scene.AddCampaign();
        Scene.GameMode->BeginMainMenuGate();
        Scene.GameMode->ExposedPrepareRun();

        TestTrue(TEXT("Desert needs the map loaded again"), Scene.GameMode->ApplyMainMenuChoice(UGrantMoneyLevelSelection::DesertId, true) == EMainMenuStartResult::NeedsTravel);
        TestTrue(TEXT("The campaign continues from the Desert"), Campaign->IsCampaign() && Campaign->GetCurrentLevelId() == UGrantMoneyLevelSelection::DesertId);
        TestEqual(TEXT("as level 2 of 3"), Campaign->GetLevelNumber(), 2);
        TestFalse(TEXT("so its boss opens a portal, not Victory"), Campaign->IsFinalLevel());

        // Going back to the menu from there: a fresh campaign on Plains, and the menu asked for again.
        TestTrue(TEXT("Returning to the menu is prepared"), Scene.GameMode->PrepareReturnToMainMenu());
        TestTrue(TEXT("The session asks for the menu"), Campaign->GetMenuSession().bRequested);
        TestTrue(TEXT("The run is the campaign from Plains again"), Campaign->IsCampaign() && Campaign->GetLevelNumber() == 1 && Campaign->GetCurrentLevelId() == UGrantMoneyLevelSelection::PlainsId);
        TestFalse(TEXT("with nothing selected, so Plains loads as set up in the Editor"), Scene.Selection->HasSelection());

        FMainMenuStartContext Context;
        Context.bHasMenuCapablePlayer = true;
        Context.Session = Campaign->GetMenuSession();
        TestTrue(TEXT("The next load shows the menu although it was dismissed before"), FMainMenuLogic::ShouldShowOnStart(Context));
    }

    // Play, or Level Select -> Grassy Plains: the level already loaded. No reload.
    {
        MainMenuGateTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        UGrantMoneyCampaign* Campaign = Scene.AddCampaign();
        Scene.GameMode->BeginMainMenuGate();
        Scene.GameMode->ExposedPrepareRun();
        if (!TestNotNull(TEXT("Run"), Scene.Run()))
        {
            return false;
        }

        TestTrue(TEXT("Plains starts here"), Scene.GameMode->ApplyMainMenuChoice(UGrantMoneyLevelSelection::PlainsId, true) == EMainMenuStartResult::StartedHere);
        TestTrue(TEXT("The run has started"), Scene.Run()->HasStarted());
        TestTrue(TEXT("The menu is dismissed for the session"), Campaign->GetMenuSession().bDismissed);
        TestTrue(TEXT("The campaign was not touched"), Campaign->IsCampaign() && Campaign->GetLevelNumber() == 1);
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
