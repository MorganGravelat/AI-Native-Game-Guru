// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "DamageNumberComponent.generated.h"

class UFont;
class UMaterialInterface;
class UTextRenderComponent;

/** Pure rules for floating damage numbers: the text, how it moves, how it shrinks and which way it faces. */
struct GRANTMONEY_API FDamageNumberMath
{
	// "12" for a normal hit, "24!" for a critical one. Rounded to the nearest whole number, and never "0"
	// for a hit that did some damage.
	static FString FormatDamage(float Damage, bool bCritical);

	// How far up the number has floated at Alpha (0 = just appeared, 1 = about to vanish): fast at first,
	// slowing to a stop at RiseDistance.
	static float GetRiseAt(float Alpha, float RiseDistance);

	// The number's size multiplier at Alpha: it pops in a little oversized, settles to 1, then shrinks
	// away over the last part of its life.
	static float GetScaleAt(float Alpha);

	// The rotation that turns a text component (which reads from its +X side) to face a camera looking
	// along CameraRotation, flat on the screen.
	static FRotator GetFacingRotation(const FRotator& CameraRotation);
};

/**
 * One floating damage number: text that pops up over a hit enemy, drifts upward facing the camera and
 * vanishes. Spawned and reused by UDamageNumberComponent; nothing else needs to touch it. It has no
 * collision and takes no part in gameplay.
 */
UCLASS(NotPlaceable)
class GRANTMONEY_API ADamageNumber : public AActor
{
	GENERATED_BODY()

public:
	ADamageNumber();

	virtual void Tick(float DeltaSeconds) override;

	// Shows Text at Location for LifetimeSeconds, floating up RiseDistance. Restarts a number already showing.
	void Play(const FVector& Location, const FString& Text, const FColor& Color, float WorldSize, float LifetimeSeconds, float RiseDistance);

	// Hides the number and stops its tick, ready to be reused.
	void Finish();

	bool IsPlaying() const { return bPlaying; }

	// Seconds since Play.
	float GetElapsedSeconds() const { return Elapsed; }

	// The text height asked for in Play, before the pop / shrink scale.
	float GetBaseWorldSize() const { return BaseWorldSize; }

	UTextRenderComponent* GetTextComponent() const { return TextComponent; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Damage Number")
	TObjectPtr<UTextRenderComponent> TextComponent;

private:
	// Moves, scales and turns the text for the current Elapsed time.
	void ApplyPose();

	FVector StartLocation = FVector::ZeroVector;
	float Elapsed = 0.0f;
	float Lifetime = 0.7f;
	float Rise = 80.0f;
	float BaseWorldSize = 40.0f;
	bool bPlaying = false;
};

/**
 * Floating damage numbers for the owner's attacks (SCRUM-X4). Listens to
 * UCombatDamageSubsystem::OnDamageDealt and, for every hit the owner dealt, pops a number over the
 * target: white for a normal hit, bigger and yellow for a critical one. Hits by anyone else are ignored.
 *
 * Numbers are ADamageNumber actors kept in a small pool and reused, so a crowded fight does not spawn
 * and destroy an actor per hit. At most MaxActiveNumbers show at once; past that the oldest is reused.
 * bShowDamageNumbers (and GrantMoney.DamageNumbers) switches the whole thing off.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UDamageNumberComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDamageNumberComponent();

	// Shows one number at Location. Returns the number used, or null if numbers are switched off, Damage
	// is below MinDamageToShow or there is no world.
	ADamageNumber* ShowNumber(const FVector& Location, float Damage, bool bCritical);

	// Switches numbers on or off. Switching off also removes the ones on screen.
	UFUNCTION(BlueprintCallable, Category = "Damage Numbers")
	void SetShowDamageNumbers(bool bShow);

	// Numbers on screen right now.
	UFUNCTION(BlueprintPure, Category = "Damage Numbers")
	int32 GetActiveNumberCount() const;

	// Number actors made so far (showing or waiting to be reused).
	int32 GetPooledNumberCount() const { return Numbers.Num(); }

	// Master switch.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers")
	bool bShowDamageNumbers = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers")
	FColor NormalColor = FColor(255, 255, 255);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers")
	FColor CriticalColor = FColor(255, 210, 40);

	// Text height of a normal hit's number.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (ClampMin = "1.0", Units = "cm"))
	float NormalSize = 42.0f;

	// Text height of a critical hit's number.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (ClampMin = "1.0", Units = "cm"))
	float CriticalSize = 68.0f;

	// Seconds a number stays on screen.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (ClampMin = "0.05", Units = "s"))
	float LifetimeSeconds = 0.7f;

	// How far a number floats up over its life.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (ClampMin = "0.0", Units = "cm"))
	float RiseDistance = 90.0f;

	// Each number starts up to this far to either side of the hit, so several hits on one enemy do not stack exactly.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (ClampMin = "0.0", Units = "cm"))
	float HorizontalJitter = 30.0f;

	// How far above the top of the target a number starts.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (Units = "cm"))
	float StartHeightOffset = 20.0f;

	// Most numbers on screen at once. One more reuses the oldest.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (ClampMin = "1"))
	int32 MaxActiveNumbers = 40;

	// Hits weaker than this show no number.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers", meta = (ClampMin = "0.0"))
	float MinDamageToShow = 0.5f;

	// Optional material for the text (an unlit one reads best). Empty = the text component's default.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers")
	TObjectPtr<UMaterialInterface> TextMaterial;

	// Optional font. Empty = the text component's default.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Numbers")
	TObjectPtr<UFont> TextFont;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleDamageDealt(AActor* Attacker, AActor* Target, float Damage, bool bCritical, const FVector& Location);

	// A number that is free, a new one if the pool may still grow, or else the one that has been showing longest.
	ADamageNumber* AcquireNumber();

	UPROPERTY(Transient)
	TArray<TObjectPtr<ADamageNumber>> Numbers;

	FDelegateHandle DamageDealtHandle;
};
