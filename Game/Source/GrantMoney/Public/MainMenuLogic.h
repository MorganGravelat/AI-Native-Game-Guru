// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

struct FGrantMoneyLevelDefinition;

/**
 * One line of the main menu's level list (SCRUM-X6): a level, what the button says, and whether choosing
 * it starts the three-level campaign on that level or plays the level on its own.
 */
struct GRANTMONEY_API FMainMenuLevelEntry
{
	// The level's Id (UGrantMoneyLevelSelection).
	FName LevelId = NAME_None;

	// The level's display name from its definition ("Grassy Plains").
	FText DisplayName;

	// What the button reads ("Level 2: Desert", "Highlands  (experimental)").
	FString Label;

	// True = one of the campaign's levels: choosing it starts the campaign there (StartCampaignAt).
	// False = a level outside the campaign: it is played on its own (StartSingleLevel).
	bool bCampaign = false;

	// 1-based position in the campaign, 0 for a level outside it.
	int32 CampaignNumber = 0;

	// A level outside the campaign is shown as experimental.
	bool bExperimental = false;
};

/**
 * Whether the menu has been left once this game session. Lives on the game instance (UGrantMoneyCampaign
 * holds it), so it survives the map reloads of Restart and of portal travel and the menu is shown once.
 */
struct GRANTMONEY_API FMainMenuSession
{
	// The player has chosen something on the menu this session.
	bool bDismissed = false;

	// Someone asked to go back to the menu (GrantMoney.MainMenu, the Main Menu shortcut): the next map
	// load shows it even if it was dismissed before, and even if it is switched off for development.
	bool bRequested = false;

	void MarkDismissed() { bDismissed = true; bRequested = false; }
	void RequestMenu() { bRequested = true; }
};

/** Everything the "show the menu when this map starts?" rule looks at. */
struct GRANTMONEY_API FMainMenuStartContext
{
	// AGrantMoneyGameMode::bShowMainMenuOnStart.
	bool bEnabledOnGameMode = true;

	// The GrantMoney.SkipMainMenu console variable.
	bool bSkipRequested = false;

	FMainMenuSession Session;

	// There is a local player whose controller can show the menu.
	bool bHasMenuCapablePlayer = false;

	// An automation test, a commandlet, a dedicated server or a process that cannot draw.
	bool bHeadless = false;
};

// What choosing a level on the menu led to.
enum class EMainMenuStartResult : uint8
{
	// Nothing happened: the menu is not up, or the level is not known.
	Refused,
	// The level already loaded behind the menu is the one chosen: the menu closed and the run starts here.
	StartedHere,
	// A different level was chosen: it is now the campaign's level and the map must be loaded again.
	NeedsTravel
};

/** The main menu's rules as pure functions (SCRUM-X6). No world access, so they can be unit tested. */
struct GRANTMONEY_API FMainMenuLogic
{
	// The level list: the campaign's levels in campaign order, then every other defined level marked
	// experimental. A campaign Id with no definition is left out.
	static TArray<FMainMenuLevelEntry> BuildLevelEntries(const TArray<FGrantMoneyLevelDefinition>& Definitions, const TArray<FName>& CampaignOrder);

	// What Play starts: the campaign's first level. False if Entries has no campaign level (then the
	// first entry of any kind is returned, and false only for an empty list).
	static bool FindPlayEntry(const TArray<FMainMenuLevelEntry>& Entries, FMainMenuLevelEntry& OutEntry);

	// Shown when a map starts? Never in a headless process or without a player who can see it. Otherwise:
	// an explicit request always shows it; a menu already dismissed this session stays away (Restart,
	// portal travel); and a first load shows it unless it is switched off or skipped.
	static bool ShouldShowOnStart(const FMainMenuStartContext& Context);

	// The level loaded behind the menu is played without a reload only when it is the same level in the
	// same mode (campaign / on its own) as the one chosen.
	static bool NeedsTravel(FName LoadedLevelId, bool bLoadedAsCampaign, FName ChosenLevelId, bool bChosenAsCampaign);

	// "Move: W A S D    Jump: Space Bar    Dash: Left Shift    Slide: Left Ctrl    Pause: Escape". Gamepad keys are left
	// out; an action with no keyboard key is left out; a default line if nothing is known at all.
	static FString FormatControlsHint(const TArray<FKey>& MoveKeys, const TArray<FKey>& JumpKeys, const TArray<FKey>& DashKeys, const TArray<FKey>& PauseKeys, const TArray<FKey>& SlideKeys = TArray<FKey>());

	// "M  -  Main Menu" for the pause and result screens. Empty if Keys has no keyboard key.
	static FString FormatReturnHint(const TArray<FKey>& Keys);

	// The GrantMoney.SkipMainMenu console variable (0 = show the menu, 1 = skip it).
	static bool IsSkipRequested();
	static void SetSkipRequested(bool bSkip);
};
