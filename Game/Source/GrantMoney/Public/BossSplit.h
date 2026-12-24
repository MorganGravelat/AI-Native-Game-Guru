// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

struct FSpawnArena;

enum class EBossSplitPhase : uint8
{
	// The boss is in one piece.
	None,
	// The pieces are flying outward from the slam.
	Scattering,
	// The pieces have landed, wide apart, and pause for a moment so the player can read what is coming.
	Landed,
	// The pieces race back to where the boss slammed down. This is the attack: touching one hurts.
	Crawling
};

enum class EBossSplitEvent : uint8
{
	None,
	PiecesLanded,
	CrawlStarted,
	// Every piece is back (or time ran out): the boss grows back out of them.
	Regrouped
};

struct GRANTMONEY_API FBossSplitSettings
{
	// Seconds the pieces are in the air after the slam.
	float ScatterSeconds = 0.7f;

	// Seconds they sit still after landing.
	float LandedPauseSeconds = 0.35f;

	// The boss re-forms after this long even if a piece is still missing, so it can never stay split.
	float MaxCrawlSeconds = 6.0f;
};

/** None -> Scattering -> Landed -> Crawling -> None. Pure timing: the boss moves the pieces. */
struct GRANTMONEY_API FBossSplitState
{
	EBossSplitPhase Phase = EBossSplitPhase::None;
	float PhaseElapsed = 0.0f;

	void Begin();
	void Reset();

	// Moves time forward. bAllGathered is only read while Crawling. At most one event per call.
	EBossSplitEvent Advance(const FBossSplitSettings& Settings, float DeltaSeconds, bool bAllGathered);

	bool IsActive() const { return Phase != EBossSplitPhase::None; }
};

/**
 * Notices a piece that is not getting anywhere on its way back (SCRUM-X13): one pushing into something it may not
 * climb, such as a pushable boulder or an overhang. Fed the piece's position each frame it is trying to move.
 */
struct GRANTMONEY_API FBossFragmentProgress
{
	// Over this long (s) it must have moved at least MinDistance (cm), in any direction: climbing counts.
	float WindowSeconds = 0.3f;
	float MinDistance = 40.0f;

	// True once a whole window went by with too little movement.
	bool Advance(float DeltaSeconds, const FVector& Location);

	// Starts a fresh window from here (after a flight, or when it was not trying to move).
	void Reset(const FVector& Location);

private:
	FVector WindowStart = FVector::ZeroVector;
	float WindowElapsed = 0.0f;
	bool bStarted = false;
};

class GRANTMONEY_API FBossSplitMath
{
public:
	// Where Count pieces land around Centre (a ground point): evenly spread, Distance away, starting at
	// BaseYawDegrees. Near a map edge the whole pattern is turned to the angle with the most room, and a
	// piece that still has no room lands closer. The straight line from Centre to each point stays on
	// playable cells, and each point's Z is the ground there. An invalid arena gives the plain ring at Centre's Z.
	static TArray<FVector> ComputeScatterPoints(const FSpawnArena& Arena, const FVector& Centre, float BaseYawDegrees, int32 Count, float Distance, float Radius);

	// True if a piece is back: within MergeDistance of the rally point on the ground plane, and its feet
	// within HeightTolerance of it. So a piece at the foot of a cliff right below the rally point is not back yet.
	static bool IsGathered(const FVector& RallyPoint, const FVector& PieceFeet, float MergeDistance, float HeightTolerance);

	// Where a piece at From should head next to reach To. That is To itself when the straight way stays on the
	// map, whatever the height difference: cliffs and props are climbed, not walked around. When the straight
	// way would leave the map (the boundary wall cannot be climbed) it is the furthest point, along the
	// shortest way round, that can be reached in a straight line. False (with To) if there is no way.
	static bool FindWaypoint(const FSpawnArena& Arena, const FVector& From, const FVector& To, float Radius, FVector& OutWaypoint);
};
