// Fill out your copyright notice in the Description page of Project Settings.

// The menu's layout and colours are checked by eye in the Editor. What it contains and what its buttons
// report is tested in MainMenuWidgetTests.cpp; the rules behind it in MainMenuLogicTests.cpp.

#include "MainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GrantMoneyAudio.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SViewport.h"

namespace
{
	// The HUD's palette (GameplayHudWidget.cpp), so the menu and the HUD read as one game.
	const FLinearColor MenuPanelColor(0.02f, 0.02f, 0.05f, 0.78f);
	const FLinearColor MenuLabelGrey(0.72f, 0.74f, 0.80f, 1.0f);
	const FLinearColor MenuGold(1.0f, 0.82f, 0.25f, 1.0f);

	const FLinearColor MenuButtonColor(0.04f, 0.04f, 0.08f, 0.88f);
	const FLinearColor MenuButtonHighlightColor(1.0f, 0.72f, 0.12f, 0.96f);
	const FLinearColor MenuButtonPressedColor(0.85f, 0.55f, 0.05f, 1.0f);
	const FLinearColor MenuButtonTextColor(1.0f, 1.0f, 1.0f, 1.0f);
	const FLinearColor MenuButtonHighlightTextColor(0.05f, 0.04f, 0.02f, 1.0f);

	constexpr float MenuButtonColumnWidth = 460.0f;

	UTextBlock* MenuLabelOf(const UButton* Button)
	{
		return Button ? Cast<UTextBlock>(Button->GetChildAt(0)) : nullptr;
	}
}

void UMainMenuLevelButtonRelay::HandleClicked()
{
	if (UMainMenuWidget* Target = Menu.Get())
	{
		Target->ChooseLevel(LevelIndex);
	}
}

UMainMenuWidget::UMainMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	TitleText = FText::FromString(TEXT("Grant Money"));
	SubtitleText = FText::FromString(TEXT("Survive. Level up. Take the portal."));
	VersionText = FText::FromString(TEXT("Demo build  -  Module 4"));
	ClickSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/UI/ButtonPress.ButtonPress"));
}

// ---------------------------------------------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------------------------------------------

void UMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EnsureLayout();
}

TSharedRef<SWidget> UMainMenuWidget::RebuildWidget()
{
	EnsureLayout();
	return Super::RebuildWidget();
}

UTextBlock* UMainMenuWidget::MakeText(int32 Size, const FLinearColor& Color, bool bBold, ETextJustify::Type Justification)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
	Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.95f));
	Text->SetJustification(Justification);
	return Text;
}

UButton* UMainMenuWidget::MakeButton(const FString& Label, int32 FontSize)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	// One flat brush for every state: the colour is driven from UpdateFocusAndHighlight, so a button
	// focused with the keyboard or a gamepad looks exactly like one under the mouse.
	FButtonStyle Style = Button->GetStyle();
	const FSlateColorBrush Flat(FLinearColor::White);
	Style.SetNormal(Flat);
	Style.SetHovered(Flat);
	Style.SetPressed(Flat);
	Style.SetDisabled(Flat);
	Style.SetNormalPadding(FMargin(28.0f, 12.0f));
	Style.SetPressedPadding(FMargin(28.0f, 13.0f, 28.0f, 11.0f));
	Button->SetStyle(Style);
	Button->SetBackgroundColor(MenuButtonColor);

	UTextBlock* Text = MakeText(FontSize, MenuButtonTextColor, true, ETextJustify::Center);
	Text->SetText(FText::FromString(Label));
	Button->AddChild(Text);
	return Button;
}

