// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "RangedEnemyBase.h"
#include "SpitterEnemy.generated.h"

class AGroundTelegraphAttack;
class UAnimSequenceBase;

// What the Mole is doing (SCRUM-X13).
enum class EMoleState : uint8
{
	// Above ground, walking toward the target.
	Walking,
	// Putting its head into the ground and sinking (Dog Eat clip).
	Digging,
	// In the ground, turning to face the target and firing the barrel on its back.
	Burrowed,
	// Coming back out, up on its haunches (Wolf Alert clip).
	Surfacing,
	// Running away from a target that came too close.
	Fleeing
};

struct GRANTMONEY_API FMoleSettings
{
	// Closer than this and it gets out of the ground and runs.
	float PanicDistance = 750.0f;
	// It digs in once it is this close, or closer.
	float DigDistance = 1900.0f;
	// It runs away until it is this far, then digs in again.
	float FleeToDistance = 1400.0f;
	// Further than this while in the ground and it comes out to walk closer.
	float LeaveDistance = 2500.0f;
	float DigSeconds = 0.8f;
	float SurfaceSeconds = 0.9f;
	// A run never lasts longer than this before it digs in where it is.
	float MaxFleeSeconds = 4.0f;
};

/** The Mole's choices, apart from the actor so tests can check every rule. */
struct GRANTMONEY_API FMoleBehaviour
{
	// The state to be in now. StateSeconds is how long it has been in Current, Distance is the flat distance
	// to the target and bHasTarget whether there is one at all.
	static EMoleState Next(EMoleState Current, float StateSeconds, float Distance, bool bHasTarget, const FMoleSettings& Settings);

	// How far into the ground the body is, 0 (standing on it) to 1 (BurrowDepth down).
	static float GetSinkAlpha(EMoleState State, float StateSeconds, const FMoleSettings& Settings, float RiseSeconds);
};

/**
 * The Mole artillery (SCRUM-X3, model SCRUM-X13). Still called the Spitter in code so spawners, level mixes
 * and the debug command keep working ("Mole" also works for GrantMoney.SpawnEnemy).
 *
 * It walks in (Dog Walk) until it is DigDistance from the player, digs into the ground (Dog Eat), and fires
 * from there: it turns to face the player and each shot puts a red circle right under the player (no lead
 * by default), so standing still gets you hit. The circle sits on whatever the player stands on, a rock or
 * a wall top included, not on the ground underneath it. If the player comes within PanicDistance it comes
 * back out (Wolf Alert) and runs away (Dog Run) at FleeSpeed, twice its walk, until it is FleeToDistance
 * away, then digs in again. It only fires while in the ground.
 *
 * Each shot: a short aim (ARangedEnemyBase), then the circle appears and fills over SpitFuseSeconds while a
 * shell arcs toward it; when full, everything in it takes SpitDamage once (AGroundTelegraphAttack).
 */
UCLASS()
class GRANTMONEY_API ASpitterEnemy : public ARangedEnemyBase
{
	GENERATED_BODY()

public:
	ASpitterEnemy();

	virtual void Tick(float DeltaTime) override;

	// Seconds from the circle appearing to the shot landing. Also the time the aim looks ahead.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.1", Units = "s"))
	float SpitFuseSeconds = 1.4f;

	// Radius of the circle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "1.0", Units = "cm"))
	float SpitRadius = 170.0f;

	// Damage to the player if they are in the circle when it fills.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.0"))
	float SpitDamage = 15.0f;

	// How much of the player's movement the aim allows for. 0 (the Mole's way) = right on top of where they
	// are; 1 = at exactly where they will be if they keep going.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float SpitLeadStrength = 0.0f;

	// The aim never leads further than this from the player. 0 = no limit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.0", Units = "cm"))
	float SpitMaxLeadDistance = 900.0f;

	// The circle. Make a Blueprint child of AGroundTelegraphAttack to change its look and sounds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit")
	TSubclassOf<AGroundTelegraphAttack> TelegraphClass;

	// Closer than this and it comes out of the ground and runs.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.0", Units = "cm"))
	float PanicDistance = 750.0f;

	// It digs in once the player is this close.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.0", Units = "cm"))
	float DigDistance = 1900.0f;

	// A run away ends this far from the player.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.0", Units = "cm"))
	float FleeToDistance = 1400.0f;

	// Running-away speed. The walk in is MoveSpeed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.0", Units = "cm/s"))
	float FleeSpeed = 400.0f;

