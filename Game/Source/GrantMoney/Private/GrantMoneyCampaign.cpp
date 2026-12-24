// Fill out your copyright notice in the Description page of Project Settings.

#include "GrantMoneyCampaign.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GrantMoneyLevelSelection.h"

void UGrantMoneyCampaign::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// The campaign reads and sets the level selection, so that subsystem must exist first.
	Collection.InitializeDependency<UGrantMoneyLevelSelection>();
	EnsureLevelOrder();
}

UGrantMoneyCampaign* UGrantMoneyCampaign::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UGrantMoneyCampaign>() : nullptr;
}

TArray<FName> UGrantMoneyCampaign::MakeDefaultLevelOrder()
{
	return { UGrantMoneyLevelSelection::PlainsId, UGrantMoneyLevelSelection::DesertId, UGrantMoneyLevelSelection::HellId };
}

void UGrantMoneyCampaign::EnsureLevelOrder()
{
	if (Progress.LevelOrder.IsEmpty())
	{
		Progress.LevelOrder = MakeDefaultLevelOrder();
	}
}

void UGrantMoneyCampaign::SetLevelSelection(UGrantMoneyLevelSelection* InSelection)
{
	SelectionOverride = InSelection;
}

UGrantMoneyLevelSelection* UGrantMoneyCampaign::ResolveSelection() const
{
	if (SelectionOverride)
	{
		return SelectionOverride;
	}

	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UGrantMoneyLevelSelection>() : nullptr;
}

void UGrantMoneyCampaign::SelectCurrentLevel()
{
	UGrantMoneyLevelSelection* Selection = ResolveSelection();
	if (!Selection)
	{
		return;
	}

	Selection->ClearSelection();

	// The campaign's first level is the map as it is set up in the Editor: nothing is selected, so
	// nothing is applied and Module 3's level is untouched. Every other level is selected by name.
	const bool bFirstCampaignLevel = Progress.IsCampaign() && Progress.GetLevelNumber() == 1;
	if (!bFirstCampaignLevel)
	{
		Selection->SelectLevel(Progress.GetCurrentLevelId());
	}
}

void UGrantMoneyCampaign::StartCampaign()
{
	EnsureLevelOrder();
	Progress.StartCampaign();
	ClearCarriedState();
	SelectCurrentLevel();

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyCampaign: new campaign run (%d levels), starting on '%s'."), Progress.GetLevelCount(), *Progress.GetCurrentLevelId().ToString());
}

bool UGrantMoneyCampaign::StartSingleLevel(FName Id)
{
	const UGrantMoneyLevelSelection* Selection = ResolveSelection();
	if (Id.IsNone() || (Selection && !Selection->FindDefinition(Id)))
	{
		return false;
	}

	EnsureLevelOrder();
	Progress.StartSingleLevel(Id);
	ClearCarriedState();
	SelectCurrentLevel();

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyCampaign: new single-level run on '%s'."), *Id.ToString());
	return true;
}

bool UGrantMoneyCampaign::StartCampaignAt(FName Id)
{
	EnsureLevelOrder();
	if (!Progress.StartCampaignAt(Id))
	{
		return false;
	}

	ClearCarriedState();
	SelectCurrentLevel();

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyCampaign: new campaign run starting on level %d, '%s'."), Progress.GetLevelNumber(), *Id.ToString());
	return true;
}

bool UGrantMoneyCampaign::AdvanceToNextLevel(float LevelSurvivalSeconds)
{
	EnsureLevelOrder();
	if (!Progress.Advance(LevelSurvivalSeconds))
	{
		return false;
	}

	// Whatever was captured from the player before this call is put on the next level's player.
	bRunInProgress = false;
	SelectCurrentLevel();

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyCampaign: on to level %d of %d, '%s' (%d cleared, %.0f s carried)."),
		Progress.GetLevelNumber(), Progress.GetLevelCount(), *Progress.GetCurrentLevelId().ToString(), Progress.GetLevelsCleared(), Progress.GetCarriedSurvivalSeconds());
	return true;
}

