// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AutoAttackComponent.h"
#include "PlayerAttackMath.h"
#include "OrbitBladesComponent.generated.h"

class USoundBase;

/**
 * Orbiting blades (SCRUM-X4): blades circle the owner on one ring and cut every enemy they touch. Each
 * enemy can be cut again only after HitCooldownSeconds, whichever blade touches it, so a blade resting
 * on an enemy ticks damage at a steady rate instead of every frame.
 *
 * Unlocked and levelled by the "Orbiting Blades" upgrade (the OrbitBladesLevel stat). Per level:
 *   blades   = BaseBladeCount + BladesPerLevel x (Level - 1), at most MaxBlades
 *   speed    = RotationSpeed  + RotationSpeedPerLevel x (Level - 1)
 *   damage   = BladeDamage    + DamagePerLevel x (Level - 1), then UAutoAttackComponent::ComputeDamage
 * A hit is checked on the ground plane along the blade's whole move this tick (FOrbitBladeMath::
 * SweepTouches), so height does not matter inside VerticalReach: a Flyer overhead is cut like a slime.
 *
 * The blades are placeholder engine cubes; BladeMesh / BladeMaterial / BladeColor / BladeScale swap the
 * look without touching the rule.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UOrbitBladesComponent : public UAutoAttackComponent
{
	GENERATED_BODY()

public:
	UOrbitBladesComponent();

	// Blades on the ring at the current level. 0 while locked.
	UFUNCTION(BlueprintPure, Category = "Orbit Blades")
	int32 GetBladeCount() const;

	// Ring speed at the current level, degrees per second.
	UFUNCTION(BlueprintPure, Category = "Orbit Blades")
	float GetRotationSpeed() const;

	// Damage per cut at the current level, before the owner's Damage stat and the crit roll.
	UFUNCTION(BlueprintPure, Category = "Orbit Blades")
	float GetBladeDamage() const;

	// Where blade Index is right now, in world space (the owner's location plus its place on the ring).
	FVector GetBladeLocation(int32 Index) const;

	float GetPhaseDegrees() const { return PhaseDegrees; }

	// Enemies currently waiting out their hit cooldown.
	int32 GetCooldownCount() const { return HitCooldowns.Num(); }

	// Placeholder blades currently shown.
	int32 GetVisibleBladeCount() const;

	// Blades at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "1"))
	int32 BaseBladeCount = 2;

	// Blades added by each level after the first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0"))
	int32 BladesPerLevel = 1;

	// Never more blades than this, whatever the level.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "1"))
	int32 MaxBlades = 8;

	// Distance from the owner's centre to each blade's centre. With the default BladeHitRadius the blades
	// reach a slime whose centre is anywhere from 70 cm to 250 cm from the owner, so one pressed against
	// the player (slimes stop 80 cm away) is still cut.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0.0", Units = "cm"))
	float OrbitRadius = 160.0f;

	// How fast the ring turns at level 1, degrees per second. 180 = half a turn a second.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0.0"))
	float RotationSpeed = 170.0f;

	// Extra turn speed for each level after the first, degrees per second.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0.0"))
	float RotationSpeedPerLevel = 20.0f;

	// Damage per cut at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0.0"))
	float BladeDamage = 6.0f;

	// Extra damage per cut for each level after the first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0.0"))
	float DamagePerLevel = 1.5f;

	// How close a blade's centre has to pass to the edge of an enemy to cut it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0.0", Units = "cm"))
	float BladeHitRadius = 60.0f;

	// Seconds before the same enemy can be cut again, by any blade.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades", meta = (ClampMin = "0.0", Units = "s"))
	float HitCooldownSeconds = 0.5f;

	// Placeholder look: the mesh each blade uses (the engine cube by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades|Visual")
	TObjectPtr<UStaticMesh> BladeMesh;

	// Placeholder look: the material (the engine's emissive mesh material by default). Empty = the mesh's own.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades|Visual")
	TObjectPtr<UMaterialInterface> BladeMaterial;

	// Tint, set on the material's "Color" and "EmissiveColor" parameters. Values above 1 glow.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades|Visual")
	FLinearColor BladeColor = FLinearColor(0.35f, 1.6f, 2.4f);

	// Blade size as a scale of the mesh: X along its direction of travel, Y across, Z tall.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades|Visual")
	FVector BladeScale = FVector(0.9, 0.12, 0.3);

	// Height of the blades above (or, negative, below) the owner's centre. Visual only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades|Visual", meta = (Units = "cm"))
	float BladeHeightOffset = -20.0f;

	// Played at the enemy for every cut. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit Blades|Audio")
	TSoftObjectPtr<USoundBase> HitSound;

protected:
	virtual void TickAttack(float DeltaSeconds) override;
	virtual void OnAttackActivated() override;
	virtual void OnAttackDeactivated() override;

private:
	// Makes sure Count placeholder blades exist and shows exactly that many.
	void SyncBladeVisuals(int32 Count);

	void PlaceBladeVisual(int32 Index, const FVector& Location, float AngleDegrees);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BladeVisuals;

	// Where each blade was at the end of the last tick, for the swept hit check.
	TArray<FVector> PreviousBladeLocations;

	TAttackHitCooldowns<TWeakObjectPtr<const AActor>> HitCooldowns;

	float PhaseDegrees = 0.0f;

	// Seconds this attack has been ticking; the clock the hit cooldowns run on. It stops while the game
	// is paused or the attack is off, which is exactly when cooldowns should not run out.
	double AttackTime = 0.0;
};
