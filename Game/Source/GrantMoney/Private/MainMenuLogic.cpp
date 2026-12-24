// Fill out your copyright notice in the Description page of Project Settings.

#include "MainMenuLogic.h"

#include "GrantMoneyLevelDefinition.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// "GrantMoney.SkipMainMenu 1": Play goes straight into the run, as it did before the menu existed.
	// A console variable, so it can be typed in the Editor's Cmd box before pressing Play and it stays set
	// until it is set back to 0 or the Editor is closed.
	TAutoConsoleVariable<int32> CVarSkipMainMenu(
		TEXT("GrantMoney.SkipMainMenu"),
		0,
		TEXT("GrantMoney.SkipMainMenu <0|1>: 1 skips the main menu, so pressing Play starts the run at once (for development and recording). 0 shows the menu on the first load of a session. Typed while the menu is up, 1 closes it and starts the run."));

	// The keyboard keys of Keys as their display names, in order, without repeats.
	TArray<FString> KeyboardKeyNames(const TArray<FKey>& Keys)
	{
		TArray<FString> Names;
		for (const FKey& Key : Keys)
		{
			if (Key.IsValid() && !Key.IsGamepadKey() && !Key.IsMouseButton() && !Key.IsTouch())
			{
				Names.AddUnique(Key.GetDisplayName().ToString());
			}
		}
		return Names;
	}
}

TArray<FMainMenuLevelEntry> FMainMenuLogic::BuildLevelEntries(const TArray<FGrantMoneyLevelDefinition>& Definitions, const TArray<FName>& CampaignOrder)
{
	TArray<FMainMenuLevelEntry> Entries;

	auto FindDefinition = [&Definitions](FName Id) -> const FGrantMoneyLevelDefinition*
	{
		return Definitions.FindByPredicate([Id](const FGrantMoneyLevelDefinition& Definition) { return Definition.Id == Id; });
	};

	auto NameOf = [](const FGrantMoneyLevelDefinition& Definition)
	{
		return Definition.DisplayName.IsEmpty() ? FText::FromName(Definition.Id) : Definition.DisplayName;
	};

	// The campaign first, in the order it is played.
	int32 CampaignNumber = 0;
	for (const FName& Id : CampaignOrder)
	{
		++CampaignNumber;

		const FGrantMoneyLevelDefinition* Definition = FindDefinition(Id);
		if (!Definition || Entries.ContainsByPredicate([Id](const FMainMenuLevelEntry& Entry) { return Entry.LevelId == Id; }))
		{
			continue;
		}

		FMainMenuLevelEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.LevelId = Id;
		Entry.DisplayName = NameOf(*Definition);
		Entry.bCampaign = true;
		Entry.CampaignNumber = CampaignNumber;
		Entry.Label = FString::Printf(TEXT("Level %d:  %s"), CampaignNumber, *Entry.DisplayName.ToString());
	}

	// Then every level that is not part of the campaign (Highlands), in the order it was defined.
	for (const FGrantMoneyLevelDefinition& Definition : Definitions)
	{
		if (Definition.Id.IsNone() || CampaignOrder.Contains(Definition.Id))
		{
			continue;
		}

		FMainMenuLevelEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.LevelId = Definition.Id;
		Entry.DisplayName = NameOf(Definition);
		Entry.bExperimental = true;
		Entry.Label = FString::Printf(TEXT("%s  (experimental)"), *Entry.DisplayName.ToString());
	}

	return Entries;
}

bool FMainMenuLogic::FindPlayEntry(const TArray<FMainMenuLevelEntry>& Entries, FMainMenuLevelEntry& OutEntry)
{
	for (const FMainMenuLevelEntry& Entry : Entries)
	{
		if (Entry.bCampaign && Entry.CampaignNumber == 1)
		{
			OutEntry = Entry;
			return true;
		}
	}

	for (const FMainMenuLevelEntry& Entry : Entries)
	{
		if (Entry.bCampaign)
		{
			OutEntry = Entry;
			return true;
		}
	}

	if (!Entries.IsEmpty())
	{
		OutEntry = Entries[0];
	}

	return false;
}

bool FMainMenuLogic::ShouldShowOnStart(const FMainMenuStartContext& Context)
{
	if (Context.bHeadless || !Context.bHasMenuCapablePlayer)
	{
		return false;
	}

	if (Context.Session.bRequested)
	{
		return true;
	}

	if (Context.Session.bDismissed)
	{
		return false;
	}

	return Context.bEnabledOnGameMode && !Context.bSkipRequested;
}

bool FMainMenuLogic::NeedsTravel(FName LoadedLevelId, bool bLoadedAsCampaign, FName ChosenLevelId, bool bChosenAsCampaign)
{
	return LoadedLevelId != ChosenLevelId || bLoadedAsCampaign != bChosenAsCampaign;
}

FString FMainMenuLogic::FormatControlsHint(const TArray<FKey>& MoveKeys, const TArray<FKey>& JumpKeys, const TArray<FKey>& DashKeys, const TArray<FKey>& PauseKeys, const TArray<FKey>& SlideKeys)
{
	TArray<FString> Parts;

	// Every move key; the first keyboard key of the others. A mapping that has all of W, A, S and D is
	// shown as exactly "W A S D", whatever order the keys are mapped in and whatever else is mapped too.
	TArray<FString> Move = KeyboardKeyNames(MoveKeys);
	const TArray<FString> Wasd = { TEXT("W"), TEXT("A"), TEXT("S"), TEXT("D") };
	if (Wasd.FilterByPredicate([&Move](const FString& Name) { return Move.Contains(Name); }).Num() == Wasd.Num())
	{
		Move = Wasd;
	}

	if (!Move.IsEmpty())
	{
		Parts.Add(FString::Printf(TEXT("Move: %s"), *FString::Join(Move, TEXT(" "))));
	}

	auto AddFirst = [&Parts](const TCHAR* Action, const TArray<FKey>& Keys)
	{
		const TArray<FString> Names = KeyboardKeyNames(Keys);
		if (!Names.IsEmpty())
		{
			Parts.Add(FString::Printf(TEXT("%s: %s"), Action, *Names[0]));
		}
	};

	AddFirst(TEXT("Jump"), JumpKeys);
	AddFirst(TEXT("Dash"), DashKeys);
	AddFirst(TEXT("Slide"), SlideKeys);
	AddFirst(TEXT("Pause"), PauseKeys);

	if (Parts.IsEmpty())
	{
		return TEXT("Move: W A S D    Jump: Space Bar    Dash: Left Shift");
	}

	return FString::Join(Parts, TEXT("    "));
}

FString FMainMenuLogic::FormatReturnHint(const TArray<FKey>& Keys)
{
	const TArray<FString> Names = KeyboardKeyNames(Keys);
	return Names.IsEmpty() ? FString() : FString::Printf(TEXT("%s  -  Main Menu"), *Names[0]);
}

bool FMainMenuLogic::IsSkipRequested()
{
	return CVarSkipMainMenu.GetValueOnAnyThread() != 0;
}

void FMainMenuLogic::SetSkipRequested(bool bSkip)
{
	CVarSkipMainMenu->Set(bSkip ? 1 : 0, ECVF_SetByConsole);
}
