// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AutoAttackComponent.h"
#include "PlayerAttackMath.h"
#include "ChainLightningComponent.generated.h"

class UNiagaraSystem;
class USoundBase;

/**
 * Chain lightning (SCRUM-X4): on a timer, lightning strikes the enemy nearest the owner within
 * TargetRange, then jumps to the nearest enemy within JumpRange of the one just struck, and so on. No
 * enemy is struck twice by one bolt (FChainLightningMath::SelectChain). Each jump does a little less
 * damage than the one before (DamageFalloffPerJump).
 *
 * Unlocked and levelled by the "Chain Lightning" upgrade (the ChainLightningLevel stat). Per level:
 *   jumps    = BaseJumps       + JumpsPerLevel x (Level - 1), at most MaxJumps
 *   damage   = Damage          + DamagePerLevel x (Level - 1), then UAutoAttackComponent::ComputeDamage,
 *              then x DamageFalloffPerJump for every jump before this target
 *   interval = IntervalSeconds + IntervalPerLevel x (Level - 1), then the owner's AttackInterval stat
 *              modifiers (Attack Speed, Frenzy), never below MinIntervalSeconds
 * With nothing in range the bolt is held, not wasted: it fires the moment an enemy comes into TargetRange.
 *
 * The bolt is drawn as short-lived beam segments, thin stretched engine cubes that shrink away over
 * BeamSeconds. StrikeEffect (Niagara, at every struck enemy) and StrikeSound are empty slots for real
 * VFX and audio.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UChainLightningComponent : public UAutoAttackComponent
{
	GENERATED_BODY()

public:
	UChainLightningComponent();

	// Jumps after the first strike at the current level (2 = up to 3 enemies struck).
	UFUNCTION(BlueprintPure, Category = "Chain Lightning")
	int32 GetJumpCount() const;

	// Damage to the first enemy at the current level, before the owner's Damage stat and the crit roll.
	UFUNCTION(BlueprintPure, Category = "Chain Lightning")
	float GetStrikeDamage() const;

	// Seconds between bolts at the current level, after the owner's AttackInterval stat modifiers.
	UFUNCTION(BlueprintPure, Category = "Chain Lightning")
	float GetStrikeInterval() const;

	// Fires one bolt now, whatever the timer says. Returns how many enemies it struck (0 if the attack
	// is not active or nothing is in range; the timer is only restarted when something was struck).
	UFUNCTION(BlueprintCallable, Category = "Chain Lightning")
	int32 FireBolt();

	// Seconds until the next bolt is ready.
	float GetTimeUntilReady() const { return Timer.Remaining; }

	// Beam segments currently shown.
	int32 GetVisibleBeamCount() const;

	// The enemies the last bolt struck, in order. Entries go stale (null) as those enemies die.
	const TArray<TWeakObjectPtr<AActor>>& GetLastChain() const { return LastChain; }

	// Seconds between bolts at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.1", Units = "s"))
	float IntervalSeconds = 2.5f;

	// Change to the interval for each level after the first. Negative = more often.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (Units = "s"))
	float IntervalPerLevel = -0.2f;

	// The interval never drops below this, whatever the level and however many attack speed bonuses are stacked.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.1", Units = "s"))
	float MinIntervalSeconds = 0.6f;

	// Seconds before the first bolt after the attack is unlocked or switched back on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.0", Units = "s"))
	float FirstStrikeDelaySeconds = 0.5f;

	// Damage to the first enemy struck, at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.0"))
	float Damage = 12.0f;

	// Extra damage for each level after the first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.0"))
	float DamagePerLevel = 3.0f;

	// Each jump's damage is the previous target's damage times this. 1 = no falloff.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DamageFalloffPerJump = 0.85f;

	// Largest ground-plane distance from the owner to the first enemy struck.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.0", Units = "cm"))
	float TargetRange = 700.0f;

	// Largest ground-plane distance a jump can cover, from one struck enemy to the next.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0.0", Units = "cm"))
	float JumpRange = 380.0f;

	// Jumps after the first strike at level 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0"))
	int32 BaseJumps = 2;

	// Jumps added by each level after the first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0"))
	int32 JumpsPerLevel = 1;

	// Never more jumps than this, whatever the level.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning", meta = (ClampMin = "0"))
	int32 MaxJumps = 8;

	// Placeholder look: the mesh each beam segment stretches (the engine cube by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning|Visual")
	TObjectPtr<UStaticMesh> BeamMesh;

	// Placeholder look: the beam's material (the engine's emissive mesh material by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning|Visual")
	TObjectPtr<UMaterialInterface> BeamMaterial;

	// Tint, set on the material's "Color" and "EmissiveColor" parameters. Values above 1 glow.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning|Visual")
	FLinearColor BeamColor = FLinearColor(2.5f, 3.5f, 6.0f);

	// How thick a beam is the moment it appears.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning|Visual", meta = (ClampMin = "0.5", Units = "cm"))
	float BeamThickness = 12.0f;

	// Seconds a beam stays on screen, thinning to nothing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning|Visual", meta = (ClampMin = "0.01", Units = "s"))
	float BeamSeconds = 0.2f;

	// Optional Niagara burst at every enemy struck.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning|Visual")
	TObjectPtr<UNiagaraSystem> StrikeEffect;

	// Played (not positioned) once per bolt. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Lightning|Audio")
	TSoftObjectPtr<USoundBase> StrikeSound;

protected:
	virtual void TickAttack(float DeltaSeconds) override;
	virtual void OnAttackActivated() override;
	virtual void OnAttackDeactivated() override;

private:
	struct FBeam
	{
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		float Remaining = 0.0f;
	};

	void ShowBeam(int32 Index, const FVector& From, const FVector& To);
	void UpdateBeams(float DeltaSeconds);
	void HideBeams();

	// One mesh per beam segment, reused from bolt to bolt. Same order as Beams.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BeamVisuals;

	TArray<FBeam> Beams;

	TArray<TWeakObjectPtr<AActor>> LastChain;

	FAttackIntervalTimer Timer;
};
