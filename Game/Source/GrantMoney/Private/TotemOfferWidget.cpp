// Fill out your copyright notice in the Description page of Project Settings.

// How the menu looks is checked by eye in the Editor. What it contains and what its buttons do is tested
// in TotemOfferWidgetTests.cpp; the rules behind it in TotemOfferTests.cpp.

#include "TotemOfferWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GrantMoneyAudio.h"
#include "GrantMoneyAudioSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "TotemOfferComponent.h"

namespace
{
	const FLinearColor TotemBackdrop(0.0f, 0.0f, 0.02f, 0.5f);
	const FLinearColor TotemFrame(0.32f, 0.30f, 0.27f, 1.0f);
	const FLinearColor TotemPanel(0.008f, 0.009f, 0.011f, 0.97f);
	const FLinearColor TotemHeader(0.02f, 0.085f, 0.065f, 1.0f);
	const FLinearColor TotemGrey(0.62f, 0.62f, 0.62f, 1.0f);
	const FLinearColor TotemSkip(0.04f, 0.30f, 0.08f, 1.0f);
	const FLinearColor TotemRefresh(0.03f, 0.19f, 0.50f, 1.0f);
	const FLinearColor TotemDisabled(0.06f, 0.06f, 0.07f, 1.0f);

	constexpr float TotemPanelWidth = 760.0f;
	constexpr float TotemIconSize = 92.0f;
	constexpr float TotemTextWidth = 510.0f;

	// Cards are a dark version of their rarity's colour.
	constexpr float CardShade = 0.06f;
	constexpr float CardHighlightShade = 0.16f;

	FLinearColor Shade(const FLinearColor& Color, float Amount)
	{
		return FLinearColor(Color.R * Amount, Color.G * Amount, Color.B * Amount, 1.0f);
	}

	void AddRow(UVerticalBox* Box, UWidget* Widget, EHorizontalAlignment HAlign, float TopPadding)
	{
		UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Widget);
		BoxSlot->SetHorizontalAlignment(HAlign);
		BoxSlot->SetPadding(FMargin(0.0f, TopPadding, 0.0f, 0.0f));
	}
}

void UTotemOfferCardRelay::HandleClicked()
{
	if (UTotemOfferWidget* Target = Menu.Get())
	{
		Target->ChooseCard(CardIndex);
	}
}

UTotemOfferWidget::UTotemOfferWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	ClickSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/UI/ButtonPress.ButtonPress"));
}

void UTotemOfferWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EnsureLayout();
}

TSharedRef<SWidget> UTotemOfferWidget::RebuildWidget()
{
	EnsureLayout();
	return Super::RebuildWidget();
}

void UTotemOfferWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UGrantMoneyAudioSubsystem* Audio = UGrantMoneyAudioSubsystem::Get(this))
	{
		Audio->AcquireMusicDuck(this);
	}
}

void UTotemOfferWidget::NativeDestruct()
{
	if (UGrantMoneyAudioSubsystem* Audio = UGrantMoneyAudioSubsystem::Get(this))
	{
		Audio->ReleaseMusicDuck(this);
	}
	Super::NativeDestruct();
}

// ---------------------------------------------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------------------------------------------

UTextBlock* UTotemOfferWidget::MakeText(const FString& String, int32 Size, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(FText::FromString(String));
	Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
	Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.95f));
	return Text;
}

UBorder* UTotemOfferWidget::MakePanel(const FLinearColor& Color, const FMargin& InnerPadding, UWidget* Content)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrush(FSlateColorBrush(FLinearColor::White));
	Panel->SetBrushColor(Color);
	Panel->SetPadding(InnerPadding);
	Panel->SetContent(Content);
	return Panel;
}

