// Fill out your copyright notice in the Description page of Project Settings.

#include "EnemySpawner.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "ArcherEnemy.h"
#include "BruteEnemy.h"
#include "Curves/CurveFloat.h"
#include "EnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FlyerEnemy.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "RunController.h"
#include "RunUiPolicy.h"
#include "SlimeEnemy.h"
#include "SpitterEnemy.h"
#include "EnemyTuningSettings.h"
#include "TileMapRenderer.h"

namespace
{
	// A surface this steep or steeper is not ground.
	constexpr double MinGroundNormalZ = 0.7;

	// How often to look for a run controller while none is known.
	constexpr double RunLookupIntervalSeconds = 0.5;

	// Left-behind enemies are looked for this often, and at most this many come up again each time, so a whole
	// crowd left behind together does not need all its placement checks in one frame.
	constexpr float LeftBehindCheckSeconds = 0.2f;
	constexpr int32 MaxReappearPerCheck = 4;

	// LeftBehindDistance is at least this far beyond the spawn ring.
	constexpr float LeftBehindMargin = 300.0f;

	// The player's speed is averaged over about this long.
	constexpr double SpeedAverageSeconds = 1.5;

	// A climber this far below the player (cm) has no hope of getting there soon.
	constexpr double ClimbBelowHeight = 400.0;
}

AEnemySpawner::AEnemySpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetCanBeDamaged(false);

	// A root so the spawner can be placed in a level. Its position does not matter; it spawns around the player.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	EnemyClass = ASlimeEnemy::StaticClass();
	Roster = MakeDefaultRoster();
}

TArray<FEnemyRosterEntry> AEnemySpawner::MakeDefaultRoster()
{
	// Tuned for the default 180 s run with a 150 s difficulty ramp: one new threat roughly every half
	// minute, each capped low so the slimes stay the bulk of the crowd.
	TArray<FEnemyRosterEntry> Entries;

	// No class = the spawner's EnemyClass (the slime, or the slime Blueprint on BP_EnemySpawner).
	Entries.Emplace(nullptr, 10.0f, 0.0f, 0, 1);
	Entries.Emplace(AFlyerEnemy::StaticClass(), 2.0f, 30.0f, 6, 3);
	Entries.Emplace(AArcherEnemy::StaticClass(), 2.0f, 70.0f, 3, 1);
	Entries.Emplace(ASpitterEnemy::StaticClass(), 1.5f, 100.0f, 2, 1);
	Entries.Emplace(ABruteEnemy::StaticClass(), 1.0f, 130.0f, 2, 1);
	return Entries;
}

void AEnemySpawner::SetRoster(const TArray<FEnemyRosterEntry>& InRoster)
{
	Roster = InRoster;
}

void AEnemySpawner::RandomizeEnemyOrder()
{
	if (!bRandomEnemyOrder)
	{
		return;
	}

	// Its own seed: this can run before BeginPlay has seeded RandomStream.
	FRandomStream Order;
	Order.GenerateNewSeed();
	FEnemyRoster::ShuffleOrder(Roster, Order);

	for (const FEnemyRosterEntry& Entry : Roster)
	{
		UE_LOG(LogTemp, Log, TEXT("EnemySpawner: %s from %.0f s."), *GetNameSafe(ResolveEntryClass(Entry)), Entry.StartSeconds);
	}
}

TSubclassOf<AEnemyBase> AEnemySpawner::ResolveEntryClass(const FEnemyRosterEntry& Entry) const
{
	// The Blueprint set in Project Settings > Enemy Tuning, if there is one, so its tweaks are what spawns.
	return UEnemyTuningSettings::Resolve(Entry.EnemyClass ? Entry.EnemyClass : EnemyClass);
}

void AEnemySpawner::SetSwarmMode(bool bEnabled)
{
	if (bSwarmMode != bEnabled)
	{
		bSwarmMode = bEnabled;
		UE_LOG(LogTemp, Log, TEXT("EnemySpawner: %s swarm mode %s."), *GetName(), bEnabled ? TEXT("on") : TEXT("off"));
	}
}

