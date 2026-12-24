// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AutoAttackComponent.h"
#include "PlayerAttackMath.h"
#include "ShockwaveComponent.generated.h"

class UNiagaraSystem;
class USoundBase;

/**
 * Shockwave (SCRUM-X4): every few seconds a ring bursts out from where the owner stands, growing to its
 * full radius in ExpandSeconds. Each enemy is hit once, the moment the ring's edge reaches it, and is
 * shoved straight away from the centre (AEnemyBase::ApplyKnockback, so the boss takes the damage but
 * does not move, and a Brute mid-leap is not knocked out of it).
 *
 * Unlocked and levelled by the "Shockwave" upgrade (the ShockwaveLevel stat). Per level:
 *   radius   = MaxRadius       + RadiusPerLevel x (Level - 1)
 *   damage   = Damage          + DamagePerLevel x (Level - 1), then UAutoAttackComponent::ComputeDamage
 *   interval = IntervalSeconds + IntervalPerLevel x (Level - 1), then the owner's AttackInterval stat
 *              modifiers (Attack Speed, Frenzy), never below MinIntervalSeconds
 * With bWaitForTarget on, a ready shockwave holds until an enemy is inside its radius, so it is never
 * wasted on an empty field.
 *
 * The ring is a placeholder: RingSegments thin engine cubes laid end to end around a circle, made once
 * and reused for every shockwave. PulseEffect and PulseSound are empty slots for real VFX and audio.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UShockwaveComponent : public UAutoAttackComponent
{
	GENERATED_BODY()

public:
	UShockwaveComponent();

	// The ring's full radius at the current level.
	UFUNCTION(BlueprintPure, Category = "Shockwave")
	float GetPulseRadius() const;

	// Damage per enemy at the current level, before the owner's Damage stat and the crit roll.
	UFUNCTION(BlueprintPure, Category = "Shockwave")
	float GetPulseDamage() const;

	// Seconds from the start of one shockwave to the next at the current level, after the owner's
	// AttackInterval stat modifiers.
	UFUNCTION(BlueprintPure, Category = "Shockwave")
	float GetPulseInterval() const;

	// Starts a shockwave now, from the owner's location, whatever the timer says. Returns false if the
	// attack is not active (locked, disabled, blocked) or a shockwave is already expanding.
	UFUNCTION(BlueprintCallable, Category = "Shockwave")
	bool TriggerPulse();

	UFUNCTION(BlueprintPure, Category = "Shockwave")
	bool IsPulsing() const { return bPulsing; }

	// The expanding ring's radius right now. 0 when no shockwave is expanding.
	UFUNCTION(BlueprintPure, Category = "Shockwave")
	float GetCurrentRadius() const;

	// Seconds until the next shockwave is ready.
	float GetTimeUntilReady() const { return Timer.Remaining; }

	// Shockwaves started so far.
	int32 GetPulseCount() const { return PulseCount; }

	// Placeholder ring segments currently shown.
	int32 GetVisibleRingSegmentCount() const;

	// Seconds from the start of one shockwave to the next at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.1", Units = "s"))
	float IntervalSeconds = 4.0f;

	// Change to the interval for each level after the first. Negative = more often.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (Units = "s"))
	float IntervalPerLevel = -0.4f;

	// The interval never drops below this, whatever the level and however many attack speed bonuses are stacked.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.1", Units = "s"))
	float MinIntervalSeconds = 1.0f;

	// Seconds before the first shockwave after the attack is unlocked or switched back on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0", Units = "s"))
	float FirstPulseDelaySeconds = 0.5f;

	// The ring's full radius at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxRadius = 420.0f;

	// Extra radius for each level after the first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0", Units = "cm"))
	float RadiusPerLevel = 50.0f;

	// Seconds the ring takes to grow from nothing to its full radius.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0", Units = "s"))
	float ExpandSeconds = 0.35f;

	// Damage to each enemy the ring reaches, at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0"))
	float Damage = 14.0f;

	// Extra damage for each level after the first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0"))
	float DamagePerLevel = 5.0f;

	// How fast an enemy is thrown away from the centre, before its own KnockbackScale. 0 = no shove.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockbackSpeed = 650.0f;

	// Upward part of the shove, so enemies hop back instead of sliding.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockbackUpSpeed = 250.0f;

	// A ready shockwave waits until at least one enemy is inside its radius. Off = it fires on the timer regardless.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave")
	bool bWaitForTarget = true;

	// Placeholder look: the mesh each ring segment uses (the engine cube by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual")
	TObjectPtr<UStaticMesh> RingMesh;

	// Placeholder look: the ring's material (the engine's emissive mesh material by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual")
	TObjectPtr<UMaterialInterface> RingMaterial;

	// Tint, set on the material's "Color" and "EmissiveColor" parameters. Values above 1 glow.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual")
	FLinearColor RingColor = FLinearColor(3.0f, 1.4f, 0.2f);

	// Boxes the ring is built from. More = rounder.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual", meta = (ClampMin = "6", ClampMax = "64"))
	int32 RingSegments = 28;

	// Width of the ring's band.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual", meta = (ClampMin = "1.0", Units = "cm"))
	float RingThickness = 22.0f;

	// Height of the ring's band.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual", meta = (ClampMin = "1.0", Units = "cm"))
	float RingHeight = 14.0f;

	// How far below the owner's centre the ring is drawn (about the owner's feet for the default capsule). Visual only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual", meta = (Units = "cm"))
	float RingDropBelowOwner = 75.0f;

	// Optional Niagara burst at the centre when a shockwave starts.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Visual")
	TObjectPtr<UNiagaraSystem> PulseEffect;

	// Played (not positioned) when a shockwave starts. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Audio")
	TSoftObjectPtr<USoundBase> PulseSound;

protected:
	virtual void TickAttack(float DeltaSeconds) override;
	virtual void OnAttackActivated() override;
	virtual void OnAttackDeactivated() override;

private:
	void StartPulse();

	// Hits every enemy the ring has reached and not hit yet this shockwave.
	void HitEnemiesInside(float Radius);

	void FinishPulse();

	void UpdateRingVisual(float Radius);

	void HideRingVisual();

	// One mesh per ring segment, sharing one tinted material instance.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> RingVisuals;

	FAttackIntervalTimer Timer;

	// Enemies already hit by the shockwave that is expanding now.
	TSet<TWeakObjectPtr<const AActor>> HitThisPulse;

	FVector PulseOrigin = FVector::ZeroVector;
	float PulseElapsed = 0.0f;
	float PulseRadius = 0.0f;
	float PulseDamage = 0.0f;
	int32 PulseCount = 0;
	bool bPulsing = false;
};
