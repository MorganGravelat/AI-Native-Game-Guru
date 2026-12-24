#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RunHudFormat.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunHudFormatScoreTest,
    "GrantMoney.UI.RunHudFormat.ScoreMixesXpAndTime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunHudFormatScoreTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Nothing earned"), FRunHudFormat::ComputeScore(0.0f, 0.0f), 0);
    TestEqual(TEXT("XP only"), FRunHudFormat::ComputeScore(12.0f, 0.0f), 120);
    TestEqual(TEXT("Time only"), FRunHudFormat::ComputeScore(0.0f, 20.0f), 100);
    TestEqual(TEXT("Both add: 30 XP * 10 + 60 s * 5"), FRunHudFormat::ComputeScore(30.0f, 60.0f), 600);
    TestEqual(TEXT("Fractions are dropped, not rounded up"), FRunHudFormat::ComputeScore(0.0f, 0.39f), 1);
    TestEqual(TEXT("Negative inputs never lower the score"), FRunHudFormat::ComputeScore(-5.0f, -5.0f), 0);
    TestTrue(TEXT("More of either never lowers it"), FRunHudFormat::ComputeScore(31.0f, 60.0f) > FRunHudFormat::ComputeScore(30.0f, 60.0f));
    TestEqual(TEXT("Huge values clamp instead of overflowing"), FRunHudFormat::ComputeScore(1.0e12f, 0.0f), MAX_int32);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunHudFormatNumbersTest,
    "GrantMoney.UI.RunHudFormat.NumbersRead",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunHudFormatNumbersTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Score under 1000"), FRunHudFormat::FormatScore(999), FString(TEXT("999")));
    TestEqual(TEXT("Score with one separator"), FRunHudFormat::FormatScore(1000), FString(TEXT("1,000")));
    TestEqual(TEXT("Score with two separators"), FRunHudFormat::FormatScore(1234567), FString(TEXT("1,234,567")));
    TestEqual(TEXT("Zero"), FRunHudFormat::FormatScore(0), FString(TEXT("0")));

    TestEqual(TEXT("Health"), FRunHudFormat::FormatHealth(80.0f, 100.0f), FString(TEXT("80 / 100")));
    TestEqual(TEXT("A living player with a sliver of health never reads 0"), FRunHudFormat::FormatHealth(0.2f, 100.0f), FString(TEXT("1 / 100")));
    TestEqual(TEXT("Dead reads 0"), FRunHudFormat::FormatHealth(0.0f, 100.0f), FString(TEXT("0 / 100")));

    TestEqual(TEXT("XP"), FRunHudFormat::FormatXp(12.7f, 25.0f), FString(TEXT("12 / 25 XP")));
    TestEqual(TEXT("Level"), FRunHudFormat::FormatLevel(3), FString(TEXT("Level 3")));
    TestEqual(TEXT("Level never reads below 1"), FRunHudFormat::FormatLevel(0), FString(TEXT("Level 1")));

    TestEqual(TEXT("Fraction"), FRunHudFormat::SafeFraction(25.0f, 100.0f), 0.25f);
    TestEqual(TEXT("Fraction over the maximum clamps"), FRunHudFormat::SafeFraction(150.0f, 100.0f), 1.0f);
    TestEqual(TEXT("Fraction with a zero maximum is 0, not NaN"), FRunHudFormat::SafeFraction(5.0f, 0.0f), 0.0f);
    TestEqual(TEXT("Negative value clamps to 0"), FRunHudFormat::SafeFraction(-5.0f, 100.0f), 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunHudFormatBuffAndUpgradeTest,
    "GrantMoney.UI.RunHudFormat.BuffsUpgradesAndPhase",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunHudFormatBuffAndUpgradeTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Long remaining time is whole seconds, rounded up"), FRunHudFormat::FormatBuffRemaining(12.1f), FString(TEXT("13s")));
    TestEqual(TEXT("Exactly ten"), FRunHudFormat::FormatBuffRemaining(10.0f), FString(TEXT("10s")));
    TestEqual(TEXT("Short remaining time shows a decimal"), FRunHudFormat::FormatBuffRemaining(4.26f), FString(TEXT("4.3s")));
    TestEqual(TEXT("Negative remaining reads 0"), FRunHudFormat::FormatBuffRemaining(-1.0f), FString(TEXT("0.0s")));
    TestEqual(TEXT("Buff line"), FRunHudFormat::FormatBuffLine(FText::FromString(TEXT("Speed Surge")), 12.0f), FString(TEXT("Speed Surge  12s")));
    TestEqual(TEXT("A permanent buff line has no time at all"), FRunHudFormat::FormatBuffLine(FText::FromString(TEXT("Swiftness")), 12.0f, true), FString(TEXT("Swiftness")));

    const FText Damage = FText::FromString(TEXT("Damage"));
    TestEqual(TEXT("First pick has no count"), FRunHudFormat::FormatUpgradeLine(Damage, 1, 5), FString(TEXT("Damage")));
    TestEqual(TEXT("Repeat picks show the count"), FRunHudFormat::FormatUpgradeLine(Damage, 3, 5), FString(TEXT("Damage x3")));
    TestEqual(TEXT("At the stack limit"), FRunHudFormat::FormatUpgradeLine(Damage, 5, 5), FString(TEXT("Damage x5 (max)")));
    TestEqual(TEXT("A one-pick upgrade is not flagged max"), FRunHudFormat::FormatUpgradeLine(Damage, 1, 1), FString(TEXT("Damage")));
    TestEqual(TEXT("Unlimited upgrades are never max"), FRunHudFormat::FormatUpgradeLine(Damage, 9, 0), FString(TEXT("Damage x9")));

    TestEqual(TEXT("Phase label"), FRunHudFormat::FormatPhase(EGrantMoneyRunState::BossPhase, false), ARunController::GetStateLabel(EGrantMoneyRunState::BossPhase));
    TestTrue(TEXT("Paused is appended"), FRunHudFormat::FormatPhase(EGrantMoneyRunState::Active, true).EndsWith(TEXT("(paused)")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunHudFormatDashTest,
    "GrantMoney.UI.RunHudFormat.DashReadout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunHudFormatDashTest::RunTest(const FString& Parameters)
{
    // One stored dash: ready, or the time left.
    TestEqual(TEXT("Ready"), FRunHudFormat::FormatDash(1, 1, 0.0f), FString(TEXT("DASH  READY")));
    TestEqual(TEXT("Recharging"), FRunHudFormat::FormatDash(0, 1, 0.84f), FString(TEXT("DASH  0.8s")));
    TestEqual(TEXT("Negative time reads 0"), FRunHudFormat::FormatDash(0, 1, -2.0f), FString(TEXT("DASH  0.0s")));

    // Several: the count, plus the time to the next one while any is missing.
    TestEqual(TEXT("Full"), FRunHudFormat::FormatDash(3, 3, 0.0f), FString(TEXT("DASH  x3")));
    TestEqual(TEXT("One missing"), FRunHudFormat::FormatDash(2, 3, 1.3f), FString(TEXT("DASH  x2  1.3s")));
    TestEqual(TEXT("Empty"), FRunHudFormat::FormatDash(0, 2, 0.5f), FString(TEXT("DASH  x0  0.5s")));
    TestEqual(TEXT("More charges than the maximum is clamped"), FRunHudFormat::FormatDash(9, 2, 0.0f), FString(TEXT("DASH  x2")));

    // The upgrade toast names the stat as the player knows it.
    TestEqual(TEXT("Dash cooldown stat name"), FRunHudFormat::FormatStatName(EGrantMoneyStat::DashCooldown), FString(TEXT("Dash Cooldown")));
    TestEqual(TEXT("A shorter cooldown reads as a reduction"), FRunHudFormat::FormatStatMagnitude(EGrantMoneyStat::DashCooldown, EGrantMoneyStatModifierOp::Multiplicative, -0.15f), FString(TEXT("-15%")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunHudFormatAttackUpgradesTest,
    "GrantMoney.UI.RunHudFormat.AttackUpgradesReadByLevel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunHudFormatAttackUpgradesTest::RunTest(const FString& Parameters)
{
    const FText Blades = FText::FromString(TEXT("Orbiting Blades"));
    const FText Damage = FText::FromString(TEXT("Damage"));

    // The level-up choice: a new attack says so, a held attack names the level the pick would make it.
    TestEqual(TEXT("Not held yet"), FRunHudFormat::FormatUpgradeOfferTitle(Blades, 0, true), FString(TEXT("New: Orbiting Blades")));
    TestEqual(TEXT("Held once: the pick makes it level II"), FRunHudFormat::FormatUpgradeOfferTitle(Blades, 1, true), FString(TEXT("Orbiting Blades II")));
    TestEqual(TEXT("Held four times: the pick makes it level V"), FRunHudFormat::FormatUpgradeOfferTitle(Blades, 4, true), FString(TEXT("Orbiting Blades V")));
    TestEqual(TEXT("An ordinary upgrade is just its name"), FRunHudFormat::FormatUpgradeOfferTitle(Damage, 0, false), FString(TEXT("Damage")));
    TestEqual(TEXT("...however many are held"), FRunHudFormat::FormatUpgradeOfferTitle(Damage, 3, false), FString(TEXT("Damage")));

    // The HUD's upgrade list: an attack by level, anything else by count (unchanged).
    TestEqual(TEXT("Level 1 attack: just the name"), FRunHudFormat::FormatUpgradeLine(Blades, 1, 5, true), FString(TEXT("Orbiting Blades")));
    TestEqual(TEXT("Level 3 attack"), FRunHudFormat::FormatUpgradeLine(Blades, 3, 5, true), FString(TEXT("Orbiting Blades III")));
    TestEqual(TEXT("Attack at its level cap"), FRunHudFormat::FormatUpgradeLine(Blades, 5, 5, true), FString(TEXT("Orbiting Blades V (max)")));
    TestEqual(TEXT("An ordinary upgrade still shows a count"), FRunHudFormat::FormatUpgradeLine(Damage, 3, 5, false), FString(TEXT("Damage x3")));

    TestEqual(TEXT("Roman 1"), FRunHudFormat::FormatRoman(1), FString(TEXT("I")));
    TestEqual(TEXT("Roman 4"), FRunHudFormat::FormatRoman(4), FString(TEXT("IV")));
    TestEqual(TEXT("Roman 9"), FRunHudFormat::FormatRoman(9), FString(TEXT("IX")));
    TestEqual(TEXT("Roman 14"), FRunHudFormat::FormatRoman(14), FString(TEXT("XIV")));
    TestEqual(TEXT("Roman 38"), FRunHudFormat::FormatRoman(38), FString(TEXT("XXXVIII")));
    TestEqual(TEXT("Out of range falls back to the number"), FRunHudFormat::FormatRoman(40), FString(TEXT("40")));
    TestEqual(TEXT("Zero falls back to the number"), FRunHudFormat::FormatRoman(0), FString(TEXT("0")));

    // Crit stats as the player reads them: chance is a probability, so +0.1 shows as ten points.
    TestEqual(TEXT("Crit chance stat name"), FRunHudFormat::FormatStatName(EGrantMoneyStat::CritChance), FString(TEXT("Crit Chance")));
    TestEqual(TEXT("Crit multiplier stat name"), FRunHudFormat::FormatStatName(EGrantMoneyStat::CritMultiplier), FString(TEXT("Crit Damage")));
    TestEqual(TEXT("Flat crit chance reads as percent"), FRunHudFormat::FormatStatMagnitude(EGrantMoneyStat::CritChance, EGrantMoneyStatModifierOp::Additive, 0.1f), FString(TEXT("+10%")));
    TestEqual(TEXT("Flat crit multiplier reads as a number"), FRunHudFormat::FormatStatMagnitude(EGrantMoneyStat::CritMultiplier, EGrantMoneyStatModifierOp::Additive, 0.5f), FString(TEXT("+0.5")));
    TestEqual(TEXT("Attack level stat name"), FRunHudFormat::FormatStatName(EGrantMoneyStat::ChainLightningLevel), FString(TEXT("Chain Lightning")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunHudFormatLevelsTest,
    "GrantMoney.UI.RunHudFormat.LevelLinesAndRunTotals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunHudFormatLevelsTest::RunTest(const FString& Parameters)
{
    const FText Desert = FText::FromString(TEXT("Desert"));
    const FText Highlands = FText::FromString(TEXT("Highlands"));

    // The phase line tells the player what the portal phase wants from them.
    TestEqual(TEXT("Portal phase"), FRunHudFormat::FormatPhase(EGrantMoneyRunState::PortalPhase, false), FString(TEXT("Portal: charge it!")));
    TestEqual(TEXT("Portal phase, paused"), FRunHudFormat::FormatPhase(EGrantMoneyRunState::PortalPhase, true), FString(TEXT("Portal: charge it! (paused)")));
    TestEqual(TEXT("Level complete"), FRunHudFormat::FormatPhase(EGrantMoneyRunState::LevelComplete, false), FString(TEXT("Level Complete")));
    TestEqual(TEXT("Older phases are unchanged"), FRunHudFormat::FormatPhase(EGrantMoneyRunState::Active, false), FString(TEXT("Active")));

    // The level line and the intro toast.
    TestEqual(TEXT("A campaign level"), FRunHudFormat::FormatLevelLine(2, 3, Desert), FString(TEXT("Level 2/3: Desert")));
    TestEqual(TEXT("A level on its own is just its name"), FRunHudFormat::FormatLevelLine(1, 1, Highlands), FString(TEXT("Highlands")));
    TestEqual(TEXT("A number past the end is clamped"), FRunHudFormat::FormatLevelLine(9, 3, Desert), FString(TEXT("Level 3/3: Desert")));
    TestEqual(TEXT("The intro of a campaign level"), FRunHudFormat::FormatLevelIntro(2, 3, Desert), FString(TEXT("Level 2 of 3  -  Desert")));
    TestEqual(TEXT("The intro of a level on its own"), FRunHudFormat::FormatLevelIntro(1, 1, Highlands), FString(TEXT("Highlands")));

    // The result screen. A single level reads exactly as it did in Module 3.
    TestEqual(TEXT("Single level, time"), FRunHudFormat::FormatResultTimeLine(180.0f, 1, 1, 1, true), FString(TEXT("Survived 3:00")));
    TestEqual(TEXT("Single level, lost"), FRunHudFormat::FormatResultTimeLine(75.0f, 1, 1, 0, false), FString(TEXT("Survived 1:15")));
    TestEqual(TEXT("Single level, XP"), FRunHudFormat::FormatResultXpLine(42.9f, 180.0f, 1), FString(TEXT("XP: 42")));

    // A run of several levels folds its totals into the same two lines.
    TestEqual(TEXT("Campaign won"), FRunHudFormat::FormatResultTimeLine(552.0f, 3, 3, 3, true), FString(TEXT("Survived 9:12  -  3/3 levels")));
    TestEqual(TEXT("Campaign lost on level 2"), FRunHudFormat::FormatResultTimeLine(250.0f, 2, 3, 1, false), FString(TEXT("Survived 4:10  -  fell on level 2/3")));
    TestEqual(TEXT("Campaign XP and score"), FRunHudFormat::FormatResultXpLine(420.0f, 552.0f, 3),
        FString::Printf(TEXT("XP: 420  -  Score %s"), *FRunHudFormat::FormatScore(FRunHudFormat::ComputeScore(420.0f, 552.0f))));
    TestEqual(TEXT("The score counts every level's time"), FRunHudFormat::ComputeScore(420.0f, 552.0f), 420 * 10 + 552 * 5);
    TestEqual(TEXT("Negative XP is shown as none"), FRunHudFormat::FormatResultXpLine(-5.0f, 10.0f, 1), FString(TEXT("XP: 0")));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
