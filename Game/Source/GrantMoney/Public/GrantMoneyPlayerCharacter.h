// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Character.h"
#include "GrantMoneyStatTypes.h"
#include "InputCoreTypes.h"
#include "PlayerMovementLogic.h"
#include "StaticCharacterMotion.h"
#include "GrantMoneyPlayerCharacter.generated.h"

class UAnimationAsset;
class UAutoAttackComponent;
class UChainLightningComponent;
class UDamageNumberComponent;
class UDashComponent;
class UDashStrikeComponent;
class UInputAction;
class UInputMappingContext;
class UGrantMoneyCharacterVisualData;
class UHealthComponent;
class ULevelComponent;
class UOrbitBladesComponent;
class UPickupComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UShockwaveComponent;
class USlideComponent;
class USoundBase;
class UStarterWeaponComponent;
class UStatsComponent;
class UTotemOfferComponent;
class UUpgradeComponent;
struct FInputActionValue;

/**
 * The player's playable character. Uses the standard ACharacter capsule and
 * CharacterMovementComponent. Moves relative to the active camera's yaw.
 * Looks like Epic's Manny (SKM_Manny_Simple) and switches between an idle and
 * a jog animation based on ground speed. A UGrantMoneyCharacterVisualData asset
 * can override the mesh, animation and placement without recompiling. Health
 * comes from a UHealthComponent backed by a UStatsComponent. It starts every run
 * with a UStarterWeaponComponent that fires at nearby enemies by itself, and a UPickupComponent that
 * draws in nearby pickups such as XP orbs. XP is the Experience stat, turned into a level and upgrade
 * choices by ULevelComponent and UUpgradeComponent (SCRUM-36): see HandleLevelGained,
 * HandleUpgradeChoiceReady and HandleUpgradeChoicesResolved, which route those events to the local
 * AMapCameraPlayerController to pause the game and show the choice. The view comes from
 * the map camera, not this class. Reaching zero health ends the run as a loss (SCRUM-44): see
 * HandleHealthDepleted, which asks the level's ARunController to transition to Lost. The MoveSpeed stat
 * drives GetCharacterMovement()->MaxWalkSpeed directly (see HandleStatChanged), since the movement
 * component reads its own property every tick rather than asking Stats for it.
 *
 * Jump and dash (SCRUM-X1): Space jumps and Left Shift dashes by default. Both input actions and their
 * mapping context are created in C++ at runtime (BuildAbilityMappingContext) and added next to the map
 * camera context, so no input asset is needed; the keys are the editable JumpKeys / DashKeys lists.
 * The jump is tuned as a height in cm (JumpHeight) and converted to the engine's launch speed, with coyote
 * time and jump buffering from FJumpAssistState. The dash lives on UDashComponent. Neither works while the
 * game is paused, after the run has ended or once the player is dead (IsMovementAbilityBlocked).
 * ApplyKnockback is the one way other gameplay code should shove the player around.
 *
 * Combat variety (SCRUM-X4): next to the starter weapon the player carries four more automatic attacks,
 * all locked until an upgrade unlocks them: UOrbitBladesComponent, UShockwaveComponent,
 * UChainLightningComponent and UDashStrikeComponent. Every hit of every attack, the orb included, goes
 * through UCombatDamageSubsystem::DealDamage, which rolls a critical hit from the CritChance and
 * CritMultiplier stats set here. UDamageNumberComponent shows those hits as floating numbers.
 *
 * Player model slot (SCRUM-X7): everything about the look comes from a UGrantMoneyCharacterVisualData
 * asset (ApplyVisualDataAsset / SetVisualData), so a dedicated model is an Editor task. A rigged model
 * plays one animation per state, chosen by FPlayerLocomotion::SelectPose from Idle, Jog, Jump, Fall, Land,
 * Dash, Hurt and Death (empty slots fall back), or runs an Animation Blueprint. An unrigged model (a
 * static mesh) is hung from a pivot at the feet and bobbed, leaned and squashed by FStaticCharacterMotion.
 * The asset can also resize the capsule. DeathScreenDelaySeconds (0 by default) holds the Game Over
 * screen back so a death animation can be seen.
 */