void UMainMenuWidget::EnsureLayout()
{
	if (bLayoutBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}

	bLayoutBuilt = true;

	// The menu owns the whole screen while it is up: clicks anywhere on it stop here (NativeOnMouseButtonDown).
	SetVisibility(ESlateVisibility::Visible);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	auto AddTo = [](UVerticalBox* Box, UWidget* Widget, EHorizontalAlignment HAlign, float TopPadding)
	{
		UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Widget);
		BoxSlot->SetHorizontalAlignment(HAlign);
		BoxSlot->SetPadding(FMargin(0.0f, TopPadding, 0.0f, 0.0f));
	};

	auto Place = [Root](UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position)
	{
		UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
		CanvasSlot->SetAnchors(Anchors);
		CanvasSlot->SetAlignment(Alignment);
		CanvasSlot->SetPosition(Position);
		CanvasSlot->SetAutoSize(true);
	};

	// The whole screen, dimmed: the level stays visible behind the menu.
	Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Backdrop->SetBrush(FSlateColorBrush(FLinearColor::White));
	Backdrop->SetBrushColor(BackdropColor);
	UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(Backdrop);
	BackdropSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	BackdropSlot->SetOffsets(FMargin(0.0f));

	// Centre: title, then one of the two button panels.
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	TitleLabel = MakeText(84, MenuGold, true, ETextJustify::Center);
	TitleLabel->SetText(TitleText);
	AddTo(Column, TitleLabel, HAlign_Center, 0.0f);

	SubtitleLabel = MakeText(20, MenuLabelGrey, false, ETextJustify::Center);
	SubtitleLabel->SetText(SubtitleText);
	SubtitleLabel->SetVisibility(SubtitleText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	AddTo(Column, SubtitleLabel, HAlign_Center, 2.0f);

	USizeBox* ButtonColumn = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ButtonColumn->SetWidthOverride(MenuButtonColumnWidth);
	UVerticalBox* Panels = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ButtonColumn->AddChild(Panels);
	AddTo(Column, ButtonColumn, HAlign_Center, 36.0f);

	// Panel 1: Play, Level Select, Quit.
	RootPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	PlayButton = MakeButton(TEXT("Play"), 30);
	PlayButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandlePlayClicked);
	AddTo(RootPanel, PlayButton, HAlign_Fill, 0.0f);
	LevelSelectButton = MakeButton(TEXT("Level Select"), 24);
	LevelSelectButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleLevelSelectClicked);
	AddTo(RootPanel, LevelSelectButton, HAlign_Fill, 12.0f);
	QuitButton = MakeButton(TEXT("Quit"), 24);
	QuitButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	AddTo(RootPanel, QuitButton, HAlign_Fill, 12.0f);
	AddTo(Panels, RootPanel, HAlign_Fill, 0.0f);

	// Panel 2: the level list and Back. Hidden until Level Select is pressed.
	LevelPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* LevelTitle = MakeText(16, MenuLabelGrey, true, ETextJustify::Center);
	LevelTitle->SetText(FText::FromString(TEXT("SELECT A LEVEL")));
	AddTo(LevelPanel, LevelTitle, HAlign_Center, 0.0f);
	LevelBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	AddTo(LevelPanel, LevelBox, HAlign_Fill, 4.0f);
	BackButton = MakeButton(TEXT("Back"), 20);
	BackButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleBackClicked);
	AddTo(LevelPanel, BackButton, HAlign_Fill, 20.0f);
	LevelPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddTo(Panels, LevelPanel, HAlign_Fill, 0.0f);

	Place(Column, FAnchors(0.5f, 0.45f), FVector2D(0.5f, 0.5f), FVector2D(0.0f, 0.0f));

	// Bottom centre: the controls.
	ControlsLabel = MakeText(16, MenuLabelGrey, false, ETextJustify::Center);
	ControlsLabel->SetText(FText::FromString(ControlsHint));
	UBorder* ControlsPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ControlsPanel->SetBrush(FSlateColorBrush(FLinearColor::White));
	ControlsPanel->SetBrushColor(MenuPanelColor);
	ControlsPanel->SetPadding(FMargin(18.0f, 8.0f));
	ControlsPanel->SetContent(ControlsLabel);
	ControlsPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(ControlsPanel, FAnchors(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FVector2D(0.0f, -32.0f));

	// Bottom right: the version line.
	VersionLabel = MakeText(13, MenuLabelGrey, false, ETextJustify::Right);
	VersionLabel->SetText(VersionText);
	VersionLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(VersionLabel, FAnchors(1.0f, 1.0f), FVector2D(1.0f, 1.0f), FVector2D(-24.0f, -20.0f));

	RebuildLevelButtons();
}

void UMainMenuWidget::RebuildLevelButtons()
{
	if (!bLayoutBuilt)
	{
		return;
	}

	LevelBox->ClearChildren();
	LevelButtons.Reset();
	LevelRelays.Reset();

	for (int32 Index = 0; Index < LevelEntries.Num(); ++Index)
	{
		UButton* Button = MakeButton(LevelEntries[Index].Label, 22);

		UMainMenuLevelButtonRelay* Relay = NewObject<UMainMenuLevelButtonRelay>(this);
		Relay->Menu = this;
		Relay->LevelIndex = Index;
		Button->OnClicked.AddUniqueDynamic(Relay, &UMainMenuLevelButtonRelay::HandleClicked);

		UVerticalBoxSlot* ButtonSlot = LevelBox->AddChildToVerticalBox(Button);
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		ButtonSlot->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));

		LevelButtons.Add(Button);
		LevelRelays.Add(Relay);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Content
