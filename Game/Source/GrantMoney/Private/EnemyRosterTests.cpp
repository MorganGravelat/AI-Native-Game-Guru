#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArcherEnemy.h"
#include "BruteEnemy.h"
#include "EnemyRoster.h"
#include "FlyerEnemy.h"
#include "SlimeEnemy.h"

// The pure roster rules (SCRUM-X3): availability by time and cap, and the weighted pick.

namespace RosterRulesTest
{
    // Slime from the start, flyers from 30 s (max 4, packs of 3), brutes from 120 s (max 1).
    TArray<FEnemyRosterEntry> MakeRoster()
    {
        TArray<FEnemyRosterEntry> Entries;
        Entries.Emplace(ASlimeEnemy::StaticClass(), 6.0f, 0.0f, 0, 1);
        Entries.Emplace(AFlyerEnemy::StaticClass(), 3.0f, 30.0f, 4, 3);
        Entries.Emplace(ABruteEnemy::StaticClass(), 1.0f, 120.0f, 1, 1);
        return Entries;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRosterEligibilityTest,
    "GrantMoney.Enemies.Roster.EligibilityByTimeAndCap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRosterEligibilityTest::RunTest(const FString& Parameters)
{
    const TArray<FEnemyRosterEntry> Roster = RosterRulesTest::MakeRoster();

    TestTrue(TEXT("The slime is available from the start"), FEnemyRoster::IsEligible(Roster[0], 0.0f, 0));
    TestTrue(TEXT("However many are alive (no MaxAlive)"), FEnemyRoster::IsEligible(Roster[0], 0.0f, 500));
    TestFalse(TEXT("Flyers are not available before their start time"), FEnemyRoster::IsEligible(Roster[1], 29.9f, 0));
    TestTrue(TEXT("Flyers are available from their start time"), FEnemyRoster::IsEligible(Roster[1], 30.0f, 0));
    TestTrue(TEXT("Still available below the cap"), FEnemyRoster::IsEligible(Roster[1], 60.0f, 3));
    TestFalse(TEXT("Not available at the cap"), FEnemyRoster::IsEligible(Roster[1], 60.0f, 4));

    FEnemyRosterEntry Off = Roster[0];
    Off.Weight = 0.0f;
    TestFalse(TEXT("Weight 0 turns an entry off"), FEnemyRoster::IsEligible(Off, 60.0f, 0));

    // Pack size: the whole pack if there is room, otherwise what fits under MaxAlive and the free slots.
    TestEqual(TEXT("A full pack"), FEnemyRoster::ComputePackCount(Roster[1], 0, 10), 3);
    TestEqual(TEXT("Cut down by MaxAlive"), FEnemyRoster::ComputePackCount(Roster[1], 2, 10), 2);
    TestEqual(TEXT("Cut down by the spawner's free slots"), FEnemyRoster::ComputePackCount(Roster[1], 0, 1), 1);
    TestEqual(TEXT("No room at all"), FEnemyRoster::ComputePackCount(Roster[1], 4, 10), 0);
    TestEqual(TEXT("A single enemy is a pack of one"), FEnemyRoster::ComputePackCount(Roster[0], 50, 10), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRosterSelectionTest,
    "GrantMoney.Enemies.Roster.WeightedSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRosterSelectionTest::RunTest(const FString& Parameters)
{
    const TArray<FEnemyRosterEntry> Roster = RosterRulesTest::MakeRoster();
    const TArray<int32> NoneAlive = { 0, 0, 0 };

    // Early: only the slime exists, whatever the roll.
    for (const float Roll : { 0.0f, 0.5f, 0.999f, 1.0f })
    {
        TestEqual(FString::Printf(TEXT("At 10 s a roll of %.3f picks the slime"), Roll), FEnemyRoster::SelectIndex(Roster, 10.0f, NoneAlive, Roll), 0);
    }

    // Mid run: slime (6) and flyer (3) share the roll 6:3; the brute is not in yet.
    TestEqual(TEXT("Low roll: slime"), FEnemyRoster::SelectIndex(Roster, 60.0f, NoneAlive, 0.10f), 0);
    TestEqual(TEXT("Just under two thirds: still slime"), FEnemyRoster::SelectIndex(Roster, 60.0f, NoneAlive, 0.66f), 0);
    TestEqual(TEXT("Just over two thirds: flyer"), FEnemyRoster::SelectIndex(Roster, 60.0f, NoneAlive, 0.67f), 1);
    TestEqual(TEXT("A roll of exactly 1 still picks the last available entry"), FEnemyRoster::SelectIndex(Roster, 60.0f, NoneAlive, 1.0f), 1);

    // Late: all three, 6:3:1.
    TestEqual(TEXT("Late, 0.59: slime"), FEnemyRoster::SelectIndex(Roster, 150.0f, NoneAlive, 0.59f), 0);
    TestEqual(TEXT("Late, 0.61: flyer"), FEnemyRoster::SelectIndex(Roster, 150.0f, NoneAlive, 0.61f), 1);
    TestEqual(TEXT("Late, 0.89: flyer"), FEnemyRoster::SelectIndex(Roster, 150.0f, NoneAlive, 0.89f), 1);
    TestEqual(TEXT("Late, 0.91: brute"), FEnemyRoster::SelectIndex(Roster, 150.0f, NoneAlive, 0.91f), 2);

    // A capped type drops out and its share goes to the others.
    const TArray<int32> FlyersFull = { 0, 4, 0 };
    TestEqual(TEXT("With flyers at their cap, 0.80 is a slime (6 of 7)"), FEnemyRoster::SelectIndex(Roster, 150.0f, FlyersFull, 0.80f), 0);
    TestEqual(TEXT("And 0.90 is the brute"), FEnemyRoster::SelectIndex(Roster, 150.0f, FlyersFull, 0.90f), 2);

    // The measured share over many evenly spread rolls matches the weights.
    int32 Counts[3] = { 0, 0, 0 };
    const int32 Rolls = 1000;
    for (int32 Index = 0; Index < Rolls; ++Index)
    {
        ++Counts[FEnemyRoster::SelectIndex(Roster, 150.0f, NoneAlive, (Index + 0.5f) / Rolls)];
    }
    TestEqual(TEXT("60% slimes"), Counts[0], 600);
    TestEqual(TEXT("30% flyers"), Counts[1], 300);
    TestEqual(TEXT("10% brutes"), Counts[2], 100);

    // Nothing available.
    TArray<FEnemyRosterEntry> LateOnly;
    LateOnly.Emplace(AArcherEnemy::StaticClass(), 1.0f, 100.0f, 0, 1);
    TestEqual(TEXT("Nothing unlocked yet"), FEnemyRoster::SelectIndex(LateOnly, 10.0f, {}, 0.5f), static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("An empty roster"), FEnemyRoster::SelectIndex({}, 10.0f, {}, 0.5f), static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("Missing alive counts are treated as 0"), FEnemyRoster::SelectIndex(LateOnly, 100.0f, {}, 0.5f), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyRosterShuffleTest,
    "GrantMoney.Enemies.Roster.OrderIsMixedUpButTheTimesStay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyRosterShuffleTest::RunTest(const FString& Parameters)
{
    TArray<FEnemyRosterEntry> Original;
    for (int32 Index = 0; Index < 5; ++Index)
    {
        // The weight tells the entries apart.
        Original.Emplace(nullptr, 1.0f + Index, 120.0f * Index);
    }

    const FRandomStream Stream(2026);
    TSet<float> SecondType;
    for (int32 Run = 0; Run < 100; ++Run)
    {
        TArray<FEnemyRosterEntry> Entries = Original;
        FEnemyRoster::ShuffleOrder(Entries, Stream);

        TSet<float> Times;
        for (const FEnemyRosterEntry& Entry : Entries)
        {
            Times.Add(Entry.StartSeconds);
            if (Entry.StartSeconds == 120.0f)
            {
                SecondType.Add(Entry.Weight);
            }
        }
        if (Times.Num() != 5 || Entries[0].StartSeconds != 0.0f)
        {
            AddError(TEXT("The first type must stay first, and every time must be used once"));
            return false;
        }
    }
    TestEqual(TEXT("Any of the four later types can be the one at two minutes"), SecondType.Num(), 4);

    TArray<FEnemyRosterEntry> Empty;
    FEnemyRoster::ShuffleOrder(Empty, Stream);
    TestTrue(TEXT("An empty roster is fine"), Empty.IsEmpty());
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
