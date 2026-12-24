// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RewardTotem.generated.h"

class APawn;
class ARewardTotem;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraSystem;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTemporaryEffect;

UENUM(BlueprintType)
enum class ERewardTotemState : uint8
{
	// Waiting for the player, or charging while the player stands in range.
	Ready,
	// Used, and will be Ready again after CooldownSeconds (only when bSingleUse is off).
	Cooldown,
	// Used for good.
	Spent,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRewardTotemActivated, ARewardTotem*, Totem, AActor*, Activator);

/**
 * A world reward (SCRUM-39). While any part of the player is inside its glowing bubble, a bar above the totem fills
 * over ChargeSeconds (it drains again if they leave). When the bar is full the totem opens a choice of
 * powerups (SCRUM-X10, UTotemOfferComponent on the player). With bOfferChoice off, or for an activator
 * without that component, it gives a copy of every effect in Effects instead, through the activator's
 * UTemporaryEffectComponent.
 *
 * The rewards are data: Effects holds any UTemporaryEffect subclasses, each with its own duration and
 * strength, edited inline in the Details panel. The default is a small, permanent +10% move speed. A new
 * reward type is a new UTemporaryEffect subclass; neither this class nor the player changes.
 *
 * It looks like a stone shrine (SM_Shrine, CustomMesh) with a crystal in the slot on its front (Crystal,
 * SM_ShrineCrystal with the M_Gemstone material). The crystal grows brighter as the bar fills, dims again if
 * the bar drains, and stays fully lit once the totem has been used. Clear CustomMesh for the old glowing
 * pillar (the crystal is then hidden). A glowing disc shows the activation range and a bar turns to face
 * the camera. ARewardTotemSpawner places totems on the map at level start.
 */
UCLASS(Blueprintable)
class GRANTMONEY_API ARewardTotem : public AActor
{
	GENERATED_BODY()

public:
	ARewardTotem();

	virtual void Tick(float DeltaSeconds) override;

	// Fills or drains the bar for DeltaSeconds and activates when it is full. Called by Tick.
	void AdvanceCharge(float DeltaSeconds);

	// Opens the menu for Activator, or gives them Effects, now and regardless of charge. Returns how many
	// effects were applied (1 for an opened menu); if none could be (e.g. Activator has no Stats
	// component), the totem is not used up.
	UFUNCTION(BlueprintCallable, Category = "Totem")
	int32 Activate(AActor* Activator);

	// The ActivatorClass pawn most inside the bubble (ground distance, counting the pawn's own width), or null.
	APawn* FindActivator() const;

	// True if a body Margin cm wide around Point (on the ground, so height is ignored) touches the bubble: a
	// 100 cm engine sphere placed with BubbleTransform, so its scale is its size and it may be stretched.
	// OutDepth is how far in: 0 at the edge, 1 at the centre.
	static bool IsTouchingBubble(const FTransform& BubbleTransform, const FVector& Point, float Margin, float& OutDepth);

	// 0 = empty, 1 = full.
	UFUNCTION(BlueprintPure, Category = "Totem")
	float GetChargeProgress() const { return ChargeProgress; }

	UFUNCTION(BlueprintPure, Category = "Totem")
	ERewardTotemState GetState() const { return State; }

	// On: a full bar opens the totem menu (Project Settings > Game > Totem Powerups), and Effects is only
	// used if there is nothing to offer. Off: a full bar gives Effects at once.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Reward")
	bool bOfferChoice = true;

	// The fixed rewards. Each is copied onto the activator; these templates are never changed.
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Totem|Reward")
	TArray<TObjectPtr<UTemporaryEffect>> Effects;

	// Who can charge the totem. Defaults to the player character, so enemies standing nearby do nothing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Activation")
	TSubclassOf<APawn> ActivatorClass;


	// Seconds of standing in range to fill the bar.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Activation", meta = (ClampMin = "0.05", Units = "s"))
	float ChargeSeconds = 3.0f;

