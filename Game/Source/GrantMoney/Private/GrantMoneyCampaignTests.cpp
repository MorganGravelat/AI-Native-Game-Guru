#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArcherEnemy.h"
#include "BossEncounter.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "EnemySpawner.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FlyerEnemy.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyCampaign.h"
#include "GrantMoneyGameMode.h"
#include "GrantMoneyLevelSelection.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HealthComponent.h"
#include "LevelComponent.h"
#include "LevelTwistDirector.h"
#include "MapArrays.h"
#include "Portal.h"
#include "RunController.h"
#include "SkyLightingActor.h"
#include "StarterWeaponComponent.h"
#include "StatsComponent.h"
#include "Tests/AutomationCommon.h"
#include "TileMapRenderer.h"
#include "UpgradeComponent.h"

// The run across levels (SCRUM-X5): the campaign subsystem working with the level selection, the player
// being carried between levels, and the GameMode applying a level's rules.

namespace CampaignTest
{
    // The two subsystems live on a game instance; this makes free-standing ones wired to each other.
    struct FCampaign
    {
        UGrantMoneyLevelSelection* Selection = nullptr;
        UGrantMoneyCampaign* Campaign = nullptr;

        FCampaign()
        {
            UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
            Selection = NewObject<UGrantMoneyLevelSelection>(GameInstance);
            Campaign = NewObject<UGrantMoneyCampaign>(GameInstance);
            Campaign->SetLevelSelection(Selection);

            // What the first map load does before anything is built.
            Campaign->SyncWithSelection();
        }
    };