TSubclassOf<AEnemyBase> AEnemySpawner::FindEnemyClassByName(const FString& Name, TSubclassOf<AEnemyBase> SlimeClass)
{
	const FString Wanted = Name.TrimStartAndEnd();
	if (Wanted.Equals(TEXT("Slime"), ESearchCase::IgnoreCase))
	{
		return SlimeClass ? SlimeClass : TSubclassOf<AEnemyBase>(ASlimeEnemy::StaticClass());
	}
	if (Wanted.Equals(TEXT("Brute"), ESearchCase::IgnoreCase))
	{
		return ABruteEnemy::StaticClass();
	}
	if (Wanted.Equals(TEXT("Flyer"), ESearchCase::IgnoreCase))
	{
		return AFlyerEnemy::StaticClass();
	}
	if (Wanted.Equals(TEXT("Spitter"), ESearchCase::IgnoreCase) || Wanted.Equals(TEXT("Mole"), ESearchCase::IgnoreCase))
	{
		return ASpitterEnemy::StaticClass();
	}
	if (Wanted.Equals(TEXT("Archer"), ESearchCase::IgnoreCase) || Wanted.Equals(TEXT("Wizard"), ESearchCase::IgnoreCase))
	{
		return AArcherEnemy::StaticClass();
	}

	return nullptr;
}

int32 AEnemySpawner::GetActiveEnemyCountOfClass(TSubclassOf<AEnemyBase> InEnemyClass) const
{
	// Asking for a C++ enemy counts the Blueprint that is spawned for it.
	InEnemyClass = UEnemyTuningSettings::Resolve(InEnemyClass);
	int32 Count = 0;
	for (const TWeakObjectPtr<AEnemyBase>& Enemy : SpawnedEnemies)
	{
		const AEnemyBase* Alive = Enemy.Get();
		Count += (IsActiveEnemy(Alive) && Alive->GetClass() == InEnemyClass.Get()) ? 1 : 0;
	}

	return Count;
}

void AEnemySpawner::BeginPlay()
{
	Super::BeginPlay();

	RandomStream.GenerateNewSeed();

	if (!EnemyClass)
	{
		UE_LOG(LogTemp, Error, TEXT("EnemySpawner: %s has no EnemyClass, so it will not spawn anything."), *GetName());
	}
}

void AEnemySpawner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Normally a paused world does not tick actors at all; this keeps the rule even if something ticks us anyway.
	const UWorld* World = GetWorld();
	if (!World || World->IsPaused())
	{
		return;
	}

	AdvanceSpawning(DeltaSeconds);
	AdvanceLeftBehind(DeltaSeconds);
}

float AEnemySpawner::GetLeftBehindDistance() const
{
	return LeftBehindDistance <= 0.0f ? 0.0f : FMath::Max(LeftBehindDistance, FMath::Max(MinSpawnDistance, MaxSpawnDistance) + AheadExtraDistance + LeftBehindMargin);
}

void AEnemySpawner::AdvanceLeftBehind(float DeltaSeconds)
{
	LeftBehindTimer += FMath::Max(0.0f, DeltaSeconds);
	if (LeftBehindTimer < LeftBehindCheckSeconds)
	{
		return;
	}
	const float Elapsed = LeftBehindTimer;
	LeftBehindTimer = 0.0f;

	const AActor* Centre = FindCentreActor();
	AheadGapRemaining = FMath::Max(0.0f, AheadGapRemaining - Elapsed);
	AverageSpeed = FMath::Lerp(AverageSpeed, Centre ? Centre->GetVelocity().Size2D() : 0.0, 1.0 - FMath::Exp(-Elapsed / SpeedAverageSeconds));
	if (!bSpawningEnabled || LeftBehindDistance <= 0.0f || !Centre)
	{
		return;
	}

	if (bRequireActiveRun)
	{
		ResolveRunController();
		if (!RunController.IsValid() || FRunUiPolicy::IsTerminal(RunController->GetState()))
		{
			return;
		}
	}

	const FVector CentreLocation = Centre->GetActorLocation();
	const double MaxDistanceSquared = FMath::Square(static_cast<double>(GetLeftBehindDistance()));
	int32 Reappeared = 0;
	for (const TWeakObjectPtr<AEnemyBase>& Tracked : SpawnedEnemies)
	{
		AEnemyBase* Enemy = Tracked.Get();
		if (!IsActiveEnemy(Enemy))
		{
			continue;
		}

		if (Enemy->IsSunk())
		{
			// No free spot this time: it stays underground and is tried again at the next check.
			FVector Spot;
			if (Enemy->IsReadyToRise() && !IsBreather() && Reappeared < MaxReappearPerCheck && FindReappearLocation(Enemy->GetClass(), Spot))
			{
				++Reappeared;
				Enemy->RiseAt(Spot, FRotator(0.0, (CentreLocation - Spot).Rotation().Yaw, 0.0));
			}
		}
		else if (FVector::DistSquared2D(Enemy->GetActorLocation(), CentreLocation) > MaxDistanceSquared
			|| (MaxClimbSeconds > 0.0f && Enemy->GetClimbSeconds() > MaxClimbSeconds && CentreLocation.Z - Enemy->GetActorLocation().Z > ClimbBelowHeight))
		{
			Enemy->BeginSinking(RandomStream.FRandRange(ReturnSecondsMin, FMath::Max(ReturnSecondsMin, ReturnSecondsMax)));
		}
	}
}

