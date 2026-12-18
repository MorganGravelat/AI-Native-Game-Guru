// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuLogic.h"
#include "Types/SlateEnums.h"
#include "MainMenuWidget.generated.h"

class UBorder;
class UButton;
class UMainMenuWidget;
class USoundBase;
class UTextBlock;
class UVerticalBox;
class UWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMainMenuLevelChosen, const FMainMenuLevelEntry& /*Entry*/);

/**
 * Carries "which level button was this?" for UMainMenuWidget. A button's OnClicked is a dynamic delegate
 * with no parameters, so each level button gets one of these to remember its row.
 */
UCLASS(Transient, NotBlueprintable, HideDropdown)
class GRANTMONEY_API UMainMenuLevelButtonRelay : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void HandleClicked();

	TWeakObjectPtr<UMainMenuWidget> Menu;
	int32 LevelIndex = INDEX_NONE;
};

/**
 * The main menu (SCRUM-X6): the demo's entry point. Built entirely in C++ from basic panels, buttons and
 * text, the same way as UGameplayHudWidget, so it needs no widget Blueprint.
 *
 * It shows the game's title, Play (the three-level campaign from its first level), Level Select (a list
 * built from the level definitions: the campaign's levels, then the levels outside it marked
 * experimental), Quit, a controls hint and a version line. The map is loaded and alive behind it; the
 * backdrop only dims it.
 *
 * The widget decides nothing about the run. It reports what was chosen through OnLevelChosen and
 * OnQuitChosen; AMapCameraPlayerController shows it, owns the cursor and the input mode, and passes the
 * choice to AGrantMoneyGameMode, which holds the run back until then.
 *
 * Mouse, keyboard and gamepad all work: the buttons are ordinary focusable buttons (arrow keys / D-pad
 * move, Enter / Space / gamepad A press), the hovered or focused button is highlighted, and Escape /
 * Backspace / gamepad B leave the level list.
 */
UCLASS()
class GRANTMONEY_API UMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMainMenuWidget(const FObjectInitializer& ObjectInitializer);

	// Fired with the level to play: by Play (the campaign's first level) and by a level button.
	FOnMainMenuLevelChosen OnLevelChosen;

	// Fired by Quit.
	FSimpleMulticastDelegate OnQuitChosen;

	// The level list. Rebuilds the level buttons. See FMainMenuLogic::BuildLevelEntries.
	void SetLevelEntries(const TArray<FMainMenuLevelEntry>& InEntries);
	const TArray<FMainMenuLevelEntry>& GetLevelEntries() const { return LevelEntries; }

	// The controls line at the bottom. See FMainMenuLogic::FormatControlsHint.
	void SetControlsHint(const FString& Hint);

	// What the buttons do. Public so tests, and anything else that drives the menu, can call them.
	void ChoosePlay();
	void ChooseLevel(int32 Index);
	void ChooseQuit();
	void ShowLevelSelect();
	void ShowRootPanel();

	bool IsLevelSelectOpen() const { return bLevelSelectOpen; }

	// The button keyboard and gamepad focus should start on: Play, or the first level while the list is open.
	UButton* GetDefaultButton() const;

	// Gives keyboard focus to GetDefaultButton. Does nothing before the widget has been drawn once.
	void FocusDefaultButton();

	// What the menu currently says; the layout is checked by eye, these let tests check the content.
	FString GetTitleString() const;
	FString GetControlsHintString() const;
	FString GetVersionString() const;
	int32 GetLevelButtonCount() const { return LevelButtons.Num(); }
	FString GetLevelButtonLabel(int32 Index) const;
	UButton* GetPlayButton() const { return PlayButton; }
	UButton* GetLevelSelectButton() const { return LevelSelectButton; }
	UButton* GetQuitButton() const { return QuitButton; }
	UButton* GetBackButton() const { return BackButton; }
	UButton* GetLevelButton(int32 Index) const { return LevelButtons.IsValidIndex(Index) ? LevelButtons[Index] : nullptr; }

	// The game's name, at the top.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Main Menu")
	FText TitleText;

	// One line under the title. Empty hides it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Main Menu")
	FText SubtitleText;

	// Bottom right, small.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Main Menu")
	FText VersionText;

	// How dark the map behind the menu is made: the colour and opacity of the full-screen backdrop.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Main Menu")
	FLinearColor BackdropColor = FLinearColor(0.0f, 0.0f, 0.02f, 0.45f);

	// Played when any menu button is pressed. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TSoftObjectPtr<USoundBase> ClickSound;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	// Creates the widget tree once. Called from every entry point so it exists however the widget was made.
	void EnsureLayout();

	UTextBlock* MakeText(int32 Size, const FLinearColor& Color, bool bBold, ETextJustify::Type Justification);
	UButton* MakeButton(const FString& Label, int32 FontSize);
	void RebuildLevelButtons();

	// The buttons of the panel that is showing.
	TArray<UButton*> GetActiveButtons() const;

	// True when taking keyboard focus would not steal it from something else (the console, another window).
	bool CanTakeFocus() const;

	// Highlights the hovered / focused button and keeps keyboard focus on the menu.
	void UpdateFocusAndHighlight();

	UFUNCTION()
	void HandlePlayClicked();

	UFUNCTION()
	void HandleLevelSelectClicked();

	UFUNCTION()
	void HandleBackClicked();

	UFUNCTION()
	void HandleQuitClicked();

	bool bLayoutBuilt = false;
	bool bLevelSelectOpen = false;

	TArray<FMainMenuLevelEntry> LevelEntries;
	FString ControlsHint;

	// The button the mouse was over last tick, so hovering moves focus once and the arrow keys still work
	// while the mouse rests on a button.
	TWeakObjectPtr<UButton> LastHovered;

	// Widgets (owned by the widget tree; held here only to update them).
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Backdrop;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ControlsLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> VersionLabel;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RootPanel;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> LevelPanel;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> LevelBox;
	UPROPERTY(Transient)
	TObjectPtr<UButton> PlayButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> LevelSelectButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> QuitButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> BackButton;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> LevelButtons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMainMenuLevelButtonRelay>> LevelRelays;
};

/**
 * One line of text at the bottom of the screen, above the pause menu and the result screen: the key that
 * goes back to the main menu (SCRUM-X6). Those two screens are widget Blueprints with fixed buttons, so
 * the hint is a separate C++ widget instead of a change to them. It ignores the mouse and never takes focus.
 */
UCLASS()
class GRANTMONEY_API UMainMenuHintWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetHint(const FString& Hint);
	FString GetHintString() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void EnsureLayout();

	bool bLayoutBuilt = false;
	FString HintString;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintLabel;
};
