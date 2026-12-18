// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RunController.generated.h"

class UHealthComponent;

UENUM(BlueprintType)
enum class EGrantMoneyRunState : uint8
{
	// Before the run begins: waiting for the map and player to be ready, then the short start delay.
	Starting,
	// Survival time counts and normal enemy spawning is on.
	Active,
	// The survival timer reached zero. Normal spawning stops (by default) and the boss fight starts here (ABossEncounter).
	BossPhase,
	// The boss was defeated and the run is over (the last level, or a single level).
	Won,
	// The player died, or the run was otherwise lost.
	Lost,
	// The boss was defeated on a level that has another one after it (SCRUM-X5): a portal has appeared
	// and must be charged while enemies swarm. The player can still die here.
	PortalPhase,
	// The player went through the portal. This level is finished and the next one is about to load.
	LevelComplete
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGrantMoneyRunStateChanged, EGrantMoneyRunState, OldState, EGrantMoneyRunState, NewState);

// Fires when the whole seconds left on the clock change (and once when the run becomes Active), at most once per second of game time.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGrantMoneyRunTimeChanged, float, ElapsedSeconds, float, RemainingSeconds);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGrantMoneyBossPhaseStarted);

/**
 * The one authoritative owner of a timed survival run: its state and its clock.
 *
 * States: Starting -> Active -> BossPhase -> Won, with Lost reachable from Active and BossPhase.
 * On a campaign level that is not the last (SCRUM-X5, see bBossDefeatOpensPortal) the boss's death does
 * not win: BossPhase -> PortalPhase -> LevelComplete, with Lost reachable from PortalPhase too.
 * No state is ever re-entered, so a listener hears each transition at most once per run.
 *
 *  - Starting: waits for StartRun (called by the game mode once the map and player are ready), then for
 *    StartDelaySeconds. Neither counts as survival time.
 *  - Active: elapsed survival time grows with game time. Remaining time is RunDurationSeconds minus
 *    elapsed, so changing the duration changes the clock at once. When nothing is left the run enters
 *    BossPhase exactly once; the clock then stays at zero.
 *  - BossPhase: waits for RequestWin or RequestLoss, called by ABossEncounter (boss death -> RequestWin) and
 *    the player's death handler (RequestLoss). RequestWin
 *    refuses if the player is already dead (see SetPlayerHealthComponent), so a win and a loss that both
 *    become true in the same tick always resolve to Lost: UHealthComponent marks itself dead synchronously,
 *    before its OnDeath delegate fires, so by the time anything evaluates RequestWin the death is already
 *    visible even if the player's own OnDeath handler (which calls RequestLoss) has not run yet that tick.
 *
 *  - PortalPhase: waits for RequestLevelComplete (the player entering the charged portal) or RequestLoss.
 *    The survival clock stays at zero. Normal spawning is off; the portal turns the spawner's swarm mode on.
 *  - Won, Lost and LevelComplete are final.
 *
 * The clock moves only when the actor ticks, so pausing the game (UGameplayStatics::SetGamePaused) and time
 * dilation affect it the way they affect everything else in the game.
 *
 * A level can contain one of these (or a Blueprint child) to set its own duration; otherwise the
 * game mode spawns one with the defaults below. HUD, the enemy spawner (its difficulty ramp follows
 * GetElapsedSeconds) and boss code listen to the events or read the getters. The run keeps no score of its
 * own: the HUD derives it from the player's XP and GetElapsedSeconds (FRunHudFormat::ComputeScore).
 */
UCLASS()
class GRANTMONEY_API ARunController : public AActor
{
	GENERATED_BODY()

public:
	ARunController();

	virtual void Tick(float DeltaSeconds) override;

	// Length of the survival phase. Initially 3 minutes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Run", meta = (ClampMin = "1.0", Units = "s"))
	float RunDurationSeconds = 180.0f;

	// Pause between StartRun and the run becoming Active, so the Starting state is visible. 0 = none.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Run", meta = (ClampMin = "0.0", Units = "s"))
	float StartDelaySeconds = 1.0f;

	// Tells the run that the map and player are ready. The run becomes Active after StartDelaySeconds.
	// Ignored after the first call.
	UFUNCTION(BlueprintCallable, Category = "Run")
	void StartRun();

	// BossPhase -> Won. Returns false (and changes nothing) in any other state, or if the player (see
	// SetPlayerHealthComponent) is already dead: survival is required to win, not only defeating the boss.
	UFUNCTION(BlueprintCallable, Category = "Run")
	bool RequestWin();

	// Active, BossPhase or PortalPhase -> Lost. Returns false (and changes nothing) in any other state.
	UFUNCTION(BlueprintCallable, Category = "Run")
	bool RequestLoss();

