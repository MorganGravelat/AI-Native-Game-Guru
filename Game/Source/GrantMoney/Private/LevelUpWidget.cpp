// Fill out your copyright notice in the Description page of Project Settings.

// NO-TEST: pure UI glue (widget construction, text formatting, button bindings); no branching logic of
// its own to exercise headlessly. UUpgradeComponent (what it reads from and reports back to) is fully
// tested. Covered by PIE verification, like GameOverWidget.cpp.

#include "LevelUpWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "GrantMoneyAudio.h"
#include "GrantMoneyAudioSubsystem.h"
#include "UpgradeComponent.h"

ULevelUpWidget::ULevelUpWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    ClickSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/UI/ButtonPress.ButtonPress"));
}

void ULevelUpWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (UGrantMoneyAudioSubsystem* Audio = UGrantMoneyAudioSubsystem::Get(this))
    {
        Audio->AcquireMusicDuck(this);
    }

    // AddUnique so a re-constructed widget never double-binds.
    if (Option1Button) { Option1Button->OnClicked.AddUniqueDynamic(this, &ULevelUpWidget::HandleOption1Clicked); }
    if (Option2Button) { Option2Button->OnClicked.AddUniqueDynamic(this, &ULevelUpWidget::HandleOption2Clicked); }
    if (Option3Button) { Option3Button->OnClicked.AddUniqueDynamic(this, &ULevelUpWidget::HandleOption3Clicked); }
}

void ULevelUpWidget::NativeDestruct()
{
    if (UGrantMoneyAudioSubsystem* Audio = UGrantMoneyAudioSubsystem::Get(this))
    {
        Audio->ReleaseMusicDuck(this);
    }

    Super::NativeDestruct();
}

void ULevelUpWidget::SetUpgradeComponent(UUpgradeComponent* InUpgrades)
{
    Upgrades = InUpgrades;
}

void ULevelUpWidget::RefreshOptions()
{
    const UUpgradeComponent* Comp = Upgrades.Get();
    static const TArray<FGrantMoneyUpgradeDefinition> Empty;
    const TArray<FGrantMoneyUpgradeDefinition>& Options = Comp ? Comp->GetCurrentOptions() : Empty;

    UTextBlock* Texts[3] = { Option1Text, Option2Text, Option3Text };
    UButton* Buttons[3] = { Option1Button, Option2Button, Option3Button };

    for (int32 Index = 0; Index < 3; ++Index)
    {
        const bool bHasOption = Options.IsValidIndex(Index);

        if (Buttons[Index])
        {
            Buttons[Index]->SetVisibility(bHasOption ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        }

        if (Texts[Index] && bHasOption)
        {
            const FGrantMoneyUpgradeDefinition& Option = Options[Index];
            // The title and description depend on how many of the upgrade the player already has: a new
            // attack reads "New: Orbiting Blades", its later levels "Orbiting Blades II" (SCRUM-X4).
            Texts[Index]->SetText(FText::Format(NSLOCTEXT("GrantMoneyUpgrades", "OptionFormat", "{0}\n{1}"), Comp->GetOfferTitle(Option), Comp->GetOfferDescription(Option)));
        }
    }
}

void ULevelUpWidget::HandleOption1Clicked() { ChooseIndex(0); }
void ULevelUpWidget::HandleOption2Clicked() { ChooseIndex(1); }
void ULevelUpWidget::HandleOption3Clicked() { ChooseIndex(2); }

void ULevelUpWidget::ChooseIndex(int32 Index)
{
    GrantMoneyAudio::Play2D(this, ClickSound);

    if (UUpgradeComponent* Comp = Upgrades.Get())
    {
        Comp->ChooseUpgrade(Index);
    }
}
