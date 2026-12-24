// Fill out your copyright notice in the Description page of Project Settings.

#include "SteppedAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "AnimationStyleSettings.h"
#include "Components/SkeletalMeshComponent.h"

bool FSteppedPoseClock::Advance(float DeltaSeconds, float PosesPerSecond)
{
	if (PosesPerSecond <= 0.0f)
	{
		SecondsSincePose = 0.0f;
		return true;
	}

	// The small tolerance keeps rounding from pushing a pose a whole frame later.
	const float StepSeconds = 1.0f / PosesPerSecond;
	SecondsSincePose += FMath::Max(0.0f, DeltaSeconds);
	if (SecondsSincePose < StepSeconds - UE_KINDA_SMALL_NUMBER)
	{
		return false;
	}

	// Keep the remainder, so the average rate is right at any frame rate.
	SecondsSincePose = FMath::Max(0.0f, FMath::Fmod(SecondsSincePose + UE_KINDA_SMALL_NUMBER, StepSeconds) - UE_KINDA_SMALL_NUMBER);
	return true;
}

namespace
{
	struct FSteppedAnimInstanceProxy : public FAnimSingleNodeInstanceProxy
	{
		explicit FSteppedAnimInstanceProxy(UAnimInstance* InAnimInstance)
			: FAnimSingleNodeInstanceProxy(InAnimInstance)
		{
		}

		void BeginAnimation(bool bInAttack, float InBlendSeconds)
		{
			bAttack = bInAttack;
			BlendFrom = Shown;
			BlendDuration = BlendFrom.Num() > 0 ? FMath::Max(0.0f, InBlendSeconds) : 0.0f;
			BlendElapsed = 0.0f;
			ShowNextPoseNow();
		}

		void ShowNextPoseNow()
		{
			bPoseDue = true;
			Clock.Restart();
		}

		virtual void Initialize(UAnimInstance* InAnimInstance) override
		{
			FAnimSingleNodeInstanceProxy::Initialize(InAnimInstance);

			// Possibly another model: none of the kept poses fit it.
			Held.Reset();
			Shown.Reset();
			BlendFrom.Reset();
			BlendDuration = 0.0f;
			bPoseDue = true;
		}

		// Game thread, before the animation's time moves on.
		virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
		{
			FAnimSingleNodeInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

			bPoseDue |= Clock.Advance(DeltaSeconds, GetDefault<UAnimationStyleSettings>()->GetPoseRate(bAttack));
			BlendElapsed += DeltaSeconds;
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			const int32 BoneCount = Output.Pose.GetNumBones();
			if (bPoseDue || Held.Num() != BoneCount)
			{
				FAnimSingleNodeInstanceProxy::Evaluate(Output);
				Held = TArray<FTransform>(Output.Pose.GetBones());
				HeldCurve.CopyFrom(Output.Curve);
				bPoseDue = false;
			}
			else
			{
				Output.Curve.CopyFrom(HeldCurve);
			}

			const bool bBlending = BlendElapsed < BlendDuration && BlendFrom.Num() == BoneCount;
			const float Alpha = bBlending ? FMath::SmoothStep(0.0f, 1.0f, BlendElapsed / BlendDuration) : 1.0f;
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				FTransform& Result = Output.Pose[Bone];
				Result = Held[Bone.GetInt()];
				if (bBlending)
				{
					Result.Blend(BlendFrom[Bone.GetInt()], Held[Bone.GetInt()], Alpha);
				}
			}

			Shown = TArray<FTransform>(Output.Pose.GetBones());
			return true;
		}

	private:
		FSteppedPoseClock Clock;
		bool bAttack = false;
		bool bPoseDue = true;
		float BlendDuration = 0.0f;
		float BlendElapsed = 0.0f;

		// The animation's pose being held, what was last on screen, and what the present blend started from.
		TArray<FTransform> Held;
		TArray<FTransform> Shown;
		TArray<FTransform> BlendFrom;
		FBlendedHeapCurve HeldCurve;
	};
}

FAnimInstanceProxy* USteppedAnimInstance::CreateAnimInstanceProxy()
{
	return new FSteppedAnimInstanceProxy(this);
}

USteppedAnimInstance* USteppedAnimInstance::Play(USkeletalMeshComponent* Mesh, UAnimationAsset* Animation, bool bLoop, float PlayRate, bool bAttack, float BlendSeconds)
{
	if (!Mesh || !Animation || !Mesh->GetSkeletalMeshAsset())
	{
		return nullptr;
	}

	// Does nothing when it is already the one in use.
	Mesh->SetAnimInstanceClass(StaticClass());
	USteppedAnimInstance* Instance = Cast<USteppedAnimInstance>(Mesh->GetAnimInstance());
	if (!Instance)
	{
		return nullptr;
	}

	Instance->SetAnimationAsset(Animation, bLoop, PlayRate);
	Instance->SetPosition(0.0f, false);
	Instance->SetPlaying(true);
	Instance->GetProxyOnGameThread<FSteppedAnimInstanceProxy>().BeginAnimation(bAttack, BlendSeconds >= 0.0f ? BlendSeconds : GetDefault<UAnimationStyleSettings>()->BlendSeconds);
	return Instance;
}

void USteppedAnimInstance::ShowPoseAt(float Seconds)
{
	SetPosition(Seconds, false);
	GetProxyOnGameThread<FSteppedAnimInstanceProxy>().ShowNextPoseNow();
}
