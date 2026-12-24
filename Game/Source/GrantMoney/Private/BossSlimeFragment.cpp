// Fill out your copyright notice in the Description page of Project Settings.

#include "BossSlimeFragment.h"

#include "BossSlimeEnemy.h"
#include "BossSplit.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ContactDamageComponent.h"
#include "EnemyAttackMath.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HealthComponent.h"
#include "StatsComponent.h"

namespace
{
	// The way back is looked up again this often (s), since a piece can be thrown somewhere else.
	constexpr float WaypointRefreshSeconds = 0.2f;

	// Closer to the rally point than this (cm) it stops pushing toward it.
	constexpr double RallyStopDistance = 20.0;

	// It eases off near the rally point instead of shooting past: speed = distance x this (1/s), never below the minimum.
	constexpr float ArrivalGain = 6.0f;
	constexpr float MinArrivalSpeed = 200.0f;

	// A stuck piece's leap: this long at the least, plus this much per cm of distance.
	constexpr float LeapMinSeconds = 0.4f;
	constexpr float LeapSecondsPerCm = 1.0f / 2500.0f;
	constexpr float LeapMaxSeconds = 1.2f;

	// Back at the rally point by the boss's own measure (see ABossSlimeEnemy): no need to leap any more.
	constexpr float GatheredDistance = 130.0f;
	constexpr float GatheredHeight = 90.0f;

	// Fastest it may still be rising (cm/s) when it comes over the top of a climb. Without this the fast climb
	// would throw it high into the air at every ledge.
	constexpr double MaxClimbExitSpeed = 250.0;
}

ABossSlimeFragment::ABossSlimeFragment()
{
	StopDistance = 0.0f;
	SlowdownDistance = 0.0f;

	// Quick up a cliff: a normal enemy climbs at 80.
	ClimbSpeed = 900.0f;
	// It climbs faster than it could walk around anything, and finds its own way back.
	MaxDetourDistance = 0.0f;
	SquishFrequency = 4.0f;

	bDropsXpOrb = false;
	BonusPickupDrops.Reset();
	ContactDamage->Reach = 30.0f;

	// Passes through the crowd, the player and the other pieces; the level still blocks it. Weapons find it by
	// its object type, so they still hit it.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	// Quick on its feet, but with hardly any steering in the air (the engine's default air control), so a piece
	// that is knocked away really flies, off a cliff too, before it comes back.
	Movement->MaxAcceleration = 8000.0f;
	Movement->GravityScale = 2.0f;
}

void ABossSlimeFragment::InitFromBoss(ABossSlimeEnemy* InBoss, const UStaticMeshComponent* BossMesh, float BossCapsuleRadius, float Scale, float TouchDamage)
{
	Boss = InBoss;
	GetCapsuleComponent()->SetCapsuleSize(BossCapsuleRadius * Scale, BossCapsuleRadius * Scale);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, TouchDamage);

	if (BossMesh)
	{
		PlaceholderMesh->SetStaticMesh(BossMesh->GetStaticMesh());
		PlaceholderMesh->SetRelativeTransform(FTransform(BossMesh->GetRelativeRotation(), BossMesh->GetRelativeLocation() * Scale, BossMesh->GetRelativeScale3D() * Scale));
		for (int32 Index = 0; Index < BossMesh->GetNumMaterials(); ++Index)
		{
			PlaceholderMesh->SetMaterial(Index, BossMesh->GetMaterial(Index));
		}
	}
}