void AEnemySpawner::AdvanceSpawning(float DeltaSeconds)
{
	if (!IsSpawningAllowed())
	{
		// A fresh interval starts when spawning is allowed again (for example when the run becomes Active).
		BreatherRemaining = 0.0f;
		SpawnTimer = 0.0f;
		return;
	}

	// A lot of kills in a short time earns the player a breather. Not in swarm mode: that is meant to be relentless.
	PurgeInactiveEnemies();
	const float Delta = FMath::Max(0.0f, DeltaSeconds);
	if (BreatherRemaining > 0.0f && !bSwarmMode)
	{
		BreatherRemaining -= Delta;
		RecentKills = 0.0f;
		SpawnTimer = 0.0f;
		return;
	}

	const float KillsNeeded = FMath::Max(static_cast<float>(BreatherMinKills), GetCurrentMaxActiveEnemies() * BreatherKillFraction);
	if (RecentKills >= KillsNeeded && BreatherSeconds > 0.0f && !bSwarmMode)
	{
		BreatherRemaining = BreatherSeconds;
		UE_LOG(LogTemp, Log, TEXT("EnemySpawner: %s gives the player %.0f s to breathe after %.0f quick kills."), *GetName(), BreatherSeconds, RecentKills);
		return;
	}
	RecentKills = FMath::Max(0.0f, RecentKills - KillsNeeded * Delta / FMath::Max(0.1f, BreatherWindowSeconds));

	SpawnTimer += Delta;
	const float Interval = GetCurrentSpawnInterval();
	if (SpawnTimer < Interval)
	{
		return;
	}

	// One batch per due interval; a long frame does not cause a burst of catch-up batches.
	SpawnTimer = FMath::Min(SpawnTimer - Interval, Interval);
	SpawnBatch();
}

bool AEnemySpawner::IsSpawningAllowed() const
{
	if (!bSpawningEnabled)
	{
		return false;
	}

	// Swarm mode (the portal charge) keeps spawning whatever state the run is in.
	if (bSwarmMode || !bRequireActiveRun)
	{
		return true;
	}

	ResolveRunController();
	return RunController.IsValid() && RunController->IsNormalSpawningAllowed();
}

void AEnemySpawner::ResolveRunController() const
{
	if (RunController.IsValid())
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	const UWorld* World = GetWorld();
	if (!World || Now < NextRunLookupTime)
	{
		return;
	}

	NextRunLookupTime = Now + RunLookupIntervalSeconds;

	if (ARunController* Found = ARunController::Find(World))
	{
		RunController = Found;
		return;
	}

	if (!bLoggedNoRunController)
	{
		UE_LOG(LogTemp, Warning, TEXT("EnemySpawner: %s found no RunController; it waits for one."), *GetName());
		bLoggedNoRunController = true;
	}
}

void AEnemySpawner::SetRunController(ARunController* InRunController)
{
	RunController = InRunController;
}

void AEnemySpawner::SetElapsedSecondsOverride(float Seconds)
{
	if (Seconds < 0.0f)
	{
		ElapsedSecondsOverride.Reset();
	}
	else
	{
		ElapsedSecondsOverride = Seconds;
	}
}

double AEnemySpawner::GetEffectiveElapsedSeconds() const
{
	if (ElapsedSecondsOverride.IsSet())
	{
		return ElapsedSecondsOverride.GetValue();
	}

	ResolveRunController();
	return RunController.IsValid() ? RunController->GetElapsedSeconds() : 0.0;
}

