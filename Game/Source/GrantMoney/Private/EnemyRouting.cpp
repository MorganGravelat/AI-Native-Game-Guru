// Fill out your copyright notice in the Description page of Project Settings.

#include "EnemyRouting.h"

#include "Engine/World.h"

namespace
{
	// Distance kept from the obstacle while sliding sideways along it (cm).
	constexpr double SideClearance = 4.0;
	// Extra body width that must fit past the corner, so walking it does not scrape (cm).
	constexpr float CornerMargin = 6.0f;
	// The way from the corner must be open for at least this far, or up to the goal (cm).
	constexpr double MinLookAhead = 300.0;
	// A corner with no floor within this far below the enemy's feet is over a ledge (cm).
	constexpr double MaxDrop = 100.0;
	// The obstacle's top is looked for from this far above the enemy's feet (cm).
	constexpr double TopSearchHeight = 3000.0;
	// How far behind the touched face the top is measured (cm).
	constexpr double TopInset = 5.0;

	FVector Flatten(const FVector& Vector)
	{
		return FVector(Vector.X, Vector.Y, 0.0);
	}
}

float FEnemyRouting::ComputeDetourSeconds(const FVector& Start, const FVector& Corner, const FVector& Goal, float WalkSpeed)
{
	if (WalkSpeed <= 0.0f)
	{
		return TNumericLimits<float>::Max();
	}

	const double Extra = FVector::Dist2D(Start, Corner) + FVector::Dist2D(Corner, Goal) - FVector::Dist2D(Start, Goal);
	return static_cast<float>(FMath::Max(0.0, Extra) / WalkSpeed);
}

FEnemyRoute FEnemyRouting::Plan(const FEnemyRouteQuery& Query)
{
	FEnemyRoute Route;
	const FVector Normal = Flatten(Query.ImpactNormal).GetSafeNormal();
	if (!Query.World || Normal.IsNearlyZero() || Query.WalkSpeed <= 0.0f || Query.ClimbSpeed <= 0.0f
		|| Query.MaxDetourDistance <= 0.0f || Query.Radius <= 0.0f || Query.HalfHeight <= 0.0f)
	{
		return Route;
	}

	FCollisionResponseParams Responses = Query.ResponseParams;
	Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

	// How long climbing would take: from the feet to the top of whatever stands at the touched point.
	const double FeetZ = Query.Start.Z - Query.HalfHeight;
	const FVector Inside = Query.ImpactPoint - Normal * TopInset;
	FHitResult Top;
	++Route.Queries;
	double TopZ = Query.ImpactPoint.Z;
	if (Query.World->LineTraceSingleByChannel(Top, FVector(Inside.X, Inside.Y, FeetZ + TopSearchHeight), FVector(Inside.X, Inside.Y, FeetZ),
		Query.Channel, Query.QueryParams, Responses))
	{
		TopZ = FMath::Max(TopZ, Top.ImpactPoint.Z);
	}
	Route.ClimbSeconds = static_cast<float>(FMath::Max(0.0, TopZ - FeetZ) / Query.ClimbSpeed);

	// The body used for the checks is lifted by the step height, so floor seams and tiny lips are not obstacles.
	const float CheckRadius = FMath::Max(1.0f, Query.Radius - 2.0f);
	const FVector Lift(0.0, 0.0, Query.StepHeight);
	const FVector From = Query.Start + Normal * SideClearance + Lift;
	const FCollisionShape SideShape = FCollisionShape::MakeCapsule(CheckRadius, FMath::Max(CheckRadius, Query.HalfHeight - 2.0f));
	const float WideRadius = Query.Radius + CornerMargin;
	const FCollisionShape CornerShape = FCollisionShape::MakeCapsule(WideRadius, FMath::Max(WideRadius, Query.HalfHeight - 2.0f));

	// Distance that can be covered from A toward B; ground that can be walked up does not stop it.
	const auto FreeDistance = [&](const FVector& A, const FVector& B, const FCollisionShape& Shape)
	{
		FHitResult Hit;
		++Route.Queries;
		if (!Query.World->SweepSingleByChannel(Hit, A, B, FQuat::Identity, Query.Channel, Shape, Query.QueryParams, Responses))
		{
			return FVector::Dist(A, B);
		}
		if (Hit.bStartPenetrating)
		{
			return 0.0;
		}
		return Hit.ImpactNormal.Z >= Query.WalkableFloorZ ? FVector::Dist(A, B) : static_cast<double>(Hit.Distance);
	};

	// Wide enough steps to reach the whole distance in MaxSpotsPerSide, narrow enough to find a close corner.
	const double Spacing = FMath::Max(Query.Radius * 0.6, static_cast<double>(Query.MaxDetourDistance) / MaxSpotsPerSide);

	// The side that leads more toward the goal first.
	const FVector ToGoal = Flatten(Query.Goal - Query.Start).GetSafeNormal();
	FVector Side(-Normal.Y, Normal.X, 0.0);
	if (FVector::DotProduct(Side, ToGoal) < 0.0)
	{
		Side = -Side;
	}
	const FVector Sides[] = { Side, -Side };
	double Free[2];
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Free[Index] = FreeDistance(From, From + Sides[Index] * Query.MaxDetourDistance, SideShape);
	}

	for (int32 Spot = 1; Spot <= MaxSpotsPerSide; ++Spot)
	{
		const double Offset = Spot * Spacing;
		if (Offset > Query.MaxDetourDistance + UE_KINDA_SMALL_NUMBER)
		{
			break;
		}

		for (int32 Index = 0; Index < 2; ++Index)
		{
			if (Offset > Free[Index] + UE_KINDA_SMALL_NUMBER)
			{
				continue;
			}

			const FVector Corner = From + Sides[Index] * Offset;
			const float Seconds = ComputeDetourSeconds(Query.Start, Corner, Query.Goal, Query.WalkSpeed);
			if (Seconds >= Route.ClimbSeconds)
			{
				continue;
			}

			const FVector Onward = Flatten(Query.Goal - Corner);
			const double Needed = FMath::Min(Onward.Size(), FMath::Max(MinLookAhead, Query.Radius * 4.0));
			const FVector OnwardEnd = Corner + Onward.GetSafeNormal() * Needed;
			if (FreeDistance(Corner, OnwardEnd, CornerShape) < Needed - 1.0)
			{
				continue;
			}

			FHitResult Floor;
			++Route.Queries;
			if (!Query.World->LineTraceSingleByChannel(Floor, Corner, FVector(Corner.X, Corner.Y, FeetZ - MaxDrop), Query.Channel, Query.QueryParams, Responses))
			{
				continue;
			}

			Route.bGoAround = true;
			Route.Corner = Corner - Lift;
			Route.DetourSeconds = Seconds;
			return Route;
		}
	}

	return Route;
}
