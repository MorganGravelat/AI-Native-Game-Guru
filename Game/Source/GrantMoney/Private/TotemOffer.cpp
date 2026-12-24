// Fill out your copyright notice in the Description page of Project Settings.

#include "TotemOffer.h"

#include "RunHudFormat.h"

#define LOCTEXT_NAMESPACE "GrantMoneyTotems"

namespace
{
	FTotemPowerup MakePowerup(const TCHAR* Id, const FText& Name, const FText& Description, const TCHAR* IconText,
		EGrantMoneyStat Stat, EGrantMoneyStatModifierOp Op, float Common, float Rare, float Epic, float Legendary, float MaxTotal)
	{
		FTotemPowerup Powerup;
		Powerup.Id = Id;
		Powerup.DisplayName = Name;
		Powerup.Description = Description;
		Powerup.IconText = IconText;
		Powerup.Stat = Stat;
		Powerup.Op = Op;
		Powerup.Common = Common;
		Powerup.Rare = Rare;
		Powerup.Epic = Epic;
		Powerup.Legendary = Legendary;
		Powerup.MaxTotal = MaxTotal;
		return Powerup;
	}
}

float FTotemPowerup::GetMagnitude(ETotemRarity Rarity) const
{
	switch (Rarity)
	{
	case ETotemRarity::Common:    return Common;
	case ETotemRarity::Rare:      return Rare;
	case ETotemRarity::Epic:      return Epic;
	case ETotemRarity::Legendary: return Legendary;
	}
	return 0.0f;
}

float FTotemOfferSettings::GetWeight(ETotemRarity Rarity) const
{
	switch (Rarity)
	{
	case ETotemRarity::Common:    return FMath::Max(0.0f, CommonWeight);
	case ETotemRarity::Rare:      return FMath::Max(0.0f, RareWeight);
	case ETotemRarity::Epic:      return FMath::Max(0.0f, EpicWeight);
	case ETotemRarity::Legendary: return FMath::Max(0.0f, LegendaryWeight);
	}
	return 0.0f;
}