FVector ABossSlimeFragment::GetFeetLocation() const
{
	return GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void ABossSlimeFragment::BeginScatter(const FVector& Start, const FVector& End, float ApexHeight, float Seconds)
{
	Phase = EBossFragmentPhase::Scattering;
	BeginFlight(Start, End, ApexHeight, Seconds);
}

void ABossSlimeFragment::BeginLeap()
{
	if (IsClimbing())
	{
		StopClimbing(FVector::ZeroVector);
	}

	const FVector Start = GetActorLocation();
	const FVector End = RallyPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float Seconds = FMath::Clamp(LeapMinSeconds + static_cast<float>(FVector::Dist(Start, End)) * LeapSecondsPerCm, LeapMinSeconds, LeapMaxSeconds);

	Phase = EBossFragmentPhase::Leaping;
	++Leaps;
	// The arc peaks above the straight line between the ends, so half the height difference is added to clear the higher one.
	BeginFlight(Start, End, StuckLeapHeight + 0.5f * static_cast<float>(FMath::Abs(End.Z - Start.Z)), Seconds);
	UE_LOG(LogTemp, Log, TEXT("BossSlimeFragment: %s was held up and leaps back (%.0f cm)."), *GetName(), FVector::Dist(Start, End));
}

void ABossSlimeFragment::BeginFlight(const FVector& Start, const FVector& End, float ApexHeight, float Seconds)
{
	PhaseElapsed = 0.0f;
	PhaseSeconds = Seconds;
	ScatterApexHeight = ApexHeight;
	MoveStart = Start;
	MoveEnd = End;

	// No gravity and no walking while the arc is set by hand, as for the Brute's leap.
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
}

void ABossSlimeFragment::Land()
{
	SetActorLocation(MoveEnd, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	Phase = EBossFragmentPhase::Landed;
	PhaseElapsed = 0.0f;
}

void ABossSlimeFragment::BeginCrawl(const FVector& InRallyPoint)
{
	if (Phase == EBossFragmentPhase::Scattering)
	{
		Land();
	}

	Phase = EBossFragmentPhase::Crawling;
	PhaseElapsed = 0.0f;
	RallyPoint = InRallyPoint;
	Waypoint = InRallyPoint;
	WaypointAge = WaypointRefreshSeconds;
	Progress.WindowSeconds = StuckSeconds;
	Progress.Reset(GetActorLocation());
	Leaps = 0;
}

void ABossSlimeFragment::BeginAbsorb(const FVector& InRallyPoint, float Seconds)
{
	Phase = EBossFragmentPhase::Absorbing;
	PhaseElapsed = 0.0f;
	PhaseSeconds = Seconds;
	RallyPoint = InRallyPoint;
	MoveStart = GetFeetLocation();

	if (IsClimbing())
	{
		StopClimbing(FVector::ZeroVector);
	}
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
}

void ABossSlimeFragment::UpdateWaypoint(float DeltaTime)
{
	WaypointAge += DeltaTime;
	if (WaypointAge < WaypointRefreshSeconds)
	{
		return;
	}

	WaypointAge = 0.0f;
	Waypoint = RallyPoint;
	if (ResolveArena())
	{
		FBossSplitMath::FindWaypoint(GetArena(), GetActorLocation(), RallyPoint, GetCapsuleComponent()->GetScaledCapsuleRadius(), Waypoint);
	}
}

void ABossSlimeFragment::Tick(float DeltaTime)
{
	PhaseElapsed += DeltaTime;
	const float Alpha = PhaseSeconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(PhaseElapsed / PhaseSeconds, 0.0f, 1.0f) : 1.0f;

	if (Phase == EBossFragmentPhase::Scattering || Phase == EBossFragmentPhase::Leaping)
	{
		if (Alpha >= 1.0f)
		{
			const bool bWasLeaping = Phase == EBossFragmentPhase::Leaping;
			Land();
			if (bWasLeaping)
			{
				// Down at the rally point: on its way back as before, in case something knocks it off again.
				Phase = EBossFragmentPhase::Crawling;
				Progress.Reset(GetActorLocation());
			}
		}
		else
		{
			SetActorLocation(FLeapMath::ComputeArcPosition(MoveStart, MoveEnd, ScatterApexHeight, Alpha), false, nullptr, ETeleportType::TeleportPhysics);
			GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
	}
	else if (Phase == EBossFragmentPhase::Crawling)
	{
		UpdateWaypoint(DeltaTime);
		UpdateProgress(DeltaTime);
		if (Phase == EBossFragmentPhase::Leaping)
		{
			// The flight moves it from the next frame on; nothing else should push it this one.
			return;
		}
	}
	else if (Phase == EBossFragmentPhase::Absorbing)
	{
		if (Alpha >= 1.0f)
		{
			Destroy();
			return;
		}

		// Sinks into the rally point with its feet on the ground.
		SetActorScale3D(FVector(FMath::Max(0.05f, 1.0f - Alpha)));
		SetActorLocation(FMath::Lerp(MoveStart, RallyPoint, static_cast<double>(Alpha)) + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
			false, nullptr, ETeleportType::TeleportPhysics);
	}

	const bool bWasClimbing = IsClimbing();
	Super::Tick(DeltaTime);

	if (bWasClimbing && !IsClimbing())
	{
		FVector& Velocity = GetCharacterMovement()->Velocity;
		Velocity.Z = FMath::Min(Velocity.Z, MaxClimbExitSpeed);
	}
}

void ABossSlimeFragment::UpdateProgress(float DeltaTime)
{
	// Only while it is really trying to get somewhere on its own: knocked through the air or already back
	// does not count.
	const bool bBack = FBossSplitMath::IsGathered(RallyPoint, GetFeetLocation(), GatheredDistance, GatheredHeight);
	const bool bTrying = !bBack && (IsClimbing() || GetCharacterMovement()->IsMovingOnGround());
	if (!bTrying)
	{
		Progress.Reset(GetActorLocation());
		return;
	}

	Progress.WindowSeconds = StuckSeconds;
	if (Progress.Advance(DeltaTime, GetActorLocation()))
	{
		BeginLeap();
	}
}

float ABossSlimeFragment::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// May kill the boss, which destroys this piece before the call returns.
	UHealthComponent* SharedHealth = GetHitHealth();
	return SharedHealth && CanBeTargeted() ? SharedHealth->ApplyDamage(DamageAmount, DamageCauser) : 0.0f;
}

UHealthComponent* ABossSlimeFragment::GetHitHealth() const
{
	const ABossSlimeEnemy* WholeBoss = Boss.Get();
	return WholeBoss ? WholeBoss->GetHealth() : nullptr;
}

bool ABossSlimeFragment::CanBeTargeted() const
{
	return Phase != EBossFragmentPhase::Absorbing && Super::CanBeTargeted();
}

bool ABossSlimeFragment::ApplyKnockback(FVector LaunchVelocity)
{
	return Phase != EBossFragmentPhase::Scattering && Phase != EBossFragmentPhase::Leaping && Super::ApplyKnockback(LaunchVelocity);
}

FVector ABossSlimeFragment::GetMoveDirection() const
{
	if (Phase != EBossFragmentPhase::Crawling || FVector::Dist2D(GetActorLocation(), RallyPoint) <= RallyStopDistance)
	{
		return FVector::ZeroVector;
	}

	return FVector(Waypoint.X - GetActorLocation().X, Waypoint.Y - GetActorLocation().Y, 0.0).GetSafeNormal();
}

float ABossSlimeFragment::GetDesiredMoveSpeed() const
{
	if (Phase != EBossFragmentPhase::Crawling)
	{
		return 0.0f;
	}

	const float Distance = static_cast<float>(FVector::Dist2D(GetActorLocation(), RallyPoint));
	return FMath::Min(CrawlSpeed, FMath::Max(MinArrivalSpeed, Distance * ArrivalGain));
}

bool ABossSlimeFragment::CanDealContactDamage() const
{
	const AActor* Victim = GetTarget();
	if (Phase != EBossFragmentPhase::Crawling || !Victim)
	{
		return false;
	}

	// Contact damage only measures along the ground. A piece racing up a cliff must not hurt a player standing
	// on top of it or far below.
	float VictimRadius = 0.0f;
	float VictimHalfHeight = 0.0f;
	Victim->GetSimpleCollisionCylinder(VictimRadius, VictimHalfHeight);
	return FMath::Abs(Victim->GetActorLocation().Z - GetActorLocation().Z) <= VictimHalfHeight + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + ContactDamage->Reach;
}
