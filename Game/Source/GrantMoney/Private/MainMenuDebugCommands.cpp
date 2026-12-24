// Fill out your copyright notice in the Description page of Project Settings.

// NO-TEST: dev-only console command glue (forwards to AGrantMoneyGameMode::ReturnToMainMenu, whose state
// change is tested through PrepareReturnToMainMenu in MainMenuGateTests.cpp; the map load itself cannot run
// in a test). Compiled out of shipping builds. GrantMoney.SkipMainMenu is a console variable and lives in
// MainMenuLogic.cpp.

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "GrantMoneyGameMode.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// "GrantMoney.MainMenu": back to the main menu from anywhere in a run.
	FAutoConsoleCommandWithWorldAndArgs GMainMenuCommand(
		TEXT("GrantMoney.MainMenu"),
		TEXT("Dev only. Ends the current run and reloads the map into the main menu (a fresh campaign on Grassy Plains). Works even when GrantMoney.SkipMainMenu is 1."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyGameMode* GameMode = World ? Cast<AGrantMoneyGameMode>(World->GetAuthGameMode()) : nullptr;
			if (!GameMode)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.MainMenu: only works while the game is running (Play In Editor)."));
				return;
			}

			GameMode->ReturnToMainMenu();
		}));
}

#endif
