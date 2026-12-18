// Fill out your copyright notice in the Description page of Project Settings.

#include "BruteEnemy.h"

#include "Components/CapsuleComponent.h"
#include "ContactDamageComponent.h"
#include "EnemyEmergenceComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyAudio.h"
#include "GroundTelegraphAttack.h"
#include "HealthComponent.h"
#include "StatsComponent.h"

namespace
{
	constexpr float BruteCapsuleRadius = 60.0f;
	constexpr float BruteCapsuleHalfHeight = 70.0f;
	constexpr float BruteMaxHealth = 150.0f;
	constexpr float BruteContactDamage = 15.0f;
	constexpr float BruteAttackInterval = 1.2f;

	// Padding kept between the landing footprint and the edge of the playable map (cm).
	constexpr float LandingBoundsPadding = 10.0f;
}

ABruteEnemy::ABruteEnemy()
{
	MoveSpeed = 130.0f;
	StopDistance = 110.0f;
	SlowdownDistance = 60.0f;
	bDropsXpOrb = true;
	XpOrbValue = 25.0f;

	// Heavy: player attacks shove it less than half as far as a slime (and not at all mid-leap, see ApplyKnockback).
	KnockbackScale = 0.4f;

	// It can be killed at the top of its leap; the orb should not stay up there.
	bDropPickupsOnGround = true;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, BruteMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, BruteContactDamage);
	Stats->SetBaseStat(EGrantMoneyStat::AttackInterval, BruteAttackInterval);
	ContactDamage->Reach = 50.0f;

	GetCapsuleComponent()->InitCapsuleSize(BruteCapsuleRadius, BruteCapsuleHalfHeight);
	Emergence->Duration = 1.0f;

	VisualRoot = EnemyPlaceholder::AddVisualRoot(this, RootComponent, BruteCapsuleHalfHeight);
	BodyMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("BodyMesh"), EnemyPlaceholder::CylinderPath, FVector(1.3, 1.3, 1.0), FVector(0.0, 0.0, 50.0));
	HeadMesh = EnemyPlaceholder::AddShape(this, VisualRoot, TEXT("HeadMesh"), EnemyPlaceholder::CubePath, FVector(0.6, 0.7, 0.4), FVector(15.0, 0.0, 120.0));

	TelegraphClass = AGroundTelegraphAttack::StaticClass();
}

void ABruteEnemy::BeginPlay()
{
	Super::BeginPlay();

	EnemyPlaceholder::Tint(BodyMesh, BodyColor);
	EnemyPlaceholder::Tint(HeadMesh, BodyColor * 0.5f);
	RestVisualScale = VisualRoot->GetRelativeScale3D();
	LeapState.Reset(FirstLeapDelaySeconds);
}

FBruteLeapSettings ABruteEnemy::GetLeapSettings() const
{
	FBruteLeapSettings Settings;
	Settings.WindupSeconds = LeapWindupSeconds;
	Settings.RecoverSeconds = LeapRecoverSeconds;
	Settings.CooldownSeconds = LeapCooldownSeconds;
	return Settings;
}

void ABruteEnemy::Tick(float DeltaTime)
{
	if (IsEmerging())
	{
		bWasEmerging = true;
	}
	else if (!GetHealth()->IsDead())
	{
		if (bWasEmerging)
		{
			bWasEmerging = false;
			LeapState.Reset(FirstLeapDelaySeconds);
		}

		AdvanceLeap(DeltaTime);
	}

	Super::Tick(DeltaTime);
}

bool ABruteEnemy::ApplyKnockback(FVector LaunchVelocity)
{
	return LeapState.IsIdle() && Super::ApplyKnockback(LaunchVelocity);
}

bool ABruteEnemy::PlanLeap(FVector& OutLandingGroundPoint)
{
	const AActor* TargetActor = GetTarget();
	if (!IsValid(TargetActor))
	{
		return false;
	}

	const float Distance = static_cast<float>(GetFlatOffsetToTarget().Size());
	if (Distance < LeapMinRange || Distance > LeapMaxRange)
	{
		return false;
	}

	float TargetRadius = 0.0f;
	float TargetHalfHeight = 0.0f;
	TargetActor->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
	const float OwnRadius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float OwnHalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// Both points at ground level: the brute's feet, and the ground under the target.
	const FVector OwnFeet = GetActorLocation() - FVector(0.0, 0.0, OwnHalfHeight);
	const FVector TargetFeet = TargetActor->GetActorLocation() - FVector(0.0, 0.0, TargetHalfHeight);
	FVector Landing = FLeapMath::ComputeLandingPoint(OwnFeet, TargetFeet, OwnRadius + TargetRadius + LeapStandOff, LeapMaxRange);

	if (ResolveArena())
	{
		// Pulled back toward where it stands until the whole body fits on the map; Z becomes the ground there.
		Landing = FLeadAimMath::ClampToArena(GetArena(), OwnFeet, Landing, OwnRadius + LandingBoundsPadding);
	}
	else
	{
		Landing.Z = FindGroundZ(Landing, TargetFeet.Z);
	}

	OutLandingGroundPoint = Landing;
	return true;
}

