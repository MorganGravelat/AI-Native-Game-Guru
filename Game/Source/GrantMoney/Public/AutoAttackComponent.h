// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CombatDamageSubsystem.h"
#include "Components/ActorComponent.h"
#include "GrantMoneyStatTypes.h"
#include "AutoAttackComponent.generated.h"

class AEnemyBase;
class ARunController;
class UHealthComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UStatsComponent;

/**
 * Shared base for the player's extra automatic attacks (SCRUM-X4): orbiting blades, the shockwave, chain
 * lightning and the dash strike. Several of these run at once, next to the starter weapon's orb. The base
 * owns everything they have in common, so each attack is only its own rule:
 *
 *  - Level. An attack is locked at level 0 and unlocked from level 1. The level is BaseLevel plus the
 *    owner's modifiers on LevelStat (UStatsComponent), rounded down and capped at MaxLevel. An upgrade
 *    that adds +1 to that stat is therefore all it takes to unlock or strengthen the attack, and nothing
 *    about the level is stored here: restore the stat modifiers and the attack is back at its level.
 *  - When it may run. Never while the game is paused (components do not tick then), after the run has
 *    ended, once the owner is dead, or while bEnabled is off. OnAttackActivated / OnAttackDeactivated
 *    tell the attack when that changes, so it can show or hide its visuals.
 *  - Damage. ComputeDamage adds the owner's Damage stat modifiers to the attack's own number, and
 *    DealDamageTo sends the hit through UCombatDamageSubsystem::DealDamage: the same crit roll, the same
 *    UGameplayStatics::ApplyDamage path and the same damage numbers as the magic orb.
 *  - Targets. GatherTargets returns every enemy an automatic weapon may hit (AEnemyBase::CanBeTargeted,
 *    so never one that is dead or still emerging) within VerticalReach of the owner.
 *  - Placeholder visuals. CreateVisualMesh makes a world-space, collision-free engine shape owned by the
 *    owner actor; everything made that way is removed with the component.
 *
 * Derived classes implement TickAttack, which runs every frame the attack is unlocked and allowed.
 */
