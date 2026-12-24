// Fill out your copyright notice in the Description page of Project Settings.

#include "RunController.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HealthComponent.h"

ARunController::ARunController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetCanBeDamaged(false);

	// A root so the controller can be placed in a level.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARunController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Normally a paused world does not tick actors at all; this keeps the rule even if something ticks us anyway.
	const UWorld* World = GetWorld();
	if (!World || World->IsPaused())
	{
		return;
	}

	AdvanceRun(DeltaSeconds);
}

void ARunController::StartRun()
{
	if (bStartRequested)
	{
		return;
	}

	bStartRequested = true;
	UE_LOG(LogTemp, Log, TEXT("RunController: run starting (duration %.0f s, start delay %.1f s)."), RunDurationSeconds, StartDelaySeconds);

	// With no delay the run is Active immediately instead of one tick later.
	AdvanceRun(0.0f);
}

void ARunController::AdvanceRun(float DeltaSeconds)
{
	const float Delta = FMath::Max(0.0f, DeltaSeconds);

	switch (State)
	{
	case EGrantMoneyRunState::Starting:
		if (!bStartRequested)
		{
			return;
		}

		StartDelayElapsed += Delta;
		if (StartDelayElapsed >= StartDelaySeconds)
		{
			TryTransition(EGrantMoneyRunState::Active);
			BroadcastTimeIfChanged();
		}
		return;

	case EGrantMoneyRunState::Active:
		ElapsedSeconds = FMath::Min(ElapsedSeconds + Delta, RunDurationSeconds);
		BroadcastTimeIfChanged();

		if (GetRemainingSeconds() <= 0.0f && TryTransition(EGrantMoneyRunState::BossPhase))
		{
			OnBossPhaseStarted.Broadcast();
		}
		return;

	default:
		// BossPhase, PortalPhase and the final states: the survival clock no longer moves.
		return;
	}
}

void ARunController::SetPlayerHealthComponent(UHealthComponent* InPlayerHealth)
{
	PlayerHealthComponent = InPlayerHealth;
}

bool ARunController::RequestWin()
{
	// A dead player cannot claim victory. Checking the live fact (IsDead) rather than racing two event
	// handlers is what makes a same-tick win/loss deterministic regardless of call order: HealthComponent
	// marks itself dead before OnDeath broadcasts, so this is already true if the player's own death this
	// tick has been processed at all, even if RequestLoss for it has not been called yet.
	if (IsPlayerDead())
	{
		return false;
	}

	return TryTransition(EGrantMoneyRunState::Won);
}

bool ARunController::IsPlayerDead() const
{
	const UHealthComponent* PlayerHealth = PlayerHealthComponent.Get();
	return PlayerHealth && PlayerHealth->IsDead();
}

bool ARunController::RequestBossDefeated()
{
	return bBossDefeatOpensPortal ? RequestPortalPhase() : RequestWin();
}

bool ARunController::RequestPortalPhase()
{
	// The same rule as a win: a boss kill and a player death in one tick resolve to Lost.
	return !IsPlayerDead() && TryTransition(EGrantMoneyRunState::PortalPhase);
}

bool ARunController::RequestLevelComplete()
{
	return !IsPlayerDead() && TryTransition(EGrantMoneyRunState::LevelComplete);
}

bool ARunController::IsFinalState(EGrantMoneyRunState InState)
{
	return InState == EGrantMoneyRunState::Won || InState == EGrantMoneyRunState::Lost || InState == EGrantMoneyRunState::LevelComplete;
}

bool ARunController::RequestLoss()
{
	return TryTransition(EGrantMoneyRunState::Lost);
}

ARunController* ARunController::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ARunController> It(World); It; ++It)
	{
		return *It;
	}

	return nullptr;
}

float ARunController::GetRemainingSeconds() const
{
	return FMath::Max(0.0f, RunDurationSeconds - ElapsedSeconds);
}

bool ARunController::TryTransition(EGrantMoneyRunState NewState)
{
	bool bAllowed = false;
	switch (State)
	{
	case EGrantMoneyRunState::Starting:
		bAllowed = NewState == EGrantMoneyRunState::Active;
		break;
	case EGrantMoneyRunState::Active:
		bAllowed = NewState == EGrantMoneyRunState::BossPhase || NewState == EGrantMoneyRunState::Lost;
		break;
	case EGrantMoneyRunState::BossPhase:
		bAllowed = NewState == EGrantMoneyRunState::Won || NewState == EGrantMoneyRunState::Lost || NewState == EGrantMoneyRunState::PortalPhase;
		break;
	case EGrantMoneyRunState::PortalPhase:
		bAllowed = NewState == EGrantMoneyRunState::LevelComplete || NewState == EGrantMoneyRunState::Lost;
		break;
	default:
		// Won, Lost and LevelComplete are final.
		break;
	}

	if (!bAllowed)
	{
		return false;
	}

	const EGrantMoneyRunState OldState = State;
	State = NewState;
	UE_LOG(LogTemp, Log, TEXT("RunController: %s -> %s (elapsed %.1f s)."),
		*GetStateLabel(OldState), *GetStateLabel(NewState), ElapsedSeconds);

	OnStateChanged.Broadcast(OldState, NewState);
	return true;
}

void ARunController::BroadcastTimeIfChanged()
{
	const int32 WholeSeconds = FMath::CeilToInt32(GetRemainingSeconds());
	if (WholeSeconds == LastReportedWholeSeconds)
	{
		return;
	}

	LastReportedWholeSeconds = WholeSeconds;
	OnTimeChanged.Broadcast(ElapsedSeconds, GetRemainingSeconds());
}

FString ARunController::GetStateLabel(EGrantMoneyRunState InState)
{
	switch (InState)
	{
	case EGrantMoneyRunState::Starting:  return TEXT("Starting");
	case EGrantMoneyRunState::Active:    return TEXT("Active");
	case EGrantMoneyRunState::BossPhase: return TEXT("Boss Phase");
	case EGrantMoneyRunState::Won:       return TEXT("Won");
	case EGrantMoneyRunState::Lost:      return TEXT("Lost");
	case EGrantMoneyRunState::PortalPhase:   return TEXT("Portal");
	case EGrantMoneyRunState::LevelComplete: return TEXT("Level Complete");
	}

	return TEXT("Unknown");
}

FString ARunController::FormatClock(float Seconds)
{
	const int32 Whole = FMath::Max(0, FMath::CeilToInt32(Seconds));
	return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
}