float AEnemySpawner::GetCurrentHealthMultiplier() const
{
	return EnemyHealthMultiplier * FMath::Lerp(1.0f, EnemyHealthGrowth, GetDifficultyAlpha());
}

float AEnemySpawner::GetRampSeconds() const
{
	if (bMatchRoundTimer)
	{
		ResolveRunController();
		if (RunController.IsValid() && RunController->RunDurationSeconds > 0.0f)
		{
			return RunController->RunDurationSeconds;
		}
	}

	return FMath::Max(0.01f, DifficultyRampSeconds);
}

float AEnemySpawner::GetDifficultyAlpha() const
{
	if (bSwarmMode)
	{
		return 1.0f;
	}

	const float Linear = FMath::Clamp(static_cast<float>(GetEffectiveElapsedSeconds()) / GetRampSeconds(), 0.0f, 1.0f);

	if (DifficultyCurve)
	{
		return FMath::Clamp(DifficultyCurve->GetFloatValue(Linear), 0.0f, 1.0f);
	}

	// No curve asset: ease the ramp by a plain exponent instead (SCRUM-37), so the default out-of-the-box
	// feel already begins gently and saves the busiest pressure for the end, without requiring a
	// UCurveFloat asset (which cannot be authored from code).
	return FMath::Pow(Linear, FMath::Max(0.01f, DifficultyCurveExponent));
}

float AEnemySpawner::GetCurrentSpawnInterval() const
{
	const float Interval = FMath::Lerp(SpawnIntervalAtStart, SpawnIntervalAtEnd, GetDifficultyAlpha());
	return FMath::Max(0.05f, bSwarmMode ? Interval * SwarmIntervalScale : Interval);
}

int32 AEnemySpawner::GetCurrentBatchSize() const
{
	return FMath::Max(1, FMath::RoundToInt32(FMath::Lerp(static_cast<float>(BatchSizeAtStart), static_cast<float>(BatchSizeAtEnd), GetDifficultyAlpha())));
}

int32 AEnemySpawner::GetCurrentMaxActiveEnemies() const
{
	return FMath::Max(0, FMath::RoundToInt32(FMath::Lerp(static_cast<float>(MaxActiveEnemiesAtStart), static_cast<float>(MaxActiveEnemiesAtEnd), GetDifficultyAlpha())));
}

void AEnemySpawner::SetArenaOverride(const FSpawnArena& InArena)
{
	Arena = InArena;
	bArenaOverridden = true;
}

void AEnemySpawner::SetCentreActor(AActor* InCentreActor)
{
	CentreOverride = InCentreActor;
}

void AEnemySpawner::SetRandomSeed(int32 Seed)
{
	RandomStream.Initialize(Seed);
}

AActor* AEnemySpawner::FindCentreActor() const
{
	if (AActor* Override = CentreOverride.Get())
	{
		return Override;
	}

	return UGameplayStatics::GetPlayerPawn(this, 0);
}

bool AEnemySpawner::IsActiveEnemy(const AEnemyBase* Enemy)
{
	const UHealthComponent* Health = IsValid(Enemy) ? Enemy->GetHealth() : nullptr;
	return Health && !Health->IsDead() && !Enemy->IsActorBeingDestroyed();
}

int32 AEnemySpawner::GetActiveEnemyCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AEnemyBase>& Enemy : SpawnedEnemies)
	{
		Count += IsActiveEnemy(Enemy.Get()) ? 1 : 0;
	}

	return Count;
}

void AEnemySpawner::PurgeInactiveEnemies()
{
	RecentKills += SpawnedEnemies.RemoveAllSwap([](const TWeakObjectPtr<AEnemyBase>& Enemy)
	{
		return !IsActiveEnemy(Enemy.Get());
	});
}

bool AEnemySpawner::ResolveArena()
{
	if (bArenaOverridden)
	{
		return Arena.IsValid();
	}

	const ATileMapRenderer* Renderer = nullptr;
	for (TActorIterator<ATileMapRenderer> It(GetWorld()); It; ++It)
	{
		Renderer = *It;
		break;
	}

	// The ground slabs the trace needs only exist once the renderer has built the map.
	if (!Renderer || !Renderer->IsMapReady() || !FSpawnArena::FromRenderer(Renderer, Arena))
	{
		if (!bLoggedMapNotReady)
		{
			UE_LOG(LogTemp, Warning, TEXT("EnemySpawner: %s has no built map to spawn on yet."), *GetName());
			bLoggedMapNotReady = true;
		}

		return false;
	}

	bLoggedMapNotReady = false;
	return true;
}

