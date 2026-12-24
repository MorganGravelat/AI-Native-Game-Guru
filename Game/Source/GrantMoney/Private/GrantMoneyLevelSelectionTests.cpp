#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArcherEnemy.h"
#include "BruteEnemy.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FlyerEnemy.h"
#include "GeneratedFootprint.h"
#include "GrantMoneyLevelSelection.h"
#include "MapArrays.h"
#include "MapEnvironmentPopulator.h"
#include "PlayerSpawnResolver.h"
#include "SpitterEnemy.h"
#include "TerrainHeightField.h"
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
    FGrantMoneyLevelDefinition Canyon;
    Canyon.Id = TEXT("Canyon");
    Canyon.MapLevel = 2;
    Canyon.bGenerateTerrain = true;
    Canyon.Theme.TopColor = FLinearColor(0.8f, 0.6f, 0.3f);
    const int32 CountBefore = Selection->GetDefinitions().Num();
    Selection->RegisterDefinition(Canyon);
    TestEqual(TEXT("A new level is added"), Selection->GetDefinitions().Num(), CountBefore + 1);
    Canyon.Terrain.Seed = 99;
    Selection->RegisterDefinition(Canyon);
    TestEqual(TEXT("The same id replaces it"), Selection->GetDefinitions().Num(), CountBefore + 1);
    TestEqual(TEXT("with the new values"), Selection->FindDefinition(TEXT("Canyon"))->Terrain.Seed, 99);
    TestTrue(TEXT("Map 2 now selects the registered level"), Selection->SelectMapLevel(2) && Selection->GetSelectedLevelId() == FName(TEXT("Canyon")));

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

namespace LevelDefinitionTest
{
    // Share of a roster's total weight that goes to the given enemy classes.
    float WeightShare(const TArray<FEnemyRosterEntry>& Roster, std::initializer_list<UClass*> Classes)
    {
        float Total = 0.0f;
        float Wanted = 0.0f;
        for (const FEnemyRosterEntry& Entry : Roster)
        {
            Total += Entry.Weight;
            for (const UClass* Class : Classes)
            {
                Wanted += Entry.EnemyClass.Get() == Class ? Entry.Weight : 0.0f;
            }
        }
        return Total > 0.0f ? Wanted / Total : 0.0f;
    }

