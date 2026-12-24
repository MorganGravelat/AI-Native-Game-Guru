// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TotemOffer.h"
#include "TotemOfferComponent.generated.h"

class UStatModifierEffect;

/**
 * The player's side of a charged totem: rolls the cards, applies the one picked, and counts the run's
 * refreshes. ARewardTotem calls BeginOffer; the player character shows UTotemOfferWidget while an offer is
 * active, which pauses the game the same way the level-up choice does.
 *
 * Each powerup is one permanent UStatModifierEffect holding everything picked of it so far, so the HUD's
 * buff list shows one line per powerup with its total, and FPlayerRunSnapshot carries it to the next level
 * like any other permanent buff.
 */
UCLASS(ClassGroup = (Progression), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UTotemOfferComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTotemOfferComponent();

	// Rolls cards and opens an offer. False if one is already open or nothing is left to offer.
	bool BeginOffer();

	// Applies card Index and closes the offer. False (and nothing changes) if it cannot.
	bool ChooseOffer(int32 Index);

	// Swaps the cards for new ones and uses up a refresh. False if none are left.
	bool RefreshOffer();

	// Closes the offer without taking anything.
	bool SkipOffer();

	bool IsOfferActive() const { return bOfferActive; }
	const TArray<FTotemOffer>& GetOffers() const { return Offers; }
	const FText& GetWhisper() const { return Whisper; }

	int32 GetRefreshesLeft() const;

	// Refreshes used this run; carried between levels by FPlayerRunSnapshot.
	int32 GetRefreshesUsed() const { return RefreshesUsed; }
	void SetRefreshesUsed(int32 Used) { RefreshesUsed = FMath::Max(0, Used); }

	// Everything the owner has picked of the powerup Id, added up.
	float GetTotal(FName Id) const;

	// Project Settings > Game > Totem Powerups, unless overridden (tests).
	const FTotemOfferSettings& GetSettings() const;
	void SetSettingsOverride(const FTotemOfferSettings& Settings) { SettingsOverride = Settings; }
	void SetRandomSeed(int32 Seed) { RandomStream.Initialize(Seed); }

	// An offer opened.
	FSimpleMulticastDelegate OnOfferOpened;

	// The offer was answered or skipped; the game may go on.
	FSimpleMulticastDelegate OnOfferClosed;

protected:
	virtual void BeginPlay() override;

private:
	void RollCards(const TSet<FName>& Avoid);
	void CloseOffer();
	UStatModifierEffect* FindBuff(FName Id) const;

	TArray<FTotemOffer> Offers;
	FText Whisper;
	TOptional<FTotemOfferSettings> SettingsOverride;
	FRandomStream RandomStream;
	int32 RefreshesUsed = 0;
	bool bOfferActive = false;
};
