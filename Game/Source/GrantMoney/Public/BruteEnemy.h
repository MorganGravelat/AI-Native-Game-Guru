// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyAttackMath.h"
#include "EnemyBase.h"
#include "BruteEnemy.generated.h"

class AGroundTelegraphAttack;
class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMeshComponent;

/**
 * The Brute (SCRUM-X3): slow, tough, and it jumps on you. Health, targeting, walking, climbing, contact
 * damage, death, drops and emergence all come from AEnemyBase; this class adds the leap.
 *
 * Leap (FBruteLeapState): when the target is between LeapMinRange and LeapMaxRange and the cooldown is
 * over, the brute stops and crouches for LeapWindupSeconds while a red circle (AGroundTelegraphAttack)
 * appears where it will land and starts filling. It then flies a fixed arc to that spot. The landing spot is
 * chosen when the windup starts and never changes, so a player who moves out of the circle is safe; it is
 * just short of where the player stood (so the bodies do not overlap) and always on the playable map.
 * When it lands the circle goes off: everything in it is thrown away from the centre (SlamKnockbackSpeed /
 * SlamKnockbackUpSpeed). The slam does no damage by default (SlamDamage = 0): it only moves the player,
 * usually into the rest of the crowd. A dash that grants immunity dodges it unless bSlamDodgeableByDash is
 * turned off. After landing it stands still for LeapRecoverSeconds, then walks again.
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
	float LeapMaxRange = 1100.0f;

	// Seconds crouched, with the landing circle showing, before take-off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "s"))
	float LeapWindupSeconds = 0.7f;

	// Ground speed of the leap; the flight time is the distance divided by this, kept between the two limits below.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "1.0", Units = "cm/s"))
	float LeapHorizontalSpeed = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.05", Units = "s"))
	float LeapMinAirSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.05", Units = "s"))
	float LeapMaxAirSeconds = 1.2f;

	// How high above the straight line the arc peaks.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "cm"))
	float LeapApexHeight = 350.0f;

	// Seconds standing still after landing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Leap", meta = (ClampMin = "0.0", Units = "s"))
	float LeapRecoverSeconds = 0.8f;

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

	// When true the slam also shoves other enemies in the circle outward (never damaging them). Off by default.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam")
	bool bSlamKnocksBackEnemies = false;

	// The landing circle. Make a Blueprint child of AGroundTelegraphAttack to change its look and sounds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Slam")
	TSubclassOf<AGroundTelegraphAttack> TelegraphClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Visual")
	FLinearColor BodyColor = FLinearColor(0.35f, 0.02f, 0.02f);

	// How far the body flattens by the end of the windup (0.4 = 40% shorter).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brute|Visual", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float WindupSquash = 0.4f;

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

	// Runs the leap for this much game time. Tick calls it before the base class moves the brute; tests call it directly.
	void AdvanceLeap(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual FVector GetMoveDirection() const override;
	virtual float GetDesiredMoveSpeed() const override;
	virtual bool CanDealContactDamage() const override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual USceneComponent* GetEmergenceVisual() const override { return VisualRoot; }

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<USceneComponent> VisualRoot;

	// Temporary look: a wide, squat dark-red cylinder with a block for a head. Visual only.
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

private:
	// Picks the landing spot for a leap at the current target. False if the target is out of leap range.
	bool PlanLeap(FVector& OutLandingGroundPoint);

	void BeginWindup(const FVector& LandingGroundPoint);
	void Land();
	void ApplySquash(float Alpha);

	FBruteLeapState LeapState;
	FVector LeapStart = FVector::ZeroVector;
	FVector LeapEnd = FVector::ZeroVector;
	FVector RestVisualScale = FVector::OneVector;
	bool bWasEmerging = false;

	UPROPERTY(Transient)
	TWeakObjectPtr<AGroundTelegraphAttack> ActiveTelegraph;
};
