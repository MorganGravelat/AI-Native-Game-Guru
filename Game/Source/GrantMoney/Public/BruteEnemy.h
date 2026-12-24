// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyAttackMath.h"
#include "EnemyBase.h"
#include "BruteEnemy.generated.h"

class AGroundTelegraphAttack;
class UAnimSequenceBase;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class USoundBase;
class UStaticMeshComponent;

/**
 * The Brute (SCRUM-X3), shown as an ogre (SCRUM-X13): slow, tough, and it belly-flops on you. Health, targeting, walking, climbing, contact
 * damage, death, drops and emergence all come from AEnemyBase; this class adds the leap.
 *
 * Leap (FBruteLeapState): when the target is between LeapMinRange and LeapMaxRange and the cooldown is
 * over, the brute stops and crouches for LeapWindupSeconds while a red circle (AGroundTelegraphAttack)
 * appears where it will land and starts filling. It then flies an arc to that spot. The circle starts just short
 * of the player (so the bodies do not overlap) and follows them at SlamChaseSpeed of their normal running speed
 * until the brute lands, always on the playable map. Standing still or turning back gets the player caught;
 * running straight out of it does not.
 * When it lands the circle goes off: everything in it is thrown away from the centre (SlamKnockbackSpeed /
 * SlamKnockbackUpSpeed). The slam does no damage by default (SlamDamage = 0): it only moves the player,
 * usually into the rest of the crowd. A dash that grants immunity dodges it unless bSlamDodgeableByDash is
 * turned off. After landing it stands still for LeapRecoverSeconds, then walks again. The landing also throws the
 * other enemies in the circle outward (bSlamKnocksBackEnemies), never hurting them, as the slime boss's slam does.
 *
 * Its look is one body-slam animation in three parts, each played at the speed that makes it fit its phase:
 * crouch to take-off (the windup), the flight (however long this leap is), and the belly flop and getting up (the
 * recovery). SlamTakeoffSeconds and SlamImpactSeconds say where the parts meet in the animation.
 *
 * While winding up or in the air its touch does no contact damage. It can be shot at any time.
 */
UCLASS()
class GRANTMONEY_API ABruteEnemy : public AEnemyBase
{
	GENERATED_BODY()

public:
	ABruteEnemy();

	virtual void Tick(float DeltaTime) override;

	// A Brute that is winding up, in the air or landing cannot be knocked out of its leap.
	virtual bool ApplyKnockback(FVector LaunchVelocity) override;

	// The target must be at least this far away for a leap (closer and it just walks and hits).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "cm"))
	float LeapMinRange = 350.0f;

	// The target must be within this distance for a leap. Also the furthest a leap travels.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "cm"))
	float LeapMaxRange = 1600.0f;

	// Seconds crouched, with the landing circle showing, before take-off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "s"))
	float LeapWindupSeconds = 0.7f;

	// Ground speed of the leap; the flight time is the distance divided by this, kept between the two limits below.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "1.0", Units = "cm/s"))
	float LeapHorizontalSpeed = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.05", Units = "s"))
	float LeapMinAirSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.05", Units = "s"))
	float LeapMaxAirSeconds = 1.6f;

	// How high above the straight line the arc peaks.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "cm"))
	float LeapApexHeight = 650.0f;

	// Seconds after landing before it walks again: the belly flop and getting up.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "s"))
	float LeapRecoverSeconds = 1.3f;

	// Seconds after recovering before the next leap.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "s"))
	float LeapCooldownSeconds = 5.0f;

	// Seconds after it finishes emerging before its first leap.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "s"))
	float FirstLeapDelaySeconds = 1.5f;

	// Extra gap left between the brute and where the target stood, on top of both bodies' radii.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "cm"))
	float LeapStandOff = 20.0f;

	// Radius of the slam circle around the landing spot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam", meta = (ClampMin = "1.0", Units = "cm"))
	float SlamRadius = 320.0f;

	// How fast the circle follows the player until the brute lands, as a part of the player's normal running speed
	// (the one they start a level with; upgrades do not count). 0 = it stays where it appeared.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float SlamChaseSpeed = 0.6f;

	// Damage the slam does. 0 (the default) = knockback only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam", meta = (ClampMin = "0.0"))
	float SlamDamage = 0.0f;

	// Speed the slam throws the player away from the landing spot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SlamKnockbackSpeed = 1100.0f;

	// Upward part of the throw.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SlamKnockbackUpSpeed = 550.0f;

	// When true (the default) a dash that grants immunity avoids the knockback, which rewards a well-timed dash.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam")
	bool bSlamDodgeableByDash = true;

	// When true (the default) the slam also throws other enemies in the circle outward, never damaging them.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam")
	bool bSlamKnocksBackEnemies = true;