	// How fast the bar empties when nobody is in range, relative to filling. 1 = same speed, 0 = keeps its progress.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Activation", meta = (ClampMin = "0.0"))
	float DrainRate = 1.0f;

	// On: one use per run. Off: usable again after CooldownSeconds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Activation")
	bool bSingleUse = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Activation", meta = (ClampMin = "0.0", Units = "s", EditCondition = "!bSingleUse"))
	float CooldownSeconds = 30.0f;

	// The totem's look: the stone shrine by default. Its bottom is placed on the ground. Null = the glowing
	// pillar, without the crystal.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	TObjectPtr<UStaticMesh> CustomMesh;

	// Put on every material slot of the totem. Null = CustomMesh keeps its own materials.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	TObjectPtr<UMaterialInterface> CustomMaterial;

	// Size of the whole shrine: the stone, its crystal, its light and the height of the bar above it grow and
	// shrink together. Shown in the Blueprint viewport and in the level. The bubble (the charging area) is
	// separate. A much bigger shrine may need a larger Footprint Radius on the totem spawner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual", meta = (ClampMin = "0.25", ClampMax = "4.0", UIMin = "0.5", UIMax = "2.5"))
	float ShrineSize = 1.0f;

	// The scale the stone (or pillar) is drawn at: CustomMeshScale x ShrineSize.
	FVector GetTotemScale() const { return CustomMeshScale * ShrineSize; }

	// Scale of CustomMesh, before ShrineSize.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	FVector CustomMeshScale = FVector::OneVector;

	// On: the default pillar glows ReadyColor/SpentColor, replacing its material. Ignored (no tint) when
	// CustomMesh or CustomMaterial is set, so your own look is kept. The bar and range disc always glow.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	bool bTintTotemMesh = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	FLinearColor ReadyColor = FLinearColor(0.2f, 1.5f, 0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	FLinearColor SpentColor = FLinearColor(0.05f, 0.05f, 0.05f);

	// The crystal's glow with an empty bar (the Glow of its material). 0 = clear glass with no colour; the
	// glass fills with coloured light as the glow rises.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.0"))
	float CrystalMinGlow = 0.0f;

	// Its glow with a full bar, and from then on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.0"))
	float CrystalMaxGlow = 4.0f;

	// The colour it glows, and the colour of its light, when fully charged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal")
	FLinearColor CrystalGlowColor = FLinearColor(1.0f, 0.6f, 0.15f);

	// The colour it glows with an empty bar. It shifts towards CrystalGlowColor as the bar fills (through the
	// hues between them), so the colour shows the charge as well as the brightness.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal")
	FLinearColor CrystalStartColor = FLinearColor(0.15f, 0.3f, 1.0f);

	// Seconds for one slow "breath" of the glow and its light.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.1", Units = "s"))
	float CrystalPulseSeconds = 2.5f;

	// How far each breath dims the glow and light when fully lit: 0 = steady, 0.35 = down to 65% and back.
	// It breathes less with a part-charged bar, and not at all with an empty one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CrystalPulseDepth = 0.35f;

	// Brightness of the light the crystal casts when fully lit (none when the bar is empty). Kept low with a
	// wide reach, so it tints the stone and ground around it rather than lighting a bright spot. 0 = no light.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.0", Units = "cd"))
	float CrystalLightIntensity = 15.0f;

	// How far that light reaches.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.0", Units = "cm"))
	float CrystalLightRadius = 900.0f;

	// Size of the light's source: bigger spreads it out, with softer edges and no bright shine on the stone.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.0", Units = "cm"))
	float CrystalLightSoftness = 40.0f;

	// How much shine the light puts on nearby surfaces. Low keeps it a glow, not a flashlight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Crystal", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CrystalLightShine = 0.25f;

	// The breathing brightness, 1 - Depth at its dimmest and 1 at its brightest; 1 at TimeSeconds 0.
	static float ComputeCrystalPulse(float TimeSeconds, float PeriodSeconds, float Depth);

