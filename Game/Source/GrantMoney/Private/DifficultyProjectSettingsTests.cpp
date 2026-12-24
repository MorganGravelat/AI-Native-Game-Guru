#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DifficultyProjectSettings.h"
#include "EnemySpawner.h"
#include "Engine/World.h"
#include "GrantMoneyGameMode.h"
#include "GrantMoneyLevelDefinition.h"
#include "GrantMoneyLevelSelection.h"
#include "Tests/AutomationCommon.h"

namespace DifficultyTest
{
    FGrantMoneyLevelDefinition Find(FName Id)
    {
        for (const FGrantMoneyLevelDefinition& Definition : UGrantMoneyLevelSelection::MakeDefaultDefinitions())
        {
            if (Definition.Id == Id)
            {
                return Definition;
            }
        }
        return FGrantMoneyLevelDefinition();
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDifficultyDefaultsTest,
    "GrantMoney.Levels.Difficulty.UntouchedSettingsChangeNothing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDifficultyDefaultsTest::RunTest(const FString& Parameters)
{
    // The built-in values, not the page: the page may have been changed.
    const FDifficultySettings Defaults = FDifficultySettings::MakeDefaults();
    for (const FGrantMoneyLevelDefinition& Before : UGrantMoneyLevelSelection::MakeDefaultDefinitions())
    {
        const FString Name = Before.Id.ToString();
        TestNotNull(*(Name + TEXT(" is on the page")), Defaults.FindLevel(Before.Id));

        FGrantMoneyLevelDefinition After = Before;
        Defaults.ApplyTo(After);
        TestTrue(*(Name + TEXT(" is unchanged")), FGrantMoneyLevelDefinition::StaticStruct()->CompareScriptStruct(&Before, &After, 0));
    }

    TestEqual(TEXT("The page is listed under Game"), GetDefault<UDifficultyProjectSettings>()->GetCategoryName(), FName(TEXT("Game")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDifficultyApplyTest,
    "GrantMoney.Levels.Difficulty.SettingsReachTheLevel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDifficultyApplyTest::RunTest(const FString& Parameters)
{
    FDifficultySettings Settings = FDifficultySettings::MakeDefaults();
    Settings.EnemyAmount = 0.5f;
    Settings.SpawnSpeed = 2.0f;
    Settings.EnemyHealth = 2.0f;
    Settings.EnemyDamage = 0.5f;
    Settings.BossHealth = 3.0f;
    Settings.Highlands.RoundSeconds = 300.0f;
    Settings.Highlands.EnemyAmount = 0.8f;
    Settings.Highlands.EnemyHealth = 1.5f;
    Settings.Highlands.HealthGrowth = 4.0f;
    Settings.Highlands.EnemyDamage = 1.2f;
    Settings.Highlands.BossHealth = 2.0f;

    const FGrantMoneyLevelDefinition Before = DifficultyTest::Find(UGrantMoneyLevelSelection::HighlandsId);
    FGrantMoneyLevelDefinition After = Before;
    Settings.ApplyTo(After);
    TestEqual(TEXT("Round length"), After.RunDurationSeconds, 300.0f);
    TestEqual(TEXT("Enemy amount: the level's times the dial"), After.EnemyCapMultiplier, 0.4f, 0.001f);
    TestEqual(TEXT("Spawn speed"), After.SpawnSpeedMultiplier, 2.0f);
    TestEqual(TEXT("Enemy health"), After.EnemyHealthMultiplier, 3.0f, 0.001f);
    TestEqual(TEXT("Health growth"), After.EnemyHealthGrowth, 4.0f);
    TestEqual(TEXT("Enemy damage"), After.EnemyDamageMultiplier, 0.6f, 0.001f);
    TestEqual(TEXT("Boss health"), After.BossHealthMultiplier, 6.0f, 0.001f);

    // Half the time: each enemy type comes at half its time, so all of them still come.
    if (TestEqual(TEXT("The same enemy types"), After.Roster.Num(), Before.Roster.Num()))
    {
        for (int32 Index = 0; Index < After.Roster.Num(); ++Index)
        {
            TestEqual(TEXT("An enemy type arrives at the same part of the round"), After.Roster[Index].StartSeconds, Before.Roster[Index].StartSeconds * 0.5f, 0.01f);
        }
    }

    // Another level only feels the dials.
    const FGrantMoneyLevelDefinition HellBefore = DifficultyTest::Find(UGrantMoneyLevelSelection::HellId);
    FGrantMoneyLevelDefinition Hell = HellBefore;
    Settings.ApplyTo(Hell);
    TestEqual(TEXT("Hell keeps its round"), Hell.RunDurationSeconds, HellBefore.RunDurationSeconds);
    TestEqual(TEXT("Hell's health follows the dial"), Hell.EnemyHealthMultiplier, HellBefore.EnemyHealthMultiplier * 2.0f, 0.001f);

    // A level that is not on the page.
    FGrantMoneyLevelDefinition Other;
    Other.Id = TEXT("Map2");
    Settings.ApplyTo(Other);
    TestEqual(TEXT("An unknown level keeps its round"), Other.RunDurationSeconds, 0.0f);
    TestEqual(TEXT("and gets the dials"), Other.EnemyCapMultiplier, 0.5f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDifficultySpawnSpeedTest,
    "GrantMoney.Levels.Difficulty.SpawnSpeedShortensTheInterval",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDifficultySpawnSpeedTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    AEnemySpawner* Spawner = World->SpawnActor<AEnemySpawner>();
    AGrantMoneyGameMode* GameMode = World->SpawnActor<AGrantMoneyGameMode>();
    if (!TestNotNull(TEXT("Spawner"), Spawner) || !TestNotNull(TEXT("Game mode"), GameMode))
    {
        return false;
    }

    const float StartBefore = Spawner->SpawnIntervalAtStart;
    const float EndBefore = Spawner->SpawnIntervalAtEnd;
    FGrantMoneyLevelDefinition Definition;
    Definition.SpawnSpeedMultiplier = 2.0f;
    GameMode->ApplyLevelDefinition(Definition);
    TestEqual(TEXT("Twice as fast at the start"), Spawner->SpawnIntervalAtStart, StartBefore * 0.5f, 0.001f);
    TestEqual(TEXT("and at the end"), Spawner->SpawnIntervalAtEnd, EndBefore * 0.5f, 0.001f);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