FTotemOfferSettings::FTotemOfferSettings()
{
	constexpr EGrantMoneyStatModifierOp Percent = EGrantMoneyStatModifierOp::Multiplicative;
	constexpr EGrantMoneyStatModifierOp Flat = EGrantMoneyStatModifierOp::Additive;

	Powerups = {
		MakePowerup(TEXT("Might"), LOCTEXT("Might", "Might"), LOCTEXT("MightDesc", "Every attack hits harder."), TEXT("ATK"),
			EGrantMoneyStat::Damage, Percent, 0.08f, 0.12f, 0.18f, 0.30f, 0.0f),
		MakePowerup(TEXT("Frenzy"), LOCTEXT("Frenzy", "Frenzy"), LOCTEXT("FrenzyDesc", "Every attack comes sooner."), TEXT("SPD"),
			EGrantMoneyStat::AttackInterval, Percent, -0.05f, -0.07f, -0.10f, -0.15f, 0.30f),
		MakePowerup(TEXT("Swiftness"), LOCTEXT("Swiftness", "Swiftness"), LOCTEXT("SwiftnessDesc", "You run faster."), TEXT("RUN"),
			EGrantMoneyStat::MoveSpeed, Percent, 0.05f, 0.08f, 0.12f, 0.20f, 0.40f),
		MakePowerup(TEXT("Vitality"), LOCTEXT("Vitality", "Vitality"), LOCTEXT("VitalityDesc", "A bigger health bar."), TEXT("HP"),
			EGrantMoneyStat::MaxHealth, Flat, 10.0f, 20.0f, 35.0f, 60.0f, 0.0f),
		MakePowerup(TEXT("Precision"), LOCTEXT("Precision", "Precision"), LOCTEXT("PrecisionDesc", "More of your hits are critical."), TEXT("CRT"),
			EGrantMoneyStat::CritChance, Flat, 0.04f, 0.06f, 0.10f, 0.15f, 0.40f),
		MakePowerup(TEXT("Ruin"), LOCTEXT("Ruin", "Ruin"), LOCTEXT("RuinDesc", "Critical hits do more damage."), TEXT("CRT+"),
			EGrantMoneyStat::CritMultiplier, Percent, 0.10f, 0.15f, 0.25f, 0.40f, 0.0f),
		MakePowerup(TEXT("Quickfoot"), LOCTEXT("Quickfoot", "Quickfoot"), LOCTEXT("QuickfootDesc", "Your dash recharges sooner."), TEXT("DSH"),
			EGrantMoneyStat::DashCooldown, Percent, -0.06f, -0.09f, -0.13f, -0.20f, 0.30f),

		// Whole-number stats: a Common one would be as good as a Rare one, so they start higher.
		MakePowerup(TEXT("Piercing"), LOCTEXT("Piercing", "Piercing"), LOCTEXT("PiercingDesc", "Each orb passes through more enemies."), TEXT("PRC"),
			EGrantMoneyStat::Penetration, Flat, 0.0f, 1.0f, 2.0f, 3.0f, 6.0f),
		MakePowerup(TEXT("Multishot"), LOCTEXT("Multishot", "Multishot"), LOCTEXT("MultishotDesc", "You fire more orbs at once."), TEXT("ORB"),
			EGrantMoneyStat::ProjectileCount, Flat, 0.0f, 0.0f, 1.0f, 2.0f, 3.0f),
	};

	Whispers = {
		LOCTEXT("Whisper1", "The totem hums. Choose well."),
		LOCTEXT("Whisper2", "Old stone. New tricks."),
		LOCTEXT("Whisper3", "The totem approves of your standing around."),
		LOCTEXT("Whisper4", "It has waited a thousand years. Take your time."),
		LOCTEXT("Whisper5", "Grant approved."),
	};
}

FText FTotemOfferMath::GetRarityName(ETotemRarity Rarity)
{
	switch (Rarity)
	{
	case ETotemRarity::Common:    return LOCTEXT("Common", "Common");
	case ETotemRarity::Rare:      return LOCTEXT("Rare", "Rare");
	case ETotemRarity::Epic:      return LOCTEXT("Epic", "Epic");
	case ETotemRarity::Legendary: return LOCTEXT("Legendary", "Legendary");
	}
	return FText::GetEmpty();
}

FLinearColor FTotemOfferMath::GetRarityColor(ETotemRarity Rarity)
{
	switch (Rarity)
	{
	case ETotemRarity::Common:    return FLinearColor(0.35f, 0.75f, 0.35f);
	case ETotemRarity::Rare:      return FLinearColor(0.15f, 0.45f, 1.0f);
	case ETotemRarity::Epic:      return FLinearColor(0.65f, 0.22f, 1.0f);
	case ETotemRarity::Legendary: return FLinearColor(1.0f, 0.75f, 0.05f);
	}
	return FLinearColor::White;
}

float FTotemOfferMath::GetGain(const FTotemPowerup& Powerup, ETotemRarity Rarity, float CurrentTotal)
{
	const float Magnitude = Powerup.GetMagnitude(Rarity);
	if (Powerup.MaxTotal <= 0.0f)
	{
		return Magnitude;
	}

	// Floats: a total that should be exactly at the limit may be a hair below it.
	const float Room = Powerup.MaxTotal - FMath::Abs(CurrentTotal);
	return Room <= 0.001f ? 0.0f : FMath::Sign(Magnitude) * FMath::Min(FMath::Abs(Magnitude), Room);
}

