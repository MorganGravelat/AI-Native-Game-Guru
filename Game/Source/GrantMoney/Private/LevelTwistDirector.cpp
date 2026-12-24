// Fill out your copyright notice in the Description page of Project Settings.

#include "LevelTwistDirector.h"

#include "Components/SceneComponent.h"
#include "EnemySpawner.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FlyerEnemy.h"
#include "GameplayHudWidget.h"
#include "GroundTelegraphAttack.h"
#include "Kismet/GameplayStatics.h"
#include "RunController.h"
#include "TileMapRenderer.h"

namespace
{
	bool GLevelTwistsEnabled = true;
}

bool FLevelTwistTimer::Advance(float DeltaSeconds)
{
	ElapsedSeconds += FMath::Max(0.0f, DeltaSeconds);
	if (ElapsedSeconds < NextAtSeconds())
	{
		return false;
	}

	++FiredCount;

	// A very long step still fires once: the next one is a full interval after this one at the earliest.
	ElapsedSeconds = FMath::Min(ElapsedSeconds, NextAtSeconds() - FMath::Max(IntervalSeconds, 0.01f));
	return true;
}

float FLevelTwistTimer::NextAtSeconds() const
{
	return FMath::Max(0.0f, FirstDelaySeconds) + FiredCount * FMath::Max(IntervalSeconds, 0.01f);
}

void FLevelTwistTimer::Reset()
{
	ElapsedSeconds = 0.0f;
	FiredCount = 0;
}

ALevelTwistDirector::ALevelTwistDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	EruptionClass = AGroundTelegraphAttack::StaticClass();
	RandomStream.GenerateNewSeed();
}

void ALevelTwistDirector::Configure(const FLevelTwistSettings& InSettings, float InDamageMultiplier)
{
	Settings = InSettings;
	DamageMultiplier = FMath::Max(0.0f, InDamageMultiplier);
	Timer.FirstDelaySeconds = Settings.FirstDelaySeconds;
	Timer.IntervalSeconds = Settings.IntervalSeconds;
	Timer.Reset();
}

void ALevelTwistDirector::SetSpawner(AEnemySpawner* InSpawner) { SpawnerOverride = InSpawner; }
void ALevelTwistDirector::SetRunController(ARunController* InRunController) { RunController = InRunController; }
void ALevelTwistDirector::SetTargetOverride(AActor* InTarget) { TargetOverride = InTarget; }
void ALevelTwistDirector::SetRandomSeed(int32 Seed) { RandomStream.Initialize(Seed); }

void ALevelTwistDirector::SetArenaOverride(const FSpawnArena& InArena)
{
	ArenaOverride = InArena;
	bArenaOverridden = true;
}

void ALevelTwistDirector::SetTwistsGloballyEnabled(bool bEnabled)
{
	GLevelTwistsEnabled = bEnabled;
}

bool ALevelTwistDirector::AreTwistsGloballyEnabled()
{
	return GLevelTwistsEnabled;
}

ALevelTwistDirector* ALevelTwistDirector::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ALevelTwistDirector> It(World); It; ++It)
		{
			return *It;
		}
	}

	return nullptr;
}

void ALevelTwistDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (!World || World->IsPaused())
	{
		return;
	}

	AdvanceTwist(DeltaSeconds);
}

bool ALevelTwistDirector::IsTwistAllowed() const
{
	if (!bTwistEnabled || !GLevelTwistsEnabled || Settings.Type == EGrantMoneyLevelTwist::None)
	{
		return false;
	}

	if (!bRequireRun)
	{
		return true;
	}

	if (!RunController.IsValid())
	{
		RunController = ARunController::Find(GetWorld());
	}

	const ARunController* Run = RunController.Get();
	if (!Run)
	{
		return false;
	}

	const EGrantMoneyRunState State = Run->GetState();
	return State == EGrantMoneyRunState::Active || State == EGrantMoneyRunState::BossPhase || State == EGrantMoneyRunState::PortalPhase;
}

void ALevelTwistDirector::AdvanceTwist(float DeltaSeconds)
{
	if (!IsTwistAllowed())
	{
		return;
	}

	Timer.FirstDelaySeconds = Settings.FirstDelaySeconds;
	Timer.IntervalSeconds = Settings.IntervalSeconds;
	if (Timer.Advance(DeltaSeconds))
	{
		TriggerNow();
	}
}

int32 ALevelTwistDirector::TriggerNow()
{
	int32 Made = 0;
	switch (Settings.Type)
	{
	case EGrantMoneyLevelTwist::FlyerSwarm:
		Made = TriggerFlyerSwarm();
		break;
	case EGrantMoneyLevelTwist::FireEruptions:
		Made = TriggerFireEruptions();
		break;
	default:
		return 0;
	}

	++TriggerCount;

	if (Made > 0 && !Settings.Announcement.IsEmpty())
	{
		UGameplayHudWidget::ShowMessage(this, Settings.Announcement.ToString());
	}

	UE_LOG(LogTemp, Log, TEXT("LevelTwistDirector: twist %d made %d."), TriggerCount, Made);
	return Made;
}

