// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkyLightingActor.generated.h"

class UDirectionalLightComponent;
class UPostProcessComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
struct FLevelSkyTint;

/**
 * Procedural skybox and global lighting: sky atmosphere, one sun that drives it, and a
 * real-time-captured sky light for ambient fill.
 * AGrantMoneyGameMode spawns one into every level that does not already contain one,
 * so a designer can still drop one into a level to override the defaults.
 */
UCLASS()
class GRANTMONEY_API ASkyLightingActor : public AActor
{
	GENERATED_BODY()

public:
	ASkyLightingActor();

	// Recolours the sun and the ambient light for a level's theme (SCRUM-X5), and holds the exposure if the
	// theme asks for it. Does nothing if the tint is
	// not enabled.
	void ApplyTint(const FLevelSkyTint& Tint);

	// Dims the sun and the ambient light to Scale times their normal strength. 1 puts them back exactly.
	void SetBrightness(float Scale);

	// Sets the Sky Mood below and applies it at once. 1, 1, 0 = the lights exactly as set.
	void SetMood(float SunScale, float AmbientScale, float ExposureBias);

	// The world's mood, on top of the lights' own strengths (the Sun and SkyLight components) and any level
	// tint: the sun at this fraction of its strength. A slightly dimmer world makes glows (the shrine
	// crystal, effects) and colours stand out. 1 = as set.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Mood", meta = (ClampMin = "0.0", UIMax = "1.5"))
	float SunBrightness = 0.85f;

	// The ambient (sky) light at this fraction of its strength. Lower deepens the shade, so lit things pop.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Mood", meta = (ClampMin = "0.0", UIMax = "1.5"))
	float AmbientBrightness = 0.65f;

	// The whole picture this many stops darker (negative) or brighter. -0.3 is a touch darker; -1 is half as bright.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Mood", meta = (UIMin = "-2.0", UIMax = "1.0"))
	float PictureBrightness = -0.3f;

	UDirectionalLightComponent* GetSun() const { return Sun; }
	USkyLightComponent* GetSkyLight() const { return SkyLight; }
	UPostProcessComponent* GetExposure() const { return Exposure; }

protected:
	// Applies the Sky Mood to the lights as they are set.
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sky")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sky")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sky")
	TObjectPtr<USkyLightComponent> SkyLight;

	// Holds the exposure on levels with a fixed one; off otherwise.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sky")
	TObjectPtr<UPostProcessComponent> Exposure;

private:
	// Sets the lights and exposure from the level's strengths and the mood.
	void ApplyLighting(bool bFixedExposure, float FixedExposure);

	// The level's own strengths, before the mood. Read from the lights the first time if no tint set them.
	bool bHasBase = false;
	float BaseSunIntensity = 5.0f;
	float BaseSkyLightIntensity = 1.0f;
	bool bBaseFixedExposure = false;
	float BaseFixedExposure = 0.0f;

	// Reads the base strengths from the lights, once.
	void CaptureBase();

	// The normal strengths, kept while dimmed.
	bool bDimmed = false;
	float NormalSunIntensity = 0.0f;
	float NormalSkyLightIntensity = 0.0f;
};