// ---------------------------------------------------------------------------------------------------------------

void UMainMenuWidget::SetLevelEntries(const TArray<FMainMenuLevelEntry>& InEntries)
{
	EnsureLayout();
	LevelEntries = InEntries;
	RebuildLevelButtons();
}

void UMainMenuWidget::SetControlsHint(const FString& Hint)
{
	EnsureLayout();
	ControlsHint = Hint;
	ControlsLabel->SetText(FText::FromString(Hint));
}

FString UMainMenuWidget::GetTitleString() const
{
	return TitleLabel ? TitleLabel->GetText().ToString() : FString();
}

FString UMainMenuWidget::GetControlsHintString() const
{
	return ControlsLabel ? ControlsLabel->GetText().ToString() : FString();
}

FString UMainMenuWidget::GetVersionString() const
{
	return VersionLabel ? VersionLabel->GetText().ToString() : FString();
}

FString UMainMenuWidget::GetLevelButtonLabel(int32 Index) const
{
	const UTextBlock* Label = MenuLabelOf(GetLevelButton(Index));
	return Label ? Label->GetText().ToString() : FString();
}

// ---------------------------------------------------------------------------------------------------------------
// Choices
// ---------------------------------------------------------------------------------------------------------------

void UMainMenuWidget::ChoosePlay()
{
	GrantMoneyAudio::Play2D(this, ClickSound);

	// Play is the campaign from its first level. With no level list at all (a world with no campaign) it
	// still reports a choice, with no level named: "play what is loaded".
	FMainMenuLevelEntry Entry;
	FMainMenuLogic::FindPlayEntry(LevelEntries, Entry);
	OnLevelChosen.Broadcast(Entry);
}

void UMainMenuWidget::ChooseLevel(int32 Index)
{
	if (!LevelEntries.IsValidIndex(Index))
	{
		return;
	}

	GrantMoneyAudio::Play2D(this, ClickSound);

	// A copy: a listener may rebuild the list while it is being told.
	const FMainMenuLevelEntry Entry = LevelEntries[Index];
	OnLevelChosen.Broadcast(Entry);
}

void UMainMenuWidget::ChooseQuit()
{
	GrantMoneyAudio::Play2D(this, ClickSound);
	OnQuitChosen.Broadcast();
}

void UMainMenuWidget::ShowLevelSelect()
{
	EnsureLayout();
	bLevelSelectOpen = true;
	RootPanel->SetVisibility(ESlateVisibility::Collapsed);
	LevelPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	LastHovered.Reset();
	FocusDefaultButton();
}

void UMainMenuWidget::ShowRootPanel()
{
	EnsureLayout();
	bLevelSelectOpen = false;
	LevelPanel->SetVisibility(ESlateVisibility::Collapsed);
	RootPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	LastHovered.Reset();
	FocusDefaultButton();
}

void UMainMenuWidget::HandlePlayClicked()
{
	ChoosePlay();
}

void UMainMenuWidget::HandleLevelSelectClicked()
{
	GrantMoneyAudio::Play2D(this, ClickSound);
	ShowLevelSelect();
}

void UMainMenuWidget::HandleBackClicked()
{
	GrantMoneyAudio::Play2D(this, ClickSound);
	ShowRootPanel();
}

void UMainMenuWidget::HandleQuitClicked()
{
	ChooseQuit();
}

// ---------------------------------------------------------------------------------------------------------------
// Focus, highlight and keys
// ---------------------------------------------------------------------------------------------------------------

TArray<UButton*> UMainMenuWidget::GetActiveButtons() const
{
	TArray<UButton*> Buttons;
	if (bLevelSelectOpen)
	{
		for (UButton* Button : LevelButtons)
		{
			Buttons.Add(Button);
		}
		Buttons.Add(BackButton);
	}
	else
	{
		Buttons.Add(PlayButton);
		Buttons.Add(LevelSelectButton);
		Buttons.Add(QuitButton);
	}

	Buttons.RemoveAll([](const UButton* Button) { return Button == nullptr; });
	return Buttons;
}

UButton* UMainMenuWidget::GetDefaultButton() const
{
	if (bLevelSelectOpen)
	{
		return LevelButtons.IsEmpty() ? BackButton.Get() : LevelButtons[0].Get();
	}

	return PlayButton;
}

