// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PortalLogic.h"
#include "Portal.generated.h"

class AEnemySpawner;
class APawn;
class APortal;
class UAudioComponent;
class UChargeBarComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPortalOpened, APortal*, Portal);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPortalEntered, APortal*, Portal, AActor*, Traveller);

/**
 * The way from one level to the next (SCRUM-X5): a swirling vortex with a charging zone around it.
 *
 *  - It appears when the boss dies on a level that has another one after it (the GameMode spawns it when
 *    the run enters PortalPhase), on level ground a moderate walk from the player (FPortalPlacement).
 *  - From the moment it appears the level's enemy spawner is in swarm mode (AEnemySpawner::SetSwarmMode):
 *    full pressure, every enemy type of the level, for as long as the portal is not entered.
 *  - While the player stands inside ChargeRadius the charge fills over ChargeSeconds. Outside it the
 *    charge drains very slowly (DrainPerSecond of a full bar each second). The rules are FPortalCharge.
 *  - At 100% the vortex opens: it grows, turns OpenColor and stays open. The player goes through by
 *    walking into its centre (EnterRadius). OnEntered fires once; the GameMode then locks input, makes
 *    the player invulnerable, fades out and loads the next level. Swarming stops at that moment.
 *
 * The readout is a bar above the vortex (UChargeBarComponent, the same look as a totem's bar), the
 * shrinking and growing vortex itself, and the HUD's portal line. A tall thin beacon rises from it so
 * it can be found from across a hilly map.
 *
 * Everything is engine shapes: a ground disc for the zone, a dark core disc with a glowing rim, two
 * spirals of small glowing spheres turning in opposite directions at different tilts, and the beacon.
 * VortexEffect (Niagara), VortexMaterial and the three sound slots are there for the developer to replace
 * the placeholder look and add audio; all are optional and safe when empty.
 */
UCLASS(Blueprintable)
class GRANTMONEY_API APortal : public AActor
{
	GENERATED_BODY()

public:
	APortal();

	virtual void Tick(float DeltaSeconds) override;

	// Fills or drains the charge for DeltaSeconds of game time, opens the portal when it is full and lets
	// a traveller through once it is open. Called by Tick; tests call it directly.
	void AdvanceCharge(float DeltaSeconds);

	// Sets the charge directly, 0..1 (GrantMoney.PortalCharge). 1 opens the portal.
	UFUNCTION(BlueprintCallable, Category = "Portal")
	void SetChargeProgress(float Progress);

	// 0 = empty, 1 = full.
	UFUNCTION(BlueprintPure, Category = "Portal")
	float GetChargeProgress() const { return Charge.GetProgress(); }

	UFUNCTION(BlueprintPure, Category = "Portal")
	bool IsOpen() const { return Charge.IsOpen(); }

	// True once somebody has gone through. The portal does nothing more after that.
	UFUNCTION(BlueprintPure, Category = "Portal")
	bool HasBeenEntered() const { return bEntered; }

	// True while the charge is filling: an ActivatorClass pawn is inside the zone.
	UFUNCTION(BlueprintPure, Category = "Portal")
	bool IsOccupied() const { return bOccupied; }

	// The closest ActivatorClass pawn within Radius of the portal's centre (ground distance), or null.
	APawn* FindPawnWithin(float Radius) const;

	// Uses this spawner for the swarm instead of the first one in the level. For tests and custom setups.
	void SetSpawner(AEnemySpawner* InSpawner);

	// The first portal in a world, or null.
	static APortal* Find(const UWorld* World);

	// Who can charge and enter the portal. Defaults to the player character, so enemies in the zone do nothing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Charge")
	TSubclassOf<APawn> ActivatorClass;

	// Radius of the charging zone (ground distance from the portal's centre). The glowing disc shows it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Charge", meta = (ClampMin = "50.0", Units = "cm"))
	float ChargeRadius = 350.0f;

	// Seconds of standing in the zone to charge the portal from empty.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Charge", meta = (ClampMin = "0.1", Units = "s"))
	float ChargeSeconds = 20.0f;

	// How much of a full charge drains per second while the player is outside the zone. 0.02 = 2% a
	// second, so a full bar would take fifty seconds to empty. 0 = it never drains.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Charge", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DrainPerSecond = 0.02f;

	// Once open, a player this close to the centre goes through.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Charge", meta = (ClampMin = "10.0", Units = "cm"))
	float EnterRadius = 120.0f;

	// On: the level's spawner is put in swarm mode when the portal appears, and taken out of it when the
	// portal is entered or removed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Swarm")
	bool bSwarmWhileActive = true;

	// Radius of the vortex when fully charged.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (ClampMin = "20.0", Units = "cm"))
	float VortexRadius = 150.0f;

	// Height of the vortex's centre above the ground.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (ClampMin = "0.0", Units = "cm"))
	float VortexHeight = 140.0f;

	// How far the vortex leans toward the viewer, so its face is visible from the game's high camera.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float VortexTiltDegrees = 20.0f;

	// The vortex's size with no charge, as a fraction of its full size. It grows with the charge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float EmptyVortexScale = 0.4f;

