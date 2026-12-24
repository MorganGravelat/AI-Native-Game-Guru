// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GrantMoneyStatTypes.h"
#include "UObject/SoftObjectPtr.h"
#include "TotemOffer.generated.h"

class UTexture2D;

/** How good a totem powerup is. Rarer ones are stronger and roll less often. */
UENUM(BlueprintType)
enum class ETotemRarity : uint8
{
	Common,
	Rare,
	Epic,
	Legendary,
};

/**
 * One powerup a totem can offer: a permanent change to one stat, with a strength for each rarity.
 * A strength of 0 means the powerup never appears at that rarity.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FTotemPowerup
{
	GENERATED_BODY()

	// Must be unique. Picks of the same Id add up into one buff.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	FText DisplayName;

	// One short sentence under the number.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	FText Description;

	// Shown in the icon square until Icon is set.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	FString IconText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	EGrantMoneyStat Stat = EGrantMoneyStat::Damage;

	// Additive = flat amount. Multiplicative = fraction of the stat (0.1 = +10%).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	EGrantMoneyStatModifierOp Op = EGrantMoneyStatModifierOp::Multiplicative;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	float Common = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	float Rare = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	float Epic = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup")
	float Legendary = 0.0f;

	// The most this powerup can add up to in one run, ignoring its sign. Once reached it is no longer
	// offered. 0 = no limit. Keep one on stats where lower is better, so they can never reach zero.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerup", meta = (ClampMin = "0.0"))
	float MaxTotal = 0.0f;

	float GetMagnitude(ETotemRarity Rarity) const;
};

/** Everything tunable about totem offers. Edited under Project Settings > Game > Totem Powerups. */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FTotemOfferSettings
{
	GENERATED_BODY()

	FTotemOfferSettings();

	// Cards per totem.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem Offers", meta = (ClampMin = "1", ClampMax = "4"))
	int32 OffersPerTotem = 3;

	// Times per run the player may swap the cards for new ones.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem Offers", meta = (ClampMin = "0"))
	int32 RefreshesPerRun = 3;

	// How often each rarity comes up, relative to the others.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rarity", meta = (ClampMin = "0.0"))
	float CommonWeight = 55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rarity", meta = (ClampMin = "0.0"))
	float RareWeight = 28.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rarity", meta = (ClampMin = "0.0"))
	float EpicWeight = 13.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rarity", meta = (ClampMin = "0.0"))
	float LegendaryWeight = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Powerups", meta = (TitleProperty = "DisplayName"))
	TArray<FTotemPowerup> Powerups;

	// One is picked at random for the line above the cards.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Text")
	TArray<FText> Whispers;

	float GetWeight(ETotemRarity Rarity) const;
};

/** One card: a powerup at a rolled rarity. */
struct GRANTMONEY_API FTotemOffer
{
	FTotemPowerup Powerup;
	ETotemRarity Rarity = ETotemRarity::Common;

	// What picking it adds: the rarity's strength, cut to what is left below MaxTotal.
	float Magnitude = 0.0f;

	// What the player already has from this powerup.
	float CurrentTotal = 0.0f;
};

/** The rules of a totem offer, without a world. */
struct GRANTMONEY_API FTotemOfferMath
{
	static constexpr int32 RarityCount = 4;

	static FText GetRarityName(ETotemRarity Rarity);
	static FLinearColor GetRarityColor(ETotemRarity Rarity);

	// What picking Powerup at Rarity would add on top of CurrentTotal. 0 = it cannot be offered.
	static float GetGain(const FTotemPowerup& Powerup, ETotemRarity Rarity, float CurrentTotal);

	// Rolls up to Settings.OffersPerTotem cards, each a different powerup. Totals holds what the player
	// already has, by powerup Id. Powerups in Avoid are left out as long as enough others remain (a
	// refresh should show new cards).
	static TArray<FTotemOffer> RollOffers(const FTotemOfferSettings& Settings, const TMap<FName, float>& Totals, const TSet<FName>& Avoid, const FRandomStream& Stream);

	// "+12% Damage"
	static FString FormatGain(const FTotemOffer& Offer);

	// "You have +8%", or empty when the player has none yet.
	static FString FormatCurrent(const FTotemOffer& Offer);

	// "Might (+20% Damage)": the buff list's line for everything picked so far.
	static FText FormatBuffName(const FTotemPowerup& Powerup, float Total);
};
