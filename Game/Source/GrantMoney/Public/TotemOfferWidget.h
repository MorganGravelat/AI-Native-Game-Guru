// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TotemOfferWidget.generated.h"

class UBorder;
class UButton;
class USoundBase;
class UTextBlock;
class UTotemOfferComponent;
class UTotemOfferWidget;
class UVerticalBox;
struct FTotemOffer;

/** Remembers which card a button belongs to: a button's OnClicked has no parameters. */
UCLASS(Transient, NotBlueprintable, HideDropdown)
class GRANTMONEY_API UTotemOfferCardRelay : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void HandleClicked();

	TWeakObjectPtr<UTotemOfferWidget> Menu;
	int32 CardIndex = INDEX_NONE;
};

/**
 * The menu a fully charged totem opens: a title, a line of text, one card per offered powerup in its
 * rarity's colour, and Skip and Refresh. Built in C++ like UMainMenuWidget, so it needs no widget Blueprint.
 *
 * It reads and answers UTotemOfferComponent and decides nothing itself; AMapCameraPlayerController shows
 * it and owns the pause and the input mode.
 *
 * Mouse, keyboard (arrows and Enter, or 1 to 4, R and Backspace) and gamepad (D-pad and A, X, B). No button
 * has focus when it opens: the player may be in the middle of a jump, and Space would pick a card.
 */
UCLASS()
class GRANTMONEY_API UTotemOfferWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UTotemOfferWidget(const FObjectInitializer& ObjectInitializer);

	// Shows InOffers' current cards. Call it every time the menu opens.
	void SetOfferComponent(UTotemOfferComponent* InOffers);

	void ChooseCard(int32 Index);
	void ChooseRefresh();
	void ChooseSkip();

	int32 GetCardCount() const { return Cards.Num(); }
	UButton* GetCardButton(int32 Index) const { return Cards.IsValidIndex(Index) ? Cards[Index] : nullptr; }

	// Everything written on a card, one line each.
	FString GetCardText(int32 Index) const { return CardTexts.IsValidIndex(Index) ? CardTexts[Index] : FString(); }
	UButton* GetSkipButton() const { return SkipButton; }
	UButton* GetRefreshButton() const { return RefreshButton; }
	FString GetRefreshLabel() const;

	// Played when a button is pressed. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TSoftObjectPtr<USoundBase> ClickSound;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void EnsureLayout();
	void RebuildCards();
	void AddCard(int32 Index, const FTotemOffer& Offer);
	UTextBlock* MakeText(const FString& String, int32 Size, const FLinearColor& Color, bool bBold);
	UBorder* MakePanel(const FLinearColor& Color, const FMargin& InnerPadding, UWidget* Content);
	UButton* MakeButton(const FMargin& InnerPadding, UWidget* Content);

	// Lights up the card or button under the mouse or with focus.
	void UpdateHighlight();

	UFUNCTION()
	void HandleSkipClicked();

	UFUNCTION()
	void HandleRefreshClicked();

	bool bLayoutBuilt = false;
	TWeakObjectPtr<UTotemOfferComponent> OfferSource;
	TArray<FLinearColor> CardColors;
	TArray<FString> CardTexts;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WhisperLabel;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> CardBox;
	UPROPERTY(Transient)
	TObjectPtr<UButton> SkipButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> RefreshButton;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RefreshLabel;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> Cards;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> CardFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTotemOfferCardRelay>> CardRelays;
};