AActor* ALevelTwistDirector::ResolveTarget() const
{
	if (AActor* Override = TargetOverride.Get())
	{
		return Override;
	}

	return UGameplayStatics::GetPlayerPawn(this, 0);
}

AEnemySpawner* ALevelTwistDirector::ResolveSpawner() const
{
	if (AEnemySpawner* Override = SpawnerOverride.Get())
	{
		return Override;
	}

	for (TActorIterator<AEnemySpawner> It(GetWorld()); It; ++It)
	{
		return *It;
	}

	return nullptr;
}

bool ALevelTwistDirector::ResolveArena(FSpawnArena& OutArena) const
{
	if (bArenaOverridden)
	{
		OutArena = ArenaOverride;
		return OutArena.IsValid();
	}

	const ATileMapRenderer* Renderer = ATileMapRenderer::Find(GetWorld());
	return Renderer && Renderer->IsMapReady() && FSpawnArena::FromRenderer(Renderer, OutArena);
}

int32 ALevelTwistDirector::TriggerFlyerSwarm()
{
	AEnemySpawner* Spawner = ResolveSpawner();
	if (!Spawner)
	{
		return 0;
	}

	// Each Flyer gets its own validated spot in the spawner's usual ring, so the swarm closes in from all sides.
	int32 Spawned = 0;
	for (int32 Index = 0; Index < FMath::Max(1, Settings.Count); ++Index)
	{
		Spawned += Spawner->SpawnEnemyOfClass(AFlyerEnemy::StaticClass(), Spawner->MinSpawnDistance, Spawner->MaxSpawnDistance) ? 1 : 0;
	}

	return Spawned;
}

void ALevelTwistDirector::ComputeEruptionPoints(const FVector& TargetLocation, const FVector& TargetVelocity, float LeadSeconds, int32 Count, float ScatterRadius, float StartAngleRadians, TArray<FVector>& OutPoints)
{
	OutPoints.Reset();
	if (Count <= 0)
	{
		return;
	}

	// The first circle is aimed where the target will be, so standing still and running straight are both punished.
	const FVector FlatVelocity(TargetVelocity.X, TargetVelocity.Y, 0.0);
	OutPoints.Add(TargetLocation + FlatVelocity * FMath::Max(0.0f, LeadSeconds));

	const float Scatter = FMath::Max(0.0f, ScatterRadius);
	for (int32 Index = 1; Index < Count; ++Index)
	{
		const float Angle = StartAngleRadians + UE_TWO_PI * (Index - 1) / FMath::Max(1, Count - 1);

		// Alternate near and far so the circles do not form one ring.
		const float Distance = Scatter * (Index % 2 == 1 ? 1.0f : 0.5f);
		OutPoints.Add(TargetLocation + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Distance);
	}
}

int32 ALevelTwistDirector::TriggerFireEruptions()
{
	LastEruptions.Reset();

	UWorld* World = GetWorld();
	const AActor* Target = ResolveTarget();
	FSpawnArena Arena;
	if (!World || !Target || !EruptionClass || !ResolveArena(Arena))
	{
		return 0;
	}

	TArray<FVector> Points;
	ComputeEruptionPoints(Target->GetActorLocation(), Target->GetVelocity(), Settings.FuseSeconds * 0.8f, FMath::Max(1, Settings.Count), Settings.ScatterRadius,
		RandomStream.FRandRange(0.0f, UE_TWO_PI), Points);

	int32 Started = 0;
	for (const FVector& Point : Points)
	{
		// Only on the map: a circle over a gap or past the wall would warn about nothing.
		if (!Arena.IsLocationPlayable(Point))
		{
			continue;
		}

		const FVector GroundPoint(Point.X, Point.Y, Arena.GetGroundZAt(Point));

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AGroundTelegraphAttack* Eruption = World->SpawnActor<AGroundTelegraphAttack>(EruptionClass, FTransform(GroundPoint), SpawnParams);
		if (!Eruption)
		{
			continue;
		}

		Eruption->Radius = Settings.Radius;
		Eruption->FuseSeconds = Settings.FuseSeconds;
		Eruption->Damage = Settings.Damage * DamageMultiplier;

		// Lava colours, so it reads as the level's hazard and not as a Spitter's shot.
		Eruption->RingColor = FLinearColor(0.35f, 0.08f, 0.0f);
		Eruption->FillColor = FLinearColor(1.0f, 0.30f, 0.02f);
		Eruption->ImpactColor = FLinearColor(1.0f, 0.9f, 0.3f);
		Eruption->Begin(GroundPoint);

		LastEruptions.Add(Eruption);
		++Started;
	}

	return Started;
}