    AGrantMoneyPlayerCharacter* SpawnPlayer(UWorld* World, const FVector& Location)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AGrantMoneyPlayerCharacter* Player = World->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(Location), Params);
        if (Player)
        {
            Player->GetCharacterMovement()->DisableMovement();
            Player->GetStarterWeapon()->TargetRange = 0.0f;
        }
        return Player;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGrantMoneyCampaignDefaultTest,
    "GrantMoney.Campaign.Subsystem.PlainPlayIsTheCampaignOnTheEditorsLevel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGrantMoneyCampaignDefaultTest::RunTest(const FString& Parameters)
{
    CampaignTest::FCampaign Test;
    UGrantMoneyCampaign* Campaign = Test.Campaign;

    const TArray<FName> Order = UGrantMoneyCampaign::MakeDefaultLevelOrder();
    if (TestEqual(TEXT("Three campaign levels"), Order.Num(), 3))
    {
        TestEqual(TEXT("First"), Order[0], UGrantMoneyLevelSelection::PlainsId);
        TestEqual(TEXT("Second"), Order[1], UGrantMoneyLevelSelection::DesertId);
        TestEqual(TEXT("Third"), Order[2], UGrantMoneyLevelSelection::HellId);
    }
    TestFalse(TEXT("Highlands is not a campaign level"), Order.Contains(UGrantMoneyLevelSelection::HighlandsId));

    // Nothing was started and nothing was selected: this is pressing Play in the Editor.
    TestTrue(TEXT("The run is the campaign"), Campaign->IsCampaign());
    TestEqual(TEXT("on Grassy Plains"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::PlainsId);
    TestEqual(TEXT("Level 1"), Campaign->GetLevelNumber(), 1);
    TestEqual(TEXT("of 3"), Campaign->GetLevelCount(), 3);
    TestFalse(TEXT("So Plains's boss opens the portal: it is not the final level"), Campaign->IsFinalLevel());
    TestFalse(TEXT("Nothing is selected: the level plays as set up in the Editor"), Test.Selection->HasSelection());
    TestEqual(TEXT("Its name"), Campaign->GetCurrentLevelDisplayName().ToString(), FString(TEXT("Grassy Plains")));
    TestFalse(TEXT("No run in progress yet"), Campaign->HasRunInProgress());
    TestFalse(TEXT("Nothing carried"), Campaign->HasCarriedPlayer());
    TestEqual(TEXT("Nothing cleared"), Campaign->GetLevelsCleared(), 0);

    FGrantMoneyLevelDefinition Definition;
    TestTrue(TEXT("Its definition is the Plains one"), Campaign->GetCurrentDefinition(Definition) && Definition.Id == UGrantMoneyLevelSelection::PlainsId);
    TestTrue(TEXT("so a plain Play gets the ten-minute run, with enemies at their normal strength at the start"), Definition.RunDurationSeconds == 600.0f && Definition.EnemyHealthMultiplier == 1.0f);

    Campaign->NotifyLevelStarted();
    TestTrue(TEXT("The run is in progress once the level starts"), Campaign->HasRunInProgress());

    // Starting the campaign explicitly (the menu's Play) lands in the same place.
    Campaign->StartCampaign();
    TestEqual(TEXT("StartCampaign is level 1"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::PlainsId);
    TestFalse(TEXT("with nothing selected"), Test.Selection->HasSelection());
    TestFalse(TEXT("and not yet in progress"), Campaign->HasRunInProgress());

    // A real game instance (when the test world has one) starts the same way.
    FTestWorldWrapper WorldWrapper;
    if (WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        if (const UGrantMoneyCampaign* WorldCampaign = UGrantMoneyCampaign::Get(WorldWrapper.GetTestWorld()))
        {
            TestTrue(TEXT("A fresh game instance is on the campaign's first level"), WorldCampaign->IsCampaign() && WorldCampaign->GetLevelNumber() == 1 && WorldCampaign->GetLevelCount() == 3);
        }
    }
    TestNull(TEXT("No world, no campaign"), UGrantMoneyCampaign::Get(nullptr));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGrantMoneyCampaignAdvanceTest,
    "GrantMoney.Campaign.Subsystem.AdvancingSelectsTheNextLevelAndRestartGoesBackToTheFirst",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGrantMoneyCampaignAdvanceTest::RunTest(const FString& Parameters)
{
    CampaignTest::FCampaign Test;
    UGrantMoneyCampaign* Campaign = Test.Campaign;
    Campaign->NotifyLevelStarted();

    // Plains -> Desert.
    TestTrue(TEXT("Plains can be left"), Campaign->AdvanceToNextLevel(180.0f));
    TestEqual(TEXT("Desert is the current level"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::DesertId);
    TestEqual(TEXT("and the level the next map load builds"), Test.Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::DesertId);
    TestEqual(TEXT("on its own generated map"), Test.Selection->GetSelectedMapLevel(), FMapArrays::DesertLevel);
    TestEqual(TEXT("Level 2"), Campaign->GetLevelNumber(), 2);
    TestEqual(TEXT("One cleared"), Campaign->GetLevelsCleared(), 1);
    TestEqual(TEXT("Its time carried"), Campaign->GetCarriedSurvivalSeconds(), 180.0f);
    TestFalse(TEXT("Desert is not the last"), Campaign->IsFinalLevel());
    TestFalse(TEXT("The new level's run has not started yet"), Campaign->HasRunInProgress());

    FGrantMoneyLevelDefinition Definition;
    TestTrue(TEXT("The current definition is the Desert"), Campaign->GetCurrentDefinition(Definition) && Definition.Id == UGrantMoneyLevelSelection::DesertId);
    TestTrue(TEXT("with its own roster"), !Definition.Roster.IsEmpty());

    // Desert -> Hell.
    Campaign->NotifyLevelStarted();
    TestTrue(TEXT("Desert can be left"), Campaign->AdvanceToNextLevel(170.0f));
    TestEqual(TEXT("Hell is selected"), Test.Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::HellId);
    TestEqual(TEXT("Level 3"), Campaign->GetLevelNumber(), 3);
    TestTrue(TEXT("Hell is the final level: its boss wins the run"), Campaign->IsFinalLevel());
    TestEqual(TEXT("Both times carried"), Campaign->GetCarriedSurvivalSeconds(), 350.0f);

    // There is nothing after Hell.
    TestFalse(TEXT("Hell cannot be advanced past"), Campaign->AdvanceToNextLevel(200.0f));
    TestEqual(TEXT("Still Hell"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::HellId);
    Campaign->RecordLevelCleared(200.0f);
    TestEqual(TEXT("All three cleared"), Campaign->GetLevelsCleared(), 3);
    TestEqual(TEXT("Total time of the run"), Campaign->GetCarriedSurvivalSeconds(), 550.0f);

    // Restart from the result screen: a fresh run on level 1 with nothing carried.
    Campaign->ResetRun();
    TestTrue(TEXT("Restart keeps the campaign"), Campaign->IsCampaign());
    TestEqual(TEXT("back on Grassy Plains"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::PlainsId);
    TestFalse(TEXT("which is 'nothing selected' again"), Test.Selection->HasSelection());
    TestEqual(TEXT("Nothing cleared"), Campaign->GetLevelsCleared(), 0);
    TestEqual(TEXT("No carried time"), Campaign->GetCarriedSurvivalSeconds(), 0.0f);
    TestFalse(TEXT("No carried player"), Campaign->HasCarriedPlayer());

    // A developer jump into the middle of the campaign.
    TestTrue(TEXT("The campaign can start on Hell"), Campaign->StartCampaignAt(UGrantMoneyLevelSelection::HellId));
    TestEqual(TEXT("Hell selected"), Test.Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::HellId);
    TestTrue(TEXT("as the final campaign level"), Campaign->IsCampaign() && Campaign->IsFinalLevel() && Campaign->GetLevelNumber() == 3);
    TestFalse(TEXT("Highlands is not a campaign level to start on"), Campaign->StartCampaignAt(UGrantMoneyLevelSelection::HighlandsId));
    TestEqual(TEXT("so nothing changed"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::HellId);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGrantMoneyCampaignSingleLevelTest,
    "GrantMoney.Campaign.Subsystem.SingleLevelModeIsTheModule3Flow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGrantMoneyCampaignSingleLevelTest::RunTest(const FString& Parameters)
{
    CampaignTest::FCampaign Test;
    UGrantMoneyCampaign* Campaign = Test.Campaign;

    TestFalse(TEXT("An unknown level cannot be started"), Campaign->StartSingleLevel(TEXT("Nowhere")));
    TestFalse(TEXT("Nor no level"), Campaign->StartSingleLevel(NAME_None));
    TestTrue(TEXT("The campaign is untouched"), Campaign->IsCampaign());

    // Plains on its own: the boss's death is Victory, as in Module 3.
    TestTrue(TEXT("Plains can be played on its own"), Campaign->StartSingleLevel(UGrantMoneyLevelSelection::PlainsId));
    TestTrue(TEXT("Single-level mode"), Campaign->IsSingleLevel());
    TestTrue(TEXT("It is its own final level: no portal"), Campaign->IsFinalLevel());
    TestEqual(TEXT("Plains is selected by name this time"), Test.Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::PlainsId);
    TestEqual(TEXT("1 of 1"), Campaign->GetLevelCount(), 1);
    TestFalse(TEXT("There is no next level"), Campaign->AdvanceToNextLevel(100.0f));

    // Highlands, with a seed chosen for it.
    TestTrue(TEXT("Highlands can be played on its own"), Campaign->StartSingleLevel(UGrantMoneyLevelSelection::HighlandsId));
    TestEqual(TEXT("Highlands selected"), Test.Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::HighlandsId);
    TestEqual(TEXT("Its name"), Campaign->GetCurrentLevelDisplayName().ToString(), FString(TEXT("Highlands")));
    Test.Selection->SetTerrainSeedOverride(77);

    FGrantMoneyLevelDefinition Definition;
    TestTrue(TEXT("The current definition carries the seed override"), Campaign->GetCurrentDefinition(Definition) && Definition.Terrain.Seed == 77);

    // Restart plays the same level again, same seed.
    Campaign->RecordLevelCleared(120.0f);
    Campaign->ResetRun();
    TestTrue(TEXT("Restart keeps single-level mode"), Campaign->IsSingleLevel());
    TestEqual(TEXT("on Highlands"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::HighlandsId);
    TestEqual(TEXT("still selected"), Test.Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::HighlandsId);
    TestTrue(TEXT("with the same seed"), Test.Selection->HasTerrainSeedOverride());
    TestEqual(TEXT("and clean totals"), Campaign->GetLevelsCleared(), 0);

    // Back to the campaign.
    Campaign->StartCampaign();
    TestTrue(TEXT("The campaign again"), Campaign->IsCampaign() && Campaign->GetCurrentLevelId() == UGrantMoneyLevelSelection::PlainsId);
    TestFalse(TEXT("with nothing selected"), Test.Selection->HasSelection());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGrantMoneyCampaignSyncTest,
    "GrantMoney.Campaign.Subsystem.FollowsALevelSelectedOutsideTheCampaign",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGrantMoneyCampaignSyncTest::RunTest(const FString& Parameters)
{
    CampaignTest::FCampaign Test;
    UGrantMoneyCampaign* Campaign = Test.Campaign;
    UGrantMoneyLevelSelection* Selection = Test.Selection;

    // GrantMoney.Highlands selects the level directly: the campaign follows as a single level.
    Selection->SelectLevel(UGrantMoneyLevelSelection::HighlandsId);
    Campaign->SyncWithSelection();
    TestTrue(TEXT("A non-campaign level is played on its own"), Campaign->IsSingleLevel() && Campaign->GetCurrentLevelId() == UGrantMoneyLevelSelection::HighlandsId);

    // A campaign level selected directly continues the campaign from there.
    Selection->ClearSelection();
    Selection->SelectLevel(UGrantMoneyLevelSelection::DesertId);
    Campaign->SyncWithSelection();
    TestTrue(TEXT("A campaign level is played as part of the campaign"), Campaign->IsCampaign() && Campaign->GetLevelNumber() == 2);
    TestFalse(TEXT("with a portal at its end"), Campaign->IsFinalLevel());

    // A TileGen map with no definition is a single level too.
    Selection->ClearSelection();
    Selection->SelectMapLevel(2);
    Campaign->SyncWithSelection();
    TestTrue(TEXT("An undefined map is played on its own"), Campaign->IsSingleLevel());
    TestEqual(TEXT("under the name the selection gave it"), Campaign->GetCurrentLevelId(), Selection->GetSelectedLevelId());

    // Clearing the selection goes back to the campaign's first level.
    Selection->ClearSelection();
    Campaign->SyncWithSelection();
    TestTrue(TEXT("Nothing selected is the campaign's first level"), Campaign->IsCampaign() && Campaign->GetLevelNumber() == 1);

    // When the two already agree nothing is reset: progress through the campaign survives a reload of the
    // same level (GrantMoney.TerrainSeed on the Desert, for example).
    Campaign->AdvanceToNextLevel(100.0f);
    Selection->SetTerrainSeedOverride(5);
    Campaign->SyncWithSelection();
    TestEqual(TEXT("Still on the Desert"), Campaign->GetCurrentLevelId(), UGrantMoneyLevelSelection::DesertId);
    TestEqual(TEXT("with the cleared level still counted"), Campaign->GetLevelsCleared(), 1);
    TestEqual(TEXT("and its time still carried"), Campaign->GetCarriedSurvivalSeconds(), 100.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGrantMoneyCampaignCarryTest,
    "GrantMoney.Campaign.Subsystem.CarriesThePlayerToTheNextLevelAndNotPastARestart",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGrantMoneyCampaignCarryTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    CampaignTest::FCampaign Test;
    UGrantMoneyCampaign* Campaign = Test.Campaign;
    Campaign->ArrivalHealFraction = 0.25f;

    AGrantMoneyPlayerCharacter* PlainsPlayer = CampaignTest::SpawnPlayer(World, FVector(0.0, 0.0, 200.0));
    AGrantMoneyPlayerCharacter* DesertPlayer = CampaignTest::SpawnPlayer(World, FVector(1000.0, 0.0, 200.0));
    AGrantMoneyPlayerCharacter* ReloadedPlayer = CampaignTest::SpawnPlayer(World, FVector(2000.0, 0.0, 200.0));
    AGrantMoneyPlayerCharacter* RestartPlayer = CampaignTest::SpawnPlayer(World, FVector(3000.0, 0.0, 200.0));
    if (!TestNotNull(TEXT("Players"), PlainsPlayer) || !TestNotNull(TEXT("Players"), DesertPlayer) || !TestNotNull(TEXT("Players"), ReloadedPlayer) || !TestNotNull(TEXT("Players"), RestartPlayer))
    {
        return false;
    }

    // The first level of a run has nothing to restore.
    TestFalse(TEXT("Nothing to restore on level 1"), Campaign->RestorePlayer(PlainsPlayer));

    // Progress on Plains, then through the portal.
    PlainsPlayer->GetUpgradeComponent()->GrantUpgrade(TEXT("Damage"), 2);
    PlainsPlayer->GetLevelComponent()->RestoreProgress(4, 3.0f, 48.0f);
    PlainsPlayer->GetHealth()->ApplyDamage(PlainsPlayer->GetHealth()->GetMaxHealth() * 0.6f);
    const float CarriedDamage = PlainsPlayer->GetStats()->GetStat(EGrantMoneyStat::Damage);

    Campaign->CapturePlayer(PlainsPlayer);
    TestTrue(TEXT("The player is being carried"), Campaign->HasCarriedPlayer());
    TestTrue(TEXT("Plains is left"), Campaign->AdvanceToNextLevel(180.0f));
    TestTrue(TEXT("The carried player survives the move to the next level"), Campaign->HasCarriedPlayer());

    // The Desert's new player gets it all, once.
    TestTrue(TEXT("The new player is restored"), Campaign->RestorePlayer(DesertPlayer));
    TestEqual(TEXT("Level carried"), DesertPlayer->GetLevelComponent()->GetLevel(), 4);
    TestEqual(TEXT("XP carried"), DesertPlayer->GetExperience(), 48.0f);
    TestEqual(TEXT("Upgrades carried"), DesertPlayer->GetUpgradeComponent()->GetStackCount(TEXT("Damage")), 2);
    TestEqual(TEXT("Their effect carried"), DesertPlayer->GetStats()->GetStat(EGrantMoneyStat::Damage), CarriedDamage, 0.001f);
    TestEqual(TEXT("40% health plus the arrival heal"), DesertPlayer->GetHealth()->GetHealthFraction(), 0.65f, 0.001f);
    TestFalse(TEXT("The same player is never restored twice"), Campaign->RestorePlayer(DesertPlayer));
    TestEqual(TEXT("so nothing doubled"), DesertPlayer->GetStats()->GetStat(EGrantMoneyStat::Damage), CarriedDamage, 0.001f);

    // The same level loaded again (a developer reloading the Desert) restores what the player arrived with.
    TestTrue(TEXT("A reload of the same level restores its new player too"), Campaign->RestorePlayer(ReloadedPlayer));
    TestEqual(TEXT("with the same level"), ReloadedPlayer->GetLevelComponent()->GetLevel(), 4);

    // Restart: a new run, nothing carried.
    Campaign->ResetRun();
    TestFalse(TEXT("After Restart nothing is carried"), Campaign->HasCarriedPlayer());
    TestFalse(TEXT("so the new player stays fresh"), Campaign->RestorePlayer(RestartPlayer));
    TestEqual(TEXT("Level 1"), RestartPlayer->GetLevelComponent()->GetLevel(), 1);
    TestEqual(TEXT("No upgrades"), RestartPlayer->GetUpgradeComponent()->GetPickedUpgrades().Num(), 0);
    TestEqual(TEXT("Full health"), RestartPlayer->GetHealth()->GetHealthFraction(), 1.0f);
    TestFalse(TEXT("No player to restore"), Campaign->RestorePlayer(nullptr));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGrantMoneyCampaignPrepareWorldTest,
    "GrantMoney.Campaign.Subsystem.PrepareWorldBuildsTheCurrentLevel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGrantMoneyCampaignPrepareWorldTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    ATileMapRenderer* Renderer = World->SpawnActor<ATileMapRenderer>();
    CampaignTest::FCampaign Test;
    if (!TestNotNull(TEXT("Renderer"), Renderer))
    {
        return false;
    }

    // Level 1 of the campaign: nothing is applied. This is the Module 3 level, untouched.
    TestEqual(TEXT("The campaign's first level changes no actors"), Test.Campaign->PrepareWorld(World), 0);
    TestEqual(TEXT("The renderer keeps its own level"), Renderer->LevelToRender, 1);
    TestFalse(TEXT("and stays flat"), Renderer->bGenerateTerrain);

    // Level 2: the Desert is built.
    Test.Campaign->AdvanceToNextLevel(180.0f);
    TestEqual(TEXT("The Desert changes the renderer"), Test.Campaign->PrepareWorld(World), 1);
    TestEqual(TEXT("to the Desert's map"), Renderer->LevelToRender, FMapArrays::DesertLevel);
    TestTrue(TEXT("with dunes"), Renderer->bGenerateTerrain);
    TestTrue(TEXT("and sand-coloured walls"), Renderer->TerrainTheme.bTintBoundaryWall);

    // A level selected behind the campaign's back is followed and built.
    Test.Selection->ClearSelection();
    Test.Selection->SelectLevel(UGrantMoneyLevelSelection::HighlandsId);
    TestEqual(TEXT("Highlands changes the renderer"), Test.Campaign->PrepareWorld(World), 1);
    TestEqual(TEXT("to the Highlands map"), Renderer->LevelToRender, FMapArrays::HighlandsLevel);
    TestTrue(TEXT("and the campaign plays it on its own"), Test.Campaign->IsSingleLevel());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGrantMoneyGameModeLevelDefinitionTest,
    "GrantMoney.Campaign.GameMode.AppliesALevelsRulesToTheRunSpawnerAndBoss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGrantMoneyGameModeLevelDefinitionTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    ARunController* Run = World->SpawnActor<ARunController>();
    AEnemySpawner* Spawner = World->SpawnActor<AEnemySpawner>();
    ABossEncounter* Encounter = World->SpawnActor<ABossEncounter>();
    AGrantMoneyGameMode* GameMode = World->SpawnActor<AGrantMoneyGameMode>();
    if (!TestNotNull(TEXT("Run"), Run) || !TestNotNull(TEXT("Spawner"), Spawner) || !TestNotNull(TEXT("Encounter"), Encounter) || !TestNotNull(TEXT("GameMode"), GameMode))
    {
        return false;
    }

    const int32 CapStartBefore = Spawner->MaxActiveEnemiesAtStart;
    const int32 CapEndBefore = Spawner->MaxActiveEnemiesAtEnd;
    const int32 AttemptsBefore = Spawner->MaxPlacementAttempts;
    const FString BossNameBefore = Encounter->BossDisplayName;
    const TSubclassOf<AEnemyBase> BossClassBefore = Encounter->BossClass;

    const CampaignTest::FCampaign Levels;
    const FGrantMoneyLevelDefinition* Plains = Levels.Selection->FindDefinition(UGrantMoneyLevelSelection::PlainsId);
    const FGrantMoneyLevelDefinition* Hell = Levels.Selection->FindDefinition(UGrantMoneyLevelSelection::HellId);
    if (!TestNotNull(TEXT("Plains"), Plains) || !TestNotNull(TEXT("Hell"), Hell))
    {
        return false;
    }

    // Grassy Plains: a ten-minute run with its own ramp and roster; the rest is "leave it alone".
    GameMode->ApplyLevelDefinition(*Plains);
    TestEqual(TEXT("Plains' run length"), Run->RunDurationSeconds, Plains->RunDurationSeconds);
    TestEqual(TEXT("Plains gets harder for the whole round"), Spawner->GetRampSeconds(), Plains->RunDurationSeconds);
    TestEqual(TEXT("Plains' health growth"), Spawner->EnemyHealthGrowth, Plains->EnemyHealthGrowth);
    TestEqual(TEXT("Plains' roster"), Spawner->Roster.Num(), Plains->Roster.Num());

    // Harder minute by minute, up to the very end of the ten minutes.
    float PreviousInterval = TNumericLimits<float>::Max();
    float PreviousHealth = 0.0f;
    for (int32 Minute = 0; Minute <= 10; ++Minute)
    {
        Spawner->SetElapsedSecondsOverride(Minute * 60.0f);
        TestTrue(FString::Printf(TEXT("Minute %d: batches come faster"), Minute), Spawner->GetCurrentSpawnInterval() < PreviousInterval);
        TestTrue(FString::Printf(TEXT("Minute %d: enemies are tougher"), Minute), Spawner->GetCurrentHealthMultiplier() > PreviousHealth);
        PreviousInterval = Spawner->GetCurrentSpawnInterval();
        PreviousHealth = Spawner->GetCurrentHealthMultiplier();
    }
    TestEqual(TEXT("Full health growth at ten minutes"), PreviousHealth, Plains->EnemyHealthGrowth, 0.001f);
    Spawner->SetElapsedSecondsOverride(-1.0f);
    TestEqual(TEXT("Plains keeps the cap at the start"), Spawner->MaxActiveEnemiesAtStart, CapStartBefore);
    TestEqual(TEXT("and at the end"), Spawner->MaxActiveEnemiesAtEnd, CapEndBefore);
    TestEqual(TEXT("Plains does not scale enemies"), Spawner->EnemyHealthMultiplier, 1.0f);
    TestEqual(TEXT("Plains keeps the spawn distance"), Spawner->MinSpawnDistance, GetDefault<AEnemySpawner>()->MinSpawnDistance);
    TestFalse(TEXT("Plains keeps the Module 3 spawn rule"), Spawner->bRequireClearPathToPlayer);
    TestEqual(TEXT("Plains keeps the boss's name"), Encounter->BossDisplayName, BossNameBefore);
    TestEqual(TEXT("Plains keeps the boss's health"), Encounter->BossHealthMultiplier, 1.0f);
    TestFalse(TEXT("and its colour"), Encounter->bTintBoss);
    TestNull(TEXT("Plains has no twist director"), GameMode->GetTwistDirector());

    // Hell: everything the definition says reaches the run, the spawner and the boss.
    GameMode->ApplyLevelDefinition(*Hell);
    TestEqual(TEXT("Hell's run length"), Run->RunDurationSeconds, Hell->RunDurationSeconds);
    TestEqual(TEXT("and it gets harder for the whole round too"), Spawner->GetRampSeconds(), Hell->RunDurationSeconds);
    TestEqual(TEXT("Hell's roster"), Spawner->Roster.Num(), Hell->Roster.Num());
    TestEqual(TEXT("Hell's enemy health"), Spawner->EnemyHealthMultiplier, Hell->EnemyHealthMultiplier);
    TestEqual(TEXT("Hell's enemy damage"), Spawner->EnemyDamageMultiplier, Hell->EnemyDamageMultiplier);
    TestEqual(TEXT("Hell's cap at the start"), Spawner->MaxActiveEnemiesAtStart, FMath::RoundToInt32(CapStartBefore * Hell->EnemyCapMultiplier));
    TestEqual(TEXT("Hell's cap at the end"), Spawner->MaxActiveEnemiesAtEnd, FMath::RoundToInt32(CapEndBefore * Hell->EnemyCapMultiplier));
    TestTrue(TEXT("More enemies at once than on Plains"), Spawner->MaxActiveEnemiesAtEnd > CapEndBefore);
    TestTrue(TEXT("Hell's gaps turn the clear-path rule on"), Spawner->bRequireClearPathToPlayer);
    TestEqual(TEXT("Hell's tight arenas bring the spawn ring in"), Spawner->MinSpawnDistance, Hell->EnemySpawnMinDistance);
    TestEqual(TEXT("and set its outer edge"), Spawner->MaxSpawnDistance, Hell->EnemySpawnMaxDistance);
    TestTrue(TEXT("with more placement tries to make up for it"), Spawner->MaxPlacementAttempts >= 24 && Spawner->MaxPlacementAttempts >= AttemptsBefore);
    TestEqual(TEXT("Hell's boss name"), Encounter->BossDisplayName, Hell->BossDisplayName.ToString());
    TestEqual(TEXT("Hell's boss health"), Encounter->BossHealthMultiplier, Hell->BossHealthMultiplier);
    TestEqual(TEXT("The boss hits as hard as the level's enemies"), Encounter->BossDamageMultiplier, Hell->EnemyDamageMultiplier);
    TestTrue(TEXT("Hell's boss colour"), Encounter->bTintBoss && Encounter->BossColor.Equals(Hell->BossColor));
    TestTrue(TEXT("No boss class in the definition keeps the encounter's own"), Encounter->BossClass == BossClassBefore);

    const ALevelTwistDirector* Director = GameMode->GetTwistDirector();
    if (TestNotNull(TEXT("Hell has a twist director"), Director))
    {
        TestTrue(TEXT("set to fire eruptions"), Director->Settings.Type == EGrantMoneyLevelTwist::FireEruptions);
        TestEqual(TEXT("with the level's timing"), Director->Settings.IntervalSeconds, Hell->Twist.IntervalSeconds);
        TestEqual(TEXT("and the level's damage multiplier"), Director->DamageMultiplier, Hell->EnemyDamageMultiplier);
        TestTrue(TEXT("It is the director found in the world"), ALevelTwistDirector::Find(World) == Director);
    }

    // The portal: one per level, asked for twice gives the same one.
    APortal* Portal = GameMode->SpawnPortal();
    if (TestNotNull(TEXT("A portal can be spawned"), Portal))
    {
        TestTrue(TEXT("Asking again returns the same portal"), GameMode->SpawnPortal() == Portal);
        TestTrue(TEXT("It is the game mode's portal"), GameMode->GetPortal() == Portal && APortal::Find(World) == Portal);
        TestTrue(TEXT("The swarm starts with it"), Spawner->IsSwarmMode());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSkyLightingTintTest,
    "GrantMoney.Campaign.Sky.LevelTintRecoloursTheSunAndAmbientLight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSkyLightingTintTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    ASkyLightingActor* Sky = WorldWrapper.GetTestWorld()->SpawnActor<ASkyLightingActor>();
    if (!TestNotNull(TEXT("Sky"), Sky))
    {
        return false;
    }

    const float SunBefore = Sky->GetSun()->Intensity;
    const FColor SunColorBefore = Sky->GetSun()->LightColor;

    // A tint that is not enabled changes nothing (Grassy Plains).
    FLevelSkyTint Off;
    Off.SunColor = FLinearColor::Red;
    Off.SunIntensity = 99.0f;
    Sky->ApplyTint(Off);
    TestEqual(TEXT("A disabled tint keeps the sun's strength"), Sky->GetSun()->Intensity, SunBefore);
    TestTrue(TEXT("and its colour"), Sky->GetSun()->LightColor == SunColorBefore);

    // Hell's sky.
    const CampaignTest::FCampaign Levels;
    const FGrantMoneyLevelDefinition* Hell = Levels.Selection->FindDefinition(UGrantMoneyLevelSelection::HellId);
    if (!TestNotNull(TEXT("Hell"), Hell))
    {
        return false;
    }

    Sky->ApplyTint(Hell->Sky);
    TestEqual(TEXT("The sun takes the level's strength, with the mood"), Sky->GetSun()->Intensity, Hell->Sky.SunIntensity * Sky->SunBrightness, 0.001f);
    TestTrue(TEXT("The sun turns red"), Sky->GetSun()->LightColor.R > Sky->GetSun()->LightColor.B + 60);
    TestEqual(TEXT("The ambient light takes the level's strength, with the mood"), Sky->GetSkyLight()->Intensity, Hell->Sky.SkyLightIntensity * Sky->AmbientBrightness, 0.001f);
    TestFalse(TEXT("Hell keeps automatic exposure"), Sky->GetExposure()->Settings.bOverride_AutoExposureMinBrightness || Sky->GetExposure()->Settings.bOverride_AutoExposureMaxBrightness);

    // Highlands holds one brightness.
    const FGrantMoneyLevelDefinition* Highlands = Levels.Selection->FindDefinition(UGrantMoneyLevelSelection::HighlandsId);
    if (!TestNotNull(TEXT("Highlands"), Highlands))
    {
        return false;
    }

    FLevelSkyTint Dark = Highlands->Sky;
    TestTrue(TEXT("Highlands has a fixed exposure"), Dark.bEnabled && Dark.bFixedExposure);
    Dark.FixedExposure = 0.5f;
    Sky->ApplyTint(Dark);
    const FPostProcessSettings& Exposure = Sky->GetExposure()->Settings;
    TestTrue(TEXT("It applies everywhere in the level"), Sky->GetExposure()->bEnabled && Sky->GetExposure()->bUnbound);
    TestTrue(TEXT("Both limits are set"), Exposure.bOverride_AutoExposureMinBrightness && Exposure.bOverride_AutoExposureMaxBrightness);
    TestTrue(TEXT("to the same value, so nothing adapts"), Exposure.AutoExposureMinBrightness == 0.5f && Exposure.AutoExposureMaxBrightness == 0.5f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSkyLightingMoodTest,
    "GrantMoney.Campaign.Sky.MoodDimsTheWorldOnTopOfTheLevelSky",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSkyLightingMoodTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    // The defaults: a touch dimmer, with deeper shade.
    const ASkyLightingActor* Defaults = GetDefault<ASkyLightingActor>();
    TestTrue(TEXT("The sun is a little dimmer"), Defaults->SunBrightness < 1.0f && Defaults->SunBrightness >= 0.7f);
    TestTrue(TEXT("The ambient light more so"), Defaults->AmbientBrightness < Defaults->SunBrightness && Defaults->AmbientBrightness >= 0.4f);
    TestTrue(TEXT("The picture slightly darker, not dark"), Defaults->PictureBrightness < 0.0f && Defaults->PictureBrightness > -1.0f);

    // The game spawns the sky Blueprint, where the lighting is edited.
    const UClass* SkyClass = GetDefault<AGrantMoneyGameMode>()->GetSkyLightingClass();
    TestTrue(TEXT("The game mode uses BP_SkyLighting"), SkyClass && SkyClass->GetName() == TEXT("BP_SkyLighting_C") && SkyClass->IsChildOf(ASkyLightingActor::StaticClass()));

    // Spawned, the mood is applied to the lights' own strengths.
    ASkyLightingActor* Sky = WorldWrapper.GetTestWorld()->SpawnActor<ASkyLightingActor>();
    if (!TestNotNull(TEXT("Sky"), Sky))
    {
        return false;
    }
    const float Sun = Sky->GetSun()->Intensity / Defaults->SunBrightness;
    const float Ambient = Sky->GetSkyLight()->Intensity / Defaults->AmbientBrightness;
    TestEqual(TEXT("The sun starts at its own strength with the mood"), Sun, 5.0f, 0.001f);
    TestTrue(TEXT("And the picture is a touch darker"), Sky->GetExposure()->bEnabled && FMath::IsNearlyEqual(Sky->GetExposure()->Settings.AutoExposureBias, Defaults->PictureBrightness));
    Sky->SetMood(0.8f, 0.5f, -0.3f);
    TestEqual(TEXT("Sun scaled"), Sky->GetSun()->Intensity, Sun * 0.8f, 0.001f);
    TestEqual(TEXT("Ambient scaled"), Sky->GetSkyLight()->Intensity, Ambient * 0.5f, 0.001f);
    const FPostProcessSettings& Settings = Sky->GetExposure()->Settings;
    TestTrue(TEXT("The picture is darkened everywhere"), Sky->GetExposure()->bEnabled && Settings.bOverride_AutoExposureBias && FMath::IsNearlyEqual(Settings.AutoExposureBias, -0.3f));
    TestFalse(TEXT("Exposure still adapts"), Settings.bOverride_AutoExposureMinBrightness);

    // Setting it again does not stack.
    Sky->SetMood(0.8f, 0.5f, -0.3f);
    TestEqual(TEXT("No stacking"), Sky->GetSun()->Intensity, Sun * 0.8f, 0.001f);

    // A level tint takes the mood on top of its own strengths.
    FLevelSkyTint Tint;
    Tint.bEnabled = true;
    Tint.SunIntensity = 10.0f;
    Tint.SkyLightIntensity = 2.0f;
    Sky->ApplyTint(Tint);
    TestEqual(TEXT("The level's sun, with the mood"), Sky->GetSun()->Intensity, 8.0f, 0.001f);
    TestEqual(TEXT("The level's ambient, with the mood"), Sky->GetSkyLight()->Intensity, 1.0f, 0.001f);

    // Neutral puts the level back exactly, and the exposure stops being touched.
    Sky->SetMood(1.0f, 1.0f, 0.0f);
    TestEqual(TEXT("Sun back"), Sky->GetSun()->Intensity, 10.0f, 0.001f);
    TestEqual(TEXT("Ambient back"), Sky->GetSkyLight()->Intensity, 2.0f, 0.001f);
    TestFalse(TEXT("Exposure left alone"), Sky->GetExposure()->bEnabled);
    return true;
}

#endif
