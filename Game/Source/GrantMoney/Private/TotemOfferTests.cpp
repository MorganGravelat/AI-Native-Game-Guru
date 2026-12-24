#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TotemOffer.h"

// What a totem offers (SCRUM-X10): different cards, rarities by weight, and limits that cannot be passed.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferDefaultsTest,
    "GrantMoney.Rewards.TotemOffer.DefaultPowerupsAreComplete",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferDefaultsTest::RunTest(const FString& Parameters)
{
    const FTotemOfferSettings Settings;
    TestEqual(TEXT("Three cards"), Settings.OffersPerTotem, 3);

    TSet<FName> Ids;
    for (const FTotemPowerup& Powerup : Settings.Powerups)
    {
        const FString Name = Powerup.Id.ToString();
        Ids.Add(Powerup.Id);
        TestFalse(*(Name + TEXT(" has a name")), Powerup.DisplayName.IsEmpty());
        TestFalse(*(Name + TEXT(" has a description")), Powerup.Description.IsEmpty());
        TestFalse(*(Name + TEXT(" has something in its icon square")), Powerup.IconText.IsEmpty());

        // Stronger with every rarity, and always in the same direction.
        TestTrue(*(Name + TEXT(" has a Legendary")), Powerup.Legendary != 0.0f);
        TestTrue(*(Name + TEXT(" gets stronger with rarity")), FMath::Abs(Powerup.Common) <= FMath::Abs(Powerup.Rare)
            && FMath::Abs(Powerup.Rare) <= FMath::Abs(Powerup.Epic) && FMath::Abs(Powerup.Epic) < FMath::Abs(Powerup.Legendary));

        // Lower is better here, so without a limit enough picks would reach zero.
        if (Powerup.Legendary < 0.0f)
        {
            TestTrue(*(Name + TEXT(" has a safe limit")), Powerup.MaxTotal > 0.0f && Powerup.MaxTotal < 0.5f);
        }
    }
    TestEqual(TEXT("Every Id is different"), Ids.Num(), Settings.Powerups.Num());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferRollTest,
    "GrantMoney.Rewards.TotemOffer.RollsDifferentCardsByWeight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferRollTest::RunTest(const FString& Parameters)
{
    const FTotemOfferSettings Settings;
    const FRandomStream Stream(2026);
    int32 Counts[FTotemOfferMath::RarityCount] = {};
    bool bAllGood = true;
    for (int32 Roll = 0; Roll < 2000; ++Roll)
    {
        const TArray<FTotemOffer> Offers = FTotemOfferMath::RollOffers(Settings, {}, {}, Stream);
        TSet<FName> Ids;
        for (const FTotemOffer& Offer : Offers)
        {
            Ids.Add(Offer.Powerup.Id);
            ++Counts[static_cast<int32>(Offer.Rarity)];
            bAllGood &= Offer.Magnitude != 0.0f && Offer.Magnitude == Offer.Powerup.GetMagnitude(Offer.Rarity);
        }
        bAllGood &= Offers.Num() == 3 && Ids.Num() == 3;
    }
    TestTrue(TEXT("Always three different powerups at a strength they have"), bAllGood);
    TestTrue(TEXT("Common is the most common, Legendary the rarest"), Counts[0] > Counts[1] && Counts[1] > Counts[2] && Counts[2] > Counts[3]);
    TestTrue(TEXT("But it does come up"), Counts[3] > 0);

    const FRandomStream A(5);
    const FRandomStream B(5);
    TestEqual(TEXT("Same seed, same first card"), FTotemOfferMath::RollOffers(Settings, {}, {}, A)[0].Powerup.Id, FTotemOfferMath::RollOffers(Settings, {}, {}, B)[0].Powerup.Id);

    // A rarity with no weight never comes up, and a powerup that has only that one is not offered.
    FTotemOfferSettings OnlyCommon;
    OnlyCommon.RareWeight = OnlyCommon.EpicWeight = OnlyCommon.LegendaryWeight = 0.0f;
    OnlyCommon.OffersPerTotem = 99;
    for (const FTotemOffer& Offer : FTotemOfferMath::RollOffers(OnlyCommon, {}, {}, Stream))
    {
        TestTrue(TEXT("Only Common"), Offer.Rarity == ETotemRarity::Common);
        TestTrue(TEXT("Multishot has no Common"), Offer.Powerup.Id != TEXT("Multishot"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferLimitsTest,
    "GrantMoney.Rewards.TotemOffer.StopsAtTheLimitAndAvoidsShownCards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferLimitsTest::RunTest(const FString& Parameters)
{
    FTotemPowerup Frenzy;
    Frenzy.Id = TEXT("Frenzy");
    Frenzy.Common = -0.1f;
    Frenzy.Legendary = -0.2f;
    Frenzy.MaxTotal = 0.3f;
    TestEqual(TEXT("Full strength with room to spare"), FTotemOfferMath::GetGain(Frenzy, ETotemRarity::Legendary, 0.0f), -0.2f);
    TestEqual(TEXT("Cut to what is left"), FTotemOfferMath::GetGain(Frenzy, ETotemRarity::Legendary, -0.25f), -0.05f, 1.e-4f);
    TestEqual(TEXT("Nothing at the limit"), FTotemOfferMath::GetGain(Frenzy, ETotemRarity::Common, -0.1f - 0.1f - 0.1f), 0.0f);
    TestEqual(TEXT("Not offered at a rarity it lacks"), FTotemOfferMath::GetGain(Frenzy, ETotemRarity::Epic, 0.0f), 0.0f);

    FTotemOfferSettings Settings;
    const FRandomStream Stream(3);
    const TMap<FName, float> Full = { { TEXT("Frenzy"), -0.3f } };
    const TSet<FName> Shown = { TEXT("Might"), TEXT("Vitality"), TEXT("Ruin") };
    for (int32 Roll = 0; Roll < 200; ++Roll)
    {
        for (const FTotemOffer& Offer : FTotemOfferMath::RollOffers(Settings, Full, Shown, Stream))
        {
            if (Offer.Powerup.Id == TEXT("Frenzy") || Shown.Contains(Offer.Powerup.Id))
            {
                AddError(FString::Printf(TEXT("%s should not have been offered"), *Offer.Powerup.Id.ToString()));
                return false;
            }
        }
    }

    // With only three powerups in all, a refresh has to show them again rather than come up short.
    Settings.Powerups.RemoveAll([&Shown](const FTotemPowerup& Powerup) { return !Shown.Contains(Powerup.Id); });
    TestEqual(TEXT("Still three cards"), FTotemOfferMath::RollOffers(Settings, {}, Shown, Stream).Num(), 3);

    Settings.Powerups.Reset();
    TestEqual(TEXT("Nothing to offer"), FTotemOfferMath::RollOffers(Settings, {}, {}, Stream).Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemOfferTextTest,
    "GrantMoney.Rewards.TotemOffer.CardsSayWhatTheyGive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemOfferTextTest::RunTest(const FString& Parameters)
{
    FTotemOffer Offer;
    Offer.Powerup.DisplayName = FText::FromString(TEXT("Frenzy"));
    Offer.Powerup.Stat = EGrantMoneyStat::AttackInterval;
    Offer.Magnitude = -0.1f;
    TestEqual(TEXT("A shorter interval reads as more speed"), FTotemOfferMath::FormatGain(Offer), FString(TEXT("+10% Attack Speed")));
    TestTrue(TEXT("Nothing owned yet, nothing said"), FTotemOfferMath::FormatCurrent(Offer).IsEmpty());
    Offer.CurrentTotal = -0.05f;
    TestEqual(TEXT("What the player has"), FTotemOfferMath::FormatCurrent(Offer), FString(TEXT("You have +5%")));
    TestEqual(TEXT("The buff list's line"), FTotemOfferMath::FormatBuffName(Offer.Powerup, -0.15f).ToString(), FString(TEXT("Frenzy (+15% Attack Speed)")));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
