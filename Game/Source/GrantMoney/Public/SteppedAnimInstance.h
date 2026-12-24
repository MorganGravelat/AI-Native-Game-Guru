// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "SteppedAnimInstance.generated.h"

class UAnimationAsset;
class USkeletalMeshComponent;

// Decides when a stepped animation shows its next pose. Plain numbers, no world.
struct GRANTMONEY_API FSteppedPoseClock
{
	// Moves on by real time. True when a new pose is due. A rate of 0 or less means every frame.
	bool Advance(float DeltaSeconds, float PosesPerSecond);

	// The next pose is due a full step from now, or sooner by HeadStart seconds.
	void Restart(float HeadStart = 0.0f) { SecondsSincePose = HeadStart; }

private:
	float SecondsSincePose = 0.0f;
};

/**
 * Plays one animation at a time with the project's retro look (UAnimationStyleSettings): each pose is held until the
 * next is due, and a change of animation eases from the pose on screen instead of snapping.
 *
 * The animation's own time runs on normally underneath, so its length, play rate and notifies are those of the
 * asset, and no asset has to be edited. Every character plays its animations through Play, which is what makes the
 * look apply to new ones too. A character with its own Animation Blueprint does not go through here.
 */
UCLASS(Transient)
class GRANTMONEY_API USteppedAnimInstance : public UAnimSingleNodeInstance
{
	GENERATED_BODY()

public:
	// Plays Animation on Mesh from its start. BlendSeconds below 0 uses the project's setting. Returns the instance,
	// or null if the component has no model.
	static USteppedAnimInstance* Play(USkeletalMeshComponent* Mesh, UAnimationAsset* Animation, bool bLoop, float PlayRate = 1.0f, bool bAttack = false, float BlendSeconds = -1.0f);

	// Jumps to Seconds and shows that pose at the next update without waiting for the step: for the moment of a hit
	// or a throw.
	void ShowPoseAt(float Seconds);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
