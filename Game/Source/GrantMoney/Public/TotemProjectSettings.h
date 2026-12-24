// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TotemOffer.h"
#include "TotemProjectSettings.generated.h"

/**
 * The totem menu's powerups, rarities and refreshes, in the Editor under Edit > Project Settings > Game >
 * Totem Powerups. Changes are saved to DefaultGame.ini and count from the next totem, during Play too.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Totem Powerups"))
class GRANTMONEY_API UTotemProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Totems", meta = (ShowOnlyInnerProperties))
	FTotemOfferSettings Totems;
};