UCLASS()
class GRANTMONEY_API AGrantMoneyPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AGrantMoneyPlayerCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UStatsComponent* GetStats() const { return Stats; }
	UHealthComponent* GetHealth() const { return Health; }
	UStarterWeaponComponent* GetStarterWeapon() const { return StarterWeapon; }
	UPickupComponent* GetPickups() const { return Pickups; }
	ULevelComponent* GetLevelComponent() const { return LevelComponent; }
	UUpgradeComponent* GetUpgradeComponent() const { return UpgradeComponent; }
	UTotemOfferComponent* GetTotemOffers() const { return TotemOffers; }
	UDashComponent* GetDash() const { return Dash; }
	UOrbitBladesComponent* GetOrbitBlades() const { return OrbitBlades; }
	UShockwaveComponent* GetShockwave() const { return Shockwave; }
	UChainLightningComponent* GetChainLightning() const { return ChainLightning; }
	UDashStrikeComponent* GetDashStrike() const { return DashStrike; }
	UDamageNumberComponent* GetDamageNumbers() const { return DamageNumbers; }

	// Switches every automatic attack on or off at once: the starter weapon (through its target range,
	// as GrantMoney.PlayerWeapon always did) and every UAutoAttackComponent. Levels and upgrades are untouched.
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetAutoAttacksEnabled(bool bEnabled);

	// What the jump key does: jumps now if standing (or just walked off a ledge, within CoyoteTimeSeconds),
	// otherwise remembers the press for JumpBufferSeconds so landing in time still jumps. Returns true if a
	// jump was started by this call. Does nothing while IsMovementAbilityBlocked.
	UFUNCTION(BlueprintCallable, Category = "Movement|Jump")
	bool RequestJump();

	// What the dash key does: dashes along the current movement input, or the facing direction with no input.
	UFUNCTION(BlueprintCallable, Category = "Movement|Dash")
	bool RequestDash();

	// Holds (or lets go of) the slide from code, as if its key were down. The key works whatever this is set to.
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetSlideRequested(bool bRequested) { bSlideRequested = bRequested; }

	// Throws the player with LaunchVelocity (cm/s, world space; replaces the current velocity). The safe way
	// for an enemy attack or a level hazard to push the player: it ends a dash in progress first, and is
	// ignored (returns false) while the player is dead, the game is paused or the run is over. A dash that is
	// currently granting immunity dodges the knockback too, unless bIgnoreDashInvulnerability is set.
	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool ApplyKnockback(FVector LaunchVelocity, bool bIgnoreDashInvulnerability = false);

	// True while jump and dash must not start: the game is paused, the run is Won or Lost, or the player is dead.
	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsMovementAbilityBlocked() const;

	// Pushes JumpHeight, JumpGravityScale and JumpAirControl into the movement component. Called at
	// BeginPlay; call it again after changing those values at runtime.
	UFUNCTION(BlueprintCallable, Category = "Movement|Jump")
	void ApplyJumpSettings();

	// Gravity acting on the player in cm/s^2, as a positive number (world gravity times JumpGravityScale).
	UFUNCTION(BlueprintPure, Category = "Movement|Jump")
	float GetJumpGravity() const;

	// Seconds a full jump spends in the air when it lands at the height it left from.
	UFUNCTION(BlueprintPure, Category = "Movement|Jump")
	float GetJumpAirTime() const;

	// Ground distance (cm) a full jump covers at the current top move speed, landing at the same height.
	UFUNCTION(BlueprintPure, Category = "Movement|Jump")
	float GetJumpDistance() const;

	// ---- Player model (SCRUM-X7) ----

	// Puts the class's built-in look back (Manny, idle/jog, the default capsule), then applies Data on top.
	// Null just restores the built-in look. Safe to call at any time during play, any number of times.
	UFUNCTION(BlueprintCallable, Category = "Visual")
	void SetVisualData(const UGrantMoneyCharacterVisualData* Data);

	// The asset currently applied, or null for the built-in look.
	const UGrantMoneyCharacterVisualData* GetAppliedVisualData() const { return AppliedVisualData; }

	// True while the player is shown as an unrigged static mesh.
	bool IsUsingStaticMeshVisual() const { return StaticVisualMesh != nullptr; }
	UStaticMeshComponent* GetStaticVisualMesh() const { return StaticVisualMesh; }

	// The static mesh's parent, at the player's feet: the procedural motion moves and scales this.
	USceneComponent* GetStaticVisualPivot() const { return StaticVisualPivot; }
	const FStaticCharacterMotionState& GetStaticMotionState() const { return StaticMotionState; }

	// False when an Animation Blueprint, a preview animation or a static mesh has taken over.
	bool IsUsingBuiltInLocomotion() const { return bUseBuiltInLocomotion; }

	// The animation the built-in logic plays for Pose, or null if that slot is empty.
	UAnimationAsset* GetAnimationForPose(EPlayerLocomotionPose Pose) const;

	// Which slots have an animation right now.
	FPlayerAnimationSlots GetAnimationSlots() const;

	// The pose the built-in logic chose last tick.
	EPlayerLocomotionPose GetCurrentPose() const { return CurrentPose; }

	// What the animation logic and the static motion are told about this frame.
	FPlayerLocomotionInput MakeLocomotionInput() const;

	// True between a death and the loss it causes, while DeathScreenDelaySeconds runs.
	bool IsDying() const { return bDying; }

	// Seconds between the player's death and the run being lost (which shows the Game Over screen and
	// pauses the game). 0 = at once, as it always was. A visual data asset sets it with its death animation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (ClampMin = "0.0", ClampMax = "5.0", Units = "s"))
	float DeathScreenDelaySeconds = 0.0f;

	const UInputAction* GetMoveAction() const { return MoveAction; }
	const TArray<FKey>& GetJumpKeys() const { return JumpKeys; }
	const TArray<FKey>& GetDashKeys() const { return DashKeys; }
	const TArray<FKey>& GetSlideKeys() const { return SlideKeys; }

	USlideComponent* GetSlide() const { return Slide; }

	// Builds the runtime mapping context for the actions: every key in JumpKeys to JumpAction, every key
	// in DashKeys to DashAction, every key in SlideKeys to SlideAction. Invalid keys are skipped. Static and world-free so it can be tested.
	static UInputMappingContext* BuildAbilityMappingContext(UObject* Outer, UInputAction* InJumpAction, const TArray<FKey>& InJumpKeys, UInputAction* InDashAction, const TArray<FKey>& InDashKeys,
		UInputAction* InSlideAction = nullptr, const TArray<FKey>& InSlideKeys = TArray<FKey>());

	virtual bool CanJumpWhileFalling() const override;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;

	// How high a full jump lifts the player's feet, in cm. Must comfortably exceed one terrain step
	// (about 100 cm) and stay well under the boundary wall (300 cm by default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Jump", meta = (ClampMin = "0.0", Units = "cm"))
	float JumpHeight = 160.0f;

	// Gravity multiplier for the player. Higher = a snappier, shorter jump for the same JumpHeight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Jump", meta = (ClampMin = "0.1"))
	float JumpGravityScale = 2.5f;

	// How much steering the player has in the air: 0 = none, 1 = the same as on the ground.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Jump", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float JumpAirControl = 0.7f;

	// A jump is still allowed this long after walking off a ledge. 0 turns it off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Jump", meta = (ClampMin = "0.0", Units = "s"))
	float CoyoteTimeSeconds = 0.12f;

	// A jump pressed this long before landing still happens on touchdown. 0 turns it off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Jump", meta = (ClampMin = "0.0", Units = "s"))
	float JumpBufferSeconds = 0.12f;
	// Running XP total (the Experience stat). Orbs add to it when they arrive.
	float GetExperience() const;
