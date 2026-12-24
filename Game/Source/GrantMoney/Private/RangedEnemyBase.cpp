// Fill out your copyright notice in the Description page of Project Settings.

#include "RangedEnemyBase.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyAudio.h"
#include "HealthComponent.h"

namespace
{
	// How far ahead a retreat checks that it is still on the map (cm).
	constexpr double RetreatProbeDistance = 60.0;
}

ARangedEnemyBase::ARangedEnemyBase()
{
	// A ranged enemy has no reason to walk into melee, so its stop distance is not used for the approach;
	// it only matters as the base class's fallback.
	StopDistance = 100.0f;
	SlowdownDistance = 0.0f;
	bDropsXpOrb = true;
}

void ARangedEnemyBase::BeginPlay()
{
	Super::BeginPlay();

	for (UStaticMeshComponent* TintedMesh : GetTintedMeshes())
	{
		if (UMaterialInstanceDynamic* Material = EnemyPlaceholder::Tint(TintedMesh, BodyColor))
		{
			TintMaterials.Add(Material);
		}
	}

	ShotState.Reset(FirstShotDelaySeconds);
}

FRangedShotSettings ARangedEnemyBase::GetShotSettings() const
{
	FRangedShotSettings Settings;
	Settings.AimSeconds = AimSeconds;
	Settings.CooldownSeconds = ShotCooldownSeconds;
	return Settings;
}

void ARangedEnemyBase::Tick(float DeltaTime)
{
	if (IsEmerging())
	{
		bWasEmerging = true;
	}
	else if (!GetHealth()->IsDead())
	{
		if (bWasEmerging)
		{
			// The first-shot delay counts from the moment it is out of the ground.
			bWasEmerging = false;
			ShotState.Reset(FirstShotDelaySeconds);
		}

		AdvanceRanged(DeltaTime);
	}

	Super::Tick(DeltaTime);
}

void ARangedEnemyBase::AdvanceRanged(float DeltaSeconds)
{
	AActor* TargetActor = GetTarget();
	if (!IsValid(TargetActor) && AcquireTarget())
	{
		TargetActor = GetTarget();
	}

	if (!IsValid(TargetActor))
	{
		ShotState.Reset(ShotState.CooldownRemaining);
		ApplyAimTint(0.0f);
		return;
	}

	const FVector ToTarget = GetFlatOffsetToTarget();
	const float Distance = static_cast<float>(ToTarget.Size());

	RangeMove = FKeepRangeMath::Decide(Distance, PreferredRangeMin, PreferredRangeMax, RangeMove, RangeHysteresis);
	bRetreatBlocked = RangeMove == ERangeMove::Retreat && (RetreatSpeedScale <= 0.0f || !CanRetreatAlong(-ToTarget.GetSafeNormal()));

	const FRangedShotSettings Settings = GetShotSettings();
	// Not from half-way up a wall: aiming stops it moving, and a climber that stops moving falls off.
	const bool bCanAttack = Distance <= AttackRange && !IsClimbing() && CanStartAim();

	switch (ShotState.Advance(Settings, DeltaSeconds, bCanAttack))
	{
	case ERangedShotEvent::AimStarted:
	{
		// Plant its feet: the aim is a real pause.
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		Movement->Velocity = FVector(0.0, 0.0, Movement->Velocity.Z);
		GrantMoneyAudio::PlayAtLocation(this, AimSound, GetActorLocation());
		break;
	}

	case ERangedShotEvent::Fired:
		++ShotsFired;
		GrantMoneyAudio::PlayAtLocation(this, ShotSound, GetActorLocation());
		FireShot(TargetActor);
		break;

	default:
		break;
	}

	ApplyAimTint(ShotState.GetAimAlpha(Settings));

	// Standing or aiming: keep facing the target (walking already turns the body the way it moves).
	if ((ShotState.bAiming || GetMoveDirection().IsNearlyZero()) && Distance > UE_KINDA_SMALL_NUMBER && !IsClimbing())
	{
		const float TurnRate = GetFacingTurnRate();
		const float WantedYaw = static_cast<float>(ToTarget.Rotation().Yaw);
		const float Yaw = TurnRate > 0.0f ? FMath::FixedTurn(static_cast<float>(GetActorRotation().Yaw), WantedYaw, TurnRate * DeltaSeconds) : WantedYaw;
		SetActorRotation(FRotator(0.0, Yaw, 0.0));
	}
}

bool ARangedEnemyBase::CanRetreatAlong(const FVector& Direction)
{
	// Backing into a wall or prop would start a climb up it, backwards. It stands its ground instead.
	FHitResult Obstacle;
	if (FindClimbableObstacle(Direction, Obstacle))
	{
		return false;
	}

	if (!ResolveArena())
	{
		return true;
	}

	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	return GetArena().IsFootprintPlayable(GetActorLocation() + Direction * RetreatProbeDistance, Radius);
}

FVector ARangedEnemyBase::GetMoveDirection() const
{
	if (ShotState.bAiming)
	{
		return FVector::ZeroVector;
	}

	const FVector ToTarget = GetFlatOffsetToTarget();
	switch (RangeMove)
	{
	case ERangeMove::Approach:
		return ToTarget.GetSafeNormal();
	case ERangeMove::Retreat:
		return bRetreatBlocked ? FVector::ZeroVector : -ToTarget.GetSafeNormal();
	default:
		return FVector::ZeroVector;
	}
}

float ARangedEnemyBase::GetDesiredMoveSpeed() const
{
	if (ShotState.bAiming)
	{
		return 0.0f;
	}

	switch (RangeMove)
	{
	case ERangeMove::Approach:
		return MoveSpeed;
	case ERangeMove::Retreat:
		return bRetreatBlocked ? 0.0f : MoveSpeed * RetreatSpeedScale;
	default:
		return 0.0f;
	}
}

void ARangedEnemyBase::HandleDeath(AActor* Killer)
{
	ShotState.Reset();
	ApplyAimTint(0.0f);
	Super::HandleDeath(Killer);
}

void ARangedEnemyBase::ApplyAimTint(float AimAlpha)
{
	const FLinearColor Color = FMath::Lerp(BodyColor, AimColor, FMath::Clamp(AimAlpha, 0.0f, 1.0f));
	for (UMaterialInstanceDynamic* Material : TintMaterials)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(EnemyPlaceholder::ColorParameterName, Color);
		}
	}
}
