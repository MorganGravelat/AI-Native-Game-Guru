#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GrantMoneyLevelSelection.h"
#include "MapArrays.h"
#include "MapEnvironmentPopulator.h"
#include "Tests/AutomationCommon.h"
#include "TileMapRenderer.h"

namespace LevelSelectionTest
{
    // The subsystem lives on a game instance; this makes a free-standing one to test its logic.
    UGrantMoneyLevelSelection* MakeSelection()
    {
        UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
        return NewObject<UGrantMoneyLevelSelection>(GameInstance);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelSelectionDefinitionsTest,
    "GrantMoney.Levels.Selection.BuiltInLevelsAndSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelSelectionDefinitionsTest::RunTest(const FString& Parameters)
{
    UGrantMoneyLevelSelection* Selection = LevelSelectionTest::MakeSelection();
    if (!TestNotNull(TEXT("Selection created"), Selection))
    {
        return false;
    }

    // Built-in levels.
    const FGrantMoneyLevelDefinition* Plains = Selection->FindDefinition(UGrantMoneyLevelSelection::PlainsId);
    const FGrantMoneyLevelDefinition* Highlands = Selection->FindDefinition(UGrantMoneyLevelSelection::HighlandsId);
    if (!TestNotNull(TEXT("Plains is defined"), Plains) || !TestNotNull(TEXT("Highlands is defined"), Highlands))
    {
        return false;
    }

    TestEqual(TEXT("Plains is the level 1 map"), Plains->MapLevel, 1);
    TestFalse(TEXT("Plains is flat, as in Module 3"), Plains->bGenerateTerrain);
    TestEqual(TEXT("Highlands is the generated map"), Highlands->MapLevel, FMapArrays::HighlandsLevel);
    TestTrue(TEXT("Highlands has hills"), Highlands->bGenerateTerrain);
    TestTrue(TEXT("Highlands has cliffs the player cannot jump"), Highlands->Terrain.CliffHeightSteps >= 2 && Highlands->Terrain.MaxHeightSteps >= 3);
    TestTrue(TEXT("Highlands has ramps"), Highlands->Terrain.bGenerateRamps);
    TestFalse(TEXT("Levels have display names"), Highlands->DisplayName.IsEmpty());
    TestTrue(TEXT("Found by map number too"), Selection->FindDefinitionByMapLevel(FMapArrays::HighlandsLevel) == Highlands);
    TestNull(TEXT("Unknown ids are not found"), Selection->FindDefinition(TEXT("Nowhere")));

    FGrantMoneyMapData Map;
    for (const FGrantMoneyLevelDefinition& Definition : Selection->GetDefinitions())
    {
        TestTrue(*FString::Printf(TEXT("Level '%s' uses a registered map"), *Definition.Id.ToString()), FMapArrays::GetMap(Definition.MapLevel, Map));
    }

    // Nothing selected by default.
    FGrantMoneyLevelDefinition Chosen;
    TestFalse(TEXT("Nothing is selected at first"), Selection->HasSelection());
    TestFalse(TEXT("So there is no selected definition"), Selection->GetSelectedDefinition(Chosen));
    TestEqual(TEXT("and no selected map"), Selection->GetSelectedMapLevel(), 0);
    TestTrue(TEXT("and no selected id"), Selection->GetSelectedLevelId().IsNone());

    // Selecting.
    TestFalse(TEXT("An unknown level cannot be selected"), Selection->SelectLevel(TEXT("Nowhere")));
    TestFalse(TEXT("and leaves nothing selected"), Selection->HasSelection());
    TestTrue(TEXT("Highlands can be selected"), Selection->SelectLevel(UGrantMoneyLevelSelection::HighlandsId));
    TestTrue(TEXT("Selected"), Selection->HasSelection() && Selection->GetSelectedDefinition(Chosen));
    TestEqual(TEXT("Selected id"), Selection->GetSelectedLevelId(), UGrantMoneyLevelSelection::HighlandsId);
    TestEqual(TEXT("Selected map"), Selection->GetSelectedMapLevel(), FMapArrays::HighlandsLevel);
    TestEqual(TEXT("Its own seed is used"), Chosen.Terrain.Seed, FMapArrays::DefaultGeneratedSeed);

    // Seed and hills overrides.
    Selection->SetTerrainSeedOverride(4242);
    TestTrue(TEXT("Seed override set"), Selection->HasTerrainSeedOverride() && Selection->GetSelectedDefinition(Chosen));
    TestEqual(TEXT("The override replaces the seed"), Chosen.Terrain.Seed, 4242);
    TestEqual(TEXT("The stored definition is untouched"), Selection->FindDefinition(UGrantMoneyLevelSelection::HighlandsId)->Terrain.Seed, FMapArrays::DefaultGeneratedSeed);
    Selection->SetTerrainEnabledOverride(false);
    TestTrue(TEXT("Hills can be forced off"), Selection->GetSelectedDefinition(Chosen) && !Chosen.bGenerateTerrain);
    Selection->ClearTerrainEnabledOverride();
    Selection->ClearTerrainSeedOverride();
    TestTrue(TEXT("Overrides cleared"), Selection->GetSelectedDefinition(Chosen) && Chosen.bGenerateTerrain && Chosen.Terrain.Seed == FMapArrays::DefaultGeneratedSeed);

    // By map number: a defined map uses its definition, any other gets a plain flat one.
    TestTrue(TEXT("Map 1 selects Plains"), Selection->SelectMapLevel(1) && Selection->GetSelectedLevelId() == UGrantMoneyLevelSelection::PlainsId);
    TestTrue(TEXT("Map 2 has no definition but can still be played"), Selection->SelectMapLevel(2) && Selection->GetSelectedDefinition(Chosen));
    TestEqual(TEXT("as map 2"), Chosen.MapLevel, 2);
    TestFalse(TEXT("flat"), Chosen.bGenerateTerrain);
    TestFalse(TEXT("Map 0 is not a map"), Selection->SelectMapLevel(0));
    TestEqual(TEXT("and the selection is kept"), Selection->GetSelectedMapLevel(), 2);

    // Registering: a new level is added, the same id is replaced.
    FGrantMoneyLevelDefinition Desert;
    Desert.Id = TEXT("Desert");
    Desert.MapLevel = 2;
    Desert.bGenerateTerrain = true;
    Desert.Theme.TopColor = FLinearColor(0.8f, 0.6f, 0.3f);
    const int32 CountBefore = Selection->GetDefinitions().Num();
    Selection->RegisterDefinition(Desert);
    TestEqual(TEXT("A new level is added"), Selection->GetDefinitions().Num(), CountBefore + 1);
    Desert.Terrain.Seed = 99;
    Selection->RegisterDefinition(Desert);
    TestEqual(TEXT("The same id replaces it"), Selection->GetDefinitions().Num(), CountBefore + 1);
    TestEqual(TEXT("with the new values"), Selection->FindDefinition(TEXT("Desert"))->Terrain.Seed, 99);
    TestTrue(TEXT("Map 2 now selects the registered level"), Selection->SelectMapLevel(2) && Selection->GetSelectedLevelId() == FName(TEXT("Desert")));

    Selection->SetTerrainSeedOverride(1);
    Selection->ClearSelection();
    TestFalse(TEXT("Cleared"), Selection->HasSelection());
    TestFalse(TEXT("Clearing also drops the overrides"), Selection->HasTerrainSeedOverride());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelSelectionApplyTest,
    "GrantMoney.Levels.Selection.AppliesToTheMapActors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelSelectionApplyTest::RunTest(const FString& Parameters)
{
    const int32 SeedBefore = FMapArrays::GetGeneratedMapSeed(FMapArrays::HighlandsLevel);

    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    ATileMapRenderer* Renderer = World->SpawnActor<ATileMapRenderer>();
    AMapEnvironmentPopulator* Populator = World->SpawnActor<AMapEnvironmentPopulator>();
    UGrantMoneyLevelSelection* Selection = LevelSelectionTest::MakeSelection();
    if (!TestNotNull(TEXT("Renderer"), Renderer) || !TestNotNull(TEXT("Populator"), Populator) || !TestNotNull(TEXT("Selection"), Selection))
    {
        return false;
    }

    // Nothing selected: nothing changes. This is the Module 3 game.
    TestEqual(TEXT("No selection changes no actors"), Selection->ApplyToWorld(World), 0);
    TestEqual(TEXT("The renderer keeps level 1"), Renderer->LevelToRender, 1);
    TestFalse(TEXT("and stays flat"), Renderer->bGenerateTerrain);
    TestEqual(TEXT("The populator keeps level 1"), Populator->LevelToRender, 1);
    TestEqual(TEXT("A null world changes nothing"), Selection->ApplyToWorld(nullptr), 0);

    // Highlands with a seed: both map actors follow.
    Selection->SelectLevel(UGrantMoneyLevelSelection::HighlandsId);
    Selection->SetTerrainSeedOverride(31);
    TestEqual(TEXT("The renderer and the populator are changed"), Selection->ApplyToWorld(World), 2);
    TestEqual(TEXT("The renderer builds the Highlands map"), Renderer->LevelToRender, FMapArrays::HighlandsLevel);
    TestTrue(TEXT("with hills"), Renderer->bGenerateTerrain);
    TestEqual(TEXT("from the overridden seed"), Renderer->TerrainSettings.Seed, 31);
    TestEqual(TEXT("The populator follows the same map"), Populator->LevelToRender, FMapArrays::HighlandsLevel);

    // And the map then builds as that level.
    if (!WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    TestTrue(TEXT("The selected level builds"), Renderer->IsMapReady());
    TestTrue(TEXT("with terrain"), Renderer->HasTerrain());
    TestEqual(TEXT("and an island from the same seed"), FMapArrays::GetGeneratedMapSeed(FMapArrays::HighlandsLevel), 31);

    // Back to Plains: flat again after a rebuild.
    Selection->ClearSelection();
    Selection->SelectLevel(UGrantMoneyLevelSelection::PlainsId);
    Selection->ApplyToWorld(World);
    Renderer->RebuildMap();
    TestEqual(TEXT("Plains is level 1"), Renderer->LevelToRender, 1);
    TestFalse(TEXT("with no terrain"), Renderer->HasTerrain());
    TestTrue(TEXT("and it builds"), Renderer->IsMapReady());

    TestNull(TEXT("No world, no selection"), UGrantMoneyLevelSelection::Get(nullptr));

    // A world with a game instance has a selection of its own, with nothing selected until asked.
    if (const UGrantMoneyLevelSelection* WorldSelection = UGrantMoneyLevelSelection::Get(World))
    {
        TestFalse(TEXT("A fresh game instance has nothing selected"), WorldSelection->HasSelection());
    }

    FMapArrays::SetGeneratedMapSeed(FMapArrays::HighlandsLevel, SeedBefore);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
