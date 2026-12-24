#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RunUiPolicy.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunUiPolicyTerminalStatesTest,
    "GrantMoney.UI.RunUiPolicy.OnlyWonAndLostAreTerminal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunUiPolicyTerminalStatesTest::RunTest(const FString& Parameters)
{
    TestFalse(TEXT("Starting"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::Starting));
    TestFalse(TEXT("Active"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::Active));
    TestFalse(TEXT("BossPhase"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::BossPhase));
    TestTrue(TEXT("Won"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::Won));
    TestTrue(TEXT("Lost"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::Lost));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunUiPolicyFinishedRunTest,
    "GrantMoney.UI.RunUiPolicy.FinishedRunAllowsNoPauseMenuNoUpgradesNoResume",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunUiPolicyFinishedRunTest::RunTest(const FString& Parameters)
{
    // The whole point: a finished run can never be reopened into upgrade selection or resumed through the pause menu.
    TestFalse(TEXT("No pause menu after the run"), FRunUiPolicy::CanOpenPauseMenu(true, false));
    TestFalse(TEXT("No pause menu after the run, even with a level-up showing"), FRunUiPolicy::CanOpenPauseMenu(true, true));
    TestFalse(TEXT("No upgrade choice after the run"), FRunUiPolicy::CanShowLevelUp(true));
    TestFalse(TEXT("The pause menu cannot resume a finished run"), FRunUiPolicy::CanResumeFromPauseMenu(true, false));
    TestFalse(TEXT("Closing a level-up does not return to gameplay after the run"), FRunUiPolicy::ShouldReturnToGameplayAfterLevelUp(true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunUiPolicyRunningTest,
    "GrantMoney.UI.RunUiPolicy.RunningGameKeepsNormalFlow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunUiPolicyRunningTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Pause menu opens while playing"), FRunUiPolicy::CanOpenPauseMenu(false, false));
    TestFalse(TEXT("Pause menu cannot open over a forced level-up choice"), FRunUiPolicy::CanOpenPauseMenu(false, true));
    TestTrue(TEXT("Level-up choice shows while playing"), FRunUiPolicy::CanShowLevelUp(false));
    TestTrue(TEXT("Resume works from the pause menu"), FRunUiPolicy::CanResumeFromPauseMenu(false, false));
    TestFalse(TEXT("Resume must not unpause a level-up choice"), FRunUiPolicy::CanResumeFromPauseMenu(false, true));
    TestTrue(TEXT("Finishing the last level-up returns to gameplay"), FRunUiPolicy::ShouldReturnToGameplayAfterLevelUp(false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunUiPolicyPortalStatesTest,
    "GrantMoney.UI.RunUiPolicy.PortalPhaseIsPlayableAndLevelCompleteIsNot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunUiPolicyPortalStatesTest::RunTest(const FString& Parameters)
{
    // The portal phase is still the game being played: pausing and upgrade choices work as usual.
    TestFalse(TEXT("PortalPhase is not terminal"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::PortalPhase));
    TestTrue(TEXT("So the pause menu opens in it"), FRunUiPolicy::CanOpenPauseMenu(FRunUiPolicy::IsTerminal(EGrantMoneyRunState::PortalPhase), false));
    TestTrue(TEXT("and a level-up choice shows in it"), FRunUiPolicy::CanShowLevelUp(FRunUiPolicy::IsTerminal(EGrantMoneyRunState::PortalPhase)));

    // On the way through the portal nothing may pause, resume or open a choice any more.
    TestTrue(TEXT("LevelComplete is terminal"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::LevelComplete));
    TestFalse(TEXT("No pause menu while travelling"), FRunUiPolicy::CanOpenPauseMenu(FRunUiPolicy::IsTerminal(EGrantMoneyRunState::LevelComplete), false));
    TestFalse(TEXT("No level-up choice while travelling"), FRunUiPolicy::CanShowLevelUp(FRunUiPolicy::IsTerminal(EGrantMoneyRunState::LevelComplete)));

    // Only a won or lost run ends on the result screen.
    TestTrue(TEXT("Won shows the result screen"), FRunUiPolicy::ShowsResultScreen(EGrantMoneyRunState::Won));
    TestTrue(TEXT("Lost shows the result screen"), FRunUiPolicy::ShowsResultScreen(EGrantMoneyRunState::Lost));
    TestFalse(TEXT("LevelComplete loads the next level instead"), FRunUiPolicy::ShowsResultScreen(EGrantMoneyRunState::LevelComplete));
    TestFalse(TEXT("PortalPhase shows nothing"), FRunUiPolicy::ShowsResultScreen(EGrantMoneyRunState::PortalPhase));
    TestFalse(TEXT("Nor does BossPhase"), FRunUiPolicy::ShowsResultScreen(EGrantMoneyRunState::BossPhase));

    // The older states kept their meaning.
    TestTrue(TEXT("Won is terminal"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::Won));
    TestTrue(TEXT("Lost is terminal"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::Lost));
    TestFalse(TEXT("Active is not"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::Active));
    TestFalse(TEXT("BossPhase is not"), FRunUiPolicy::IsTerminal(EGrantMoneyRunState::BossPhase));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunUiPolicyMainMenuTest,
    "GrantMoney.UI.RunUiPolicy.MainMenuHoldsTheRunAndOwnsTheScreen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunUiPolicyMainMenuTest::RunTest(const FString& Parameters)
{
    TestFalse(TEXT("The run does not start while the menu is up"), FRunUiPolicy::CanStartRun(true));
    TestTrue(TEXT("It may start once the menu is gone"), FRunUiPolicy::CanStartRun(false));

    TestFalse(TEXT("No pause menu over the main menu"), FRunUiPolicy::CanOpenPauseMenu(false, false, true));
    TestTrue(TEXT("The pause menu still opens during play"), FRunUiPolicy::CanOpenPauseMenu(false, false, false));
    TestTrue(TEXT("Callers that do not know about the menu behave as before"), FRunUiPolicy::CanOpenPauseMenu(false, false));

    TestTrue(TEXT("Back to the menu from the pause menu"), FRunUiPolicy::CanReturnToMainMenu(true, false, false));
    TestTrue(TEXT("Back to the menu from a result screen"), FRunUiPolicy::CanReturnToMainMenu(false, true, false));
    TestFalse(TEXT("Not in the middle of play"), FRunUiPolicy::CanReturnToMainMenu(false, false, false));
    TestFalse(TEXT("Not from the menu itself"), FRunUiPolicy::CanReturnToMainMenu(false, false, true));
    TestFalse(TEXT("Not from the menu even if something else claims the screen"), FRunUiPolicy::CanReturnToMainMenu(true, true, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunUiPolicyTotemOfferTest,
    "GrantMoney.UI.RunUiPolicy.TotemMenuWaitsForTheLevelUpChoice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunUiPolicyTotemOfferTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Shows during play"), FRunUiPolicy::CanShowTotemOffer(false, false));
    TestFalse(TEXT("Not over a level-up choice"), FRunUiPolicy::CanShowTotemOffer(false, true));
    TestFalse(TEXT("Not once the run is finished"), FRunUiPolicy::CanShowTotemOffer(true, false));
    TestFalse(TEXT("Answering the level-up does not resume the game while a totem menu waits"), FRunUiPolicy::ShouldReturnToGameplayAfterLevelUp(false, true));
    TestTrue(TEXT("It does when none waits"), FRunUiPolicy::ShouldReturnToGameplayAfterLevelUp(false, false));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