void UGrantMoneyCampaign::ResetRun()
{
	EnsureLevelOrder();

	if (Progress.IsSingleLevel())
	{
		// The same level again. The selection (and a seed chosen for it) is left as it is.
		Progress.Reset();
		ClearCarriedState();
		return;
	}

	StartCampaign();
}

void UGrantMoneyCampaign::Travel(const UObject* WorldContextObject)
{
	UGrantMoneyLevelSelection::ReloadCurrentMap(WorldContextObject);
}

bool UGrantMoneyCampaign::GetCurrentDefinition(FGrantMoneyLevelDefinition& OutDefinition) const
{
	const UGrantMoneyLevelSelection* Selection = ResolveSelection();
	if (!Selection)
	{
		return false;
	}

	const FName CurrentId = Progress.GetCurrentLevelId();

	// The selected copy carries the seed and hills overrides.
	if (Selection->HasSelection() && Selection->GetSelectedLevelId() == CurrentId)
	{
		return Selection->GetSelectedDefinition(OutDefinition);
	}

	if (const FGrantMoneyLevelDefinition* Definition = Selection->FindDefinition(CurrentId))
	{
		OutDefinition = *Definition;
		return true;
	}

	return false;
}

FText UGrantMoneyCampaign::GetCurrentLevelDisplayName() const
{
	FGrantMoneyLevelDefinition Definition;
	if (GetCurrentDefinition(Definition) && !Definition.DisplayName.IsEmpty())
	{
		return Definition.DisplayName;
	}

	return FText::FromName(Progress.GetCurrentLevelId());
}

void UGrantMoneyCampaign::SyncWithSelection()
{
	EnsureLevelOrder();

	const UGrantMoneyLevelSelection* Selection = ResolveSelection();
	if (!Selection)
	{
		return;
	}

	if (!Selection->HasSelection())
	{
		// Nothing selected means "the map as set up in the Editor", which is the campaign's first level.
		if (!(Progress.IsCampaign() && Progress.GetLevelNumber() == 1))
		{
			Progress.StartCampaign();
			ClearCarriedState();
		}
		return;
	}

	const FName SelectedId = Selection->GetSelectedLevelId();
	if (SelectedId == Progress.GetCurrentLevelId())
	{
		return;
	}

	// Something other than the campaign chose a level (GrantMoney.Highlands, a level-select screen
	// calling the selection directly). Follow it with a fresh run rather than fight it.
	if (!Progress.StartCampaignAt(SelectedId))
	{
		Progress.StartSingleLevel(SelectedId);
	}

	ClearCarriedState();

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyCampaign: following the selected level '%s' (%s)."), *SelectedId.ToString(), Progress.IsCampaign() ? TEXT("campaign") : TEXT("single level"));
}

int32 UGrantMoneyCampaign::PrepareWorld(UWorld* World)
{
	SyncWithSelection();

	const UGrantMoneyLevelSelection* Selection = ResolveSelection();
	return Selection ? Selection->ApplyToWorld(World) : 0;
}

void UGrantMoneyCampaign::ClearCarriedState()
{
	Snapshot.Reset();
	RestoredPlayer.Reset();
	bRunInProgress = false;
}

void UGrantMoneyCampaign::CapturePlayer(const AActor* Player)
{
	FPlayerRunSnapshotter::Capture(Player, this, Snapshot);
}

bool UGrantMoneyCampaign::RestorePlayer(AActor* Player)
{
	if (!Snapshot.bValid || !IsValid(Player) || RestoredPlayer.Get() == Player)
	{
		return false;
	}

	if (!FPlayerRunSnapshotter::Apply(Snapshot, Player, ArrivalHealFraction))
	{
		return false;
	}

	RestoredPlayer = Player;
	return true;
}