	// The crystal's colour at a charge (0 to 1): CrystalStartColor to CrystalGlowColor.
	FLinearColor ComputeCrystalColor(float Alpha) const;

	// How lit the crystal is: the bar's fill while it can be charged, fully lit once used.
	static float ComputeCrystalAlpha(ERewardTotemState State, float ChargeProgress);

	// How lit it is now, 0 to 1.
	float GetCrystalAlpha() const { return ComputeCrystalAlpha(State, ChargeProgress); }

	// The soft bubble around the shrine: a low dome (the Bubble component, BubbleMaterial, glowing at its edge)
	// and a soft light on the ground under it (the RangeDisc component, GroundGlowMaterial, fading out towards
	// the edge). Both take the crystal's colour, brighten as it charges and breathe with it. Hidden once the
	// shrine is used up.
	//
	// The bubble is the charging area: the bar fills while any part of the player is inside it. Its size and
	// place are the Bubble component's own: select it in the Blueprint viewport and scale or move it (X/Y =
	// width, Z = height). The ground light is attached to it and follows. By default it is 250 cm across in
	// radius (scale 5, 5, 2.75).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Bubble")
	TObjectPtr<UMaterialInterface> BubbleMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Bubble")
	TObjectPtr<UMaterialInterface> GroundGlowMaterial;

	// The bubble's radius in cm, from the Bubble component's scale.
	float GetBubbleRadius() const;

	// How bright the bubble is with an empty bar, so the range can be seen before charging.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Bubble", meta = (ClampMin = "0.0"))
	float BubbleIdleGlow = 0.3f;

	// How bright it is fully charged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Bubble", meta = (ClampMin = "0.0"))
	float BubbleChargedGlow = 1.2f;

	// The ground light's brightness compared with the bubble's.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Bubble", meta = (ClampMin = "0.0"))
	float GroundGlowStrength = 0.6f;

	// The bubble's colour and brightness now (the "Color" of its material).
	FLinearColor ComputeBubbleColor(float Alpha, float Pulse) const;

	UStaticMeshComponent* GetBubble() const { return Bubble; }
	UStaticMeshComponent* GetGroundGlow() const { return RangeDisc; }

	UStaticMeshComponent* GetCrystal() const { return Crystal; }
	UPointLightComponent* GetCrystalLight() const { return CrystalLight; }

	// Colour of the filled part of the bar. BarMaterial is Opaque and Lit, not an HDR glow, so this is a
	// plain 0..1 colour: a bold, clearly-visible red against BarBackgroundColor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	FLinearColor BarColor = FLinearColor(0.85f, 0.05f, 0.05f);

	// Colour of the unfilled part of the bar, behind BarColor. Default is white, so the red fill reads
	// clearly against it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual")
	FLinearColor BarBackgroundColor = FLinearColor::White;

	// Height (cm) of the bar's centre above the totem's base.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual", meta = (Units = "cm"))
	float BarHeight = 230.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Visual", meta = (ClampMin = "1.0", Units = "cm"))
	float BarLength = 120.0f;

	// Played once on activation (2D, full volume wherever the camera is).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Feedback")
	TObjectPtr<USoundBase> ActivationSound;

	// The sound of the bar charging, which should be as long as ChargeSeconds (3 s by default): the sound's
	// position follows the bar. It plays while the player stands in range. When the player steps off it stops, and
	// the bar drains; when they step back on it starts again at the point that matches where the bar now is (the
	// bar at 1 s of 3 resumes the sound from its 1 s mark), and a bar that drained to empty restarts the sound from the
	// beginning. Needs no Looping. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Feedback")
	TObjectPtr<USoundBase> ChargeSound;

	// Seconds into ChargeSound that match a bar fill (0 to 1): the fill times ChargeSeconds.
	static float ComputeChargeSoundTime(float Progress, float ChargeSeconds);

	// Optional Niagara burst at the totem on activation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Totem|Feedback")
	TObjectPtr<UNiagaraSystem> ActivationEffect;

