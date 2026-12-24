// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyAttackMath.h"
#include "EnemyBase.h"
#include "RangedEnemyBase.generated.h"

class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMeshComponent;

/**
 * Shared behaviour of the enemies that fight from a distance (SCRUM-X3: the Spitter and the Archer).
 * Health, targeting, death, drops, emergence and climbing all still come from AEnemyBase. This class adds:
 *
 *  - Keep a preferred distance: walk in until inside PreferredRangeMin..PreferredRangeMax, stand there, and
 *    back away (at RetreatSpeedScale of the walk speed) if the target comes closer than the minimum. A
 *    retreat never leaves the playable map and never backs up a wall. See FKeepRangeMath::Decide.
 *  - Aim, then fire: whenever the target is within AttackRange and the cooldown is over, the enemy stops,
 *    turns to the target and shifts toward AimColor for AimSeconds, then FireShot runs. Once it has started
 *    aiming it always fires. See FRangedShotState.
 *
 * A subclass supplies the body (GetTintedMeshes) and the shot itself (FireShot).
 */
UCLASS(Abstract)
class GRANTMONEY_API ARangedEnemyBase : public AEnemyBase
{
	GENERATED_BODY()

public:
	ARangedEnemyBase();

	virtual void Tick(float DeltaTime) override;

	// Closest the enemy likes to be. Nearer than this and it backs away.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Movement", meta = (ClampMin = "0.0", Units = "cm"))
	float PreferredRangeMin = 600.0f;

	// Farthest the enemy likes to be. Further than this and it walks in.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Movement", meta = (ClampMin = "0.0", Units = "cm"))
	float PreferredRangeMax = 1000.0f;

	// How far inside the band an approach or retreat carries on before stopping, so the enemy does not
	// shuffle back and forth on the edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Movement", meta = (ClampMin = "0.0", Units = "cm"))
	float RangeHysteresis = 80.0f;

	// Backing-away speed as a fraction of MoveSpeed. 0 = never backs away.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RetreatSpeedScale = 0.6f;

	// The enemy may start aiming when the target is within this distance.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float AttackRange = 1150.0f;

	// Seconds of visible aiming (standing still, changing colour) before the shot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Attack", meta = (ClampMin = "0.0", Units = "s"))
	float AimSeconds = 0.5f;

	// Seconds between a shot and the start of the next aim.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Attack", meta = (ClampMin = "0.0", Units = "s"))
	float ShotCooldownSeconds = 2.5f;

	// Seconds after it finishes emerging before its first aim may start.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Attack", meta = (ClampMin = "0.0", Units = "s"))
	float FirstShotDelaySeconds = 1.0f;

	// The body's normal colour (the placeholder shapes are tinted with it).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Visual")
	FLinearColor BodyColor = FLinearColor(0.2f, 0.4f, 1.0f);

	// The colour the body shifts toward while aiming.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Visual")
	FLinearColor AimColor = FLinearColor(1.0f, 0.1f, 0.05f);

	// Played where the enemy stands when it starts aiming. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Audio")
	TSoftObjectPtr<USoundBase> AimSound;

	// Played where the enemy stands when the shot leaves. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Audio")
	TSoftObjectPtr<USoundBase> ShotSound;

	const FRangedShotState& GetShotState() const { return ShotState; }
	ERangeMove GetRangeMove() const { return RangeMove; }
	FRangedShotSettings GetShotSettings() const;

	// How many shots this enemy has fired.
	int32 GetShotsFired() const { return ShotsFired; }

	// Runs the range decision and the aim/fire loop for this much game time. Tick calls it before moving;
	// tests call it directly.
	void AdvanceRanged(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual FVector GetMoveDirection() const override;
	virtual float GetDesiredMoveSpeed() const override;
	virtual void HandleDeath(AActor* Killer) override;

	// The shot itself. Called once per attack when the aim finishes; TargetActor is valid.
	virtual void FireShot(AActor* TargetActor) PURE_VIRTUAL(ARangedEnemyBase::FireShot, );

	// False while this enemy may not start a new aim (the Mole above ground). An aim already started still fires.
	virtual bool CanStartAim() const { return true; }

	// Degrees per second it turns to face the target while standing or aiming. 0 = faces it at once.
	virtual float GetFacingTurnRate() const { return 0.0f; }

	// The meshes that take BodyColor and the aim tint.
	virtual TArray<UStaticMeshComponent*> GetTintedMeshes() const { return {}; }

	// True if stepping back along Direction stays on the playable map (always true without a map) and
	// there is no wall or prop right behind.
	bool CanRetreatAlong(const FVector& Direction);

private:
	void ApplyAimTint(float AimAlpha);

	FRangedShotState ShotState;
	ERangeMove RangeMove = ERangeMove::Approach;
	bool bRetreatBlocked = false;
	bool bWasEmerging = false;
	int32 ShotsFired = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TintMaterials;
};
