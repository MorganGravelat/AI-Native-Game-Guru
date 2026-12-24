// Fill out your copyright notice in the Description page of Project Settings.

#include "Portal.h"

#include "ChargeBarComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnemySpawner.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GrantMoneyAudio.h"
#include "GrantMoneyPlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Engine basic shapes are 100 cm on every side, centred on their origin.
	constexpr double PortalShapeSize = 100.0;

	constexpr double ZoneDiscThickness = 2.0;
	constexpr double VortexDiscThickness = 3.0;
	constexpr double BeaconDiameter = 16.0;

	// The zone disc and the beacon are dimmer than the vortex so the vortex stays the brightest thing.
	constexpr float ZoneBrightness = 0.22f;
	constexpr float BeaconBrightness = 0.6f;

	// The counter spiral turns the other way, this much faster than the main one.
	constexpr float CounterSpinRatio = -1.7f;

	// Both placeholder materials expose their colour as a vector parameter named "Color".
	const FName PortalColorParameterName(TEXT("Color"));

	void MakeVisualOnly(UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
	}
}

APortal::APortal()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetCanBeDamaged(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CoreFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UStaticMesh* Cylinder = CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr;
	UStaticMesh* Sphere = SphereFinder.Succeeded() ? SphereFinder.Object : nullptr;
	GlowMaterial = GlowFinder.Succeeded() ? GlowFinder.Object : nullptr;
	CoreMaterial = CoreFinder.Succeeded() ? CoreFinder.Object : nullptr;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	ZoneDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ZoneDisc"));
	ZoneDisc->SetupAttachment(SceneRoot);
	ZoneDisc->SetStaticMesh(Cylinder);
	MakeVisualOnly(ZoneDisc);

	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(SceneRoot);
	Beacon->SetStaticMesh(Cylinder);
	MakeVisualOnly(Beacon);

	VortexPivot = CreateDefaultSubobject<USceneComponent>(TEXT("VortexPivot"));
	VortexPivot->SetupAttachment(SceneRoot);

	RimDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RimDisc"));
	RimDisc->SetupAttachment(VortexPivot);
	RimDisc->SetStaticMesh(Cylinder);
	MakeVisualOnly(RimDisc);

	CoreDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreDisc"));
	CoreDisc->SetupAttachment(VortexPivot);
	CoreDisc->SetStaticMesh(Cylinder);
	MakeVisualOnly(CoreDisc);

	MainSpiral = CreateDefaultSubobject<USceneComponent>(TEXT("MainSpiral"));
	MainSpiral->SetupAttachment(VortexPivot);

	CounterSpiral = CreateDefaultSubobject<USceneComponent>(TEXT("CounterSpiral"));
	CounterSpiral->SetupAttachment(VortexPivot);

	const int32 MainCount = MainSpiralArms * MainSpiralSpheresPerArm;
	const int32 TotalCount = MainCount + CounterSpiralArms * CounterSpiralSpheresPerArm;
	for (int32 Index = 0; Index < TotalCount; ++Index)
	{
		UStaticMeshComponent* SphereMesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("SpiralSphere_%02d"), Index));
		SphereMesh->SetupAttachment(Index < MainCount ? MainSpiral : CounterSpiral);
		SphereMesh->SetStaticMesh(Sphere);
		MakeVisualOnly(SphereMesh);
		SpiralSpheres.Add(SphereMesh);
	}

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(VortexPivot);
	GlowLight->SetIntensity(8000.0f);
	GlowLight->SetAttenuationRadius(900.0f);
	GlowLight->SetCastShadows(false);

	ChargeBar = CreateDefaultSubobject<UChargeBarComponent>(TEXT("ChargeBar"));
	ChargeBar->SetupAttachment(SceneRoot);
	ChargeBar->BarLength = 220.0f;
	ChargeBar->BarTall = 22.0f;
	ChargeBar->FillColor = FLinearColor(0.60f, 0.10f, 0.85f);

	ActivatorClass = AGrantMoneyPlayerCharacter::StaticClass();
}