	// The landing circle. Make a Blueprint child of AGroundTelegraphAttack to change its look and sounds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam")
	TSubclassOf<AGroundTelegraphAttack> TelegraphClass;

	// Played on the ground under him the moment he lands: a low-poly puff of dust and a few flying stones
	// (NS_OgreSlam, stepped at 12 frames a second like the animations). Empty = none.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam")
	TObjectPtr<UNiagaraSystem> SlamEffect;

	// Size of SlamEffect. 1 = made for the default slam circle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam", meta = (ClampMin = "0.1", ClampMax = "5.0"))
	float SlamEffectScale = 1.0f;

	// How many landing effects he has asked for and where the last one went (tests). Without graphics (the
	// headless test runs) Unreal spawns no particles, so the effect itself (GetLastSlamEffect) may be null.
	int32 GetSlamEffectsPlayed() const { return SlamEffectsPlayed; }
	const FVector& GetLastSlamEffectLocation() const { return LastSlamEffectLocation; }
	UNiagaraComponent* GetLastSlamEffect() const { return LastSlamEffect.Get(); }

	// The colour the body glows in while winding up, and how strongly at the end of it. 0 = no glow.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Visual")
	FLinearColor WindupGlowColor = FLinearColor(1.0f, 0.1f, 0.02f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Visual", meta = (ClampMin = "0.0"))
	float WindupGlow = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation")
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation")
	TObjectPtr<UAnimSequenceBase> WalkAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation")
	TObjectPtr<UAnimSequenceBase> RunAnimation;

	// Crouch, take-off, flight, belly flop and getting up, in one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation")
	TObjectPtr<UAnimSequenceBase> SlamAnimation;

	// Where in the slam animation it leaves the ground, and where it hits it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float SlamTakeoffSeconds = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float SlamImpactSeconds = 1.7f;

	// Faster than this it runs instead of walking; and the ground speeds the two animations were made for.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation", meta = (ClampMin = "0.0", Units = "cm/s"))
	float RunAboveSpeed = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkAnimationSpeed = 110.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float RunAnimationSpeed = 330.0f;

	// Played where the brute stands when the windup starts. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Audio")
	TSoftObjectPtr<USoundBase> LeapWindupSound;

	// Played at take-off. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Audio")
	TSoftObjectPtr<USoundBase> LeapSound;

	// Played at the landing spot when it slams down. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Audio")
	TSoftObjectPtr<USoundBase> SlamSound;

	const FBruteLeapState& GetLeapState() const { return LeapState; }
	FBruteLeapSettings GetLeapSettings() const;

	// Capsule-centre positions of the current (or last) leap's take-off and landing.
	const FVector& GetLeapStart() const { return LeapStart; }
	const FVector& GetLeapEnd() const { return LeapEnd; }

	// The landing circle of the leap in progress (null otherwise).
	AGroundTelegraphAttack* GetActiveTelegraph() const { return ActiveTelegraph.Get(); }

	// The animation playing now (null before the first), and the part of the slam it has reached.
	UAnimSequenceBase* GetPlayingAnimation() const { return PlayingAnimation; }

	// Runs the leap for this much game time. Tick calls it before the base class moves the brute; tests call it directly.
	void AdvanceLeap(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual FVector GetMoveDirection() const override;
	virtual float GetDesiredMoveSpeed() const override;
	virtual bool CanDealContactDamage() const override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual USceneComponent* GetEmergenceVisual() const override { return VisualRoot; }

public:
	// Never in the middle of a leap.
	virtual bool CanSink() const override;

protected:

	// Sits at the feet; the body hangs from it, so rising out of the ground scales the whole ogre.
	UPROPERTY(VisibleAnywhere, Category = "Brute")
	TObjectPtr<USceneComponent> VisualRoot;

private:
	void BeginWindup(const FVector& LandingGroundPoint);
	void Land();
	void ApplyGlow(float Alpha);
	void UpdateWalkAnimation();
	void PlaySlamPart(float StartSeconds, float PartSeconds, float PhaseSeconds);
	void Play(UAnimSequenceBase* Animation, bool bLoop, float PlayRate, bool bAttack);
	void ChaseTarget(float DeltaSeconds);

	FBruteLeapState LeapState;
	FVector LeapStart = FVector::ZeroVector;
	FVector LeapEnd = FVector::ZeroVector;

	// The centre of the landing circle, on the ground.
	FVector LandingPoint = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> PlayingAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	bool bWasEmerging = false;

	UPROPERTY(Transient)
	TWeakObjectPtr<AGroundTelegraphAttack> ActiveTelegraph;
private:
	int32 SlamEffectsPlayed = 0;
	FVector LastSlamEffectLocation = FVector::ZeroVector;

	UPROPERTY(Transient)
	TWeakObjectPtr<UNiagaraComponent> LastSlamEffect;
};