bool UMainMenuWidget::CanTakeFocus() const
{
	if (!FSlateApplication::IsInitialized() || !IsInViewport())
	{
		return false;
	}

	// Already on the menu: moving it between the menu's own buttons steals nothing.
	if (HasFocusedDescendants() || HasAnyUserFocus())
	{
		return true;
	}

	// Nothing has focus, or the game viewport has it (a click on the map): the menu may take it. Anything
	// else (the console's input line, another window) keeps it.
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(0);
	if (!Focused.IsValid())
	{
		return true;
	}

	const UWorld* World = GetWorld();
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	const TSharedPtr<SWidget> ViewportWidget = Viewport ? TSharedPtr<SWidget>(Viewport->GetGameViewportWidget()) : nullptr;
	return ViewportWidget.IsValid() && ViewportWidget == Focused;
}

void UMainMenuWidget::FocusDefaultButton()
{
	UButton* Button = GetDefaultButton();
	if (Button && Button->GetCachedWidget().IsValid() && CanTakeFocus())
	{
		Button->SetKeyboardFocus();
	}
}

void UMainMenuWidget::UpdateFocusAndHighlight()
{
	const TArray<UButton*> Buttons = GetActiveButtons();

	UButton* Focused = nullptr;
	UButton* Hovered = nullptr;
	for (UButton* Button : Buttons)
	{
		if (Button->HasKeyboardFocus())
		{
			Focused = Button;
		}

		if (Button->IsHovered())
		{
			Hovered = Button;
		}
	}

	if (CanTakeFocus())
	{
		// Moving the mouse onto a button moves the focus there, once: after that the arrow keys are free
		// to move it away even though the mouse has not left.
		if (Hovered && Hovered != LastHovered.Get() && Hovered != Focused)
		{
			Hovered->SetKeyboardFocus();
			Focused = Hovered;
		}
		else if (!Focused)
		{
			if (UButton* Default = GetDefaultButton())
			{
				if (Default->GetCachedWidget().IsValid())
				{
					Default->SetKeyboardFocus();
					Focused = Default;
				}
			}
		}
	}

	LastHovered = Hovered;

	for (UButton* Button : Buttons)
	{
		const bool bHighlighted = Button == Focused || Button->IsHovered();
		const FLinearColor Wanted = Button->IsPressed() ? MenuButtonPressedColor : (bHighlighted ? MenuButtonHighlightColor : MenuButtonColor);
		if (Button->GetBackgroundColor() != Wanted)
		{
			Button->SetBackgroundColor(Wanted);
			if (UTextBlock* Label = MenuLabelOf(Button))
			{
				Label->SetColorAndOpacity(FSlateColor(bHighlighted || Button->IsPressed() ? MenuButtonHighlightTextColor : MenuButtonTextColor));
			}
		}
	}
}

void UMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateFocusAndHighlight();
}

FReply UMainMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (bLevelSelectOpen && (Key == EKeys::Escape || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right))
	{
		HandleBackClicked();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UMainMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A click on the dimmed map must not reach the game viewport, which would capture the mouse and take
	// keyboard focus away from the buttons.
	return FReply::Handled();
}

// ---------------------------------------------------------------------------------------------------------------
// The "back to the main menu" hint
// ---------------------------------------------------------------------------------------------------------------

void UMainMenuHintWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EnsureLayout();
}

TSharedRef<SWidget> UMainMenuHintWidget::RebuildWidget()
{
	EnsureLayout();
	return Super::RebuildWidget();
}

void UMainMenuHintWidget::EnsureLayout()
{
	if (bLayoutBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}

	bLayoutBuilt = true;

	// Display only: it must never take clicks or focus from the screen it sits on.
	SetVisibility(ESlateVisibility::HitTestInvisible);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	HintLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	HintLabel->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 16));
	HintLabel->SetColorAndOpacity(FSlateColor(MenuLabelGrey));
	HintLabel->SetShadowOffset(FVector2D(1.5f, 1.5f));
	HintLabel->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.95f));
	HintLabel->SetText(FText::FromString(HintString));

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrush(FSlateColorBrush(FLinearColor::White));
	Panel->SetBrushColor(MenuPanelColor);
	Panel->SetPadding(FMargin(16.0f, 8.0f));
	Panel->SetContent(HintLabel);

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 1.0f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 1.0f));
	PanelSlot->SetPosition(FVector2D(0.0f, -24.0f));
	PanelSlot->SetAutoSize(true);
}

void UMainMenuHintWidget::SetHint(const FString& Hint)
{
	EnsureLayout();
	HintString = Hint;
	HintLabel->SetText(FText::FromString(Hint));
}

FString UMainMenuHintWidget::GetHintString() const
{
	return HintLabel ? HintLabel->GetText().ToString() : HintString;
}