TArray<FTotemOffer> FTotemOfferMath::RollOffers(const FTotemOfferSettings& Settings, const TMap<FName, float>& Totals, const TSet<FName>& Avoid, const FRandomStream& Stream)
{
	struct FCandidate
	{
		const FTotemPowerup* Powerup = nullptr;
		float CurrentTotal = 0.0f;
		float Gains[RarityCount] = {};
		float TotalWeight = 0.0f;
	};

	TArray<FCandidate> Fresh;
	TArray<FCandidate> Avoided;
	for (const FTotemPowerup& Powerup : Settings.Powerups)
	{
		FCandidate Candidate;
		Candidate.Powerup = &Powerup;
		Candidate.CurrentTotal = Totals.FindRef(Powerup.Id);
		for (int32 Index = 0; Index < RarityCount; ++Index)
		{
			const ETotemRarity Rarity = static_cast<ETotemRarity>(Index);
			Candidate.Gains[Index] = GetGain(Powerup, Rarity, Candidate.CurrentTotal);
			Candidate.TotalWeight += Candidate.Gains[Index] != 0.0f ? Settings.GetWeight(Rarity) : 0.0f;
		}

		if (Candidate.TotalWeight > 0.0f)
		{
			(Avoid.Contains(Powerup.Id) ? Avoided : Fresh).Add(Candidate);
		}
	}

	// Shuffled separately, so an avoided powerup only comes back when there is nothing else left.
	auto Shuffle = [&Stream](TArray<FCandidate>& Items)
	{
		for (int32 Index = Items.Num() - 1; Index > 0; --Index)
		{
			Items.Swap(Index, Stream.RandRange(0, Index));
		}
	};
	Shuffle(Fresh);
	Shuffle(Avoided);
	Fresh.Append(Avoided);

	TArray<FTotemOffer> Offers;
	const int32 Count = FMath::Min(FMath::Max(1, Settings.OffersPerTotem), Fresh.Num());
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		const FCandidate& Candidate = Fresh[Slot];

		// Only the rarities this powerup has, in proportion to their weights.
		float Roll = Stream.FRandRange(0.0f, Candidate.TotalWeight);
		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < RarityCount; ++Index)
		{
			const float Weight = Candidate.Gains[Index] != 0.0f ? Settings.GetWeight(static_cast<ETotemRarity>(Index)) : 0.0f;
			if (Weight <= 0.0f)
			{
				continue;
			}

			Chosen = Index;
			Roll -= Weight;
			if (Roll < 0.0f)
			{
				break;
			}
		}

		FTotemOffer& Offer = Offers.AddDefaulted_GetRef();
		Offer.Powerup = *Candidate.Powerup;
		Offer.Rarity = static_cast<ETotemRarity>(Chosen);
		Offer.Magnitude = Candidate.Gains[Chosen];
		Offer.CurrentTotal = Candidate.CurrentTotal;
	}

	return Offers;
}

FString FTotemOfferMath::FormatGain(const FTotemOffer& Offer)
{
	return FString::Printf(TEXT("%s %s"), *FRunHudFormat::FormatStatMagnitude(Offer.Powerup.Stat, Offer.Powerup.Op, Offer.Magnitude),
		*FRunHudFormat::FormatStatName(Offer.Powerup.Stat));
}

FString FTotemOfferMath::FormatCurrent(const FTotemOffer& Offer)
{
	return Offer.CurrentTotal == 0.0f ? FString()
		: FString::Printf(TEXT("You have %s"), *FRunHudFormat::FormatStatMagnitude(Offer.Powerup.Stat, Offer.Powerup.Op, Offer.CurrentTotal));
}

FText FTotemOfferMath::FormatBuffName(const FTotemPowerup& Powerup, float Total)
{
	return FText::FromString(FString::Printf(TEXT("%s (%s %s)"), *Powerup.DisplayName.ToString(),
		*FRunHudFormat::FormatStatMagnitude(Powerup.Stat, Powerup.Op, Total), *FRunHudFormat::FormatStatName(Powerup.Stat)));
}

#undef LOCTEXT_NAMESPACE
