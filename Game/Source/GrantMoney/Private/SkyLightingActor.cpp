// Fill out your copyright notice in the Description page of Project Settings.


#include "SkyLightingActor.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "GrantMoneyLevelDefinition.h"

ASkyLightingActor::ASkyLightingActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
	SkyAtmosphere->SetupAttachment(Root);

	// The sun's rotation sets the time of day; the atmosphere reads it as sun light index 0.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-50.0, 40.0, 0.0));
	Sun->SetIntensity(5.0f);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetAtmosphereSunLightIndex(0);

	// Captures the sky at runtime, so ambient light follows the atmosphere without baked lighting.
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCaptureEnabled(true);
	SkyLight->SetIntensity(1.0f);

	Exposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposure"));
	Exposure->SetupAttachment(Root);
	Exposure->bUnbound = true;
	Exposure->bEnabled = false;
}

void ASkyLightingActor::ApplyTint(const FLevelSkyTint& Tint)
{
	if (!Tint.bEnabled)
	{
		return;
	}

	// These are the new normal strengths.
	bDimmed = false;
	Sun->SetLightColor(Tint.SunColor);
	SkyLight->SetLightColor(Tint.SkyLightColor);
	BaseSunIntensity = Tint.SunIntensity;
	BaseSkyLightIntensity = Tint.SkyLightIntensity;
	bBaseFixedExposure = Tint.bFixedExposure;
	BaseFixedExposure = Tint.FixedExposure;
	bHasBase = true;
	ApplyLighting(bBaseFixedExposure, BaseFixedExposure);
}

void ASkyLightingActor::BeginPlay()
{
	Super::BeginPlay();
	CaptureBase();
	ApplyLighting(bBaseFixedExposure, BaseFixedExposure);
}

void ASkyLightingActor::CaptureBase()
{
	if (bHasBase)
	{
		return;
	}

	// As the lights are set (in the Blueprint, or by hand on a placed sky).
	BaseSunIntensity = Sun->Intensity;
	BaseSkyLightIntensity = SkyLight->Intensity;
	bBaseFixedExposure = Exposure->Settings.bOverride_AutoExposureMinBrightness;
	BaseFixedExposure = Exposure->Settings.AutoExposureMinBrightness;
	bHasBase = true;
}

void ASkyLightingActor::SetMood(float SunScale, float AmbientScale, float ExposureBias)
{
	CaptureBase();
	bDimmed = false;
	SunBrightness = FMath::Max(SunScale, 0.0f);
	AmbientBrightness = FMath::Max(AmbientScale, 0.0f);
	PictureBrightness = ExposureBias;
	ApplyLighting(bBaseFixedExposure, BaseFixedExposure);
}

void ASkyLightingActor::ApplyLighting(bool bFixedExposure, float FixedExposure)
{
	Sun->SetIntensity(BaseSunIntensity * SunBrightness);
	SkyLight->SetIntensity(BaseSkyLightIntensity * AmbientBrightness);

	// The same lowest and highest brightness leaves automatic exposure nothing to adapt. The mood's bias
	// shifts whatever brightness the exposure picks.
	const bool bBias = !FMath::IsNearlyZero(PictureBrightness);
	Exposure->bEnabled = bFixedExposure || bBias;
	Exposure->Settings.bOverride_AutoExposureMinBrightness = bFixedExposure;
	Exposure->Settings.bOverride_AutoExposureMaxBrightness = bFixedExposure;
	Exposure->Settings.AutoExposureMinBrightness = FixedExposure;
	Exposure->Settings.AutoExposureMaxBrightness = FixedExposure;
	Exposure->Settings.bOverride_AutoExposureBias = bBias;
	Exposure->Settings.AutoExposureBias = PictureBrightness;
}

void ASkyLightingActor::SetBrightness(float Scale)
{
	if (!bDimmed)
	{
		if (Scale >= 1.0f)
		{
			return;
		}

		bDimmed = true;
		NormalSunIntensity = Sun->Intensity;
		NormalSkyLightIntensity = SkyLight->Intensity;
	}

	const float Clamped = FMath::Clamp(Scale, 0.0f, 1.0f);
	Sun->SetIntensity(NormalSunIntensity * Clamped);
	SkyLight->SetIntensity(NormalSkyLightIntensity * Clamped);
	bDimmed = Clamped < 1.0f;
}