    // Puts every generated map back the way the built-in definitions shape it, for the tests that follow.
    void RestoreGeneratedMaps()
    {
        for (const FGrantMoneyLevelDefinition& Definition : UGrantMoneyLevelSelection::MakeDefaultDefinitions())
        {
            if (FMapArrays::IsGeneratedMap(Definition.MapLevel))
            {
                FMapArrays::SetGeneratedMapFootprint(Definition.MapLevel, Definition.Footprint);
            }
        }
        FMapArrays::SetGeneratedMapSeed(FMapArrays::HighlandsLevel, FMapArrays::DefaultGeneratedSeed);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelDefinitionsValidTest,
    "GrantMoney.Levels.Definitions.EveryLevelCanBeBuiltAndWalked",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelDefinitionsValidTest::RunTest(const FString& Parameters)
{
    const TArray<FGrantMoneyLevelDefinition> Definitions = UGrantMoneyLevelSelection::MakeDefaultDefinitions();
    TestEqual(TEXT("Four built-in levels: Plains, Desert, Hell and Highlands"), Definitions.Num(), 4);

    TSet<FName> Ids;
    TSet<int32> MapLevels;
    for (const FGrantMoneyLevelDefinition& Definition : Definitions)
    {
        const FString Name = Definition.Id.ToString();
        TestFalse(*FString::Printf(TEXT("%s: has an id"), *Name), Definition.Id.IsNone());
        TestFalse(*FString::Printf(TEXT("%s: has a display name"), *Name), Definition.DisplayName.IsEmpty());
        Ids.Add(Definition.Id);
        MapLevels.Add(Definition.MapLevel);

        // The numbers the GameMode multiplies by must be usable.
        TestTrue(*FString::Printf(TEXT("%s: sane multipliers"), *Name), Definition.EnemyHealthMultiplier >= 1.0f && Definition.EnemyDamageMultiplier >= 1.0f
            && Definition.EnemyCapMultiplier >= 1.0f && Definition.BossHealthMultiplier >= 1.0f);
        TestTrue(*FString::Printf(TEXT("%s: run length is 'keep' or a real time"), *Name), Definition.RunDurationSeconds == 0.0f || Definition.RunDurationSeconds >= 60.0f);

        // Every roster line has a weight; a line with no class means "the spawner's slime".
        int32 SlimeLines = 0;
        for (const FEnemyRosterEntry& Entry : Definition.Roster)
        {
            TestTrue(*FString::Printf(TEXT("%s: roster weights are positive"), *Name), Entry.Weight > 0.0f);
            TestTrue(*FString::Printf(TEXT("%s: roster entries start inside the run"), *Name), Entry.StartSeconds < FMath::Max(Definition.RunDurationSeconds, 180.0f));
            TestTrue(*FString::Printf(TEXT("%s: packs are at least one enemy"), *Name), Entry.PackSize >= 1);
            SlimeLines += Entry.EnemyClass ? 0 : 1;
        }
        if (!Definition.Roster.IsEmpty())
        {
            TestEqual(*FString::Printf(TEXT("%s: the basic enemy is in the roster once"), *Name), SlimeLines, 1);
            TestEqual(*FString::Printf(TEXT("%s: the basic enemy is there from the start"), *Name), Definition.Roster[0].StartSeconds, 0.0f);
        }

        if (Definition.Twist.Type != EGrantMoneyLevelTwist::None)
        {
            TestTrue(*FString::Printf(TEXT("%s: the twist has a usable timing"), *Name), Definition.Twist.IntervalSeconds >= 1.0f && Definition.Twist.Count >= 1);
        }

        // The map itself.
        FGrantMoneyMapData Map;
        if (FMapArrays::IsGeneratedMap(Definition.MapLevel))
        {
            FMapArrays::SetGeneratedMapFootprint(Definition.MapLevel, Definition.Footprint);
            FMapArrays::SetGeneratedMapSeed(Definition.MapLevel, Definition.Terrain.Seed);
        }

        if (!TestTrue(*FString::Printf(TEXT("%s: its map is registered"), *Name), FMapArrays::GetMap(Definition.MapLevel, Map)))
        {
            continue;
        }

        // One connected footprint with somewhere safe to start.
        const int32 Size = Map.Width;
        TArray<uint8> Mask;
        Mask.Init(0, Size * Size);
        for (int32 X = 0; X < Size; ++X)
        {
            for (int32 Y = 0; Y < Size; ++Y)
            {
                Mask[X * Size + Y] = (Map.Valid[X][Y] != 0 && Map.Ground[X][Y] != 0) ? 1 : 0;
            }
        }
        TestTrue(*FString::Printf(TEXT("%s: a real play area"), *Name), FGeneratedFootprint::CountCells(Mask) > 600);
        TestTrue(*FString::Printf(TEXT("%s: the footprint is one piece"), *Name), FGeneratedFootprint::IsConnected(Mask, Size));

        const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(Map);
        if (!TestFalse(*FString::Printf(TEXT("%s: has a safe start"), *Name), SafeCells.IsEmpty()))
        {
            continue;
        }

        // The terrain, exactly as the renderer generates it: every cell can be walked to from the start.
        if (Definition.bGenerateTerrain)
        {
            const FTerrainHeightField Field = FTerrainHeightField::Generate(Map, Definition.Terrain, SafeCells[0]);
            TestTrue(*FString::Printf(TEXT("%s: terrain generated"), *Name), Field.IsValid());
            TestTrue(*FString::Printf(TEXT("%s: it has hills"), *Name), Field.GetMaxHeightSteps() > 0);
            TestEqual(*FString::Printf(TEXT("%s: every cell is reachable on foot"), *Name), Field.CountUnreachable(SafeCells[0], 0.0f), 0);
            TestTrue(*FString::Printf(TEXT("%s: the start stands on flat ground"), *Name), Field.IsFlat(SafeCells[0]));
        }
    }

    TestEqual(TEXT("Ids are unique"), Ids.Num(), Definitions.Num());
    TestEqual(TEXT("Every level has its own map number"), MapLevels.Num(), Definitions.Num());

    LevelDefinitionTest::RestoreGeneratedMaps();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelDefinitionsDifficultyTest,
    "GrantMoney.Levels.Definitions.CampaignLevelsDifferAndGetHarder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelDefinitionsDifficultyTest::RunTest(const FString& Parameters)
{
    UGrantMoneyLevelSelection* Selection = LevelSelectionTest::MakeSelection();
    const FGrantMoneyLevelDefinition* Plains = Selection->FindDefinition(UGrantMoneyLevelSelection::PlainsId);
    const FGrantMoneyLevelDefinition* Desert = Selection->FindDefinition(UGrantMoneyLevelSelection::DesertId);
    const FGrantMoneyLevelDefinition* Hell = Selection->FindDefinition(UGrantMoneyLevelSelection::HellId);
    const FGrantMoneyLevelDefinition* Highlands = Selection->FindDefinition(UGrantMoneyLevelSelection::HighlandsId);
    if (!TestNotNull(TEXT("Plains"), Plains) || !TestNotNull(TEXT("Desert"), Desert) || !TestNotNull(TEXT("Hell"), Hell) || !TestNotNull(TEXT("Highlands"), Highlands))
    {
        return false;
    }

    // Plains is Module 3's map and boss, with a ten-minute run that gets harder the whole way.
    TestEqual(TEXT("Plains is the TileGen map"), Plains->MapLevel, 1);
    TestFalse(TEXT("Plains is flat"), Plains->bGenerateTerrain);
    TestEqual(TEXT("Plains lasts ten minutes"), Plains->RunDurationSeconds, 600.0f);
    TestTrue(TEXT("Enemies get tougher along the way"), Plains->EnemyHealthGrowth > 1.0f);
    TestEqual(TEXT("All five enemy types appear"), Plains->Roster.Num(), 5);
    TestTrue(TEXT("The last one has time to matter"), Plains->Roster.Last().StartSeconds <= 480.0f);
    TestTrue(TEXT("Every level's difficulty follows its round timer"), Plains->DifficultyRampSeconds == 0.0f && Desert->DifficultyRampSeconds == 0.0f
        && Hell->DifficultyRampSeconds == 0.0f && Highlands->DifficultyRampSeconds == 0.0f);
    for (const FGrantMoneyLevelDefinition* Level : { Plains, Desert, Hell, Highlands })
    {
        const FString Name = Level->Id.ToString();
        TestEqual(*(Name + TEXT(" lasts ten minutes")), Level->RunDurationSeconds, 600.0f);
        TestTrue(*(Name + TEXT(": enemies get tougher along the way")), Level->EnemyHealthGrowth > 1.0f);
        if (TestEqual(*(Name + TEXT(" has five enemy types")), Level->Roster.Num(), 5))
        {
            for (int32 Index = 0; Index < Level->Roster.Num(); ++Index)
            {
                TestEqual(*(Name + TEXT(": slimes, then one more type every two minutes")), Level->Roster[Index].StartSeconds, 120.0f * Index);
            }
        }
    }
    TestTrue(TEXT("Highlands has Plains' pacing"), Highlands->EnemyHealthGrowth == Plains->EnemyHealthGrowth && Highlands->Roster.Num() == Plains->Roster.Num()
        && Highlands->Roster.Last().StartSeconds == Plains->Roster.Last().StartSeconds);
    TestEqual(TEXT("Highlands is twice as wide"), Highlands->CellScale, 2.0f);
    TestTrue(TEXT("The campaign levels keep their size"), Plains->CellScale == 1.0f && Desert->CellScale == 1.0f && Hell->CellScale == 1.0f);
    TestTrue(TEXT("Plains leaves enemies as they are"), Plains->EnemyHealthMultiplier == 1.0f && Plains->EnemyDamageMultiplier == 1.0f
        && Plains->EnemyCapMultiplier == 1.0f && Plains->BossHealthMultiplier == 1.0f);
    TestTrue(TEXT("Plains has no twist"), Plains->Twist.Type == EGrantMoneyLevelTwist::None);
    TestFalse(TEXT("Plains keeps the sky"), Plains->Sky.bEnabled);
    TestTrue(TEXT("Plains keeps the boss"), Plains->BossClass == nullptr && Plains->BossDisplayName.IsEmpty() && !Plains->bTintBoss);

    // Each later level is harder for a player who kept their upgrades.
    TestTrue(TEXT("Enemy health rises"), Plains->EnemyHealthMultiplier < Desert->EnemyHealthMultiplier && Desert->EnemyHealthMultiplier < Hell->EnemyHealthMultiplier);
    TestTrue(TEXT("Enemy damage rises"), Plains->EnemyDamageMultiplier < Desert->EnemyDamageMultiplier && Desert->EnemyDamageMultiplier < Hell->EnemyDamageMultiplier);
    TestTrue(TEXT("The enemy cap rises"), Plains->EnemyCapMultiplier < Desert->EnemyCapMultiplier && Desert->EnemyCapMultiplier < Hell->EnemyCapMultiplier);
    TestTrue(TEXT("Boss health rises"), Plains->BossHealthMultiplier < Desert->BossHealthMultiplier && Desert->BossHealthMultiplier < Hell->BossHealthMultiplier);

    // Different maps and layouts.
    TestEqual(TEXT("Desert has its own generated map"), Desert->MapLevel, FMapArrays::DesertLevel);
    TestEqual(TEXT("Hell has its own generated map"), Hell->MapLevel, FMapArrays::HellLevel);
    TestTrue(TEXT("Desert is a basin"), Desert->Footprint.Shape == EFootprintShape::Basin);
    TestTrue(TEXT("Hell is shards"), Hell->Footprint.Shape == EFootprintShape::Shards);
    TestTrue(TEXT("Highlands is still an island"), Highlands->Footprint.Shape == EFootprintShape::Island);
    TestTrue(TEXT("Seeds differ, so the hills differ"), Desert->Terrain.Seed != Hell->Terrain.Seed && Desert->Terrain.Seed != Highlands->Terrain.Seed);

    // Desert: low, long dunes. Hell: tall, tight and harsh.
    TestTrue(TEXT("Desert dunes are low"), Desert->bGenerateTerrain && Desert->Terrain.MaxHeightSteps <= 2 && Desert->Terrain.CliffHeightSteps == 1);
    TestTrue(TEXT("Hell is tall"), Hell->bGenerateTerrain && Hell->Terrain.MaxHeightSteps >= 5 && Hell->Terrain.CliffHeightSteps >= 2);
    TestTrue(TEXT("Desert features are broad, Hell's are tight"), Desert->Terrain.FeatureScaleCells > Hell->Terrain.FeatureScaleCells * 2.0f);
    TestTrue(TEXT("Both have ramps"), Desert->Terrain.bGenerateRamps && Hell->Terrain.bGenerateRamps);

    // Their own colours, walls and skies.
    TestFalse(TEXT("Desert is not grass green"), Desert->Theme.TopColor.Equals(Plains->Theme.TopColor));
    TestTrue(TEXT("Desert sand is bright"), Desert->Theme.TopColor.R > 0.6f && Desert->Theme.TopColor.R > Desert->Theme.TopColor.B);
    TestTrue(TEXT("Hell rock is dark"), Hell->Theme.TopColor.GetLuminance() < 0.15f);
    TestTrue(TEXT("Hell's cliffs are lava red"), Hell->Theme.SideColor.R > 0.5f && Hell->Theme.SideColor.G < 0.25f);
    TestTrue(TEXT("Both paint the boundary wall"), Desert->Theme.bTintBoundaryWall && Hell->Theme.bTintBoundaryWall);
    TestTrue(TEXT("Both tint the sky"), Desert->Sky.bEnabled && Hell->Sky.bEnabled);
    TestTrue(TEXT("Hell is darker than the Desert"), Hell->Sky.SunIntensity < Desert->Sky.SunIntensity);

    // Distinct enemy mixes: the Desert leans on Flyers and Archers, Hell on Brutes and Spitters.
    const float DesertRanged = LevelDefinitionTest::WeightShare(Desert->Roster, { AFlyerEnemy::StaticClass(), AArcherEnemy::StaticClass() });
    const float HellRanged = LevelDefinitionTest::WeightShare(Hell->Roster, { AFlyerEnemy::StaticClass(), AArcherEnemy::StaticClass() });
    const float DesertHeavy = LevelDefinitionTest::WeightShare(Desert->Roster, { ABruteEnemy::StaticClass(), ASpitterEnemy::StaticClass() });
    const float HellHeavy = LevelDefinitionTest::WeightShare(Hell->Roster, { ABruteEnemy::StaticClass(), ASpitterEnemy::StaticClass() });
    TestTrue(TEXT("Desert has more Flyers and Archers than Hell"), DesertRanged > HellRanged + 0.1f);
    TestTrue(TEXT("Hell has more Brutes and Spitters than the Desert"), HellHeavy > DesertHeavy + 0.1f);
    TestTrue(TEXT("Hell's gaps need clear-path spawns"), Hell->bSpawnWithClearPath && !Desert->bSpawnWithClearPath);

    // One twist each, and they are not the same one.
    TestTrue(TEXT("Desert's twist is the Flyer swarm"), Desert->Twist.Type == EGrantMoneyLevelTwist::FlyerSwarm);
    TestTrue(TEXT("Hell's twist is fire eruptions"), Hell->Twist.Type == EGrantMoneyLevelTwist::FireEruptions);

    // Bosses have their own names and colours.
    TestFalse(TEXT("Desert names its boss"), Desert->BossDisplayName.IsEmpty());
    TestFalse(TEXT("Hell names its boss"), Hell->BossDisplayName.IsEmpty());
    TestFalse(TEXT("They are different bosses"), Desert->BossDisplayName.EqualTo(Hell->BossDisplayName));
    TestTrue(TEXT("Both recolour the boss"), Desert->bTintBoss && Hell->bTintBoss && !Desert->BossColor.Equals(Hell->BossColor));

    // Highlands is outside the campaign and paced like Plains on a different map.
    TestTrue(TEXT("Highlands has no other difficulty changes"), Highlands->EnemyHealthMultiplier == 1.0f && Highlands->Twist.Type == EGrantMoneyLevelTwist::None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelSelectionResolveNameTest,
    "GrantMoney.Levels.Selection.ResolvesIdsNamesAndMapNumbers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelSelectionResolveNameTest::RunTest(const FString& Parameters)
{
    const UGrantMoneyLevelSelection* Selection = LevelSelectionTest::MakeSelection();

    TestEqual(TEXT("An id"), Selection->ResolveLevelName(TEXT("Desert")), UGrantMoneyLevelSelection::DesertId);
    TestEqual(TEXT("Case does not matter"), Selection->ResolveLevelName(TEXT("hELL")), UGrantMoneyLevelSelection::HellId);
    TestEqual(TEXT("Spaces around it do not matter"), Selection->ResolveLevelName(TEXT("  Highlands ")), UGrantMoneyLevelSelection::HighlandsId);
    TestEqual(TEXT("A display name"), Selection->ResolveLevelName(TEXT("Grassy Plains")), UGrantMoneyLevelSelection::PlainsId);
    TestEqual(TEXT("A map number"), Selection->ResolveLevelName(TEXT("1")), UGrantMoneyLevelSelection::PlainsId);
    TestEqual(TEXT("A generated map number"), Selection->ResolveLevelName(TEXT("102")), UGrantMoneyLevelSelection::HellId);
    TestTrue(TEXT("An unknown name"), Selection->ResolveLevelName(TEXT("Nowhere")).IsNone());
    TestTrue(TEXT("A map with no definition"), Selection->ResolveLevelName(TEXT("2")).IsNone());
    TestTrue(TEXT("Nothing"), Selection->ResolveLevelName(TEXT("")).IsNone());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FLevelDefinitionsBuildTest,
    "GrantMoney.Levels.Definitions.DesertAndHellBuildInTheWorld",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelDefinitionsBuildTest::RunTest(const FString& Parameters)
{
    for (const FName LevelId : { UGrantMoneyLevelSelection::DesertId, UGrantMoneyLevelSelection::HellId })
    {
        FTestWorldWrapper WorldWrapper;
        if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
        {
            WorldWrapper.ForwardErrorMessages(this);
            return false;
        }

        UWorld* World = WorldWrapper.GetTestWorld();
        ATileMapRenderer* Renderer = World->SpawnActor<ATileMapRenderer>();
        UGrantMoneyLevelSelection* Selection = LevelSelectionTest::MakeSelection();
        const FGrantMoneyLevelDefinition* Definition = Selection->FindDefinition(LevelId);
        if (!TestNotNull(TEXT("Renderer"), Renderer) || !TestNotNull(TEXT("Definition"), Definition))
        {
            return false;
        }

        // A different shape left behind by something else must not survive: applying the level reshapes
        // its map before anything (the player's start cell) reads it.
        FMapArrays::SetGeneratedMapFootprint(Definition->MapLevel, FGeneratedFootprint::MakeDefaultSettings(EFootprintShape::Island));
        FMapArrays::SetGeneratedMapSeed(Definition->MapLevel, 4);

        Selection->SelectLevel(LevelId);
        TestEqual(TEXT("The renderer is changed"), Selection->ApplyToWorld(World), 1);

        const FString Name = LevelId.ToString();
        FFootprintSettings Shape;
        FMapArrays::GetGeneratedMapFootprint(Definition->MapLevel, Shape);
        TestTrue(*FString::Printf(TEXT("%s: applying the level shapes its map at once"), *Name), Shape == Definition->Footprint);
        TestEqual(*FString::Printf(TEXT("%s: and seeds it"), *Name), FMapArrays::GetGeneratedMapSeed(Definition->MapLevel), Definition->Terrain.Seed);
        TestEqual(*FString::Printf(TEXT("%s: the renderer builds its map"), *Name), Renderer->LevelToRender, Definition->MapLevel);
        TestTrue(*FString::Printf(TEXT("%s: with its colours"), *Name), Renderer->TerrainTheme.TopColor.Equals(Definition->Theme.TopColor) && Renderer->TerrainTheme.bTintBoundaryWall);

        if (!WorldWrapper.BeginPlayInTestWorld())
        {
            WorldWrapper.ForwardErrorMessages(this);
            return false;
        }

        TestTrue(*FString::Printf(TEXT("%s: builds"), *Name), Renderer->IsMapReady());
        TestTrue(*FString::Printf(TEXT("%s: has terrain"), *Name), Renderer->HasTerrain());

        // Somewhere on the map the ground is raised above the tile plane.
        const TSharedPtr<const FTerrainHeightField> Terrain = Renderer->GetTerrain();
        if (TestTrue(*FString::Printf(TEXT("%s: terrain is available"), *Name), Terrain.IsValid()))
        {
            TestTrue(*FString::Printf(TEXT("%s: hills exist"), *Name), Terrain->GetMaxHeightSteps() > 0);
            TestEqual(*FString::Printf(TEXT("%s: nothing is cut off"), *Name), Terrain->CountUnreachable(Terrain->GetStartCell(), 0.0f), 0);
        }
    }

    LevelDefinitionTest::RestoreGeneratedMaps();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
