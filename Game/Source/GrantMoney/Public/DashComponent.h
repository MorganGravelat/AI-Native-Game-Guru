// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DashLogic.h"
#include "EnemySpawnPlacement.h"
#include "DashComponent.generated.h"

class ACharacter;
class UHealthComponent;
class USoundBase;
class UStatsComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGrantMoneyDashStarted, FVector, Direction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGrantMoneyDashEnded);

/**
 * A short burst of speed for a character (SCRUM-X1): a fixed distance in a fixed time, then a cooldown.
 *
 * The rules (charges, cooldown, the air-dash allowance, the immunity window) are the pure FDashState in
 * DashLogic.h. This component is the part that touches the world: it moves the owner through its
 * UCharacterMovementComponent with a constant-velocity root motion source, so the dash is swept like any
 * other movement (it stops at walls and enemies' blocking shapes instead of teleporting through them),
 * works the same on the ground and in the air (the dash is flat: gravity is suspended for its length),
 * and ignores movement input until it ends.
 *
 * Staying on the map: when a TileMapRenderer with a built map exists, the dash is shortened so the owner's
 * centre never leaves the playable cells (the same FSpawnArena rule the boss lunge uses). The boundary wall
 * is the second line of defence. A dash that was shortened this way ends at a standstill; a full-length one
 * ends at no more than normal top speed. With no map (a test world, an empty level) only collision limits it.
 *
 * Cooldown: CooldownSeconds is the base number. If the owner has a UStatsComponent, its DashCooldown
 * modifiers apply on top (UStatsComponent::GetStatFromBase), which is how the "Quick Step" upgrade and any
 * later buff shorten it. Nothing needs to set a DashCooldown base stat.
 *
 * Immunity: with bInvulnerableWhileDashing, the owner's UHealthComponent ignores damage for
 * InvulnerabilitySeconds from the start of each dash (source name "Dash").
 */
