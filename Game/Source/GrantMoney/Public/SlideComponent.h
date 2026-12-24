// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SlideLogic.h"
#include "SlideComponent.generated.h"

class ACharacter;
class UDashComponent;

/**
 * A momentum slide for a character, held for as long as the slide key is down. The rules are the pure
 * FSlideState and FSlideMath in SlideLogic.h; this component applies them to the movement component.
 *
 * On the ground the slide owns the velocity: running, ground friction and braking are switched off, and the speed
 * changes only by friction, slopes and steering. In the air the movement component already keeps a speed above the
 * running speed, so a jump out of a slide carries it. For LandingGraceSeconds after touching down braking stays off,
 * so landing with the key held goes straight back into a slide, and a quick jump keeps its speed even without it.
 *
 * A slide held through a dash, or started just after one, takes most of the dash's speed along (DashCarry).
 *
 * The numbers are not on this component but in Project Settings > Game > Player Slide, read afresh every frame.
 *
 * Collision is untouched: the player keeps its normal capsule, and walls and enemies stop a slide as they stop a run.
 */
UCLASS(ClassGroup = (Movement), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API USlideComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USlideComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// Whether the slide key is down, and whether sliding is allowed now (not while dashing, dead and so on).
	// The character sets this every frame.
	void SetInput(bool bInHeld, bool bInAllowed);

	// Ends a slide and forgets its momentum (a knockback took over).
	UFUNCTION(BlueprintCallable, Category = "Slide")
	void CancelSlide();

	// True while sliding on the ground. For animation.
	UFUNCTION(BlueprintPure, Category = "Slide")
	bool IsSliding() const { return State.bSliding; }

	const FSlideState& GetState() const { return State; }

	// The project's settings, or the override.
	const FSlideSettings& GetSettings() const;

	// Uses these numbers instead of the project's. For tests, and for characters that should slide differently.
	void SetSettingsOverride(const FSlideSettings& InSettings) { SettingsOverride = InSettings; }

	// What TickComponent does.
	void AdvanceSlide(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleDashStarted(FVector Direction);

	UFUNCTION()
	void HandleDashEnded();

	// Switches the movement component's ground braking, and its input acceleration, off or back to normal.
	void SetMovementOverride(bool bNoBraking, bool bNoInput);

	FSlideState State;
	bool bHeld = false;
	bool bAllowed = true;
	TOptional<FSlideSettings> SettingsOverride;

	// Seconds until a slide may get its starting push again.
	float BoostCooldownRemaining = 0.0f;

	// The speed the last dash leaves for a slide, its direction, and how much longer it is on offer.
	float SpeedBeforeDash = 0.0f;
	float DashOfferSpeed = 0.0f;
	float DashOfferRemaining = 0.0f;
	FVector DashOfferDirection = FVector::ForwardVector;

	// The movement component's own values, kept while bOverridden.
	bool bOverridden = false;
	float NormalAcceleration = 0.0f;
	float NormalBrakingFrictionFactor = 0.0f;
	float NormalBrakingDeceleration = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> OwnerCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UDashComponent> Dash;
};
