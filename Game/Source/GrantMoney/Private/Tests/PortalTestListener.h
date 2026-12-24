// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Portal.h"
#include "UObject/Object.h"
#include "PortalTestListener.generated.h"

/**
 * Test helper only. Records the portal events it receives, because dynamic delegates can bind only to
 * UFUNCTIONs, not to lambdas inside a test.
 */
UCLASS(Transient, NotBlueprintable, HideDropdown)
class UPortalTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnOpened(APortal* Portal)
	{
		++OpenedCount;
		LastPortal = Portal;
	}

	UFUNCTION()
	void OnEntered(APortal* Portal, AActor* Traveller)
	{
		++EnteredCount;
		LastPortal = Portal;
		LastTraveller = Traveller;
	}

	int32 OpenedCount = 0;
	int32 EnteredCount = 0;

	UPROPERTY(Transient)
	TObjectPtr<APortal> LastPortal;

	UPROPERTY(Transient)
	TObjectPtr<AActor> LastTraveller;
};