void ABruteEnemy::BeginWindup(const FVector& LandingGroundPoint)
{
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	LeapStart = GetActorLocation();
	LeapEnd = LandingGroundPoint + FVector(0.0, 0.0, HalfHeight);
	LeapState.AirSeconds = FLeapMath::ComputeAirSeconds(static_cast<float>(FVector::Dist2D(LeapStart, LeapEnd)), LeapHorizontalSpeed, LeapMinAirSeconds, LeapMaxAirSeconds);

	// Plant its feet and face the landing spot.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector(0.0, 0.0, Movement->Velocity.Z);
	const FVector Facing = LeapEnd - LeapStart;
	if (!Facing.IsNearlyZero(1.0))
	{
		SetActorRotation(FRotator(0.0, Facing.Rotation().Yaw, 0.0));
	}

	// The landing circle fills over the windup plus the flight, so it is full exactly as the brute arrives.
	// It does not go off by itself: Land() sets it off, so the slam can never happen without the brute.
	UWorld* World = GetWorld();
	if (World && TelegraphClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AGroundTelegraphAttack* Telegraph = World->SpawnActor<AGroundTelegraphAttack>(TelegraphClass, FTransform(LandingGroundPoint), SpawnParams))
		{
			Telegraph->Radius = SlamRadius;
			Telegraph->FuseSeconds = LeapWindupSeconds + LeapState.AirSeconds;
			Telegraph->Damage = SlamDamage * GetAttackDamageScale();
			Telegraph->KnockbackSpeed = SlamKnockbackSpeed;
			Telegraph->KnockbackUpSpeed = SlamKnockbackUpSpeed;
			Telegraph->bKnockbackIgnoresDash = !bSlamDodgeableByDash;
			Telegraph->bKnockbackEnemies = bSlamKnocksBackEnemies;
			Telegraph->bDetonateWhenFull = false;
			Telegraph->ImpactSound = SlamSound;
			Telegraph->Begin(LandingGroundPoint);
			ActiveTelegraph = Telegraph;
		}
	}

	GrantMoneyAudio::PlayAtLocation(this, LeapWindupSound, GetActorLocation());
	UE_LOG(LogTemp, Log, TEXT("BruteEnemy: %s winds up a leap of %.0f cm (%.2f s in the air)."), *GetName(), FVector::Dist2D(LeapStart, LeapEnd), LeapState.AirSeconds);
}

void ABruteEnemy::Land()
{
	SetActorLocation(LeapEnd, false, nullptr, ETeleportType::TeleportPhysics);

	// Back to ordinary movement; falling first so it settles onto whatever is really under it.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector::ZeroVector;
	Movement->SetMovementMode(MOVE_Falling);

	if (AGroundTelegraphAttack* Telegraph = ActiveTelegraph.Get())
	{
		const int32 Affected = Telegraph->Detonate();
		UE_LOG(LogTemp, Log, TEXT("BruteEnemy: %s slams down and throws %d target(s)."), *GetName(), Affected);
	}

	ActiveTelegraph = nullptr;
}

void ABruteEnemy::AdvanceLeap(float DeltaSeconds)
{
	if (!IsValid(GetTarget()) && !AcquireTarget() && LeapState.IsIdle())
	{
		return;
	}

	const FBruteLeapSettings Settings = GetLeapSettings();

	// Only look for a landing spot when a leap could actually start this frame.
	bool bWantsLeap = false;
	FVector LandingGroundPoint = FVector::ZeroVector;
	if (LeapState.IsIdle() && LeapState.CooldownRemaining <= DeltaSeconds && !IsClimbing())
	{
		bWantsLeap = PlanLeap(LandingGroundPoint);
	}

	switch (LeapState.Advance(Settings, DeltaSeconds, bWantsLeap))
	{
	case EBruteLeapEvent::WindupStarted:
		BeginWindup(LandingGroundPoint);
		break;

	case EBruteLeapEvent::Launched:
		// Flying mode: no gravity and no walking while the arc is set by hand below.
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		GrantMoneyAudio::PlayAtLocation(this, LeapSound, GetActorLocation());
		break;

	case EBruteLeapEvent::Landed:
		Land();
		break;

	default:
		break;
	}

	if (LeapState.Phase == EBruteLeapPhase::Windup)
	{
		ApplySquash(LeapState.GetWindupAlpha(Settings));
	}
	else
	{
		ApplySquash(0.0f);
	}

	if (LeapState.IsAirborne())
	{
		// No sweep: the arc goes over the crowd and any props between the two points.
		SetActorLocation(FLeapMath::ComputeArcPosition(LeapStart, LeapEnd, LeapApexHeight, LeapState.GetAirAlpha()), false, nullptr, ETeleportType::TeleportPhysics);
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
	}
}

FVector ABruteEnemy::GetMoveDirection() const
{
	return LeapState.IsIdle() ? Super::GetMoveDirection() : FVector::ZeroVector;
}

float ABruteEnemy::GetDesiredMoveSpeed() const
{
	return LeapState.IsIdle() ? Super::GetDesiredMoveSpeed() : 0.0f;
}

bool ABruteEnemy::CanDealContactDamage() const
{
	return LeapState.Phase == EBruteLeapPhase::Idle || LeapState.Phase == EBruteLeapPhase::Recover;
}

void ABruteEnemy::HandleDeath(AActor* Killer)
{
	LeapState.Reset();
	ApplySquash(0.0f);

	// A brute killed in the windup or in the air never lands, so its circle goes with it.
	if (AGroundTelegraphAttack* Telegraph = ActiveTelegraph.Get())
	{
		Telegraph->Cancel();
	}
	ActiveTelegraph = nullptr;

	Super::HandleDeath(Killer);
}

void ABruteEnemy::ApplySquash(float Alpha)
{
	// VisualRoot sits on the ground, so scaling its height keeps the feet where they are.
	const double Squash = 1.0 - WindupSquash * FMath::Clamp(Alpha, 0.0f, 1.0f);
	const double Widen = 1.0 + (1.0 - Squash) * 0.5;
	const FVector Scale(RestVisualScale.X * Widen, RestVisualScale.Y * Widen, RestVisualScale.Z * Squash);
	if (!VisualRoot->GetRelativeScale3D().Equals(Scale, 0.001))
	{
		VisualRoot->SetRelativeScale3D(Scale);
	}
}