	// Longest run before it digs in wherever it is.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.1", Units = "s"))
	float MaxFleeSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.1", Units = "s"))
	float DigSeconds = 0.8f;

	// Coming out, the alert pose included. A player who reaches it can hit it before it runs.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.1", Units = "s"))
	float SurfaceSeconds = 0.9f;

	// Of SurfaceSeconds, the part spent rising out of the ground.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.05", Units = "s"))
	float RiseSeconds = 0.35f;

	// How deep the body goes. With the lean (BurrowTiltPitch) its barrel and the top of its back stay above the
	// ground and its head stays under it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.0", Units = "cm"))
	float BurrowDepth = 85.0f;

	// Turning speed in the ground.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.0", Units = "deg"))
	float BurrowedTurnRate = 240.0f;

	// In the ground the body leans back this much (nose up, tail down), so the barrel on its back points up
	// into the air. It leans as it sinks and straightens as it comes out.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Mole", meta = (ClampMin = "0.0", ClampMax = "60.0", Units = "deg"))
	float BurrowTiltPitch = 30.0f;

	// The body tips back this much more when the barrel fires, then settles.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Visual", meta = (Units = "deg"))
	float RecoilPitch = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Visual", meta = (ClampMin = "0.01", Units = "s"))
	float RecoilSeconds = 0.3f;

	// How strongly the body glows AimColor while it aims.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Visual", meta = (ClampMin = "0.0"))
	float AimGlow = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation")
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation")
	TObjectPtr<UAnimSequenceBase> WalkAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation")
	TObjectPtr<UAnimSequenceBase> RunAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation")
	TObjectPtr<UAnimSequenceBase> DigAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation")
	TObjectPtr<UAnimSequenceBase> BurrowedAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation")
	TObjectPtr<UAnimSequenceBase> AlertAnimation;

	// Ground speed the walk clip is made for (it plays faster or slower to match). Twice the clip's own, as the
	// model is shown twice as big and takes strides twice as long.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkAnimationSpeed = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float RunAnimationSpeed = 800.0f;

	// Where the next shot would land right now: under the player (or ahead of them, with a lead), kept on the
	// map, on top of whatever they stand on.
	FVector ComputeSpitTarget(const AActor* TargetActor);

	// The most recent circle this spitter made (null once it has gone).
	AGroundTelegraphAttack* GetLastTelegraph() const { return LastTelegraph.Get(); }

	EMoleState GetMoleState() const { return MoleState; }
	FMoleSettings GetMoleSettings() const;

	// Moves the state on by this much game time. Tick calls it; tests call it directly.
	void AdvanceMole(float DeltaSeconds);

	// The direction and speed it wants to move this frame.
	FVector GetWantedMoveDirection() const { return GetMoveDirection(); }
	float GetWantedMoveSpeed() const { return GetDesiredMoveSpeed(); }

	// The clip on screen now.
	const UAnimSequenceBase* GetPlayingAnimation() const { return PlayingAnimation; }

	// How far the body is sunk into the ground now (cm, 0 = standing on it).
	float GetSinkDepth() const;

	// How far it leans back now (degrees, 0 = level).
	float GetBurrowTilt() const;

protected:
	virtual void BeginPlay() override;
	virtual void FireShot(AActor* TargetActor) override;
	virtual FVector GetMoveDirection() const override;
	virtual float GetDesiredMoveSpeed() const override;
	virtual bool CanStartAim() const override { return MoleState == EMoleState::Burrowed; }
	virtual float GetFacingTurnRate() const override;
	virtual USceneComponent* GetEmergenceVisual() const override { return VisualRoot; }

	UPROPERTY(VisibleAnywhere, Category = "Spitter")
	TObjectPtr<USceneComponent> VisualRoot;

private:
	void UpdateVisual(float DeltaSeconds);
	void Play(UAnimSequenceBase* Animation, bool bLoop, float PlayRate);
	// Away from the target, or as close to that as the map and walls allow. Zero if every way is shut.
	FVector FindFleeDirection() const;

	EMoleState MoleState = EMoleState::Walking;
	float StateSeconds = 0.0f;
	float RecoilElapsed = -1.0f;
	FVector FleeDirection = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<const UAnimSequenceBase> PlayingAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	UPROPERTY(Transient)
	TWeakObjectPtr<AGroundTelegraphAttack> LastTelegraph;
};