bool AEnemySpawner::TryPlaceAt(const FVector2D& GroundPlanePosition, float CapsuleRadius, float CapsuleHalfHeight, const AActor* Centre, FVector& OutCapsuleCentre) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// The ground height here: the tile height on a flat level, the top of the hill on terrain (SCRUM-X2).
	const double ExpectedGroundZ = Arena.GetGroundZAt(FVector(GroundPlanePosition.X, GroundPlanePosition.Y, 0.0));
	const FVector Probe(GroundPlanePosition.X, GroundPlanePosition.Y, ExpectedGroundZ);
	const float CheckRadius = CapsuleRadius + ClearancePadding;

	// 1. Map data: the whole footprint must be on playable cells, which keeps spawns off the map edge.
	if (!Arena.IsFootprintPlayable(Probe, CheckRadius))
	{
		return false;
	}

	// 1b. Levels with gaps (SCRUM-X5): nothing spawns where it would have to cross a gap to reach the player.
	if (bRequireClearPathToPlayer && Centre && !Arena.IsSegmentPlayable(Probe, Centre->GetActorLocation()))
	{
		return false;
	}

	// 2. Ground: something solid at about the tile height, and level enough to stand on.
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GrantMoneyEnemySpawn), false);
	QueryParams.AddIgnoredActor(Centre);

	FHitResult GroundHit;
	const FVector TraceStart = Probe + FVector(0.0, 0.0, GroundTraceHalfHeight);
	const FVector TraceEnd = Probe - FVector(0.0, 0.0, GroundTraceHalfHeight);
	if (!World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, GroundTraceChannel, QueryParams)
		|| GroundHit.ImpactNormal.Z < MinGroundNormalZ
		|| FMath::Abs(GroundHit.ImpactPoint.Z - ExpectedGroundZ) > GroundHeightTolerance)
	{
		return false;
	}

	// 3. Clearance: a capsule a little wider than the enemy's must not overlap walls, props or other enemies.
	// A capsule is never shorter than its radius, so the padded one gets a matching half-height and is
	// raised to keep its bottom exactly where the enemy's bottom will be.
	const float CheckHalfHeight = FMath::Max(CapsuleHalfHeight, CheckRadius);
	const FVector CheckCentre(Probe.X, Probe.Y, GroundHit.ImpactPoint.Z + CheckHalfHeight + GroundClearance);
	if (World->OverlapBlockingTestByChannel(CheckCentre, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(CheckRadius, CheckHalfHeight), QueryParams))
	{
		return false;
	}

	OutCapsuleCentre = FVector(Probe.X, Probe.Y, GroundHit.ImpactPoint.Z + CapsuleHalfHeight + GroundClearance);
	return true;
}

bool AEnemySpawner::FindSpawnLocation(FVector& OutCapsuleCentre)
{
	return FindSpawnLocationForClass(EnemyClass, MinSpawnDistance, MaxSpawnDistance, OutCapsuleCentre);
}

bool AEnemySpawner::FindSpawnLocationForClass(TSubclassOf<AEnemyBase> InEnemyClass, float MinDistance, float MaxDistance, FVector& OutCapsuleCentre)
{
	const AActor* Centre = FindCentreActor();
	return Centre && FindSpawnLocationAround(InEnemyClass, Centre->GetActorLocation(), MinDistance, MaxDistance, OutCapsuleCentre);
}

bool AEnemySpawner::FindSpawnLocationAround(TSubclassOf<AEnemyBase> InEnemyClass, const FVector& CentreLocation, float MinDistance, float MaxDistance, FVector& OutCapsuleCentre)
{
	if (!InEnemyClass || !ResolveArena())
	{
		return false;
	}

	// The player is ignored by the placement queries wherever the search is centred.
	const AActor* Centre = FindCentreActor();
	if (!Centre)
	{
		return false;
	}

	float CapsuleRadius = 0.0f;
	float CapsuleHalfHeight = 0.0f;
	InEnemyClass->GetDefaultObject<AEnemyBase>()->GetCapsuleComponent()->GetScaledCapsuleSize(CapsuleRadius, CapsuleHalfHeight);

	const int32 Attempts = FMath::Max(1, MaxPlacementAttempts);

	for (int32 Attempt = 0; Attempt < Attempts; ++Attempt)
	{
		++PlacementAttemptCount;
		const FVector2D Offset = FEnemySpawnPlacement::SampleRingOffset(MinDistance, MaxDistance, RandomStream.FRand(), RandomStream.FRand());
		const FVector2D Position(CentreLocation.X + Offset.X, CentreLocation.Y + Offset.Y);

		if (TryPlaceAt(Position, CapsuleRadius, CapsuleHalfHeight, Centre, OutCapsuleCentre))
		{
			return true;
		}
	}

	return false;
}