UButton* UTotemOfferWidget::MakeButton(const FMargin& InnerPadding, UWidget* Content)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	// One flat brush for every state; UpdateHighlight sets the colour, so focus looks like hovering.
	FButtonStyle Style = Button->GetStyle();
	const FSlateColorBrush Flat(FLinearColor::White);
	Style.SetNormal(Flat);
	Style.SetHovered(Flat);
	Style.SetPressed(Flat);
	Style.SetDisabled(Flat);
	Style.SetNormalPadding(InnerPadding);
	Style.SetPressedPadding(InnerPadding);
	Button->SetStyle(Style);

	if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Button->AddChild(Content)))
	{
		ContentSlot->SetPadding(FMargin(0.0f));
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Button;
}

void UTotemOfferWidget::EnsureLayout()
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
	SetVisibility(ESlateVisibility::Visible);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	// The whole screen, dimmed.
	UBorder* Backdrop = MakePanel(TotemBackdrop, FMargin(0.0f), nullptr);
	UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(Backdrop);
	BackdropSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	BackdropSlot->SetOffsets(FMargin(0.0f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	AddRow(Column, MakePanel(TotemHeader, FMargin(28.0f, 12.0f), MakeText(TEXT("TOTEM OFFERS"), 28, FLinearColor::White, true)), HAlign_Fill, 0.0f);

	WhisperLabel = MakeText(FString(), 18, TotemGrey, false);
	AddRow(Column, WhisperLabel, HAlign_Center, 18.0f);

	CardBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	AddRow(Column, CardBox, HAlign_Fill, 4.0f);
	Cast<UVerticalBoxSlot>(CardBox->Slot)->SetPadding(FMargin(32.0f, 4.0f, 32.0f, 0.0f));

	// Skip and Refresh.
	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	SkipButton = MakeButton(FMargin(30.0f, 12.0f), MakeText(TEXT("SKIP"), 20, FLinearColor::White, true));
	SkipButton->OnClicked.AddUniqueDynamic(this, &UTotemOfferWidget::HandleSkipClicked);
	Buttons->AddChildToHorizontalBox(SkipButton);
	RefreshLabel = MakeText(FString(), 20, FLinearColor::White, true);
	RefreshButton = MakeButton(FMargin(30.0f, 12.0f), RefreshLabel);
	RefreshButton->OnClicked.AddUniqueDynamic(this, &UTotemOfferWidget::HandleRefreshClicked);
	Buttons->AddChildToHorizontalBox(RefreshButton)->SetPadding(FMargin(24.0f, 0.0f, 0.0f, 0.0f));
	AddRow(Column, Buttons, HAlign_Center, 24.0f);

	UTextBlock* KeysLabel = MakeText(TEXT("1 2 3 pick   -   R refresh   -   Backspace skip"), 13, TotemGrey, false);
	AddRow(Column, KeysLabel, HAlign_Center, 12.0f);

	USizeBox* Sized = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Sized->SetWidthOverride(TotemPanelWidth);
	Sized->AddChild(MakePanel(TotemFrame, FMargin(4.0f), MakePanel(TotemPanel, FMargin(0.0f, 0.0f, 0.0f, 18.0f), Column)));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Sized);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetPosition(FVector2D::ZeroVector);
	PanelSlot->SetAutoSize(true);
}