	UPROPERTY(BlueprintAssignable, Category = "Totem")
	FOnRewardTotemActivated OnActivated;

	// True while the charge bar is drawn (hidden when empty and once spent).
	bool IsBarVisible() const;

protected:
	virtual void BeginPlay() override;
	// Applies the look and size, so the Blueprint viewport and the level show them before play.
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Base of the totem, at ground level.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<USceneComponent> SceneRoot;

	// The pillar. Blocks pawns, so nothing walks through it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<UStaticMeshComponent> TotemMesh;

	// The crystal in the shrine's slot. Move it in the Blueprint's viewport to fine-tune where it sits. No collision.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<UStaticMeshComponent> Crystal;

	// The crystal's light. Off with an empty bar.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<UPointLightComponent> CrystalLight;

	// The soft light on the ground under the bubble, attached to it, so it is as wide. No collision.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<UStaticMeshComponent> RangeDisc;

	// The soft dome around the shrine. Scale and move it to resize the bubble. No collision.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<UStaticMeshComponent> Bubble;

	// Turned to face the camera; holds the bar.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<USceneComponent> BarPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<UStaticMeshComponent> BarBackground;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Totem")
	TObjectPtr<UStaticMeshComponent> BarFill;

	UPROPERTY(EditAnywhere, Category = "Totem|Visual")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	// Separate material for the bar's two meshes. GlowMaterial (EmissiveMeshMaterial) is Additive blend,
	// meant for bright overlay glows: it never occludes what is behind it, so two Additive segments next
	// to each other both show through to the sky/background instead of reading as solid blocks, which is
	// why the bar used to look like a washed-out white blob rather than a two-tone progress bar. This one
	// (BasicShapeMaterial, the engine's own "give a basic shape a flat colour" material) is Opaque, so the
	// fill and background actually occlude each other and whatever is behind the totem.
	UPROPERTY(EditAnywhere, Category = "Totem|Visual")
	TObjectPtr<UMaterialInterface> BarMaterial;

	// The pillar used when CustomMesh is empty.
	UPROPERTY()
	TObjectPtr<UStaticMesh> PillarMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CrystalMaterial;

	void UpdateCrystal();
	void UpdateBubble();

	// The crystal's breath now (1 = brightest), scaled by how charged it is.
	float GetCurrentPulse() const;

private:
	// Swaps in CustomMesh/CustomMaterial. Returns true if the totem now has a custom look.
	bool ApplyCustomLook();
	void SetState(ERewardTotemState NewState);
	void UpdateBar();
	void UpdateChargeSound();
	void FaceBarToCamera();
	void ApplyColors();

	// Keeps the ground light just above the ground under the bubble, whatever the bubble's height.
	void ApplyRangeLook();

	// Puts a dynamic copy of Material (GlowMaterial if null) on Mesh.
	UMaterialInstanceDynamic* MakeSoftGlow(UStaticMeshComponent* Mesh, UMaterialInterface* Material);

	// Tints Mesh with Color using GlowMaterial (the additive pillar/disc glow).
	UMaterialInstanceDynamic* MakeGlow(UStaticMeshComponent* Mesh, const FLinearColor& Color);

	// Tints Mesh with Color using BarMaterial (opaque, for the two bar segments).
	UMaterialInstanceDynamic* MakeBarSegment(UStaticMeshComponent* Mesh, const FLinearColor& Color);

	float ChargeProgress = 0.0f;
	float CooldownRemaining = 0.0f;
	ERewardTotemState State = ERewardTotemState::Ready;

	// True while the player is in range and the bar is filling. Drives the charge sound and the music duck.
	bool bFilling = false;

	// True while the charge sound and the music duck are held for a filling bar.
	bool bHoldingChargeFeedback = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TotemGlow;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DiscGlow;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BubbleGlow;

	// The playing charge sound, if any. Spawned when charging starts and fades out when it stops.
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChargeAudio;
};
