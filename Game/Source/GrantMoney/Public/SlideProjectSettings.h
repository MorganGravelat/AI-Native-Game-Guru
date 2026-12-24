// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SlideLogic.h"
#include "SlideProjectSettings.generated.h"

/**
 * The slide's numbers, in the Editor under Edit > Project Settings > Game > Player Slide. The player has no Blueprint to
 * edit them on. Changes are saved to DefaultGame.ini and work at once, during Play too.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Player Slide"))
class GRANTMONEY_API USlideProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Slide", meta = (ShowOnlyInnerProperties))
	FSlideSettings Slide;
};