bool AEnemySpawner::FindReappearLocation(TSubclassOf<AEnemyBase> InEnemyClass, FVector& OutCapsuleCentre)
{
	const AActor* Centre = FindCentreActor();
	const double Fast = FMath::Clamp((AverageSpeed - AheadMinSpeed) / FMath::Max(1.0, static_cast<double>(AheadFullSpeed) - AheadMinSpeed), 0.0, 1.0);
	if (Centre && InEnemyClass && AheadGapRemaining <= 0.0f && RandomStream.FRand() < ReappearAheadChance * Fast && ResolveArena())
	{
		float CapsuleRadius = 0.0f;
		float CapsuleHalfHeight = 0.0f;
		InEnemyClass->GetDefaultObject<AEnemyBase>()->GetCapsuleComponent()->GetScaledCapsuleSize(CapsuleRadius, CapsuleHalfHeight);

		const FVector Velocity = Centre->GetVelocity();
		const FVector Forward = Velocity.IsNearlyZero(1.0) ? Centre->GetActorForwardVector() : Velocity;
		const float Heading = static_cast<float>(FMath::Atan2(Forward.Y, Forward.X));
		const float HalfAngle = FMath::DegreesToRadians(ReappearAheadAngle);

		for (int32 Attempt = 0; Attempt < FMath::Max(1, MaxPlacementAttempts); ++Attempt)
		{
			++PlacementAttemptCount;
			const float Angle = Heading + RandomStream.FRandRange(-HalfAngle, HalfAngle);
			const FVector2D Offset = FEnemySpawnPlacement::SampleRingOffset(MaxSpawnDistance, MaxSpawnDistance + AheadExtraDistance, FMath::Frac(Angle / UE_TWO_PI), RandomStream.FRand());
			const FVector2D Position(Centre->GetActorLocation().X + Offset.X, Centre->GetActorLocation().Y + Offset.Y);
			if (TryPlaceAt(Position, CapsuleRadius, CapsuleHalfHeight, Centre, OutCapsuleCentre))
			{
				AheadGapRemaining = AheadGapSeconds;
				return true;
			}
		}
	}

	// Anywhere around the player, also when there is no room ahead (the edge of the map).
	return FindSpawnLocationForClass(InEnemyClass, MinSpawnDistance, MaxSpawnDistance, OutCapsuleCentre);
}

TSubclassOf<AEnemyBase> AEnemySpawner::PickSpawn(int32 FreeSlots, int32& OutPackCount)
{
	OutPackCount = FreeSlots > 0 ? 1 : 0;

	// No roster: the Module 3 behaviour, one EnemyClass at a time.
	if (Roster.IsEmpty())
	{
		return EnemyClass;
	}

	TArray<int32> AliveCounts;
	AliveCounts.Reserve(Roster.Num());
	for (const FEnemyRosterEntry& Entry : Roster)
	{
		const TSubclassOf<AEnemyBase> EntryClass = ResolveEntryClass(Entry);
		AliveCounts.Add(EntryClass ? GetActiveEnemyCountOfClass(EntryClass) : 0);
	}

	// In swarm mode every entry counts as unlocked.
	const float Elapsed = bSwarmMode ? TNumericLimits<float>::Max() : static_cast<float>(GetEffectiveElapsedSeconds());
	const int32 Index = FEnemyRoster::SelectIndex(Roster, Elapsed, AliveCounts, RandomStream.FRand());
	if (!Roster.IsValidIndex(Index))
	{
		return nullptr;
	}

	OutPackCount = FEnemyRoster::ComputePackCount(Roster[Index], AliveCounts[Index], FreeSlots);
	return ResolveEntryClass(Roster[Index]);
}

