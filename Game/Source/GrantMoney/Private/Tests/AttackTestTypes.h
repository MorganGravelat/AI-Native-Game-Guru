// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AutoAttackComponent.h"
#include "AttackTestTypes.generated.h"

/**
 * Test helper only (SCRUM-X4). UAutoAttackComponent is abstract, so this is the smallest concrete attack:
 * it does nothing but count the calls the base class makes, which is what the base class tests check.
 */
UCLASS(Transient, NotBlueprintable, HideDropdown)
class UTestAutoAttackComponent : public UAutoAttackComponent
{
	GENERATED_BODY()

public:
	int32 TickAttackCount = 0;
	int32 ActivatedCount = 0;
	int32 DeactivatedCount = 0;
	int32 LevelChangedCount = 0;
	int32 LastOldLevel = 0;
	int32 LastNewLevel = 0;

	UStaticMeshComponent* MakeVisual(UStaticMesh* Mesh) { return CreateVisualMesh(Mesh, nullptr, FLinearColor::Red); }

protected:
	virtual void TickAttack(float DeltaSeconds) override { ++TickAttackCount; }
	virtual void OnAttackActivated() override { ++ActivatedCount; }
	virtual void OnAttackDeactivated() override { ++DeactivatedCount; }

	virtual void OnLevelChanged(int32 OldLevel, int32 NewLevel) override
	{
		++LevelChangedCount;
		LastOldLevel = OldLevel;
		LastNewLevel = NewLevel;
	}
};
