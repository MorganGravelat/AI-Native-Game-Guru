// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "RunController.h"

/**
 * Who may open or close which screen, as pure rules. AMapCameraPlayerController asks these before it
 * pauses, unpauses or changes the input mode, so the pause menu, the level-up choice and the Game Over /
 * Victory screens cannot undo each other:
 *  - A finished run (Won, Lost or LevelComplete, or a result screen already showing) accepts no pause menu and no
 *    upgrade choice, and nothing may unpause it: only Restart and Quit leave that screen.
 *  - A level-up choice is a forced decision, so the pause menu cannot be opened over it.
 *  - A totem's powerup menu (SCRUM-X10) is a forced decision too. If a level-up comes at the same moment,
 *    the level-up is answered first and the totem menu follows.
 *  - The main menu (SCRUM-X6) holds the run back: while it is up the run does not start and there is
 *    nothing to pause. It can be returned to only from the pause menu or a result screen.
 */
struct GRANTMONEY_API FRunUiPolicy
{
	// Won, Lost or LevelComplete (the player is on their way through the portal, SCRUM-X5): nothing may
	// pause, resume or open a choice any more. PortalPhase is not terminal: the run is still being played.
	static bool IsTerminal(EGrantMoneyRunState State);

	// Only Won and Lost show the result screen. LevelComplete loads the next level instead.
	static bool ShowsResultScreen(EGrantMoneyRunState State);

	// The game mode starts the run (the clock, and with it enemy spawning) only when this is true: the
	// map and the player being ready is not enough while the main menu is still up (SCRUM-X6).
	static bool CanStartRun(bool bMainMenuBlocking);

	// bRunFinished: the run state is terminal or a result screen is showing. Never over the main menu.
	static bool CanOpenPauseMenu(bool bRunFinished, bool bLevelUpShowing, bool bMainMenuShowing = false);

	// "Back to the main menu" (the M shortcut, an optional Main Menu button) is offered on the pause menu
	// and on the Game Over / Victory screen, and nowhere else: not during play, and not on the menu itself.
	static bool CanReturnToMainMenu(bool bPauseMenuOpen, bool bResultShowing, bool bMainMenuShowing);

	// A level-up choice is refused once the run is finished.
	static bool CanShowLevelUp(bool bRunFinished);

	// The pause menu's Resume may unpause only if the run is still going and no level-up choice needs the pause.
	static bool CanResumeFromPauseMenu(bool bRunFinished, bool bLevelUpShowing);

	// Closing the level-up choice returns to gameplay only if nothing else (a finished run, a totem menu
	// waiting its turn) owns the pause and input.
	static bool ShouldReturnToGameplayAfterLevelUp(bool bRunFinished, bool bTotemOfferWaiting = false);

	// The totem menu shows now, or waits for the level-up choice on screen. Never once the run is finished.
	static bool CanShowTotemOffer(bool bRunFinished, bool bLevelUpShowing);
};
