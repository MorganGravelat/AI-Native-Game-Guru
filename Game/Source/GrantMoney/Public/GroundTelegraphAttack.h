// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyAttackMath.h"
#include "GameFramework/Actor.h"
#include "GroundTelegraphAttack.generated.h"

class AEnemyBase;
class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMeshComponent;

/**
 * A telegraphed ground attack (SCRUM-X3): a red ring appears on the ground, a red disc inside it grows
 * until it fills the ring (FuseSeconds), then everything standing in the circle is hit once. The Spitter's
 * shot and the Brute's slam are both one of these with different numbers.
 *
 * What a hit does is set by the properties: Damage (0 = none), a knockback away from the centre
 * (KnockbackSpeed / KnockbackUpSpeed, 0 = none), and optionally a shove for other enemies. Only actors
 * AEnemyBase::CanEnemyAttackHurt accepts are damaged, so enemies never hurt each other. The player's dash
 * immunity blocks the damage (through UHealthComponent) and, by default, the knockback too.
 *
 * Use: spawn it with Owner set to the attacking enemy, set the properties, then call Begin. It removes
 * itself after landing, and also (without landing) if its owner dies first or the run ends. Timing runs on
 * game time, so it stops while the game is paused.
 *
 * The look is a placeholder: two flat engine cylinders (ring and fill) and an optional sphere that arcs
 * from the attacker to the circle. Swap the meshes on a Blueprint child for real art.
 */
UCLASS()
class GRANTMONEY_API AGroundTelegraphAttack : public AActor
{
	GENERATED_BODY()

public:
	AGroundTelegraphAttack();

	virtual void Tick(float DeltaSeconds) override;

	// Radius of the circle on the ground.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph", meta = (ClampMin = "1.0", Units = "cm"))
	float Radius = 170.0f;

	// Seconds from the circle appearing to the attack landing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph", meta = (ClampMin = "0.0", Units = "s"))
	float FuseSeconds = 1.4f;

	// Damage to each target caught in the circle. 0 = none.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph", meta = (ClampMin = "0.0"))
	float Damage = 15.0f;

	// Speed the caught targets are thrown away from the centre. 0 = no knockback.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Knockback", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockbackSpeed = 0.0f;

	// Upward part of the knockback.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Knockback", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockbackUpSpeed = 0.0f;

	// When true the knockback also lands on a player whose dash is granting immunity.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Knockback")
	bool bKnockbackIgnoresDash = false;

	// When true other enemies in the circle are shoved away too (never damaged). The owner is not moved.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Knockback")
	bool bKnockbackEnemies = false;

	// A target whose feet are higher than this above the circle is missed (jumping high enough dodges).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxHeightAbove = 220.0f;

	// A target whose feet are further than this below the circle is missed (standing under a ledge).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxDepthBelow = 120.0f;

	// When true (the default) the attack lands by itself once the circle is full. The Brute turns this off
	// and calls Detonate at the moment it really lands.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph")
	bool bDetonateWhenFull = true;

	// When true (the default) the telegraph disappears without landing if the enemy that made it dies first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph")
	bool bCancelIfOwnerDies = true;

	// Seconds the circle stays, flashing ImpactColor, after the attack lands.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Visual", meta = (ClampMin = "0.0", Units = "s"))
	float ImpactFlashSeconds = 0.2f;

	// Height the arcing shot visual peaks at above the straight line to the circle. Visual only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Visual", meta = (ClampMin = "0.0", Units = "cm"))
	float LobApexHeight = 400.0f;

	// The outer circle, shown at full size from the start.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Visual")
	FLinearColor RingColor = FLinearColor(0.25f, 0.0f, 0.0f);

	// The disc that grows from the centre to the ring.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Visual")
	FLinearColor FillColor = FLinearColor(1.0f, 0.03f, 0.03f);

	// The colour the whole circle flashes when the attack lands.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Visual")
	FLinearColor ImpactColor = FLinearColor(1.0f, 0.75f, 0.2f);

	// Played at the circle when it appears. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Audio")
	TSoftObjectPtr<USoundBase> WarningSound;

	// Played at the circle when the attack lands. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Telegraph|Audio")
	TSoftObjectPtr<USoundBase> ImpactSound;

	// Starts the telegraph with the properties as they are now. GroundPoint is the centre of the circle on
	// the ground. With bShowLob, a small shot arcs from LobStart and arrives as the circle fills.
	void Begin(const FVector& GroundPoint, bool bShowLob = false, const FVector& LobStart = FVector::ZeroVector);

	// Moves the circle, for an attack that follows its target. The fuse is not affected.
	void MoveTo(const FVector& InGroundPoint);

	// Moves the fuse forward by game time. Tick calls this; tests call it directly.
	void Advance(float DeltaSeconds);

	// Lands the attack now, once: damages and knocks back everything caught. Returns how many targets were
	// affected (damaged or thrown). Later calls do nothing and return 0.
	int32 Detonate();

	// Removes the telegraph without landing.
	void Cancel();

	bool HasBegun() const { return bBegun; }
	bool HasDetonated() const { return State.bDetonated; }

	// 0 when the circle appears, 1 when it is full.
	float GetFillAlpha() const { return State.GetFillAlpha(); }

	// Centre of the circle on the ground.
	const FVector& GetGroundPoint() const { return GroundPoint; }

	// What the landing did, for tests and tuning.
	int32 GetDamagedCount() const { return DamagedCount; }
	int32 GetKnockedBackCount() const { return KnockedBackCount; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<USceneComponent> Root;

	// Flat disc at the full radius. Visual only.
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> RingMesh;

	// Flat disc that grows to the full radius. Visual only.
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> FillMesh;

	// The shot arcing toward the circle. Visual only; hidden unless Begin asks for it.
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> LobMesh;

private:
	void UpdateVisual();

	// True if this telegraph should disappear without landing: its owner died or the run is over.
	bool ShouldCancel() const;

	// Throws Target away from the centre. True if it was moved.
	bool ApplyKnockbackTo(AActor* Target) const;

	FGroundTelegraphState State;
	FVector GroundPoint = FVector::ZeroVector;
	FVector LobStart = FVector::ZeroVector;
	bool bBegun = false;
	bool bShowLob = false;
	bool bHadOwnerEnemy = false;
	float FlashElapsed = 0.0f;
	int32 DamagedCount = 0;
	int32 KnockedBackCount = 0;

	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemyBase> OwnerEnemy;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FillMaterial;
};
