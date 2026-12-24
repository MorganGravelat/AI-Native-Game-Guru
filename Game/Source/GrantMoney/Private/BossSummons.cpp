// Fill out your copyright notice in the Description page of Project Settings.

#include "BossSummons.h"

#include "Components/CapsuleComponent.h"
#include "ContactDamageComponent.h"
#include "EnemyAttackMath.h"
#include "EnemyEmergenceComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyAudio.h"
#include "HealthComponent.h"
#include "StatsComponent.h"

ABossHalfSlime::ABossHalfSlime()
{
	bSummoned = true;
	BodySize = 0.5f;

	MoveSpeed = 210.0f;
	StopDistance = 100.0f;
	BossMaxHealth = 300.0f;
	XpOrbValue = 60.0f;
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, 12.0f);
	ContactDamage->bLogHits = false;

	// Player attacks can nudge it, unlike the main boss.
	KnockbackScale = 0.3f;

	LungeComboCount = 3;
	LungeWindupSeconds = 0.8f;
	LungeSpeed = 1200.0f;
	LungeTriggerRange = 600.0f;

	FragmentCount = 0;
	FirstSlamDelaySeconds = 3.0f;
	SlamCooldownSeconds = 8.0f;
	SlamMaxRange = 1100.0f;
	SlamApexHeight = 350.0f;
	SlamRadius = 320.0f;
	SlamDamage = 12.0f;
	SlamKnockbackSpeed = 1100.0f;
	SlamKnockbackUpSpeed = 550.0f;

	DeathSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Enemy/SlimeDeath.SlimeDeath"));
}

ABossMiniSlime::ABossMiniSlime()
{
	bSummoned = true;
	BodySize = 0.35f;

	// A slime walks at 250.
	MoveSpeed = 300.0f;
	StopDistance = 80.0f;
	SlowdownDistance = 50.0f;
	BossMaxHealth = 40.0f;
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, 8.0f);
	Stats->SetBaseStat(EGrantMoneyStat::AttackInterval, 1.0f);
	ContactDamage->Reach = 40.0f;
	ContactDamage->bLogHits = false;
	KnockbackScale = 1.0f;

	// The boss's dash, one at a time, and no slam.
	LungeComboCount = 1;
	LungeWindupSeconds = 0.7f;
	LungeSpeed = 1100.0f;
	LungeDurationSeconds = 0.45f;
	LungeCooldownSeconds = 3.5f;
	LungeTriggerRange = 550.0f;
	bCanSlam = false;

	// A dozen boss windups at once would be a wall of noise: the dash itself is the only sound it makes.
	LungeWindupSound = nullptr;
	DeathSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Enemy/SlimeDeath.SlimeDeath"));

	HalfBossClass = ABossHalfSlime::StaticClass();
}

void ABossMiniSlime::BeginPlay()
{
	Super::BeginPlay();

	// Spread out, so a crowd does not all look around in the same frame.
	MergeCheckRemaining = MergeCheckSeconds * FMath::FRandRange(0.5f, 1.5f);
}

void ABossMiniSlime::BeginRain(const FVector& GroundPoint, float Height, float DelaySeconds, float FallSeconds)
{
	Phase = EPhase::Raining;
	PhaseElapsed = 0.0f;
	RainDelay = DelaySeconds;
	RainSeconds = FallSeconds;
	MoveEnd = GroundPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	MoveStart = MoveEnd + FVector(0.0, 0.0, Height);

	SetActorLocation(MoveStart, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
}

void ABossMiniSlime::Tick(float DeltaTime)
{
	PhaseElapsed += DeltaTime;

	if (Phase == EPhase::Raining && !IsMelting())
	{
		const float Falling = PhaseElapsed - RainDelay;
		if (Falling < 0.0f)
		{
			return;
		}

		SetActorHiddenInGame(false);
		const double Alpha = RainSeconds > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Falling / RainSeconds, 0.0f, 1.0f) : 1.0;
		SetActorLocation(FMath::Lerp(MoveStart, MoveEnd, Alpha), false, nullptr, ETeleportType::TeleportPhysics);
		if (Alpha >= 1.0)
		{
			Phase = EPhase::Fighting;
			SetActorEnableCollision(true);
			GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
		return;
	}

	Super::Tick(DeltaTime);
	if (IsMelting())
	{
		return;
	}

	MergeCheckRemaining -= DeltaTime;
	if (MergeCheckRemaining <= 0.0f)
	{
		MergeCheckRemaining = MergeCheckSeconds;
		ABossSlimeEnemy* WholeBoss = GetSwarmOwner();
		if (FMath::FRand() < MergeChance && (!WholeBoss || WholeBoss->CanSwarmMerge()) && TryMerge() && WholeBoss)
		{
			WholeBoss->NotifySwarmMerged();
		}
	}
}

bool ABossMiniSlime::CanBeTargeted() const
{
	return Phase == EPhase::Fighting && Super::CanBeTargeted();
}

bool ABossMiniSlime::CanMerge() const
{
	return CanBeTargeted() && !GetLungeState().IsLunging() && GetCharacterMovement()->IsMovingOnGround();
}

ABossSlimeEnemy* ABossMiniSlime::TryMerge()
{
	UWorld* World = GetWorld();
	if (!World || !HalfBossClass || !CanMerge())
	{
		return nullptr;
	}

	const FVector Here = GetActorLocation();
	TArray<ABossMiniSlime*> Others;
	for (TActorIterator<ABossMiniSlime> It(World); It; ++It)
	{
		if (*It != this && It->CanMerge() && FVector::Dist(It->GetActorLocation(), Here) <= MergeRadius)
		{
			Others.Add(*It);
		}
	}

	if (Others.Num() < 2)
	{
		return nullptr;
	}

	Others.Sort([&Here](const ABossMiniSlime& A, const ABossMiniSlime& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here);
	});

	// In the middle of the three, pulled toward this one until the bigger body fits on the map.
	const FVector OwnFeet = Here - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector Middle = (Here + Others[0]->GetActorLocation() + Others[1]->GetActorLocation()) / 3.0;
	const float NewRadius = GetCapsuleComponent()->GetScaledCapsuleRadius() * GetDefault<ABossSlimeEnemy>(HalfBossClass)->BodySize / BodySize;
	FVector Point(Middle.X, Middle.Y, OwnFeet.Z);
	if (ResolveArena())
	{
		Point = FLeadAimMath::ClampToArena(GetArena(), OwnFeet, Point, NewRadius);
	}
	else
	{
		Point.Z = FindGroundZ(Point, OwnFeet.Z);
	}

	ABossSlimeEnemy* HalfBoss = SpawnCopy(HalfBossClass, Point);
	if (!HalfBoss)
	{
		return nullptr;
	}

	// Worth as much of the boss's health bar as the three it is made of.
	HalfBoss->SwarmSlices = SwarmSlices + Others[0]->SwarmSlices + Others[1]->SwarmSlices;
	HalfBoss->GetEmergence()->Duration = MergeSeconds;
	HalfBoss->BeginEmergence();

	BeginMelt(Point, MergeSeconds);
	Others[0]->BeginMelt(Point, MergeSeconds);
	Others[1]->BeginMelt(Point, MergeSeconds);
	UE_LOG(LogTemp, Log, TEXT("BossMiniSlime: three mini slimes merge into %s."), *HalfBoss->GetName());
	return HalfBoss;
}
