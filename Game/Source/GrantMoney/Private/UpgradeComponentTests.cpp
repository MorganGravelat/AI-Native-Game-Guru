#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "StatsComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/ProgressionTestListener.h"
#include "UpgradeComponent.h"

namespace UpgradeTest
{
    // An empty game world with play started, an actor with a UStatsComponent and a UUpgradeComponent on
    // top of it, seeded for repeatable rolls. Destroyed when this goes out of scope.
    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        AActor* Actor = nullptr;
        UStatsComponent* Stats = nullptr;
        UUpgradeComponent* Upgrades = nullptr;
        UProgressionTestListener* Listener = nullptr;

        int32& ChoiceReadyCount() const { return Listener->ChoiceReadyCount; }
        int32& ChoicesResolvedCount() const { return Listener->ChoicesResolvedCount; }

        bool Create(FAutomationTestBase& Test, int32 Seed = 1234)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            Actor = World()->SpawnActor<AActor>();
            if (!Test.TestNotNull(TEXT("Actor spawned"), Actor))
            {
                return false;
            }

            Stats = NewObject<UStatsComponent>(Actor);
            Stats->RegisterComponent();

            Upgrades = NewObject<UUpgradeComponent>(Actor);
            Upgrades->RegisterComponent();
            Upgrades->SetRandomSeed(Seed);

