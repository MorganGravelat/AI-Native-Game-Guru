#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HealthComponent.h"
#include "PlayerRunSnapshot.h"
#include "RewardTotem.h"
#include "StarterWeaponComponent.h"
#include "StatsComponent.h"
#include "TemporaryEffectComponent.h"
#include "Tests/AutomationCommon.h"
#include "TotemOfferComponent.h"
#include "TotemProjectSettings.h"
#include "UObject/Package.h"

// The player's side of a totem (SCRUM-X10), with the real player character: picks add up, a refresh costs
// one, and everything goes along to the next level.

namespace TotemOfferTest
{
    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        AGrantMoneyPlayerCharacter* Player = nullptr;
        UTotemOfferComponent* Offers = nullptr;

        bool Create(FAutomationTestBase& Test)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            Player = SpawnPlayer(FVector(0.0, 0.0, 100.0));
            if (!Test.TestNotNull(TEXT("Player spawned"), Player))
            {
                return false;
            }
            Offers = Player->GetTotemOffers();
            return true;
        }

        AGrantMoneyPlayerCharacter* SpawnPlayer(const FVector& Location)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AGrantMoneyPlayerCharacter* Spawned = WorldWrapper.GetTestWorld()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(Location), Params);
            if (Spawned)
            {
                Spawned->GetCharacterMovement()->DisableMovement();
                Spawned->GetStarterWeapon()->TargetRange = 0.0f;

                // The shipped numbers, whatever the developer has set on the settings page.
                Spawned->GetTotemOffers()->SetSettingsOverride(FTotemOfferSettings());
                Spawned->GetTotemOffers()->SetRandomSeed(2026);
            }
            return Spawned;
        }
    };

    // Settings with Id as the only powerup, always Common.
    FTotemOfferSettings Only(const FName Id)
    {
        FTotemOfferSettings Settings;
        Settings.Powerups.RemoveAll([Id](const FTotemPowerup& Powerup) { return Powerup.Id != Id; });
        Settings.RareWeight = Settings.EpicWeight = Settings.LegendaryWeight = 0.0f;
        return Settings;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferFromTotemTest,
    "GrantMoney.Rewards.TotemOfferComponent.AFullTotemOpensTheMenu",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferFromTotemTest::RunTest(const FString& Parameters)
{
    TotemOfferTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    int32 Opened = 0;
    int32 Closed = 0;
    Scene.Offers->OnOfferOpened.AddLambda([&Opened]() { ++Opened; });
    Scene.Offers->OnOfferClosed.AddLambda([&Closed]() { ++Closed; });

    UWorld* World = Scene.WorldWrapper.GetTestWorld();
    ARewardTotem* Totem = World->SpawnActor<ARewardTotem>();
    ARewardTotem* Second = World->SpawnActor<ARewardTotem>();
    const float SpeedBefore = Scene.Player->GetStats()->GetStat(EGrantMoneyStat::MoveSpeed);

    Totem->AdvanceCharge(Totem->ChargeSeconds * 0.5f);
    TestFalse(TEXT("Half charged: no menu"), Scene.Offers->IsOfferActive());
    Totem->AdvanceCharge(Totem->ChargeSeconds);
    TestTrue(TEXT("Full: the menu opens"), Scene.Offers->IsOfferActive());
    TestEqual(TEXT("and says so once"), Opened, 1);
    TestEqual(TEXT("with three cards"), Scene.Offers->GetOffers().Num(), 3);
    TestFalse(TEXT("and a line of text"), Scene.Offers->GetWhisper().IsEmpty());
    TestTrue(TEXT("The totem is used up"), Totem->GetState() == ERewardTotemState::Spent);
    TestEqual(TEXT("It gives nothing by itself any more"), Scene.Player->GetStats()->GetStat(EGrantMoneyStat::MoveSpeed), SpeedBefore);

    TestEqual(TEXT("A second totem cannot open over it"), Second->Activate(Scene.Player), 0);
    TestTrue(TEXT("and is not wasted"), Second->GetState() == ERewardTotemState::Ready);

    TestFalse(TEXT("There is no fourth card"), Scene.Offers->ChooseOffer(3));
    TestTrue(TEXT("Skip"), Scene.Offers->SkipOffer());
    TestEqual(TEXT("Closed"), Closed, 1);
    TestEqual(TEXT("Skipping gives nothing"), UTemporaryEffectComponent::FindOrAdd(Scene.Player)->GetActiveEffectCount(), 0);
    TestFalse(TEXT("Nothing left to choose, skip or refresh"), Scene.Offers->ChooseOffer(0) || Scene.Offers->SkipOffer() || Scene.Offers->RefreshOffer());

    // The fixed-reward totem still works with the real player.
    Second->bOfferChoice = false;
    TestEqual(TEXT("With the menu switched off it gives its own reward"), Second->Activate(Scene.Player), 1);
    TestFalse(TEXT("without a menu"), Scene.Offers->IsOfferActive());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferPicksAddUpTest,
    "GrantMoney.Rewards.TotemOfferComponent.PicksAddUpIntoOneBuffAndCarryOver",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferPicksAddUpTest::RunTest(const FString& Parameters)
{
    TotemOfferTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // Vitality: max health is the one stat where a dip while swapping buffs would do lasting harm.
    UHealthComponent* Health = Scene.Player->GetHealth();
    const float BaseMax = Health->GetMaxHealth();
    const UTemporaryEffectComponent* Effects = UTemporaryEffectComponent::FindOrAdd(Scene.Player);
    Scene.Offers->SetSettingsOverride(TotemOfferTest::Only(TEXT("Vitality")));
    for (int32 Pick = 1; Pick <= 3; ++Pick)
    {
        TestTrue(TEXT("Opens"), Scene.Offers->BeginOffer());
        TestTrue(TEXT("Picked"), Scene.Offers->ChooseOffer(0));
        TestFalse(TEXT("Closed by the pick"), Scene.Offers->IsOfferActive());
        TestEqual(TEXT("+10 max health each time"), Health->GetMaxHealth(), BaseMax + 10.0f * Pick);
        TestEqual(TEXT("in one buff"), Effects->GetActiveEffectCount(), 1);
        Health->Heal(1000.0f);
        TestEqual(TEXT("Healed to the new maximum"), Health->GetHealth(), BaseMax + 10.0f * Pick);
    }
    TestEqual(TEXT("The total is known"), Scene.Offers->GetTotal(TEXT("Vitality")), 30.0f);
    TestTrue(TEXT("A pick never lowers health"), Scene.Offers->BeginOffer() && Scene.Offers->ChooseOffer(0) && Health->GetHealth() == BaseMax + 30.0f);

    // A limited powerup runs out, and then the totem has nothing to offer.
    Scene.Offers->SetSettingsOverride(TotemOfferTest::Only(TEXT("Frenzy")));
    int32 Picks = 0;
    while (Picks < 20 && Scene.Offers->BeginOffer())
    {
        Scene.Offers->ChooseOffer(0);
        ++Picks;
    }
    TestEqual(TEXT("Six Common Frenzies reach 30%"), Picks, 6);
    TestEqual(TEXT("and stop there"), Scene.Offers->GetTotal(TEXT("Frenzy")), -0.3f, 0.002f);

    // To the next level.
    FPlayerRunSnapshot Snapshot;
    FPlayerRunSnapshotter::Capture(Scene.Player, GetTransientPackage(), Snapshot);
    AGrantMoneyPlayerCharacter* Fresh = Scene.SpawnPlayer(FVector(2000.0, 0.0, 100.0));
    if (!TestNotNull(TEXT("The next level's player"), Fresh) || !TestTrue(TEXT("Applied"), FPlayerRunSnapshotter::Apply(Snapshot, Fresh, 0.0f)))
    {
        return false;
    }
    TestEqual(TEXT("Max health carried"), Fresh->GetHealth()->GetMaxHealth(), BaseMax + 40.0f);
    Fresh->GetTotemOffers()->SetSettingsOverride(TotemOfferTest::Only(TEXT("Frenzy")));
    TestFalse(TEXT("The limit is remembered"), Fresh->GetTotemOffers()->BeginOffer());
    Fresh->GetTotemOffers()->SetSettingsOverride(TotemOfferTest::Only(TEXT("Vitality")));
    TestTrue(TEXT("A pick on the next level adds to the same buff"), Fresh->GetTotemOffers()->BeginOffer() && Fresh->GetTotemOffers()->ChooseOffer(0));
    TestEqual(TEXT("Five Vitalities"), Fresh->GetHealth()->GetMaxHealth(), BaseMax + 50.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferRefreshTest,
    "GrantMoney.Rewards.TotemOfferComponent.RefreshShowsNewCardsAndRunsOut",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferRefreshTest::RunTest(const FString& Parameters)
{
    TotemOfferTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    TestFalse(TEXT("Nothing to refresh without a menu"), Scene.Offers->RefreshOffer());
    TestEqual(TEXT("Three refreshes"), Scene.Offers->GetRefreshesLeft(), 3);
    Scene.Offers->BeginOffer();
    for (int32 Left = 2; Left >= 0; --Left)
    {
        TSet<FName> Before;
        for (const FTotemOffer& Offer : Scene.Offers->GetOffers())
        {
            Before.Add(Offer.Powerup.Id);
        }
        TestTrue(TEXT("Refreshed"), Scene.Offers->RefreshOffer());
        TestEqual(TEXT("One fewer left"), Scene.Offers->GetRefreshesLeft(), Left);
        for (const FTotemOffer& Offer : Scene.Offers->GetOffers())
        {
            TestFalse(TEXT("All new cards"), Before.Contains(Offer.Powerup.Id));
        }
    }
    TestFalse(TEXT("None left"), Scene.Offers->RefreshOffer());
    TestTrue(TEXT("The menu stays open"), Scene.Offers->IsOfferActive());
    Scene.Offers->SkipOffer();
    Scene.Offers->BeginOffer();
    TestEqual(TEXT("The next totem does not give them back"), Scene.Offers->GetRefreshesLeft(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemSettingsPageTest,
    "GrantMoney.Rewards.TotemOfferComponent.ReadsTheProjectSettings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemSettingsPageTest::RunTest(const FString& Parameters)
{
    // Changed and put back in memory only: nothing is saved.
    UTotemProjectSettings* Project = GetMutableDefault<UTotemProjectSettings>();
    const int32 Before = Project->Totems.RefreshesPerRun;
    const UTotemOfferComponent* Offers = NewObject<UTotemOfferComponent>();
    Project->Totems.RefreshesPerRun = 17;
    TestEqual(TEXT("A change on the settings page applies at once"), Offers->GetRefreshesLeft(), 17);
    Project->Totems.RefreshesPerRun = Before;
    TestEqual(TEXT("It is listed under Game"), Project->GetCategoryName(), FName(TEXT("Game")));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
