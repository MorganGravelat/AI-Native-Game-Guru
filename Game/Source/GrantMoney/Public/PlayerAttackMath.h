// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

/**
 * Pure rules behind the player's automatic attacks (SCRUM-X4): orbiting blades, the shockwave, chain
 * lightning and the dash strike. No world, no actors and no components, so every rule here is covered
 * by headless tests (PlayerAttackMathTests.cpp) with made-up positions. The components that use them
 * (UOrbitBladesComponent and friends) only gather enemies, call these and apply the results.
 *
 * Every distance check is on the ground plane (X/Y only). A Flyer hovering above the player is "in
 * range" exactly as a slime standing next to them is; how far above or below still counts is a separate
 * limit on the component (UAutoAttackComponent::VerticalReach).
 */

/** How an attack's numbers grow with its level: the level 1 value plus a fixed step per further level. */
struct GRANTMONEY_API FAttackLevelMath
{
	// BaseValue at level 1 (and below), BaseValue + PerLevel at level 2, and so on.
	static float Scale(float BaseValue, float PerLevel, int32 Level);

	// The same for whole things (blades, jumps), never below 0 and never above MaxCount (0 = no cap).
	static int32 ScaleCount(int32 BaseCount, int32 PerLevel, int32 Level, int32 MaxCount = 0);
};

/** Counts down to the next automatic attack. Advance it every tick; restart it when the attack fires. */
struct GRANTMONEY_API FAttackIntervalTimer
{
	// Seconds until the attack may fire. 0 = ready now.
	float Remaining = 0.0f;

	// Counts DeltaSeconds off Remaining. Returns true while the attack is ready to fire.
	bool Advance(float DeltaSeconds);

	bool IsReady() const { return Remaining <= 0.0f; }

	// Starts the wait for the next attack. A negative interval counts as 0.
	void Restart(float IntervalSeconds);
};

/**
 * "This enemy was hit a moment ago, leave it alone for a bit": one next-allowed time per target. Used by
 * the orbiting blades so a blade resting on an enemy hits it every HitCooldown seconds, not every frame.
 * KeyType is a weak actor pointer in the game and a plain number in tests.
 */
template <typename KeyType>
struct TAttackHitCooldowns
{
	bool CanHit(const KeyType& Key, double Now) const
	{
		const double* NextTime = NextHitTimes.Find(Key);
		return !NextTime || Now >= *NextTime - UE_KINDA_SMALL_NUMBER;
	}

	void RecordHit(const KeyType& Key, double Now, double CooldownSeconds)
	{
		NextHitTimes.Add(Key, Now + FMath::Max(0.0, CooldownSeconds));
	}

	// Forgets every target whose cooldown is over, so dead enemies do not pile up in the map.
	void Prune(double Now)
	{
		for (auto It = NextHitTimes.CreateIterator(); It; ++It)
		{
			if (Now >= It.Value() - UE_KINDA_SMALL_NUMBER)
			{
				It.RemoveCurrent();
			}
		}
	}

	void Reset() { NextHitTimes.Reset(); }

	int32 Num() const { return NextHitTimes.Num(); }

private:
	TMap<KeyType, double> NextHitTimes;
};

/** Ground-plane geometry shared by the attacks. Z is ignored in every distance here. */
struct GRANTMONEY_API FAttackGeometry
{
	// Shortest ground-plane distance from Point to the segment A-B. A == B is treated as a point.
	static double DistanceToSegment2D(const FVector& Point, const FVector& A, const FVector& B);

	// Transform that stretches an engine cube (100 cm a side at scale 1) from From to To: centred between
	// them, its X axis along the line, Width across and Height tall. Used for lightning beams and the dash streak.
	static FTransform MakeBeamTransform(const FVector& From, const FVector& To, float Width, float Height);
};

/** Blades circling the player, evenly spaced on one ring. */
struct GRANTMONEY_API FOrbitBladeMath
{
	// The ring's rotation after DeltaSeconds, kept in [0, 360).
	static float AdvancePhase(float PhaseDegrees, float DegreesPerSecond, float DeltaSeconds);

	// Angle (degrees, [0, 360)) of blade Index of Count: blades sit 360 / Count apart, turned by PhaseDegrees.
	static float GetBladeAngle(int32 Index, int32 Count, float PhaseDegrees);

	// Flat offset from the ring's centre to blade Index.
	static FVector GetBladeOffset(int32 Index, int32 Count, float PhaseDegrees, float Radius);

	// True if a blade that moved from PreviousBlade to Blade this tick touched a target of TargetRadius at
	// Target. Checking the whole move, not just where the blade ended up, means a fast blade on a slow
	// frame cannot step over a small enemy.
	static bool SweepTouches(const FVector& PreviousBlade, const FVector& Blade, float BladeRadius, const FVector& Target, float TargetRadius);
};

/** A ring that grows from a point and hits each enemy once as its edge reaches them. */
struct GRANTMONEY_API FShockwaveMath
{
	// The ring's radius ElapsedSeconds after it started: 0 at the start, MaxRadius from ExpandSeconds on.
	static float GetRadiusAt(float ElapsedSeconds, float ExpandSeconds, float MaxRadius);

	// True once the ring's edge has reached the near side of a target of TargetRadius at Target.
	static bool HasReached(const FVector& Origin, float CurrentRadius, const FVector& Target, float TargetRadius);

	// Where ring segment Index of Count sits, relative to the ring's centre, as a transform for an engine
	// cube: Count thin boxes laid end to end around a circle of Radius, each Thickness wide and Height tall.
	static FTransform GetRingSegmentTransform(int32 Index, int32 Count, float Radius, float Thickness, float Height);
};

/** Lightning that hits the nearest enemy, then jumps from enemy to enemy. */
struct GRANTMONEY_API FChainLightningMath
{
	// Indices into Candidates, in the order they are struck. The first is the candidate nearest Origin
	// within FirstRange. Each further one is the nearest candidate to the one just struck within
	// JumpRange that has not been struck yet. Stops after 1 + MaxJumps targets or when nothing is in
	// reach. Empty if nothing is within FirstRange. No index ever appears twice.
	static TArray<int32> SelectChain(const FVector& Origin, TConstArrayView<FVector> Candidates, float FirstRange, float JumpRange, int32 MaxJumps);

	// Damage for the target struck at HitIndex (0 = the first): Damage x FalloffPerJump ^ HitIndex.
	// FalloffPerJump is clamped to 0..1 (1 = every target takes full damage).
	static float GetJumpDamage(float Damage, int32 HitIndex, float FalloffPerJump);
};

/** A dash that hurts whatever the player passes through or brushes past. */
struct GRANTMONEY_API FDashStrikeMath
{
	// True if a target of TargetRadius at Target is within HalfWidth of the path Start-End.
	static bool IsInSweep(const FVector& Start, const FVector& End, float HalfWidth, const FVector& Target, float TargetRadius);

	// Indices of every target the path Start-End catches (see IsInSweep), in the order given.
	// Radii may be shorter than Positions; missing entries count as radius 0.
	static TArray<int32> SelectSweepTargets(const FVector& Start, const FVector& End, float HalfWidth, TConstArrayView<FVector> Positions, TConstArrayView<float> Radii);

	// Launch velocity that pushes a target sideways out of the dash's way: SideSpeed along whichever
	// side of the dash line the target is on (the right-hand side if it is dead centre), plus UpSpeed.
	// A zero DashDirection pushes straight away from PlayerLocation instead.
	static FVector ComputeSideKnock(const FVector& DashDirection, const FVector& PlayerLocation, const FVector& Target, float SideSpeed, float UpSpeed);
};
