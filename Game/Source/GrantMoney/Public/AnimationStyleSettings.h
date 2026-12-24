// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AnimationStyleSettings.generated.h"

/**
 * The retro look of every character animation (SCRUM-X13), in the Editor under Edit > Project Settings > Game >
 * Animation Style. Changes are saved to DefaultGame.ini and work at once, during Play too.
 *
 * Only the picture is stepped: movement, collision, aiming and animation timing stay at full speed.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Animation Style"))
class GRANTMONEY_API UAnimationStyleSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Off = smooth animation, as imported.
	UPROPERTY(Config, EditAnywhere, Category = "Stepped Poses")
	bool bSteppedPoses = true;

	// Poses shown per second. 15 is slightly choppy, 10 to 12 clearly retro, 6 to 8 very stiff.
	UPROPERTY(Config, EditAnywhere, Category = "Stepped Poses", meta = (EditCondition = "bSteppedPoses", ClampMin = "1.0", ClampMax = "60.0"))
	float PosesPerSecond = 12.0f;

	// The same, for attacks.
	UPROPERTY(Config, EditAnywhere, Category = "Stepped Poses", meta = (EditCondition = "bSteppedPoses", ClampMin = "1.0", ClampMax = "60.0"))
	float AttackPosesPerSecond = 10.0f;

	// Slimes and the slime boss have no animations: their bounce is a shape worked out in code. This holds it
	// between steps too, at the same two rates.
	UPROPERTY(Config, EditAnywhere, Category = "Stepped Poses", meta = (EditCondition = "bSteppedPoses"))
	bool bStepSlimeBounce = true;

	// Poses per second to show now. 0 = every frame.
	float GetPoseRate(bool bAttack) const { return !bSteppedPoses ? 0.0f : (bAttack ? AttackPosesPerSecond : PosesPerSecond); }

	// How long a character takes to ease from one animation into the next. 0 = snap.
	UPROPERTY(Config, EditAnywhere, Category = "Transitions", meta = (ClampMin = "0.0", ClampMax = "1.0", Units = "s"))
	float BlendSeconds = 0.12f;

	// The same, for the player coming up out of a slide, on the ground or off an edge.
	UPROPERTY(Config, EditAnywhere, Category = "Transitions", meta = (ClampMin = "0.0", ClampMax = "1.0", Units = "s"))
	float SlideExitBlendSeconds = 0.3f;

	// The same, for the player tipping over into a long fall, and for running on out of a landing.
	UPROPERTY(Config, EditAnywhere, Category = "Transitions", meta = (ClampMin = "0.0", ClampMax = "1.0", Units = "s"))
	float FallBlendSeconds = 0.25f;
};