void APortal::BeginPlay()
{
	Super::BeginPlay();

	Charge.ChargeSeconds = ChargeSeconds;
	Charge.DrainPerSecond = DrainPerSecond;

	const double ZoneDiameter = 2.0 * ChargeRadius / PortalShapeSize;
	ZoneDisc->SetRelativeScale3D(FVector(ZoneDiameter, ZoneDiameter, ZoneDiscThickness / PortalShapeSize));
	ZoneDisc->SetRelativeLocation(FVector(0.0, 0.0, ZoneDiscThickness));

	Beacon->SetVisibility(BeaconHeight > 0.0f);
	Beacon->SetRelativeScale3D(FVector(BeaconDiameter / PortalShapeSize, BeaconDiameter / PortalShapeSize, FMath::Max(BeaconHeight, 1.0f) / PortalShapeSize));
	Beacon->SetRelativeLocation(FVector(0.0, 0.0, BeaconHeight * 0.5));

	// The vortex faces up, leaning a little so the game's high camera sees its face.
	VortexPivot->SetRelativeLocation(FVector(0.0, 0.0, VortexHeight));
	VortexPivot->SetRelativeRotation(FRotator(VortexTiltDegrees, 0.0, 0.0));

	const double CoreDiameter = 2.0 * VortexRadius * 0.55 / PortalShapeSize;
	CoreDisc->SetRelativeScale3D(FVector(CoreDiameter, CoreDiameter, VortexDiscThickness / PortalShapeSize));
	const double RimDiameter = 2.0 * VortexRadius * 0.68 / PortalShapeSize;
	RimDisc->SetRelativeScale3D(FVector(RimDiameter, RimDiameter, VortexDiscThickness * 0.5 / PortalShapeSize));
	RimDisc->SetRelativeLocation(FVector(0.0, 0.0, -VortexDiscThickness));

	// Two spirals at different heights and tilts, so they visibly cross as they turn opposite ways.
	MainSpiral->SetRelativeLocation(FVector(0.0, 0.0, VortexDiscThickness * 2.0));
	CounterSpiral->SetRelativeLocation(FVector(0.0, 0.0, VortexRadius * 0.18));
	CounterSpiral->SetRelativeRotation(FRotator(12.0, 0.0, 8.0));
	LayOutSpiral(MainSpiral, 0, MainSpiralArms, MainSpiralSpheresPerArm, VortexRadius, VortexRadius * 0.26f);
	LayOutSpiral(CounterSpiral, MainSpiralArms * MainSpiralSpheresPerArm, CounterSpiralArms, CounterSpiralSpheresPerArm, VortexRadius * 0.8f, VortexRadius * 0.18f);

	ChargeBar->SetRelativeLocation(FVector(0.0, 0.0, BarHeight));

	// Materials. A developer's VortexMaterial replaces the glow on the vortex pieces only.
	if (GlowMaterial)
	{
		ZoneGlow = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		ZoneDisc->SetMaterial(0, ZoneGlow);
		BeaconGlow = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		Beacon->SetMaterial(0, BeaconGlow);
	}

	if (VortexMaterial)
	{
		CoreDisc->SetMaterial(0, VortexMaterial);
		RimDisc->SetMaterial(0, VortexMaterial);
		for (UStaticMeshComponent* SphereMesh : SpiralSpheres)
		{
			SphereMesh->SetMaterial(0, VortexMaterial);
		}
	}
	else
	{
		if (GlowMaterial)
		{
			VortexGlow = UMaterialInstanceDynamic::Create(GlowMaterial, this);
			RimDisc->SetMaterial(0, VortexGlow);
			for (UStaticMeshComponent* SphereMesh : SpiralSpheres)
			{
				SphereMesh->SetMaterial(0, VortexGlow);
			}
		}

		if (CoreMaterial)
		{
			UMaterialInstanceDynamic* Core = UMaterialInstanceDynamic::Create(CoreMaterial, this);
			Core->SetVectorParameterValue(PortalColorParameterName, FLinearColor(0.01f, 0.0f, 0.02f));
			CoreDisc->SetMaterial(0, Core);
		}
	}

	if (VortexEffect)
	{
		VortexEffectComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(VortexEffect, VortexPivot, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, false);

		if (bHidePlaceholderVortex)
		{
			CoreDisc->SetVisibility(false);
			RimDisc->SetVisibility(false);
			for (UStaticMeshComponent* SphereMesh : SpiralSpheres)
			{
				SphereMesh->SetVisibility(false);
			}
		}
	}

	ApplyColors();
	UpdateVisual(0.0f);

	if (bSwarmWhileActive)
	{
		SetSwarm(true);
	}
}