UCLASS(Abstract, ClassGroup = (Combat))
class GRANTMONEY_API UAutoAttackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAutoAttackComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 0 = locked. BaseLevel plus the owner's LevelStat modifiers, rounded down, never above MaxLevel.
	UFUNCTION(BlueprintPure, Category = "Attack")
	int32 GetLevel() const { return CachedLevel; }

	UFUNCTION(BlueprintPure, Category = "Attack")
	bool IsUnlocked() const { return CachedLevel > 0; }

	// Sets BaseLevel and applies it straight away. For tests and for attacks a character starts with.
	UFUNCTION(BlueprintCallable, Category = "Attack")
	void SetBaseLevel(int32 NewBaseLevel);

	// Recomputes the level from BaseLevel and the owner's stats. Called automatically when the owner's
	// LevelStat changes; call it by hand after editing BaseLevel, LevelStat or MaxLevel while playing.
	UFUNCTION(BlueprintCallable, Category = "Attack")
	void RefreshLevel();

	// True if no attack may happen right now whatever the level: the game is paused, the run has ended
	// (Won or Lost) or the owner is dead.
	UFUNCTION(BlueprintPure, Category = "Attack")
	bool IsAttackBlocked() const;

	// True if the attack is unlocked, enabled and not blocked: TickAttack runs only while this holds.
	UFUNCTION(BlueprintPure, Category = "Attack")
	bool IsAttackActive() const;

	// Damage per hit before the crit roll, from this attack's own damage number:
	//   (AttackDamage + owner's flat Damage bonus x DamageBonusShare) x (1 + owner's percent Damage bonus).
	// See FCombatDamageMath::ComputeAttackDamage. Without a UStatsComponent it is just AttackDamage.
	UFUNCTION(BlueprintPure, Category = "Attack")
	float ComputeDamage(float AttackDamage) const;

	// Seconds between attacks: IntervalSeconds with the owner's AttackInterval stat modifiers applied
	// (the Attack Speed upgrade and the Frenzy buff shorten it), never below MinIntervalSeconds.
	UFUNCTION(BlueprintPure, Category = "Attack")
	float ComputeInterval(float IntervalSeconds, float MinIntervalSeconds) const;

	// One hit on Target: ComputeDamage(AttackDamage), then the shared crit roll and damage path.
	FCombatDamageResult DealDamageTo(AActor* Target, float AttackDamage);

	// Every enemy this attack may hit right now: alive, not emerging, and no more than VerticalReach above
	// or below the owner. OutTargets is emptied first.
	void GatherTargets(TArray<AEnemyBase*>& OutTargets) const;

	// The target's collision radius on the ground plane (its capsule radius for a character).
	static float GetTargetRadius(const AActor* Target);

	// Turns the attack off (it stops, and hides its visuals, on its next tick) or back on, without
	// touching its level. GrantMoney.PlayerWeapon uses this.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	bool bEnabled = true;

	// The attack's level before any upgrade. 0 (the default) keeps it locked until an upgrade raises
	// LevelStat; 1 or more makes the owner start with it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "0"))
	int32 BaseLevel = 0;

	// The stat whose modifiers are added to BaseLevel. Each attack has its own (set in its constructor).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	EGrantMoneyStat LevelStat = EGrantMoneyStat::OrbitBladesLevel;

	// The highest level the attack can reach, however many modifiers are stacked.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "1"))
	int32 MaxLevel = 5;

	// How much of the owner's flat Damage bonus (the +3 per Damage upgrade) each hit of this attack gets:
	// 1 = all of it, 0.5 = half, 0 = none. Percentage bonuses such as Might always apply in full.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DamageBonusShare = 1.0f;

	// Enemies further than this above or below the owner are left alone, so an attack does not reach up
	// a cliff. 400 cm covers a hovering Flyer and a Brute at the top of its leap. 0 = no limit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float VerticalReach = 400.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// The attack itself. Runs every tick while IsAttackActive().
	virtual void TickAttack(float DeltaSeconds) {}

	// The attack just became active (unlocked, re-enabled, or the block ended).
	virtual void OnAttackActivated() {}

	// The attack just stopped being active. Hide visuals and drop any half-finished attack here.
	virtual void OnAttackDeactivated() {}

	// The level changed (also called for the first level read at BeginPlay if it is not 0).
	virtual void OnLevelChanged(int32 OldLevel, int32 NewLevel) {}

	// Makes one placeholder shape: a collision-free static mesh component on the owner actor, placed in
	// world space (it does not follow the owner by itself), hidden until shown. Material may be null (the
	// mesh's own material is used); Color is set on the material's "Color" and "EmissiveColor" parameters,
	// so both the engine's BasicShapeMaterial and its EmissiveMeshMaterial are tinted. Returns null if
	// Mesh is null or there is no owner. Removed automatically in EndPlay.
	UStaticMeshComponent* CreateVisualMesh(UStaticMesh* Mesh, UMaterialInterface* Material, const FLinearColor& Color);

	// Gives MeshComponent its own instance of Material (or of its current material if Material is null)
	// tinted with Color. Returns null if there is no material to instance.
	static UMaterialInstanceDynamic* TintVisual(UMeshComponent* MeshComponent, UMaterialInterface* Material, const FLinearColor& Color);

	// Registers a component made by a derived class (an instanced mesh, say) for removal in EndPlay.
	void TrackVisual(USceneComponent* Visual);

	UPROPERTY(Transient)
	TObjectPtr<UStatsComponent> Stats;

	UPROPERTY(Transient)
	TObjectPtr<UHealthComponent> Health;

private:
	UFUNCTION()
	void HandleOwnerStatChanged(EGrantMoneyStat Stat, float OldValue, float NewValue);

	// The run controller, looked up again now and then if the level does not have one yet.
	const ARunController* ResolveRunController() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Visuals;

	mutable TWeakObjectPtr<const ARunController> CachedRunController;
	mutable double NextRunControllerSearchTime = 0.0;

	int32 CachedLevel = 0;
	bool bWasActive = false;
};