	// What the boss's death asks for: RequestPortalPhase when bBossDefeatOpensPortal is set, otherwise
	// RequestWin. ABossEncounter calls this, so it never needs to know which kind of level it is on.
	UFUNCTION(BlueprintCallable, Category = "Run")
	bool RequestBossDefeated();

	// BossPhase -> PortalPhase. Refused in any other state, and if the player is already dead (the same
	// tie-break as RequestWin: a dead player cannot move the run forward).
	UFUNCTION(BlueprintCallable, Category = "Run")
	bool RequestPortalPhase();

	// PortalPhase -> LevelComplete. Refused in any other state, and if the player is already dead.
	UFUNCTION(BlueprintCallable, Category = "Run")
	bool RequestLevelComplete();

	// True for Won, Lost and LevelComplete: nothing follows them.
	static bool IsFinalState(EGrantMoneyRunState InState);

	// Off (the default, and Module 3's behaviour): the boss's death wins the run. On: it opens the portal
	// phase instead. The GameMode turns it on for every campaign level except the last.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Run")
	bool bBossDefeatOpensPortal = false;

	// Tells the run who the player is, so RequestWin can refuse victory if they have already died.
	// Pass null to clear it (RequestWin then never refuses for this reason).
	void SetPlayerHealthComponent(UHealthComponent* InPlayerHealth);

	// Finds the one ARunController in World, or null if there is none. Used by anything that needs the
	// run but does not own a reference to it (the player's death handler, the spawner, the HUD).
	static ARunController* Find(const UWorld* World);

	// Moves the run forward by game time. Tick calls this unless the game is paused; tests and tools can call it directly.
	void AdvanceRun(float DeltaSeconds);

	UFUNCTION(BlueprintPure, Category = "Run")
	EGrantMoneyRunState GetState() const { return State; }

	// True once StartRun has been called.
	UFUNCTION(BlueprintPure, Category = "Run")
	bool HasStarted() const { return bStartRequested; }

	// Survival time so far. Frozen outside the Active state.
	UFUNCTION(BlueprintPure, Category = "Run")
	float GetElapsedSeconds() const { return ElapsedSeconds; }

	// RunDurationSeconds minus elapsed, never below 0.
	UFUNCTION(BlueprintPure, Category = "Run")
	float GetRemainingSeconds() const;

	// True when normal spawning should run: in the Active state, and in BossPhase only if
	// bAllowNormalSpawnsInBossPhase is set.
	UFUNCTION(BlueprintPure, Category = "Run")
	bool IsNormalSpawningAllowed() const
	{
		return State == EGrantMoneyRunState::Active || (State == EGrantMoneyRunState::BossPhase && bAllowNormalSpawnsInBossPhase);
	}

	// Initial boss policy: normal slimes already alive stay alive, but no new ones spawn once the boss
	// fight starts. Turn on to keep the normal spawner running during the fight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Run")
	bool bAllowNormalSpawnsInBossPhase = false;

	// Fires on every state change, with the old and new state.
	UPROPERTY(BlueprintAssignable, Category = "Run")
	FOnGrantMoneyRunStateChanged OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Run")
	FOnGrantMoneyRunTimeChanged OnTimeChanged;

	// Fires once, when the survival timer runs out, right after OnStateChanged. For the boss to hook into.
	UPROPERTY(BlueprintAssignable, Category = "Run")
	FOnGrantMoneyBossPhaseStarted OnBossPhaseStarted;

	// "Starting", "Active", "Boss Phase", "Won", "Lost", "Portal" or "Level Complete".
	static FString GetStateLabel(EGrantMoneyRunState InState);

	// Seconds as M:SS, rounding up so a clock reads 0:01 until it really is zero.
	static FString FormatClock(float Seconds);

private:
	// Applies a legal transition and broadcasts it. Returns false if NewState cannot follow the current state.
	bool TryTransition(EGrantMoneyRunState NewState);

	// True if the player given to SetPlayerHealthComponent is dead.
	bool IsPlayerDead() const;

	void BroadcastTimeIfChanged();

	EGrantMoneyRunState State = EGrantMoneyRunState::Starting;
	bool bStartRequested = false;
	float StartDelayElapsed = 0.0f;
	float ElapsedSeconds = 0.0f;

	// Whole seconds last reported by OnTimeChanged; -1 until the first report.
	int32 LastReportedWholeSeconds = -1;

	// Set by SetPlayerHealthComponent. Weak: the player could in principle be destroyed without clearing it.
	TWeakObjectPtr<UHealthComponent> PlayerHealthComponent;
};