            Listener = NewObject<UProgressionTestListener>();
            Upgrades->OnChoiceReady.AddDynamic(Listener, &UProgressionTestListener::OnChoiceReady);
            Upgrades->OnChoicesResolved.AddDynamic(Listener, &UProgressionTestListener::OnChoicesResolved);
            return true;
        }

        UWorld* World() const { return WorldWrapper.GetTestWorld(); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentDefaultsTest,
    "GrantMoney.Progression.UpgradeComponent.Defaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentDefaultsTest::RunTest(const FString& Parameters)
{
    const UUpgradeComponent* Defaults = GetDefault<UUpgradeComponent>();

    // The five SCRUM-36 starter upgrades, Quick Step (SCRUM-X1) and the SCRUM-X4 set (four attacks and
    // Keen Edge), each with a unique Id and a sensible stack limit.
    TestEqual(TEXT("Eleven upgrades in the pool"), Defaults->AvailableUpgrades.Num(), 11);
    TestEqual(TEXT("Offers up to three per choice"), Defaults->OptionsPerChoice, 3);

    TSet<FName> Ids;
    for (const FGrantMoneyUpgradeDefinition& Def : Defaults->AvailableUpgrades)
    {
        TestFalse(TEXT("Id is set"), Def.Id.IsNone());
        TestFalse(*FString::Printf(TEXT("%s's Id is unique"), *Def.Id.ToString()), Ids.Contains(Def.Id));
        Ids.Add(Def.Id);
        TestTrue(*FString::Printf(TEXT("%s has a positive stack limit"), *Def.Id.ToString()), Def.MaxStacks > 0);
    }

    TestTrue(TEXT("Includes Damage"), Ids.Contains(TEXT("Damage")));
    TestTrue(TEXT("Includes AttackSpeed"), Ids.Contains(TEXT("AttackSpeed")));
    TestTrue(TEXT("Includes Penetration"), Ids.Contains(TEXT("Penetration")));
    TestTrue(TEXT("Includes ProjectileCount"), Ids.Contains(TEXT("ProjectileCount")));
    TestTrue(TEXT("Includes MoveSpeed"), Ids.Contains(TEXT("MoveSpeed")));
    TestFalse(TEXT("ExplosionRadius is implemented but deliberately not offered yet"), Ids.Contains(TEXT("ExplosionRadius")));

    // Quick Step shortens the dash cooldown: a negative multiplicative DashCooldown modifier whose full
    // stack still leaves some cooldown.
    const FGrantMoneyUpgradeDefinition* QuickStep = Defaults->AvailableUpgrades.FindByPredicate([](const FGrantMoneyUpgradeDefinition& Def) { return Def.Id == TEXT("QuickStep"); });
    if (TestNotNull(TEXT("Includes QuickStep"), QuickStep))
    {
        TestTrue(TEXT("QuickStep changes DashCooldown"), QuickStep->Stat == EGrantMoneyStat::DashCooldown);
        TestTrue(TEXT("QuickStep is multiplicative"), QuickStep->Op == EGrantMoneyStatModifierOp::Multiplicative);
        TestTrue(TEXT("QuickStep shortens the cooldown"), QuickStep->Magnitude < 0.0f);
        TestTrue(TEXT("A full stack leaves some cooldown"), 1.0f + QuickStep->Magnitude * QuickStep->MaxStacks > 0.0f);
    }

    // SCRUM-X4: each attack upgrade adds exactly one level to its own level stat per pick, and is the
    // only kind of upgrade marked as an attack.
    const TMap<FName, EGrantMoneyStat> AttackStats = {
        { TEXT("OrbitBlades"), EGrantMoneyStat::OrbitBladesLevel },
        { TEXT("Shockwave"), EGrantMoneyStat::ShockwaveLevel },
        { TEXT("ChainLightning"), EGrantMoneyStat::ChainLightningLevel },
        { TEXT("DashStrike"), EGrantMoneyStat::DashStrikeLevel },
    };

    int32 AttackCount = 0;
    for (const FGrantMoneyUpgradeDefinition& Def : Defaults->AvailableUpgrades)
    {
        const EGrantMoneyStat* LevelStat = AttackStats.Find(Def.Id);
        TestEqual(*FString::Printf(TEXT("%s is marked as an attack only if it is one"), *Def.Id.ToString()), Def.bIsAttack, LevelStat != nullptr);
        if (!LevelStat)
        {
            continue;
        }

        ++AttackCount;
        TestTrue(*FString::Printf(TEXT("%s raises its own level stat"), *Def.Id.ToString()), Def.Stat == *LevelStat);
        TestTrue(*FString::Printf(TEXT("%s adds one level per pick"), *Def.Id.ToString()), Def.Op == EGrantMoneyStatModifierOp::Additive && Def.Magnitude == 1.0f);
        TestFalse(*FString::Printf(TEXT("%s has its own text for later levels"), *Def.Id.ToString()), Def.StackDescription.IsEmpty());
    }
    TestEqual(TEXT("All four attacks are in the pool"), AttackCount, 4);

    const FGrantMoneyUpgradeDefinition* Crit = Defaults->FindUpgrade(TEXT("CritChance"));
    if (TestNotNull(TEXT("Includes CritChance (Keen Edge)"), Crit))
    {
        TestTrue(TEXT("Keen Edge adds flat crit chance"), Crit->Stat == EGrantMoneyStat::CritChance && Crit->Op == EGrantMoneyStatModifierOp::Additive && Crit->Magnitude > 0.0f);
        TestTrue(TEXT("A full stack is still a probability"), Crit->Magnitude * Crit->MaxStacks <= 1.0f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentChooseAppliesModifierTest,
    "GrantMoney.Progression.UpgradeComponent.ChooseAppliesModifier",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentChooseAppliesModifierTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    TestFalse(TEXT("No choice active before any level is gained"), Scene.Upgrades->IsChoiceActive());

    Scene.Upgrades->NotifyLevelGained();
    TestTrue(TEXT("A choice becomes active"), Scene.Upgrades->IsChoiceActive());
    TestEqual(TEXT("One choice-ready event"), Scene.ChoiceReadyCount(), 1);
    TestTrue(TEXT("Up to three distinct options offered"), Scene.Upgrades->GetCurrentOptions().Num() > 0 && Scene.Upgrades->GetCurrentOptions().Num() <= 3);

    const FGrantMoneyUpgradeDefinition Chosen = Scene.Upgrades->GetCurrentOptions()[0];
    const float Before = Scene.Stats->GetStat(Chosen.Stat);

    TestTrue(TEXT("Choosing option 0 succeeds"), Scene.Upgrades->ChooseUpgrade(0));
    TestFalse(TEXT("No longer active (queue was empty)"), Scene.Upgrades->IsChoiceActive());
    TestEqual(TEXT("Resolved once"), Scene.ChoicesResolvedCount(), 1);
    TestEqual(TEXT("One stack recorded"), Scene.Upgrades->GetStackCount(Chosen.Id), 1);

    // Applied through the real UStatsComponent::AddModifier, the same call SCRUM-53 stat boosts use.
    const float After = Scene.Stats->GetStat(Chosen.Stat);
    if (Chosen.Op == EGrantMoneyStatModifierOp::Additive)
    {
        TestEqual(TEXT("Additive magnitude applied"), After - Before, Chosen.Magnitude);
    }
    else
    {
        TestEqual(TEXT("Multiplicative magnitude applied (base was 0)"), After, Before);
    }

    // Out-of-range / no-active-choice calls are refused, not silently accepted.
    TestFalse(TEXT("Cannot choose with no active choice"), Scene.Upgrades->ChooseUpgrade(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentStackLimitTest,
    "GrantMoney.Progression.UpgradeComponent.StackLimitExcludesFromFutureChoices",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentStackLimitTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // One upgrade, a stack limit of 1, nothing else to offer: easy to drive to its limit deterministically.
    FGrantMoneyUpgradeDefinition OnlyUpgrade;
    OnlyUpgrade.Id = TEXT("TestUpgrade");
    OnlyUpgrade.Stat = EGrantMoneyStat::Damage;
    OnlyUpgrade.Op = EGrantMoneyStatModifierOp::Additive;
    OnlyUpgrade.Magnitude = 5.0f;
    OnlyUpgrade.MaxStacks = 1;
    Scene.Upgrades->AvailableUpgrades = { OnlyUpgrade };

    Scene.Upgrades->NotifyLevelGained();
    TestEqual(TEXT("Offered once"), Scene.Upgrades->GetCurrentOptions().Num(), 1);
    Scene.Upgrades->ChooseUpgrade(0);
    TestEqual(TEXT("At its stack limit"), Scene.Upgrades->GetStackCount(TEXT("TestUpgrade")), 1);

    // Leveling again: the only upgrade is now maxed, so there is nothing eligible to offer. The pending
    // choice is consumed silently (not stuck forever) and the queue resolves with no screen shown.
    const int32 ChoiceReadyBefore = Scene.ChoiceReadyCount();
    Scene.Upgrades->NotifyLevelGained();
    TestEqual(TEXT("No new choice: nothing eligible"), Scene.ChoiceReadyCount(), ChoiceReadyBefore);
    TestFalse(TEXT("Not active"), Scene.Upgrades->IsChoiceActive());
    TestEqual(TEXT("Still only one stack: the second level-up granted nothing"), Scene.Upgrades->GetStackCount(TEXT("TestUpgrade")), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentQueuedChoicesTest,
    "GrantMoney.Progression.UpgradeComponent.QueuedChoicesResumeAfterTheLast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentQueuedChoicesTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // Two level-ups arrive before the player answers either (e.g. one big pickup crossed two
    // thresholds): both must be queued, and OnChoicesResolved must fire only once, after the second.
    Scene.Upgrades->NotifyLevelGained();
    Scene.Upgrades->NotifyLevelGained();
    TestEqual(TEXT("Two choices pending"), Scene.Upgrades->GetPendingChoiceCount(), 2);
    TestEqual(TEXT("Only the first choice was presented so far"), Scene.ChoiceReadyCount(), 1);
    TestEqual(TEXT("Not resolved yet"), Scene.ChoicesResolvedCount(), 0);

    Scene.Upgrades->ChooseUpgrade(0);
    TestEqual(TEXT("One choice left"), Scene.Upgrades->GetPendingChoiceCount(), 1);
    TestTrue(TEXT("Still (or again) active for the second choice"), Scene.Upgrades->IsChoiceActive());
    TestEqual(TEXT("The second choice was presented"), Scene.ChoiceReadyCount(), 2);
    TestEqual(TEXT("Still not resolved: one choice remains"), Scene.ChoicesResolvedCount(), 0);

    Scene.Upgrades->ChooseUpgrade(0);
    TestEqual(TEXT("No choices left"), Scene.Upgrades->GetPendingChoiceCount(), 0);
    TestFalse(TEXT("No longer active"), Scene.Upgrades->IsChoiceActive());
    TestEqual(TEXT("Resolved exactly once, after the final choice"), Scene.ChoicesResolvedCount(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentDistinctOptionsTest,
    "GrantMoney.Progression.UpgradeComponent.OffersDistinctOptions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentDistinctOptionsTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // Run the roll many times (different seeds) and check every result is internally distinct and
    // capped at OptionsPerChoice, never offering the same upgrade twice in one choice.
    for (int32 Seed = 0; Seed < 50; ++Seed)
    {
        Scene.Upgrades->SetRandomSeed(Seed);
        const TArray<FGrantMoneyUpgradeDefinition> Options = Scene.Upgrades->RollOptions();

        TestTrue(FString::Printf(TEXT("Seed %d: at most OptionsPerChoice"), Seed), Options.Num() <= Scene.Upgrades->OptionsPerChoice);

        TSet<FName> SeenIds;
        for (const FGrantMoneyUpgradeDefinition& Option : Options)
        {
            TestFalse(FString::Printf(TEXT("Seed %d: no duplicate Id in one choice"), Seed), SeenIds.Contains(Option.Id));
            SeenIds.Add(Option.Id);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentDeterministicSeedTest,
    "GrantMoney.Progression.UpgradeComponent.SameSeedSameRoll",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentDeterministicSeedTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this, 42))
    {
        return false;
    }

    Scene.Upgrades->SetRandomSeed(42);
    const TArray<FGrantMoneyUpgradeDefinition> First = Scene.Upgrades->RollOptions();

    Scene.Upgrades->SetRandomSeed(42);
    const TArray<FGrantMoneyUpgradeDefinition> Second = Scene.Upgrades->RollOptions();

    TestEqual(TEXT("Same count"), First.Num(), Second.Num());
    for (int32 Index = 0; Index < First.Num(); ++Index)
    {
        TestEqual(*FString::Printf(TEXT("Same Id at %d"), Index), First[Index].Id, Second[Index].Id);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentPickedHistoryTest,
    "GrantMoney.Progression.UpgradeComponent.PickedUpgradesListInPickOrderWithStacks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentPickedHistoryTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    Scene.Upgrades->OnUpgradeChosen.AddDynamic(Scene.Listener, &UProgressionTestListener::OnUpgradeChosen);

    FGrantMoneyUpgradeDefinition A;
    A.Id = TEXT("Alpha");
    A.DisplayName = FText::FromString(TEXT("Alpha Boost"));
    A.Stat = EGrantMoneyStat::Damage;
    A.MaxStacks = 3;

    FGrantMoneyUpgradeDefinition B;
    B.Id = TEXT("Beta");
    B.DisplayName = FText::FromString(TEXT("Beta Boost"));
    B.Stat = EGrantMoneyStat::MoveSpeed;
    B.MaxStacks = 0;

    Scene.Upgrades->AvailableUpgrades = { A, B };
    Scene.Upgrades->OptionsPerChoice = 2;
    TestEqual(TEXT("Nothing picked yet"), Scene.Upgrades->GetPickedUpgrades().Num(), 0);

    // Picks by Id so the test does not depend on the shuffled order of the options.
    auto PickById = [&Scene](FName Id)
    {
        Scene.Upgrades->NotifyLevelGained();
        const TArray<FGrantMoneyUpgradeDefinition>& Options = Scene.Upgrades->GetCurrentOptions();
        const int32 Index = Options.IndexOfByPredicate([Id](const FGrantMoneyUpgradeDefinition& Def) { return Def.Id == Id; });
        return Index != INDEX_NONE && Scene.Upgrades->ChooseUpgrade(Index);
    };

    TestTrue(TEXT("Picked Beta"), PickById(TEXT("Beta")));
    TestTrue(TEXT("Picked Alpha"), PickById(TEXT("Alpha")));
    TestTrue(TEXT("Picked Beta again"), PickById(TEXT("Beta")));
    TestEqual(TEXT("OnUpgradeChosen fired once per pick"), Scene.Listener->UpgradeChosenCount, 3);

    const TArray<FGrantMoneyPickedUpgrade> Picked = Scene.Upgrades->GetPickedUpgrades();
    if (!TestEqual(TEXT("Two distinct upgrades"), Picked.Num(), 2))
    {
        return false;
    }

    TestEqual(TEXT("First picked comes first"), Picked[0].Id, FName(TEXT("Beta")));
    TestEqual(TEXT("Beta stacks"), Picked[0].Stacks, 2);
    TestEqual(TEXT("Beta is unlimited"), Picked[0].MaxStacks, 0);
    TestEqual(TEXT("Second picked comes second"), Picked[1].Id, FName(TEXT("Alpha")));
    TestEqual(TEXT("Alpha stacks"), Picked[1].Stacks, 1);
    TestEqual(TEXT("Alpha stack limit"), Picked[1].MaxStacks, 3);
    TestEqual(TEXT("Display name comes from the definition"), Picked[1].DisplayName.ToString(), FString(TEXT("Alpha Boost")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentGrantUpgradeTest,
    "GrantMoney.Progression.UpgradeComponent.GrantUpgradeAppliesPicksWithoutAChoice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentGrantUpgradeTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    Scene.Upgrades->OnUpgradeChosen.AddDynamic(Scene.Listener, &UProgressionTestListener::OnUpgradeChosen);

    // The default pool. Damage is +3 per pick, up to 5.
    TestEqual(TEXT("Two picks applied"), Scene.Upgrades->GrantUpgrade(TEXT("Damage"), 2), 2);
    TestEqual(TEXT("Two stacks"), Scene.Upgrades->GetStackCount(TEXT("Damage")), 2);
    TestEqual(TEXT("Both stat modifiers were added"), Scene.Stats->GetStatFromBase(EGrantMoneyStat::Damage, 10.0f), 16.0f);
    TestEqual(TEXT("Listeners (the HUD) hear about it once per call"), Scene.Listener->UpgradeChosenCount, 1);
    TestEqual(TEXT("No choice was started"), Scene.ChoiceReadyCount(), 0);
    TestFalse(TEXT("No choice is active"), Scene.Upgrades->IsChoiceActive());

    // Never past the stack limit, and the return value says how many really went in.
    TestEqual(TEXT("Only three more fit"), Scene.Upgrades->GrantUpgrade(TEXT("Damage"), 10), 3);
    TestEqual(TEXT("Capped at MaxStacks"), Scene.Upgrades->GetStackCount(TEXT("Damage")), 5);
    TestEqual(TEXT("A maxed upgrade grants nothing"), Scene.Upgrades->GrantUpgrade(TEXT("Damage")), 0);
    TestEqual(TEXT("...and tells nobody"), Scene.Listener->UpgradeChosenCount, 2);
    TestEqual(TEXT("Five modifiers in total"), Scene.Stats->GetStatFromBase(EGrantMoneyStat::Damage, 10.0f), 25.0f);

    // Ids are not case sensitive (they are typed into the console), unknown ones do nothing.
    TestEqual(TEXT("Lower case id"), Scene.Upgrades->GrantUpgrade(TEXT("orbitblades")), 1);
    TestEqual(TEXT("Counted under the upgrade's own id"), Scene.Upgrades->GetStackCount(TEXT("OrbitBlades")), 1);
    TestEqual(TEXT("The attack's level stat went up"), Scene.Stats->GetStat(EGrantMoneyStat::OrbitBladesLevel), 1.0f);
    TestEqual(TEXT("Unknown id"), Scene.Upgrades->GrantUpgrade(TEXT("NoSuchUpgrade"), 3), 0);
    TestEqual(TEXT("Zero count"), Scene.Upgrades->GrantUpgrade(TEXT("MoveSpeed"), 0), 0);
    TestNull(TEXT("FindUpgrade: unknown id"), Scene.Upgrades->FindUpgrade(TEXT("NoSuchUpgrade")));

    // It shows up in the picked list like any chosen upgrade, in first-picked order.
    const TArray<FGrantMoneyPickedUpgrade> Picked = Scene.Upgrades->GetPickedUpgrades();
    if (TestEqual(TEXT("Two upgrades held"), Picked.Num(), 2))
    {
        TestTrue(TEXT("Damage first, at 5"), Picked[0].Id == FName(TEXT("Damage")) && Picked[0].Stacks == 5 && !Picked[0].bIsAttack);
        TestTrue(TEXT("Orbiting Blades second, marked as an attack"), Picked[1].Id == FName(TEXT("OrbitBlades")) && Picked[1].Stacks == 1 && Picked[1].bIsAttack);
    }

    // A choice that is waiting is left exactly as it was.
    Scene.Upgrades->NotifyLevelGained();
    TestTrue(TEXT("A choice is showing"), Scene.Upgrades->IsChoiceActive());
    const int32 OptionCount = Scene.Upgrades->GetCurrentOptions().Num();
    Scene.Upgrades->GrantUpgrade(TEXT("MoveSpeed"));
    TestTrue(TEXT("Still showing"), Scene.Upgrades->IsChoiceActive());
    TestEqual(TEXT("Same options"), Scene.Upgrades->GetCurrentOptions().Num(), OptionCount);
    TestEqual(TEXT("Still one pending"), Scene.Upgrades->GetPendingChoiceCount(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentAttackOfferTextTest,
    "GrantMoney.Progression.UpgradeComponent.AttacksReadAsNewThenByLevel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentAttackOfferTextTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const FGrantMoneyUpgradeDefinition* Found = Scene.Upgrades->FindUpgrade(TEXT("OrbitBlades"));
    if (!TestNotNull(TEXT("Orbiting Blades is in the pool"), Found))
    {
        return false;
    }
    const FGrantMoneyUpgradeDefinition Blades = *Found;

    // Not owned yet: it is offered as a new attack, with the text that says what it is.
    TestEqual(TEXT("First offer"), Scene.Upgrades->GetOfferTitle(Blades).ToString(), FString(TEXT("New: Orbiting Blades")));
    TestEqual(TEXT("First offer describes the attack"), Scene.Upgrades->GetOfferDescription(Blades).ToString(), Blades.Description.ToString());

    // Owned: the offer names the level it would become, with the text that says what a level adds.
    Scene.Upgrades->GrantUpgrade(TEXT("OrbitBlades"));
    TestEqual(TEXT("Second offer"), Scene.Upgrades->GetOfferTitle(Blades).ToString(), FString(TEXT("Orbiting Blades II")));
    TestEqual(TEXT("Second offer describes the level-up"), Scene.Upgrades->GetOfferDescription(Blades).ToString(), Blades.StackDescription.ToString());
    TestTrue(TEXT("The two descriptions differ"), Blades.Description.ToString() != Blades.StackDescription.ToString());

    Scene.Upgrades->GrantUpgrade(TEXT("OrbitBlades"), 2);
    TestEqual(TEXT("Fourth offer"), Scene.Upgrades->GetOfferTitle(Blades).ToString(), FString(TEXT("Orbiting Blades IV")));

    // An ordinary upgrade keeps its plain name and its one description however many are held.
    const FGrantMoneyUpgradeDefinition Damage = *Scene.Upgrades->FindUpgrade(TEXT("Damage"));
    TestEqual(TEXT("Plain upgrade, not owned"), Scene.Upgrades->GetOfferTitle(Damage).ToString(), FString(TEXT("Damage")));
    Scene.Upgrades->GrantUpgrade(TEXT("Damage"), 2);
    TestEqual(TEXT("Plain upgrade, owned"), Scene.Upgrades->GetOfferTitle(Damage).ToString(), FString(TEXT("Damage")));
    TestEqual(TEXT("Plain upgrade keeps its description"), Scene.Upgrades->GetOfferDescription(Damage).ToString(), Damage.Description.ToString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUpgradeComponentLargePoolOffersTest,
    "GrantMoney.Progression.UpgradeComponent.LargerPoolStillOffersThreeDistinctAndSkipsMaxed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUpgradeComponentLargePoolOffersTest::RunTest(const FString& Parameters)
{
    UpgradeTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // The real 11-entry pool, many seeds: always exactly three, never the same upgrade twice, and over
    // enough rolls every upgrade (the new attacks included) gets offered.
    TSet<FName> EverOffered;
    for (int32 Seed = 0; Seed < 200; ++Seed)
    {
        Scene.Upgrades->SetRandomSeed(Seed);
        const TArray<FGrantMoneyUpgradeDefinition> Options = Scene.Upgrades->RollOptions();
        if (Options.Num() != 3)
        {
            AddError(FString::Printf(TEXT("Seed %d offered %d options, expected 3."), Seed, Options.Num()));
            return false;
        }

        TSet<FName> Ids;
        for (const FGrantMoneyUpgradeDefinition& Option : Options)
        {
            Ids.Add(Option.Id);
            EverOffered.Add(Option.Id);
        }
        if (Ids.Num() != 3)
        {
            AddError(FString::Printf(TEXT("Seed %d offered the same upgrade twice."), Seed));
            return false;
        }
    }
    TestEqual(TEXT("Every upgrade in the pool is offered sooner or later"), EverOffered.Num(), Scene.Upgrades->AvailableUpgrades.Num());

    // Max out everything except Shockwave and Keen Edge: only those two are ever offered, as a choice of two.
    for (const FGrantMoneyUpgradeDefinition& Def : TArray<FGrantMoneyUpgradeDefinition>(Scene.Upgrades->AvailableUpgrades))
    {
        if (Def.Id != FName(TEXT("Shockwave")) && Def.Id != FName(TEXT("CritChance")))
        {
            Scene.Upgrades->GrantUpgrade(Def.Id, 100);
        }
    }

    for (int32 Seed = 0; Seed < 50; ++Seed)
    {
        Scene.Upgrades->SetRandomSeed(Seed);
        const TArray<FGrantMoneyUpgradeDefinition> Options = Scene.Upgrades->RollOptions();
        const bool bOnlyTheTwo = Options.Num() == 2
            && Options.ContainsByPredicate([](const FGrantMoneyUpgradeDefinition& Def) { return Def.Id == FName(TEXT("Shockwave")); })
            && Options.ContainsByPredicate([](const FGrantMoneyUpgradeDefinition& Def) { return Def.Id == FName(TEXT("CritChance")); });
        if (!bOnlyTheTwo)
        {
            AddError(FString::Printf(TEXT("Seed %d: a maxed upgrade was offered, or an eligible one was missing."), Seed));
            return false;
        }
    }

    // A fully levelled attack is never offered again.
    Scene.Upgrades->GrantUpgrade(TEXT("Shockwave"), 100);
    TestEqual(TEXT("Shockwave stops at its level cap"), Scene.Upgrades->GetStackCount(TEXT("Shockwave")), 5);
    const TArray<FGrantMoneyUpgradeDefinition> LastOptions = Scene.Upgrades->RollOptions();
    TestTrue(TEXT("Only Keen Edge is left to offer"), LastOptions.Num() == 1 && LastOptions[0].Id == FName(TEXT("CritChance")));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