void APortal::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A portal that goes away takes its swarm and its charge sound with it.
	SetSwarm(false);
	bOccupied = false;
	UpdateChargeSound();

	Super::EndPlay(EndPlayReason);
}

void APortal::LayOutSpiral(USceneComponent* Spiral, int32 FirstSphere, int32 Arms, int32 SpheresPerArm, float Radius, float SphereSize)
{
	// How far round the centre each arm winds on its way in.
	constexpr float ArmTwistRadians = 1.6f * UE_PI;

	for (int32 Arm = 0; Arm < Arms; ++Arm)
	{
		const float ArmAngle = UE_TWO_PI * Arm / Arms;
		for (int32 Step = 0; Step < SpheresPerArm; ++Step)
		{
			UStaticMeshComponent* SphereMesh = SpiralSpheres.IsValidIndex(FirstSphere + Arm * SpheresPerArm + Step) ? SpiralSpheres[FirstSphere + Arm * SpheresPerArm + Step].Get() : nullptr;
			if (!SphereMesh)
			{
				continue;
			}

			// 0 at the outer end of the arm, 1 nearest the centre. The spheres shrink as they fall in.
			const float Alpha = SpheresPerArm > 1 ? static_cast<float>(Step) / (SpheresPerArm - 1) : 0.0f;
			const float Distance = Radius * FMath::Lerp(1.0f, 0.22f, Alpha);
			const float Angle = ArmAngle + Alpha * ArmTwistRadians;
			const float Size = SphereSize * FMath::Lerp(1.0f, 0.4f, Alpha);

			SphereMesh->SetRelativeLocation(FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0));
			SphereMesh->SetRelativeScale3D(FVector(Size / PortalShapeSize));
		}
	}
}

void APortal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AdvanceCharge(DeltaSeconds);
	UpdateVisual(DeltaSeconds);
}

void APortal::AdvanceCharge(float DeltaSeconds)
{
	if (bEntered)
	{
		return;
	}

	// The swarm normally starts in BeginPlay; this covers a spawner that appeared after the portal did.
	if (bSwarmWhileActive && !bSwarmStarted)
	{
		SetSwarm(true);
	}

	// The designer's numbers can be changed while the portal exists (Details panel, console commands).
	Charge.ChargeSeconds = ChargeSeconds;
	Charge.DrainPerSecond = DrainPerSecond;

	bOccupied = FindPawnWithin(ChargeRadius) != nullptr;
	const bool bJustOpened = Charge.Advance(DeltaSeconds, bOccupied);
	UpdateChargeSound();

	if (bJustOpened)
	{
		HandleOpened();
	}

	// An open portal takes the first player who walks into its centre, once.
	if (Charge.IsOpen())
	{
		if (APawn* Traveller = FindPawnWithin(EnterRadius))
		{
			bEntered = true;
			bOccupied = false;
			UpdateChargeSound();
			SetSwarm(false);
			GrantMoneyAudio::Play2D(this, EnterSound);

			UE_LOG(LogTemp, Log, TEXT("Portal: %s went through %s."), *GetNameSafe(Traveller), *GetName());
			OnEntered.Broadcast(this, Traveller);
		}
	}
}

void APortal::SetChargeProgress(float Progress)
{
	if (bEntered)
	{
		return;
	}

	if (Charge.SetProgress(Progress))
	{
		HandleOpened();
	}

	UpdateVisual(0.0f);
}

void APortal::HandleOpened()
{
	UE_LOG(LogTemp, Log, TEXT("Portal: %s is fully charged and open."), *GetName());
	GrantMoneyAudio::PlayAtLocation(this, OpenSound, GetActorLocation());
	ApplyColors();
	OnOpened.Broadcast(this);
}