	// How much bigger than full size the open vortex is.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (ClampMin = "1.0", ClampMax = "3.0"))
	float OpenVortexScale = 1.3f;

	// Turning speed of the main spiral with no charge. It speeds up to SpinSpeedAtFull as the charge fills;
	// the second spiral turns the other way, faster.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (Units = "deg/s"))
	float SpinSpeedAtEmpty = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (Units = "deg/s"))
	float SpinSpeedAtFull = 260.0f;

	// Glow of the vortex, zone and beacon while charging. Values above 1 glow brighter.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual")
	FLinearColor ChargingColor = FLinearColor(1.6f, 0.25f, 2.4f);

	// Glow once the portal is open.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual")
	FLinearColor OpenColor = FLinearColor(0.2f, 2.6f, 3.0f);

	// Height of the thin beacon that marks the portal from far away. 0 = no beacon.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (ClampMin = "0.0", Units = "cm"))
	float BeaconHeight = 2500.0f;

	// Height of the charge bar's centre above the ground.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (Units = "cm"))
	float BarHeight = 360.0f;

	// Optional: a Niagara system shown at the vortex. With bHidePlaceholderVortex it replaces the shapes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual")
	TObjectPtr<UNiagaraSystem> VortexEffect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual", meta = (EditCondition = "VortexEffect != nullptr"))
	bool bHidePlaceholderVortex = true;

	// Optional: put on the spirals, rim and core instead of the glow colours.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Visual")
	TObjectPtr<UMaterialInterface> VortexMaterial;

	// Loops at the portal while the charge is filling. Turn on Looping in the Sound Wave. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Audio")
	TSoftObjectPtr<USoundBase> ChargeSound;

	// Played once when the portal opens. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Audio")
	TSoftObjectPtr<USoundBase> OpenSound;

	// Played once when the player goes through. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal|Audio")
	TSoftObjectPtr<USoundBase> EnterSound;

	// Fires once, when the charge reaches 100%.
	UPROPERTY(BlueprintAssignable, Category = "Portal")
	FOnPortalOpened OnOpened;

	// Fires once, when a player walks into the open vortex.
	UPROPERTY(BlueprintAssignable, Category = "Portal")
	FOnPortalEntered OnEntered;

	// The vortex's current scale relative to full size (EmptyVortexScale..1, OpenVortexScale when open).
	float GetVortexScale() const;

	// Degrees per second the main spiral turns at the current charge.
	float GetSpinSpeed() const;

	// Total degrees the main spiral has turned. Grows while the portal exists.
	float GetSpinAngle() const { return SpinAngle; }

	UChargeBarComponent* GetChargeBar() const { return ChargeBar; }

	// Number of spheres in each spiral, set at construction.
	static constexpr int32 MainSpiralArms = 3;
	static constexpr int32 MainSpiralSpheresPerArm = 6;
	static constexpr int32 CounterSpiralArms = 2;
	static constexpr int32 CounterSpiralSpheresPerArm = 5;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// The portal's base, at ground level.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<USceneComponent> SceneRoot;

	// Flat glowing disc on the ground showing ChargeRadius. No collision.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> ZoneDisc;

	// The tall thin marker.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> Beacon;

	// Holds the whole vortex: raised, tilted and scaled with the charge.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<USceneComponent> VortexPivot;

	// The dark middle of the vortex.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> CoreDisc;

	// A slightly larger glowing disc behind the core, seen as a bright rim.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> RimDisc;

	// The two spirals. Each turns about its own axis; their spheres are attached to them.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<USceneComponent> MainSpiral;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<USceneComponent> CounterSpiral;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TArray<TObjectPtr<UStaticMeshComponent>> SpiralSpheres;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UPointLightComponent> GlowLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UChargeBarComponent> ChargeBar;

	// Additive glow for the spirals, rim, zone and beacon (the engine's EmissiveMeshMaterial, "Color").
	UPROPERTY(EditAnywhere, Category = "Portal|Visual")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	// Opaque colour for the dark core (the engine's BasicShapeMaterial, "Color").
	UPROPERTY(EditAnywhere, Category = "Portal|Visual")
	TObjectPtr<UMaterialInterface> CoreMaterial;

private:
	// Lays the spheres of one spiral out along its arms. Radius is the spiral's outer radius.
	void LayOutSpiral(USceneComponent* Spiral, int32 FirstSphere, int32 Arms, int32 SpheresPerArm, float Radius, float SphereSize);

	void ApplyColors();
	void UpdateVisual(float DeltaSeconds);
	void UpdateChargeSound();
	void SetSwarm(bool bEnabled);
	AEnemySpawner* ResolveSpawner() const;
	void HandleOpened();

	FPortalCharge Charge;
	bool bOccupied = false;
	bool bEntered = false;
	bool bSwarmStarted = false;
	bool bChargeSoundPlaying = false;
	float SpinAngle = 0.0f;

	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemySpawner> SpawnerOverride;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VortexGlow;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ZoneGlow;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BeaconGlow;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChargeAudio;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> VortexEffectComponent;
};