protected:
	// Max health and future player stats. Buffs and upgrades add modifiers here.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UStatsComponent> Stats;

	// Current health; reads MaxHealth from Stats.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UHealthComponent> Health;

	// The weapon the player starts with. Fires automatically; tune damage, interval, range and speed on it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UStarterWeaponComponent> StarterWeapon;

	// Detects pickups within its radius and draws them in. Tune the radius on it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UPickupComponent> Pickups;

	// Turns the Experience stat into a level and progress toward the next one (SCRUM-36).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression")
	TObjectPtr<ULevelComponent> LevelComponent;

	// Queues level-ups into upgrade choices and applies the one picked (SCRUM-36).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression")
	TObjectPtr<UUpgradeComponent> UpgradeComponent;

	// The powerup menu a charged totem opens (SCRUM-X10). Tuned in Project Settings > Game > Totem Powerups.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression")
	TObjectPtr<UTotemOfferComponent> TotemOffers;

	// Dash rules and movement (SCRUM-X1). Tune distance, duration, cooldown, charges and immunity on it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<UDashComponent> Dash;

	// The momentum slide. Tune how long it lasts, how much slopes matter and how it steers on it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<USlideComponent> Slide;

	// The extra automatic attacks (SCRUM-X4). Each is locked (level 0) until its upgrade is picked; tune
	// what each level is worth on the component.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UOrbitBladesComponent> OrbitBlades;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UShockwaveComponent> Shockwave;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UChainLightningComponent> ChainLightning;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UDashStrikeComponent> DashStrike;

	// Floating damage numbers for this player's hits (SCRUM-X4). Colours, sizes and the on/off switch are on it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UDamageNumberComponent> DamageNumbers;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;

	void HandleMove(const FInputActionValue& Value);

	// Optional override of the built-in Manny defaults. Defaults to
	// /Game/Characters/Player/DA_PlayerVisual; if that asset doesn't exist the
	// Manny defaults set in the constructor are used.
	UPROPERTY(EditAnywhere, Category = "Visual")
	TSoftObjectPtr<UGrantMoneyCharacterVisualData> VisualData;

	// Played while standing still.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> IdleAnimation;

	// Played while moving.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> JogAnimation;

	// Played once while in the air (and held on its last frame). Empty keeps idle/jog in the air.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> JumpAnimation;

	// Played while dashing. Empty keeps idle/jog during a dash.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> DashAnimation;

	// Played while sliding. Empty leans the idle pose back by SlideLeanDegrees instead.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> SlideAnimation;

	// How far the model leans back in a slide when there is no slide animation, and how far its feet go ahead.
	UPROPERTY(EditAnywhere, Category = "Animation", meta = (ClampMin = "0.0", ClampMax = "85.0", Units = "deg"))
	float SlideLeanDegrees = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Animation", meta = (ClampMin = "0.0", Units = "cm"))
	float SlideFeetForward = 45.0f;

	// Played while falling (SCRUM-X7). Empty uses the jump animation for the whole time in the air.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> FallAnimation;

	// Played once just after touching down, for LandPoseSeconds. Empty goes straight back to idle/jog.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> LandAnimation;

	// Played once just after being hit, for HurtPoseSeconds. Empty shows nothing.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> HurtAnimation;

	// Played once when health reaches zero. Only seen if DeathScreenDelaySeconds gives it time.
	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimationAsset> DeathAnimation;

	// How long the landing pose lasts.
	UPROPERTY(EditAnywhere, Category = "Animation", meta = (ClampMin = "0.0", ClampMax = "2.0", Units = "s"))
	float LandPoseSeconds = 0.2f;

	// How long the hurt pose lasts.
	UPROPERTY(EditAnywhere, Category = "Animation", meta = (ClampMin = "0.0", ClampMax = "2.0", Units = "s"))
	float HurtPoseSeconds = 0.3f;

	// Ground speed (cm/s) above which the jog animation plays.
	UPROPERTY(EditAnywhere, Category = "Animation", meta = (ClampMin = "0"))
	float JogSpeedThreshold = 5.0f;

	// Defaults to /Game/Input/IA_CameraMove (Axis2D: X right, Y forward). Must be
	// mapped in the mapping context the PlayerController adds.
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	// Keys that jump. Mapped at runtime, so no input asset is involved.
	UPROPERTY(EditAnywhere, Category = "Input")
	TArray<FKey> JumpKeys;

	// Keys that dash.
	UPROPERTY(EditAnywhere, Category = "Input")
	TArray<FKey> DashKeys;

	// Keys that slide, for as long as they are held.
	UPROPERTY(EditAnywhere, Category = "Input")
	TArray<FKey> SlideKeys;

	// Priority of the runtime jump/dash/slide mapping context. Above the map camera context (0) so these keys win.
	UPROPERTY(EditAnywhere, Category = "Input")
	int32 AbilityMappingPriority = 1;

	// Played (not positioned) when a jump leaves the ground. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TSoftObjectPtr<USoundBase> JumpSound;

	// Played (not positioned) on landing from a fall faster than LandSoundMinFallSpeed. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TSoftObjectPtr<USoundBase> LandSound;

	// Downward speed (cm/s) a landing needs before LandSound plays, so stepping off a kerb is silent.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = "0.0"))
	float LandSoundMinFallSpeed = 300.0f;

	// Played (not positioned) when the player is hurt but not killed. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TSoftObjectPtr<USoundBase> HurtSound;

	// Played each time the player gains a level, as the upgrade choice opens. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TSoftObjectPtr<USoundBase> LevelUpSound;

