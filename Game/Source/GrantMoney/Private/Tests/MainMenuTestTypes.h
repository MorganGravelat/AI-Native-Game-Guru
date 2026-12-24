// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GrantMoneyGameMode.h"
#include "MainMenuTestTypes.generated.h"

/**
 * Test helper only. A game mode whose "is the map built and is there a player?" answer the test sets, so
 * the main menu's hold on the run start can be tested in a world with no map and no player controller.
 */
UCLASS(Transient, NotBlueprintable, HideDropdown)
class ATestMainMenuGameMode : public AGrantMoneyGameMode
{
	GENERATED_BODY()

public:
	bool bTestRunReady = true;

	void ExposedPrepareRun() { PrepareRun(); }
	void ExposedCheckRunReady() { CheckRunReady(); }

protected:
	virtual bool IsRunReady(FString& OutReason) const override
	{
		OutReason = TEXT("the test says the level is not ready");
		return bTestRunReady;
	}
};