AEnemyBase* AEnemySpawner::SpawnEnemyInternal(TSubclassOf<AEnemyBase> InEnemyClass, float MinDistance, float MaxDistance, const FVector* PackCentre, bool bTrack)
{
	InEnemyClass = UEnemyTuningSettings::Resolve(InEnemyClass);
	UWorld* World = GetWorld();
	if (!World || !InEnemyClass)
	{
		return nullptr;
	}

	FVector CapsuleCentre;
	const bool bFound = PackCentre
		? FindSpawnLocationAround(InEnemyClass, *PackCentre, MinDistance, MaxDistance, CapsuleCentre)
		: FindSpawnLocationForClass(InEnemyClass, MinDistance, MaxDistance, CapsuleCentre);
	if (!bFound)
	{
		return nullptr;
	}

	// Face the player as it rises.
	const AActor* Centre = FindCentreActor();
	const FVector ToCentre = Centre ? Centre->GetActorLocation() - CapsuleCentre : FVector::ForwardVector;
	const FRotator Facing(0.0, ToCentre.Rotation().Yaw, 0.0);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyBase* Enemy = World->SpawnActor<AEnemyBase>(InEnemyClass, FTransform(Facing, CapsuleCentre), SpawnParams);
	if (!Enemy)
	{
		return nullptr;
	}

	if (bTrack)
	{
		SpawnedEnemies.Add(Enemy);
	}

	// The level's difficulty (SCRUM-X5). Every enemy this spawner makes passes through here.
	Enemy->ApplyDifficultyScaling(GetCurrentHealthMultiplier(), EnemyDamageMultiplier);

	Enemy->BeginEmergence();
	return Enemy;
}

AEnemyBase* AEnemySpawner::SpawnEnemyOfClass(TSubclassOf<AEnemyBase> InEnemyClass, float MinDistance, float MaxDistance)
{
	return SpawnEnemyInternal(InEnemyClass, MinDistance, MaxDistance, nullptr, false);
}

AEnemyBase* AEnemySpawner::TrySpawnEnemy()
{
	PurgeInactiveEnemies();
	const int32 FreeSlots = GetCurrentMaxActiveEnemies() - SpawnedEnemies.Num();
	if (FreeSlots <= 0)
	{
		return nullptr;
	}

	int32 PackCount = 0;
	const TSubclassOf<AEnemyBase> PickedClass = PickSpawn(FreeSlots, PackCount);
	return SpawnEnemyInternal(PickedClass, MinSpawnDistance, MaxSpawnDistance, nullptr, true);
}

FEnemySpawnBatchResult AEnemySpawner::SpawnBatch()
{
	FEnemySpawnBatchResult Result;
	const int32 Slots = GetCurrentBatchSize();
	Result.Requested = Slots;

	PurgeInactiveEnemies();

	const int32 Cap = GetCurrentMaxActiveEnemies();
	for (int32 Index = 0; Index < Slots; ++Index)
	{
		if (SpawnedEnemies.Num() >= Cap)
		{
			Result.SkippedByCap += Slots - Index;
			break;
		}

		// One slot is one roll of the roster. A pack entry brings its extra members along in the same slot;
		// they are added to Requested so the counts still add up.
		int32 PackCount = 0;
		const TSubclassOf<AEnemyBase> PickedClass = PickSpawn(Cap - SpawnedEnemies.Num(), PackCount);
		AEnemyBase* First = SpawnEnemyInternal(PickedClass, MinSpawnDistance, MaxSpawnDistance, nullptr, true);
		if (!First)
		{
			++Result.SkippedNoPosition;
			continue;
		}

		++Result.Spawned;

		const FVector PackCentre = First->GetActorLocation();
		for (int32 Member = 1; Member < PackCount; ++Member)
		{
			++Result.Requested;
			if (SpawnEnemyInternal(PickedClass, 0.0f, PackSpreadRadius, &PackCentre, true))
			{
				++Result.Spawned;
			}
			else
			{
				++Result.SkippedNoPosition;
			}
		}
	}

	UE_LOG(LogTemp, Log, TEXT("EnemySpawner: %s spawned %d of %d (no valid position: %d, cap: %d). Active %d / %d (difficulty %.0f%%)."),
		*GetName(), Result.Spawned, Result.Requested, Result.SkippedNoPosition, Result.SkippedByCap, GetActiveEnemyCount(), Cap, GetDifficultyAlpha() * 100.0f);

	return Result;
}