UCLASS(ClassGroup = (Movement), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UDashComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDashComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// Starts a dash along MovementInput (world space, flattened), or along the owner's facing when that is
	// zero. Returns false, changing nothing, if no dash is available (cooldown, air-dash limit, already
	// dashing), the game is paused, the run is over, the owner is dead, or there is no room to move.
	UFUNCTION(BlueprintCallable, Category = "Dash")
	bool RequestDash(FVector MovementInput);

	// Ends a dash in progress at once (a knockback, a level transition). The charge stays spent.
	UFUNCTION(BlueprintCallable, Category = "Dash")
	void CancelDash();

	// Refills every charge and clears the cooldown, for example when a new level starts.
	UFUNCTION(BlueprintCallable, Category = "Dash")
	void ResetDash();

	UFUNCTION(BlueprintPure, Category = "Dash")
	bool IsDashing() const { return State.IsDashing(); }

	// True while this component is keeping the owner immune to damage.
	UFUNCTION(BlueprintPure, Category = "Dash")
	bool IsDashInvulnerable() const { return bInvulnerabilityGranted; }

	// True if RequestDash would start a dash right now.
	UFUNCTION(BlueprintPure, Category = "Dash")
	bool CanDash() const;

	// 1 when a dash is available, otherwise 0..1 progress toward the next charge. For the HUD bar.
	UFUNCTION(BlueprintPure, Category = "Dash")
	float GetReadyFraction() const;

	// Seconds until the next charge comes back; 0 when charges are full.
	UFUNCTION(BlueprintPure, Category = "Dash")
	float GetCooldownRemaining() const;

	UFUNCTION(BlueprintPure, Category = "Dash")
	int32 GetCharges() const;

	UFUNCTION(BlueprintPure, Category = "Dash")
	int32 GetMaxCharges() const { return FMath::Max(1, MaxCharges); }

	// CooldownSeconds after the owner's DashCooldown stat modifiers, never below MinCooldownSeconds.
	UFUNCTION(BlueprintPure, Category = "Dash")
	float GetEffectiveCooldownSeconds() const;

	// Dash speed in cm/s (DashDistance / DashDurationSeconds).
	UFUNCTION(BlueprintPure, Category = "Dash")
	float GetDashSpeed() const;

	// The flat unit direction of the dash in progress (or of the last one).
	FVector GetDashDirection() const { return DashDirection; }

	// True if the last dash was cancelled, or shortened to stay on the map, instead of running its full length.
	bool WasLastDashCutShort() const { return bLastDashCutShort; }

	EDashPhase GetPhase() const { return State.Phase; }

	// The designer values as the pure settings struct, with the effective cooldown filled in.
	FDashSettings MakeSettings() const;

	// What TickComponent does. Public so tests can step the dash without a ticking world.
	void AdvanceDash(float DeltaSeconds);

	// Uses this arena instead of looking for a TileMapRenderer. For tests and for levels that build
	// their playable area some other way.
	void SetArenaOverride(const FSpawnArena& InArena);

	// Fires when a dash starts, with its flat unit direction. For effects and animation.
	UPROPERTY(BlueprintAssignable, Category = "Dash")
	FOnGrantMoneyDashStarted OnDashStarted;

	// Fires when a dash ends, whether it ran its length or was cancelled.
	UPROPERTY(BlueprintAssignable, Category = "Dash")
	FOnGrantMoneyDashEnded OnDashEnded;

	// How far one dash travels on open ground, in cm.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "0.0", Units = "cm"))
	float DashDistance = 450.0f;

	// How long one dash lasts. Shorter = faster for the same distance.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "0.02", Units = "s"))
	float DashDurationSeconds = 0.18f;

	// Seconds to get one charge back, before the DashCooldown stat's modifiers.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "0.0", Units = "s"))
	float CooldownSeconds = 1.5f;

	// Upgrades can never shorten the cooldown below this.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "0.0", Units = "s"))
	float MinCooldownSeconds = 0.25f;

	// Dashes that can be stored. 1 is a single dash with a cooldown.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "1"))
	int32 MaxCharges = 1;

	// Dashes allowed between leaving the ground and landing. 0 = no air dash, -1 = unlimited.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash", meta = (ClampMin = "-1"))
	int32 MaxAirDashes = 1;

	// The owner takes no damage for InvulnerabilitySeconds from the start of each dash.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash|Invulnerability")
	bool bInvulnerableWhileDashing = true;

	// Length of that immunity. Slightly longer than the dash by default so its last frame is covered.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash|Invulnerability", meta = (ClampMin = "0.0", Units = "s", EditCondition = "bInvulnerableWhileDashing"))
	float InvulnerabilitySeconds = 0.25f;

	// Shorten a dash that would carry the owner's centre off the playable map cells.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dash")
	bool bKeepInsidePlayableArea = true;

	// Played (not positioned) when a dash starts. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TSoftObjectPtr<USoundBase> DashSound;

	// The name this component registers with UHealthComponent::AddInvulnerability.
	static const FName InvulnerabilitySourceName;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// True if the game is paused, the run has ended or the owner is dead: no dash may start.
	bool IsBlocked() const;

	// The playable area to stay inside, if any. Looked up once and cached.
	const FSpawnArena* ResolveArena();

	// Stops the movement side of a dash: removes the root motion source and caps the leftover speed.
	void StopDashMovement();

	void SetInvulnerabilityGranted(bool bGranted);

	FDashState State;

	FSpawnArena Arena;
	bool bArenaResolved = false;
	bool bArenaOverridden = false;

	// Real seconds until the next look for a TileMapRenderer, so a level without one is not searched every dash.
	float ArenaSearchCooldown = 0.0f;

	FVector DashDirection = FVector::ForwardVector;

	// The dash in progress was shortened to stay on the map: it ends at a standstill instead of carrying
	// run speed over the edge.
	bool bDashShortened = false;
	bool bLastDashCutShort = false;

	// The movement component's handle for the dash in progress; 0 when there is none.
	uint16 RootMotionSourceId = 0;

	bool bInvulnerabilityGranted = false;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> OwnerCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UStatsComponent> Stats;

	UPROPERTY(Transient)
	TObjectPtr<UHealthComponent> Health;
};