private:
	// Bound to Health->OnHealthChanged. Plays HurtSound when health went down and the player is still alive.
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* ChangedHealth, float NewHealth, float Delta);

	// Loads the VisualData asset (if there is one) and applies it. Called at BeginPlay.
	void ApplyVisualData();

	// Applies Data over whatever look the character has now.
	void ApplyVisualDataAsset(const UGrantMoneyCharacterVisualData* Data);

	// Back to the class's built-in look: mesh, placement, animations, timings and capsule.
	void ResetVisualToClassDefaults();

	// Shows StaticMesh in place of the skeletal mesh, hung from a pivot at the feet.
	void ApplyStaticMeshVisual(const UGrantMoneyCharacterVisualData* Data, UStaticMesh* LoadedMesh);
	void RemoveStaticMeshVisual();

	// Moves the static mesh's pivot for this frame.
	void UpdateStaticVisual(float DeltaSeconds);

	// Tells the slide component whether the key is down and whether sliding is allowed now.
	void UpdateSlideInput();

	// Leans a skeletal model back for a slide that has no animation of its own.
	void UpdateSlidePose(float DeltaSeconds);

	// Resizes the capsule and keeps the feet where they were.
	void SetPlayerCapsuleSize(float Radius, float HalfHeight);

	void PlayLocomotionAnimation(UAnimationAsset* Animation, bool bLooping = true);

	// Ends the run as a loss: at once, or when DeathScreenDelaySeconds has passed.
	void FinishDeath();

	void HandleJumpPressed(const FInputActionValue& Value);
	void HandleDashPressed(const FInputActionValue& Value);

	FJumpAssistSettings MakeJumpAssistSettings() const;

	// Creates the jump/dash actions and their mapping context (once) and adds the context for a local player.
	void AddAbilityMappingContext();
	void RemoveAbilityMappingContext();

	// Bound to Health->OnDeath. Ends the run as a loss; does nothing if no ARunController is found
	// (for example a test world with no run set up) or the run cannot be lost from its current state.
	UFUNCTION()
	void HandleHealthDepleted(UHealthComponent* DepletedHealth, AActor* DamageCauser);

	// Bound to LevelComponent->OnLevelUp. Forwards to UpgradeComponent->NotifyLevelGained.
	UFUNCTION()
	void HandleLevelGained(int32 NewLevel, int32 PreviousLevel);

	// Bound to UpgradeComponent->OnChoiceReady. Tells the local player controller to pause and show (or
	// refresh, if already showing) the level-up choice screen.
	UFUNCTION()
	void HandleUpgradeChoiceReady();

	// Bound to UpgradeComponent->OnChoicesResolved. Tells the local player controller to hide the
	// choice screen and unpause.
	UFUNCTION()
	void HandleUpgradeChoicesResolved();

	// The same two steps for TotemOffers.
	void HandleTotemOfferOpened();
	void HandleTotemOfferClosed();

	// Bound to Stats->OnStatChanged. Keeps GetCharacterMovement()->MaxWalkSpeed in sync with the
	// MoveSpeed stat, so a Move Speed upgrade (or any other MoveSpeed modifier) takes effect immediately.
	UFUNCTION()
	void HandleStatChanged(EGrantMoneyStat Stat, float OldValue, float NewValue);

	// The animation currently playing from the built-in idle/jog logic.
	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> CurrentAnimation;

	// False when a data asset supplies its own animation setup.
	bool bUseBuiltInLocomotion = true;

	EPlayerLocomotionPose CurrentPose = EPlayerLocomotionPose::Idle;

	// Count down from LandPoseSeconds / HurtPoseSeconds; above 0 means the pose is wanted.
	float LandPoseRemaining = 0.0f;

	// How the visual data asset wants landings and falls shown, and how fast the last landing was.
	FPlayerLandingSettings Landing;
	float FallPoseMinSpeed = 0.0f;
	float LastLandingSpeed = 0.0f;

	// Time in the air, and whether a jump started it.
	float AirSeconds = 0.0f;
	bool bJumpedIntoAir = false;
	float HurtPoseRemaining = 0.0f;

	// 0 = upright, 1 = fully leaned back in a slide.
	float SlidePoseAlpha = 0.0f;
	bool bSlideRequested = false;

	bool bDying = false;
	FTimerHandle DeathTimer;

	UPROPERTY(Transient)
	TObjectPtr<const UGrantMoneyCharacterVisualData> AppliedVisualData;

	// The unrigged model and its pivot. Created only when a visual data asset supplies a static mesh.
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> StaticVisualPivot;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> StaticVisualMesh;

	FStaticCharacterMotionSettings StaticMotionSettings;
	FStaticCharacterMotionState StaticMotionState;

	// Coyote time and jump buffering.
	FJumpAssistState JumpAssist;

	// Set when a jump was requested in the air inside the coyote window; lets the engine's jump check
	// (CanJumpWhileFalling) accept that one jump. Cleared when the jump happens, on landing, or when the
	// engine dropped the request.
	bool bCoyoteJumpPending = false;

	// Runtime input for jump and dash; no assets.
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DashAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SlideAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> AbilityMappingContext;
};
