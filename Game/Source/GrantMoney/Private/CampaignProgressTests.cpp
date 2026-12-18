#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CampaignProgress.h"

// The campaign's pure rules (SCRUM-X5): the order of the levels, when a level is the last one, what
// advancing and resetting do, and how the totals add up.

namespace CampaignProgressTest
{
    const FName Plains(TEXT("Plains"));
    const FName Desert(TEXT("Desert"));
    const FName Hell(TEXT("Hell"));
    const FName Highlands(TEXT("Highlands"));

    FCampaignProgress MakeProgress()
    {
        FCampaignProgress Progress;
        Progress.LevelOrder = { Plains, Desert, Hell };
        return Progress;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCampaignProgressOrderTest,
    "GrantMoney.Campaign.Progress.PlaysTheLevelsInOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCampaignProgressOrderTest::RunTest(const FString& Parameters)
{
    using namespace CampaignProgressTest;
    FCampaignProgress Progress = MakeProgress();

    // A fresh progress is already a campaign on its first level: what a plain Play gets.
    TestTrue(TEXT("Starts as a campaign"), Progress.IsCampaign() && !Progress.IsSingleLevel());
    TestEqual(TEXT("On the first level"), Progress.GetCurrentLevelId(), Plains);
    TestEqual(TEXT("Level 1"), Progress.GetLevelNumber(), 1);
    TestEqual(TEXT("of 3"), Progress.GetLevelCount(), 3);
    TestFalse(TEXT("The first level is not the last"), Progress.IsFinalLevel());
    TestTrue(TEXT("So its boss opens a portal"), Progress.BossDefeatOpensPortal());
    TestEqual(TEXT("Desert is next"), Progress.GetNextLevelId(), Desert);
    TestEqual(TEXT("Nothing cleared yet"), Progress.GetLevelsCleared(), 0);

    // Plains -> Desert.
    TestTrue(TEXT("Advancing from Plains works"), Progress.Advance(180.0f));
    TestEqual(TEXT("Now on Desert"), Progress.GetCurrentLevelId(), Desert);
    TestEqual(TEXT("Level 2"), Progress.GetLevelNumber(), 2);
    TestEqual(TEXT("One level cleared"), Progress.GetLevelsCleared(), 1);
    TestEqual(TEXT("Its time is carried"), Progress.GetCarriedSurvivalSeconds(), 180.0f);
    TestTrue(TEXT("Desert's boss opens a portal too"), Progress.BossDefeatOpensPortal());

    // Desert -> Hell.
    TestTrue(TEXT("Advancing from Desert works"), Progress.Advance(200.0f));
    TestEqual(TEXT("Now on Hell"), Progress.GetCurrentLevelId(), Hell);
    TestEqual(TEXT("Level 3"), Progress.GetLevelNumber(), 3);
    TestTrue(TEXT("Hell is the final level"), Progress.IsFinalLevel());
    TestFalse(TEXT("Its boss ends the run instead of opening a portal"), Progress.BossDefeatOpensPortal());
    TestTrue(TEXT("Nothing follows Hell"), Progress.GetNextLevelId().IsNone());
    TestEqual(TEXT("Two levels cleared"), Progress.GetLevelsCleared(), 2);
    TestEqual(TEXT("Both times carried"), Progress.GetCarriedSurvivalSeconds(), 380.0f);
    TestEqual(TEXT("The total adds the current level's time"), Progress.GetTotalSurvivalSeconds(45.0f), 425.0f);

    // The final level cannot be advanced past.
    TestFalse(TEXT("There is no level after Hell"), Progress.Advance(210.0f));
    TestEqual(TEXT("Still on Hell"), Progress.GetCurrentLevelId(), Hell);
    TestEqual(TEXT("A refused advance counts nothing"), Progress.GetLevelsCleared(), 2);
    TestEqual(TEXT("and carries nothing"), Progress.GetCarriedSurvivalSeconds(), 380.0f);

    // The final boss: the level is counted once.
    Progress.RecordLevelCleared(210.0f);
    Progress.RecordLevelCleared(210.0f);
    TestEqual(TEXT("All three levels cleared, counted once"), Progress.GetLevelsCleared(), 3);
    TestEqual(TEXT("Total time of the run"), Progress.GetCarriedSurvivalSeconds(), 590.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCampaignProgressResetTest,
    "GrantMoney.Campaign.Progress.ResetStartsAFreshRun",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCampaignProgressResetTest::RunTest(const FString& Parameters)
{
    using namespace CampaignProgressTest;
    FCampaignProgress Progress = MakeProgress();

    Progress.Advance(100.0f);
    Progress.Advance(100.0f);
    Progress.Reset();
    TestEqual(TEXT("Reset goes back to the first level"), Progress.GetCurrentLevelId(), Plains);
    TestEqual(TEXT("with nothing cleared"), Progress.GetLevelsCleared(), 0);
    TestEqual(TEXT("and no carried time"), Progress.GetCarriedSurvivalSeconds(), 0.0f);
    TestTrue(TEXT("Still a campaign"), Progress.IsCampaign());

    // A developer jump starts the campaign on a later level, with clean totals.
    Progress.Advance(100.0f);
    TestTrue(TEXT("Jumping to Hell works"), Progress.StartCampaignAt(Hell));
    TestEqual(TEXT("On Hell"), Progress.GetCurrentLevelId(), Hell);
    TestEqual(TEXT("as level 3"), Progress.GetLevelNumber(), 3);
    TestEqual(TEXT("Totals are clean"), Progress.GetLevelsCleared(), 0);
    TestFalse(TEXT("A level outside the campaign cannot be jumped to"), Progress.StartCampaignAt(Highlands));
    TestEqual(TEXT("and the run is left alone"), Progress.GetCurrentLevelId(), Hell);

    // An empty campaign is harmless.
    FCampaignProgress Empty;
    TestTrue(TEXT("No levels: no current level"), Empty.GetCurrentLevelId().IsNone());
    TestFalse(TEXT("No levels: nothing to advance to"), Empty.Advance(1.0f));
    TestTrue(TEXT("No levels: nothing follows"), Empty.IsFinalLevel());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCampaignProgressSingleLevelTest,
    "GrantMoney.Campaign.Progress.SingleLevelEndsAtItsBoss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCampaignProgressSingleLevelTest::RunTest(const FString& Parameters)
{
    using namespace CampaignProgressTest;
    FCampaignProgress Progress = MakeProgress();
    Progress.Advance(100.0f);

    TestFalse(TEXT("No level, no single-level run"), Progress.StartSingleLevel(NAME_None));
    TestTrue(TEXT("Still the campaign"), Progress.IsCampaign());

    // Plains on its own: the Module 3 flow.
    TestTrue(TEXT("Plains can be played on its own"), Progress.StartSingleLevel(Plains));
    TestTrue(TEXT("Single-level mode"), Progress.IsSingleLevel() && !Progress.IsCampaign());
    TestEqual(TEXT("The level"), Progress.GetCurrentLevelId(), Plains);
    TestTrue(TEXT("It is its own final level"), Progress.IsFinalLevel());
    TestFalse(TEXT("So its boss wins the run: no portal"), Progress.BossDefeatOpensPortal());
    TestEqual(TEXT("Level 1"), Progress.GetLevelNumber(), 1);
    TestEqual(TEXT("of 1"), Progress.GetLevelCount(), 1);
    TestEqual(TEXT("Totals were cleared"), Progress.GetLevelsCleared(), 0);
    TestFalse(TEXT("A single level cannot be advanced"), Progress.Advance(50.0f));
    TestTrue(TEXT("Nothing follows it"), Progress.GetNextLevelId().IsNone());

    // A level outside the campaign order (Highlands) works the same way.
    TestTrue(TEXT("Highlands can be played on its own"), Progress.StartSingleLevel(Highlands));
    TestEqual(TEXT("The level"), Progress.GetCurrentLevelId(), Highlands);
    Progress.RecordLevelCleared(120.0f);
    TestEqual(TEXT("Winning it counts one level"), Progress.GetLevelsCleared(), 1);

    // Reset restarts the same single level, not the campaign.
    Progress.Reset();
    TestTrue(TEXT("Reset keeps single-level mode"), Progress.IsSingleLevel());
    TestEqual(TEXT("on the same level"), Progress.GetCurrentLevelId(), Highlands);
    TestEqual(TEXT("with clean totals"), Progress.GetLevelsCleared(), 0);

    // And the campaign can be started again afterwards.
    Progress.StartCampaign();
    TestTrue(TEXT("Back to the campaign"), Progress.IsCampaign());
    TestEqual(TEXT("from its first level"), Progress.GetCurrentLevelId(), Plains);
    return true;
}

#endif
