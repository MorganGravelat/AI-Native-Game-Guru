// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AutoAttackComponent.h"
#include "PlayerAttackMath.h"
#include "DashStrikeComponent.generated.h"

class UDashComponent;
class UNiagaraSystem;
class USoundBase;

/**
 * Dash strike (SCRUM-X4): once unlocked, the owner's dash (UDashComponent, SCRUM-X1) hurts every enemy
 * within StrikeHalfWidth of the path it travels and knocks them aside, out of the way. Each enemy is hit
 * at most once per dash. It ties the movement upgrade to combat: the dash stops being only an escape.
 *
 * It listens to UDashComponent::OnDashStarted / OnDashEnded on the same actor and, while a dash is in
 * progress, checks the stretch the owner moved each tick (FDashStrikeMath::IsInSweep), so nothing on the
 * path is skipped however long or fast the dash is.
 *
 * Unlocked and levelled by the "Dash Strike" upgrade (the DashStrikeLevel stat). Per level:
 *   damage = Damage + DamagePerLevel x (Level - 1), then UAutoAttackComponent::ComputeDamage
 * The shove goes through AEnemyBase::ApplyKnockback, so the boss is hurt but not moved.
 *
 * The streak left along the path is a placeholder (a flat stretched engine cube that fades after the
 * dash). StrikeEffect and StrikeSound are empty slots for real VFX and audio.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UDashStrikeComponent : public UAutoAttackComponent
{
	GENERATED_BODY()

public:
	UDashStrikeComponent();

	// Damage per enemy at the current level, before the owner's Damage stat and the crit roll.
	UFUNCTION(BlueprintPure, Category = "Dash Strike")
	float GetStrikeDamage() const;

	// Starts striking along the owner's movement, as a dash in Direction would. Called by the owner's
	// UDashComponent::OnDashStarted; public so other movement abilities (and tests) can use it too.
	// Does nothing if the attack is not active.
	UFUNCTION(BlueprintCallable, Category = "Dash Strike")
	void BeginStrike(FVector Direction);

	// Checks the last stretch of the move and stops striking. Called by UDashComponent::OnDashEnded.
	UFUNCTION(BlueprintCallable, Category = "Dash Strike")
	void EndStrike();

	UFUNCTION(BlueprintPure, Category = "Dash Strike")
	bool IsStriking() const { return bStriking; }

	// Enemies hit by the dash in progress (or by the last one).
	int32 GetHitCountThisDash() const { return HitThisDash.Num(); }

	bool IsStreakVisible() const;

	// Damage to each enemy on the dash's path, at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike", meta = (ClampMin = "0.0"))
	float Damage = 18.0f;

	// Extra damage for each level after the first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike", meta = (ClampMin = "0.0"))
	float DamagePerLevel = 8.0f;

	// How far to either side of the dash's path an enemy's edge can be and still be hit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike", meta = (ClampMin = "0.0", Units = "cm"))
	float StrikeHalfWidth = 110.0f;

	// How fast a hit enemy is pushed sideways, off the dash's line, before its own KnockbackScale. 0 = no shove.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockSideSpeed = 500.0f;

	// Upward part of the shove.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockUpSpeed = 220.0f;

	// Placeholder look: the mesh the streak stretches (the engine cube by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Visual")
	TObjectPtr<UStaticMesh> StreakMesh;

	// Placeholder look: the streak's material (the engine's emissive mesh material by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Visual")
	TObjectPtr<UMaterialInterface> StreakMaterial;

	// Tint, set on the material's "Color" and "EmissiveColor" parameters. Values above 1 glow.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Visual")
	FLinearColor StreakColor = FLinearColor(4.0f, 0.4f, 2.5f);

	// Width of the streak drawn along the path. Visual only; the hit width is StrikeHalfWidth.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Visual", meta = (ClampMin = "1.0", Units = "cm"))
	float StreakWidth = 60.0f;

	// Seconds the streak stays after the dash ends, thinning to nothing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Visual", meta = (ClampMin = "0.0", Units = "s"))
	float StreakFadeSeconds = 0.2f;

	// How far below the owner's centre the streak is drawn. Visual only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Visual", meta = (Units = "cm"))
	float StreakDropBelowOwner = 70.0f;

	// Optional Niagara burst at every enemy hit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Visual")
	TObjectPtr<UNiagaraSystem> StrikeEffect;

	// Played at the enemy for every hit. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash Strike|Audio")
	TSoftObjectPtr<USoundBase> StrikeSound;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickAttack(float DeltaSeconds) override;
	virtual void OnAttackDeactivated() override;

private:
	UFUNCTION()
	void HandleDashStarted(FVector Direction);

	UFUNCTION()
	void HandleDashEnded();

	// Hits everything on the stretch from LastSweepLocation to where the owner is now.
	void SweepToCurrentLocation();

	void UpdateStreak(float Thickness);

	UPROPERTY(Transient)
	TObjectPtr<UDashComponent> Dash;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> StreakVisual;

	TSet<TWeakObjectPtr<const AActor>> HitThisDash;

	FVector StrikeDirection = FVector::ForwardVector;
	FVector StrikeStart = FVector::ZeroVector;
	FVector LastSweepLocation = FVector::ZeroVector;
	float StreakFadeRemaining = 0.0f;
	bool bStriking = false;
};
