// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyBase.h"
#include "FlyerEnemy.generated.h"

class UAnimSequenceBase;

/**
 * The Flyer (SCRUM-X3): fast, fragile, and in the air. It dies to a single starter-weapon orb.
 *
 * It flies (the movement component's Flying mode, so no gravity and no climbing) straight at the player
 * at HoverHeight above the ground, following hills by asking for the ground height under and just ahead of
 * itself, so terrain never stops it. Inside SwoopRange it dips to the player's height, and it only hurts on
 * contact once it is actually level with the player (ContactVerticalReach), not while passing overhead.
 * It passes through other enemies instead of queueing behind them.
 *
 * The player's orbs aim at the middle of the target in 3D, so a hovering flyer is hit normally. When
 * spawned by an AEnemySpawner it hatches out of the ground like every other enemy, then lifts off. Its
 * drops always land on the ground (bDropPickupsOnGround). Everything else is AEnemyBase.
 *
 * It looks like a bat (SCRUM-X13): SK_Bat with one looping wing beat, A_Bat_Fly, made in Blender because the
 * model came without clips. It plays through the stepped player like every other character.
 */
UCLASS()
class GRANTMONEY_API AFlyerEnemy : public AEnemyBase
{
	GENERATED_BODY()

public:
	AFlyerEnemy();

	virtual void Tick(float DeltaTime) override;

	// Height of the flyer's centre above the ground while cruising.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Hover", meta = (ClampMin = "0.0", Units = "cm"))
	float HoverHeight = 170.0f;

	// Within this distance of the target it starts dropping to the target's height; at half of it, it is level.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Hover", meta = (ClampMin = "0.0", Units = "cm"))
	float SwoopRange = 500.0f;

	// Fastest it climbs or dives.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Hover", meta = (ClampMin = "0.0", Units = "cm/s"))
	float VerticalSpeed = 450.0f;

	// How eagerly it closes a height gap: vertical speed per cm of gap, up to VerticalSpeed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Hover", meta = (ClampMin = "0.0"))
	float VerticalGain = 5.0f;

	// It also checks the ground this far ahead, and flies at the higher of the two, so it rises before a hill.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Hover", meta = (ClampMin = "0.0", Units = "cm"))
	float TerrainLookAhead = 150.0f;

	// Its centre never comes closer to the ground than this.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Hover", meta = (ClampMin = "0.0", Units = "cm"))
	float MinGroundClearance = 40.0f;

	// Its touch only hurts when its centre is within this height of the target's centre.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Combat", meta = (ClampMin = "0.0", Units = "cm"))
	float ContactVerticalReach = 90.0f;

	// The wing beat, looping.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Animation")
	TObjectPtr<UAnimSequenceBase> FlyAnimation;

	// Speed of the wing beat. 1 = one beat in 0.53 s.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Animation", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float FlapRate = 1.0f;

	// The body bobs up and down by this much. Visual only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Visual", meta = (ClampMin = "0.0", Units = "cm"))
	float BobAmplitude = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flyer|Visual", meta = (ClampMin = "0.0", Units = "Hz"))
	float BobFrequency = 1.5f;

	// The height (world Z of its centre) it is trying to fly at right now.
	double ComputeDesiredZ();

protected:
	virtual void BeginPlay() override;
	virtual bool CanDealContactDamage() const override;
	virtual USceneComponent* GetEmergenceVisual() const override { return VisualRoot; }

	UPROPERTY(VisibleAnywhere, Category = "Flyer")
	TObjectPtr<USceneComponent> VisualRoot;

private:
	FVector RestBodyLocation = FVector::ZeroVector;
	float BobPhase = 0.0f;
};
