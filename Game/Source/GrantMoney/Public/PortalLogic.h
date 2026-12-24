// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemySpawnPlacement.h"

/**
 * The charge of a level portal (SCRUM-X5) as pure math: it fills while the player stands in the zone,
 * drains very slowly while they are out of it, and opens once, for good, when it is full. No world and
 * no actors, so every rule is covered by headless tests; APortal owns one and draws it.
 */
struct GRANTMONEY_API FPortalCharge
{
	// Seconds of standing in the zone to go from empty to full.
	float ChargeSeconds = 20.0f;

	// How much of a full charge is lost per second outside the zone (0.02 = 2% a second: fifty seconds
	// to lose a full bar). 0 = the charge never drains.
	float DrainPerSecond = 0.02f;

	// Moves the charge by DeltaSeconds of game time. bOccupied = the player is standing in the zone.
	// Returns true only on the one step that opens the portal. An open portal never changes again.
	bool Advance(float DeltaSeconds, bool bOccupied);

	// Sets the charge directly (clamped to 0..1). 1 opens the portal. Returns true if this call opened it.
	bool SetProgress(float InProgress);

	// 0 = empty, 1 = full.
	float GetProgress() const { return Progress; }

	bool IsOpen() const { return bOpen; }

	// Seconds of standing in the zone still needed. 0 once open.
	float GetSecondsToFull() const;

	// Back to an empty, closed portal.
	void Reset();

private:
	float Progress = 0.0f;
	bool bOpen = false;
};

/** Where a level portal appears (SCRUM-X5): pure map rules, so it works on any level and can be tested with synthetic maps. */
struct GRANTMONEY_API FPortalPlacement
{
	// Every spot a portal may stand on: the surface of a playable cell where a circle of FootprintRadius
	// fits on the map, the ground around it is level (no ramp, no cliff edge), and the cell can be reached
	// from Origin by walking and one-step jumps. Origin off the map means reachability is not checked.
	static void GatherCandidates(const FSpawnArena& Arena, const FVector& Origin, float FootprintRadius, TArray<FVector>& OutPositions);

	// Picks one candidate between MinDistance and MaxDistance (ground plane) from Origin, at random.
	// If none is in that ring, the one whose distance is closest to it is used instead, so a portal is
	// placed whenever there is any candidate at all. Roll01 is a random number in 0..1. False if
	// Candidates is empty.
	static bool Choose(const TArray<FVector>& Candidates, const FVector& Origin, float MinDistance, float MaxDistance, float Roll01, FVector& OutPosition);

	// How far Distance is outside the ring MinDistance..MaxDistance. 0 inside it.
	static float DistanceOutsideRing(float Distance, float MinDistance, float MaxDistance);
};

/** The words the HUD uses to point at the portal: how far it is and which way, relative to the camera. */
struct GRANTMONEY_API FPortalHint
{
	// "ahead", "ahead-right", "right", "behind-right", "behind", "behind-left", "left" or "ahead-left":
	// where ToPortal points on screen when the camera looks along CameraYawDegrees (screen up = ahead).
	static FString DescribeDirection(const FVector& ToPortal, float CameraYawDegrees);

	// "PORTAL 62%  -  34 m ahead-right" while charging away from it, "PORTAL 62%" when standing in the
	// zone, "PORTAL OPEN  -  step in" once open.
	static FString FormatStatus(float Progress, bool bOpen, bool bPlayerInZone, float DistanceCm, const FString& Direction);
};
