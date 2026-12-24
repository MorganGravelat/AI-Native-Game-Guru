// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"

/** One blocked enemy asking whether to walk around the thing in front of it or climb it. */
struct GRANTMONEY_API FEnemyRouteQuery
{
	const UWorld* World = nullptr;

	// Centre of the enemy's capsule, and its size (cm).
	FVector Start = FVector::ZeroVector;
	float Radius = 34.0f;
	float HalfHeight = 88.0f;

	// Where it wants to go (height is ignored).
	FVector Goal = FVector::ZeroVector;

	// What blocks it: the point touched and the surface direction there.
	FVector ImpactPoint = FVector::ZeroVector;
	FVector ImpactNormal = FVector::ZeroVector;

	float WalkSpeed = 200.0f;
	float ClimbSpeed = 80.0f;

	// Furthest to the side it may go (cm).
	float MaxDetourDistance = 600.0f;

	// Bumps up to this height do not count as in the way (cm).
	float StepHeight = 10.0f;
	float WalkableFloorZ = 0.5f;

	// Collision as the enemy itself sees it.
	ECollisionChannel Channel = ECC_Pawn;
	FCollisionQueryParams QueryParams;
	FCollisionResponseParams ResponseParams;
};

struct FEnemyRoute
{
	// True: walk to Corner, then carry on to the goal. False: climbing is quicker, or there is no short way.
	bool bGoAround = false;
	FVector Corner = FVector::ZeroVector;

	// The two times that were compared, in seconds. DetourSeconds is the extra walking, 0 if no way was found.
	float DetourSeconds = 0.0f;
	float ClimbSeconds = 0.0f;

	// Collision checks used.
	int32 Queries = 0;
};

/**
 * Finds a short way around an obstacle. There is no navigation mesh: it looks to both sides of the obstacle,
 * nearest spots first, for one from which the way to the goal is open, and takes it only if the extra
 * walking is quicker than climbing. Other characters are ignored, since they move.
 */
class GRANTMONEY_API FEnemyRouting
{
public:
	// Most spots looked at on each side, so one plan never costs more than MaxQueries checks.
	static constexpr int32 MaxSpotsPerSide = 10;
	static constexpr int32 MaxQueries = 3 + MaxSpotsPerSide * 4;

	// Extra seconds of walking to the goal by way of Corner, compared with the straight line.
	static float ComputeDetourSeconds(const FVector& Start, const FVector& Corner, const FVector& Goal, float WalkSpeed);

	static FEnemyRoute Plan(const FEnemyRouteQuery& Query);
};