void UTotemOfferWidget::AddCard(int32 Index, const FTotemOffer& Offer)
{
	const FLinearColor Color = FTotemOfferMath::GetRarityColor(Offer.Rarity);
	const FString Rarity = FTotemOfferMath::GetRarityName(Offer.Rarity).ToString();
	const FString Name = Offer.Powerup.DisplayName.ToString();
	const FString Gain = FTotemOfferMath::FormatGain(Offer);
	const FString Current = FTotemOfferMath::FormatCurrent(Offer);
	const FString Detail = Current.IsEmpty() ? Offer.Powerup.Description.ToString()
		: FString::Printf(TEXT("%s  %s."), *Offer.Powerup.Description.ToString(), *Current);

	// Left: the rarity over the icon square, which shows a few letters until an icon is assigned.
	UWidget* IconContent = nullptr;
	if (UTexture2D* Icon = Offer.Powerup.Icon.LoadSynchronous())
	{
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrushFromTexture(Icon);
		IconContent = Image;
	}
	else
	{
		IconContent = MakeText(Offer.Powerup.IconText, 24, FLinearColor::White, true);
	}

	UBorder* IconInner = MakePanel(Shade(Color, 0.35f), FMargin(4.0f), IconContent);
	const bool bHasIcon = IconContent->IsA<UImage>();
	IconInner->SetHorizontalAlignment(bHasIcon ? HAlign_Fill : HAlign_Center);
	IconInner->SetVerticalAlignment(bHasIcon ? VAlign_Fill : VAlign_Center);

	USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconBox->SetWidthOverride(TotemIconSize);
	IconBox->SetHeightOverride(TotemIconSize);
	IconBox->AddChild(MakePanel(Color, FMargin(3.0f), IconInner));

	UVerticalBox* Left = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	AddRow(Left, MakeText(Rarity, 15, Color, true), HAlign_Center, 0.0f);
	AddRow(Left, IconBox, HAlign_Center, 4.0f);
	USizeBox* LeftBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LeftBox->SetWidthOverride(110.0f);
	LeftBox->AddChild(Left);

	// Right: name, what it gives, what that means.
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	AddRow(Right, MakeText(Name, 25, FLinearColor::White, true), HAlign_Left, 0.0f);
	AddRow(Right, MakeText(Gain, 20, Color, true), HAlign_Left, 4.0f);
	UTextBlock* DetailText = MakeText(Detail, 16, TotemGrey, false);
	DetailText->SetWrapTextAt(TotemTextWidth);
	AddRow(Right, DetailText, HAlign_Left, 4.0f);

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->AddChildToHorizontalBox(LeftBox)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* RightSlot = Row->AddChildToHorizontalBox(Right);
	RightSlot->SetPadding(FMargin(20.0f, 0.0f, 0.0f, 0.0f));
	RightSlot->SetVerticalAlignment(VAlign_Center);

	UButton* Button = MakeButton(FMargin(12.0f, 10.0f), Row);
	UTotemOfferCardRelay* Relay = NewObject<UTotemOfferCardRelay>(this);
	Relay->Menu = this;
	Relay->CardIndex = Index;
	Button->OnClicked.AddUniqueDynamic(Relay, &UTotemOfferCardRelay::HandleClicked);

	UBorder* Frame = MakePanel(TotemFrame, FMargin(3.0f), Button);
	AddRow(CardBox, Frame, HAlign_Fill, 14.0f);

	Cards.Add(Button);
	CardFrames.Add(Frame);
	CardRelays.Add(Relay);
	CardColors.Add(Color);
	CardTexts.Add(FString::Join(TArray<FString>{ Rarity, Name, Gain, Detail }, TEXT("\n")));
}

void UTotemOfferWidget::RebuildCards()
{
	EnsureLayout();
	CardBox->ClearChildren();
	Cards.Reset();
	CardFrames.Reset();
	CardRelays.Reset();
	CardColors.Reset();
	CardTexts.Reset();

	const UTotemOfferComponent* Source = OfferSource.Get();
	if (Source)
	{
		for (int32 Index = 0; Index < Source->GetOffers().Num(); ++Index)
		{
			AddCard(Index, Source->GetOffers()[Index]);
		}
	}

	const int32 RefreshesLeft = Source ? Source->GetRefreshesLeft() : 0;
	WhisperLabel->SetText(Source ? Source->GetWhisper() : FText::GetEmpty());
	RefreshLabel->SetText(FText::FromString(FString::Printf(TEXT("REFRESH (%d)"), RefreshesLeft)));
	RefreshButton->SetIsEnabled(RefreshesLeft > 0);
	UpdateHighlight();
}