APawn* APortal::FindPawnWithin(float Radius) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const FVector Centre = GetActorLocation();
	APawn* Closest = nullptr;
	double ClosestDistanceSquared = FMath::Square(static_cast<double>(FMath::Max(0.0f, Radius)));

	for (TActorIterator<APawn> It(World, ActivatorClass ? ActivatorClass.Get() : APawn::StaticClass()); It; ++It)
	{
		APawn* Pawn = *It;
		if (!IsValid(Pawn) || Pawn->IsActorBeingDestroyed())
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquared2D(Centre, Pawn->GetActorLocation());
		if (DistanceSquared <= ClosestDistanceSquared)
		{
			Closest = Pawn;
			ClosestDistanceSquared = DistanceSquared;
		}
	}

	return Closest;
}

void APortal::SetSpawner(AEnemySpawner* InSpawner)
{
	SpawnerOverride = InSpawner;
}

AEnemySpawner* APortal::ResolveSpawner() const
{
	if (AEnemySpawner* Override = SpawnerOverride.Get())
	{
		return Override;
	}

	for (TActorIterator<AEnemySpawner> It(GetWorld()); It; ++It)
	{
		return *It;
	}

	return nullptr;
}

void APortal::SetSwarm(bool bEnabled)
{
	// Only undo a swarm this portal started.
	if (bEnabled == bSwarmStarted)
	{
		return;
	}

	if (AEnemySpawner* Spawner = ResolveSpawner())
	{
		Spawner->SetSwarmMode(bEnabled);
		bSwarmStarted = bEnabled;
	}
}

APortal* APortal::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<APortal> It(World); It; ++It)
		{
			return *It;
		}
	}

	return nullptr;
}

float APortal::GetVortexScale() const
{
	return Charge.IsOpen() ? OpenVortexScale : FMath::Lerp(EmptyVortexScale, 1.0f, Charge.GetProgress());
}

float APortal::GetSpinSpeed() const
{
	return FMath::Lerp(SpinSpeedAtEmpty, SpinSpeedAtFull, Charge.GetProgress());
}

void APortal::ApplyColors()
{
	const FLinearColor Color = Charge.IsOpen() ? OpenColor : ChargingColor;

	if (VortexGlow)
	{
		VortexGlow->SetVectorParameterValue(PortalColorParameterName, Color);
	}

	if (ZoneGlow)
	{
		ZoneGlow->SetVectorParameterValue(PortalColorParameterName, Color * ZoneBrightness);
	}

	if (BeaconGlow)
	{
		BeaconGlow->SetVectorParameterValue(PortalColorParameterName, Color * BeaconBrightness);
	}

	GlowLight->SetLightColor(Color.GetClamped());
	ChargeBar->SetFillColor(Charge.IsOpen() ? FLinearColor(0.10f, 0.75f, 0.85f) : FLinearColor(0.60f, 0.10f, 0.85f));
}

void APortal::UpdateVisual(float DeltaSeconds)
{
	// The vortex grows with the charge and jumps to its open size at 100%.
	VortexPivot->SetRelativeScale3D(FVector(GetVortexScale()));

	SpinAngle += GetSpinSpeed() * FMath::Max(0.0f, DeltaSeconds);
	MainSpiral->SetRelativeRotation(FRotator(0.0, FRotator::NormalizeAxis(SpinAngle), 0.0));

	// Keep the counter spiral's tilt and turn it the other way about its own axis.
	const FQuat Tilt = FRotator(12.0, 0.0, 8.0).Quaternion();
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(FRotator::NormalizeAxis(SpinAngle * CounterSpinRatio)));
	CounterSpiral->SetRelativeRotation(Tilt * Turn);

	ChargeBar->SetProgress(Charge.GetProgress());
	ChargeBar->SetBarVisible(!bEntered);
	if (!bEntered)
	{
		ChargeBar->FaceCamera();
	}
}

void APortal::UpdateChargeSound()
{
	const bool bShouldPlay = bOccupied && !Charge.IsOpen() && !bEntered;
	if (bShouldPlay == bChargeSoundPlaying)
	{
		return;
	}

	bChargeSoundPlaying = bShouldPlay;

	if (bShouldPlay)
	{
		if (USoundBase* Sound = GrantMoneyAudio::Resolve(ChargeSound))
		{
			ChargeAudio = UGameplayStatics::SpawnSoundAtLocation(this, Sound, GetActorLocation());
		}
	}
	else
	{
		if (IsValid(ChargeAudio))
		{
			ChargeAudio->FadeOut(0.2f, 0.0f);
		}

		ChargeAudio = nullptr;
	}
}
