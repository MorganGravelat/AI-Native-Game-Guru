// Fill out your copyright notice in the Description page of Project Settings.

#include "TotemOfferComponent.h"

#include "GameFramework/Actor.h"
#include "TemporaryEffect.h"
#include "TemporaryEffectComponent.h"
#include "TotemProjectSettings.h"

namespace
{
	FName MakeStackKey(FName Id)
	{
		return FName(*FString::Printf(TEXT("Totem.%s"), *Id.ToString()));
	}
}

UTotemOfferComponent::UTotemOfferComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UTotemOfferComponent::BeginPlay()
{
	Super::BeginPlay();
	RandomStream.GenerateNewSeed();
}

const FTotemOfferSettings& UTotemOfferComponent::GetSettings() const
{
	return SettingsOverride.IsSet() ? SettingsOverride.GetValue() : GetDefault<UTotemProjectSettings>()->Totems;
}

UStatModifierEffect* UTotemOfferComponent::FindBuff(FName Id) const
{
	const UTemporaryEffectComponent* Effects = GetOwner() ? GetOwner()->FindComponentByClass<UTemporaryEffectComponent>() : nullptr;
	if (Effects)
	{
		const FName Key = MakeStackKey(Id);
		for (const FActiveTemporaryEffect& Active : Effects->GetActiveEffects())
		{
			if (Active.Effect && Active.Effect->bPermanent && Active.Effect->StackKey == Key)
			{
				return Cast<UStatModifierEffect>(Active.Effect);
			}
		}
	}
	return nullptr;
}

float UTotemOfferComponent::GetTotal(FName Id) const
{
	const UStatModifierEffect* Buff = FindBuff(Id);
	return Buff ? Buff->Magnitude : 0.0f;
}

int32 UTotemOfferComponent::GetRefreshesLeft() const
{
	return FMath::Max(0, GetSettings().RefreshesPerRun - RefreshesUsed);
}

void UTotemOfferComponent::RollCards(const TSet<FName>& Avoid)
{
	const FTotemOfferSettings& Settings = GetSettings();
	TMap<FName, float> Totals;
	for (const FTotemPowerup& Powerup : Settings.Powerups)
	{
		Totals.Add(Powerup.Id, GetTotal(Powerup.Id));
	}

	Offers = FTotemOfferMath::RollOffers(Settings, Totals, Avoid, RandomStream);
}

bool UTotemOfferComponent::BeginOffer()
{
	if (bOfferActive)
	{
		return false;
	}

	RollCards({});
	if (Offers.IsEmpty())
	{
		return false;
	}

	const TArray<FText>& Whispers = GetSettings().Whispers;
	Whisper = Whispers.IsEmpty() ? FText::GetEmpty() : Whispers[RandomStream.RandRange(0, Whispers.Num() - 1)];
	bOfferActive = true;
	OnOfferOpened.Broadcast();
	return true;
}

bool UTotemOfferComponent::RefreshOffer()
{
	if (!bOfferActive || GetRefreshesLeft() <= 0)
	{
		return false;
	}

	TSet<FName> Shown;
	for (const FTotemOffer& Offer : Offers)
	{
		Shown.Add(Offer.Powerup.Id);
	}

	++RefreshesUsed;
	RollCards(Shown);
	return true;
}

bool UTotemOfferComponent::SkipOffer()
{
	if (!bOfferActive)
	{
		return false;
	}

	CloseOffer();
	return true;
}

bool UTotemOfferComponent::ChooseOffer(int32 Index)
{
	UTemporaryEffectComponent* Effects = UTemporaryEffectComponent::FindOrAdd(GetOwner());
	if (!bOfferActive || !Offers.IsValidIndex(Index) || !Effects)
	{
		return false;
	}

	const FTotemOffer& Offer = Offers[Index];
	UStatModifierEffect* Old = FindBuff(Offer.Powerup.Id);

	UStatModifierEffect* Template = NewObject<UStatModifierEffect>(this);
	Template->Stat = Offer.Powerup.Stat;
	Template->ModifierOp = Offer.Powerup.Op;
	Template->Magnitude = (Old ? Old->Magnitude : 0.0f) + Offer.Magnitude;
	Template->bPermanent = true;
	Template->bShowAura = false;
	Template->DisplayName = FTotemOfferMath::FormatBuffName(Offer.Powerup, Template->Magnitude);

	// The new total goes on before the old one comes off: the other way round, max health would dip and
	// take current health down with it. It gets its stack key last, or the old one would block it.
	UTemporaryEffect* Applied = Effects->ApplyEffect(Template);
	if (!Applied)
	{
		return false;
	}

	Effects->RemoveEffect(Old);
	Applied->StackKey = MakeStackKey(Offer.Powerup.Id);

	CloseOffer();
	return true;
}

void UTotemOfferComponent::CloseOffer()
{
	bOfferActive = false;
	Offers.Reset();
	OnOfferClosed.Broadcast();
}