void UTotemOfferWidget::SetOfferComponent(UTotemOfferComponent* InOffers)
{
	OfferSource = InOffers;
	RebuildCards();
}

FString UTotemOfferWidget::GetRefreshLabel() const
{
	return RefreshLabel ? RefreshLabel->GetText().ToString() : FString();
}

// ---------------------------------------------------------------------------------------------------------------
// Choices
// ---------------------------------------------------------------------------------------------------------------

void UTotemOfferWidget::ChooseCard(int32 Index)
{
	UTotemOfferComponent* Source = OfferSource.Get();
	if (Source && Source->ChooseOffer(Index))
	{
		GrantMoneyAudio::Play2D(this, ClickSound);
	}
}

void UTotemOfferWidget::ChooseRefresh()
{
	UTotemOfferComponent* Source = OfferSource.Get();
	if (Source && Source->RefreshOffer())
	{
		GrantMoneyAudio::Play2D(this, ClickSound);
		RebuildCards();

		// The focused card is gone; keep the keys working.
		if (IsInViewport())
		{
			SetKeyboardFocus();
		}
	}
}

void UTotemOfferWidget::ChooseSkip()
{
	UTotemOfferComponent* Source = OfferSource.Get();
	if (Source && Source->SkipOffer())
	{
		GrantMoneyAudio::Play2D(this, ClickSound);
	}
}

void UTotemOfferWidget::HandleSkipClicked()
{
	ChooseSkip();
}

void UTotemOfferWidget::HandleRefreshClicked()
{
	ChooseRefresh();
}

// ---------------------------------------------------------------------------------------------------------------
// Highlight and keys
// ---------------------------------------------------------------------------------------------------------------

void UTotemOfferWidget::UpdateHighlight()
{
	auto IsLit = [](const UButton* Button) { return Button->IsHovered() || Button->HasKeyboardFocus(); };

	for (int32 Index = 0; Index < Cards.Num(); ++Index)
	{
		const bool bLit = IsLit(Cards[Index]);
		Cards[Index]->SetBackgroundColor(Shade(CardColors[Index], bLit ? CardHighlightShade : CardShade));
		CardFrames[Index]->SetBrushColor(bLit ? FLinearColor::White : TotemFrame);
	}

	SkipButton->SetBackgroundColor(IsLit(SkipButton) ? TotemSkip * 1.8f : TotemSkip);
	RefreshButton->SetBackgroundColor(!RefreshButton->GetIsEnabled() ? TotemDisabled : IsLit(RefreshButton) ? TotemRefresh * 1.8f : TotemRefresh);
}

void UTotemOfferWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateHighlight();
}

FReply UTotemOfferWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();

	// A key still held from before the menu opened must not answer it.
	if (InKeyEvent.IsRepeat())
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}

	static const FKey NumberKeys[][2] = {
		{ EKeys::One, EKeys::NumPadOne }, { EKeys::Two, EKeys::NumPadTwo }, { EKeys::Three, EKeys::NumPadThree }, { EKeys::Four, EKeys::NumPadFour } };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(NumberKeys); ++Index)
	{
		if (Key == NumberKeys[Index][0] || Key == NumberKeys[Index][1])
		{
			ChooseCard(Index);
			return FReply::Handled();
		}
	}

	if (Key == EKeys::R || Key == EKeys::Gamepad_FaceButton_Left)
	{
		ChooseRefresh();
		return FReply::Handled();
	}

	if (Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right)
	{
		ChooseSkip();
		return FReply::Handled();
	}

	// The first arrow press lands on the first card; from there the arrows move as usual.
	const bool bMoves = Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Tab || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down
		|| Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down;
	if (bMoves && !HasFocusedDescendants() && !Cards.IsEmpty())
	{
		Cards[0]->SetKeyboardFocus();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UTotemOfferWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A click beside the cards must not reach the game viewport, which would capture the mouse.
	return FReply::Handled();
}
