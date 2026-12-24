// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

struct FSpawnArena;

enum class EBossSkyFallPhase : uint8
{
	// Not happening.
	None,
	// The boss flies up and grows until it fills the sky.
	Rising,
	// It comes down face first on where the player was, whistling, while the level darkens.
	Falling,
	// The sun is blotted out: the screen is black.
	Blackout,
	// The impact. The picture comes back on a sky full of small slimes; the boss itself is gone.
	FadeIn
};

enum class EBossSkyFallEvent : uint8
{
	None,
	FallStarted,
	BlackoutStarted,
	Impact,
	Finished
};

struct GRANTMONEY_API FBossSkyFallSettings
{
	float RiseSeconds = 1.8f;

	// Set from the length of the whistle sound.
	float FallSeconds = 3.5f;
	float BlackoutSeconds = 0.5f;
	float FadeInSeconds = 2.5f;
};

/** None -> Rising -> Falling -> Blackout -> FadeIn -> None. Pure timing. */
struct GRANTMONEY_API FBossSkyFallState
{
	EBossSkyFallPhase Phase = EBossSkyFallPhase::None;
	float PhaseElapsed = 0.0f;

	void Begin();
	void Reset();

	// Moves time forward. At most one event per call.
	EBossSkyFallEvent Advance(const FBossSkyFallSettings& Settings, float DeltaSeconds);

	// How far through the current phase, 0 to 1.
	float GetAlpha(const FBossSkyFallSettings& Settings) const;

	bool IsActive() const { return Phase != EBossSkyFallPhase::None; }

	// True until the impact: the boss is out of reach.
	bool IsAway() const { return IsActive() && Phase != EBossSkyFallPhase::FadeIn; }

private:
	static float GetPhaseSeconds(const FBossSkyFallSettings& Settings, EBossSkyFallPhase InPhase);
};

class GRANTMONEY_API FBossSkyFallMath
{
public:
	// How black the screen is, 0 to 1.
	static float ComputeScreenDarkness(EBossSkyFallPhase Phase, float Alpha);

	// What the level's light is multiplied by, 1 = normal.
	static float ComputeLightScale(EBossSkyFallPhase Phase, float Alpha);

	// How far the camera looks up, 0 to 1. Up while the boss rises and early in the fall, then back down in time
	// for the player to see the circle they have to leave. Partly up again as the picture comes back, for the rain.
	static float ComputeLookUp(EBossSkyFallPhase Phase, float Alpha);

	// How high above its starting point the rising boss is, and its size. It gains height before size, so it
	// never swells into the ground or the player.
	static double ComputeRiseHeight(float Alpha, double FullHeight);
	static double ComputeRiseScale(float Alpha, double GiantScale);

	// Random ground points within Distance of Centre where a body of Radius fits on the map, at least Spacing apart and
	// KeepClear away from Centre wherever there is room for that. Without a map: anywhere in the circle, at
	// Centre's height. Always Count points (Centre itself if nothing else fits).
	static TArray<FVector> PickRainPoints(const FSpawnArena& Arena, const FVector& Centre, int32 Count, float Distance, float Radius, float Spacing, float KeepClear, FRandomStream& Random);
};
