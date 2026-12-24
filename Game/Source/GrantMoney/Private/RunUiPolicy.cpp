// Fill out your copyright notice in the Description page of Project Settings.

#include "RunUiPolicy.h"

bool FRunUiPolicy::IsTerminal(EGrantMoneyRunState State)
{
	return ARunController::IsFinalState(State);
}

bool FRunUiPolicy::ShowsResultScreen(EGrantMoneyRunState State)
{
	return State == EGrantMoneyRunState::Won || State == EGrantMoneyRunState::Lost;
}

bool FRunUiPolicy::CanStartRun(bool bMainMenuBlocking)
{
	return !bMainMenuBlocking;
}

bool FRunUiPolicy::CanOpenPauseMenu(bool bRunFinished, bool bLevelUpShowing, bool bMainMenuShowing)
{
	return !bRunFinished && !bLevelUpShowing && !bMainMenuShowing;
}

bool FRunUiPolicy::CanReturnToMainMenu(bool bPauseMenuOpen, bool bResultShowing, bool bMainMenuShowing)
{
	return !bMainMenuShowing && (bPauseMenuOpen || bResultShowing);
}

bool FRunUiPolicy::CanShowLevelUp(bool bRunFinished)
{
	return !bRunFinished;
}

bool FRunUiPolicy::CanResumeFromPauseMenu(bool bRunFinished, bool bLevelUpShowing)
{
	return !bRunFinished && !bLevelUpShowing;
}

bool FRunUiPolicy::ShouldReturnToGameplayAfterLevelUp(bool bRunFinished, bool bTotemOfferWaiting)
{
	return !bRunFinished && !bTotemOfferWaiting;
}

bool FRunUiPolicy::CanShowTotemOffer(bool bRunFinished, bool bLevelUpShowing)
{
	return !bRunFinished && !bLevelUpShowing;
}
