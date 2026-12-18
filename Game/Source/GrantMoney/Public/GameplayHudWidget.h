// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GrantMoneyStatTypes.h"
#include "RunController.h"
#include "Types/SlateEnums.h"
#include "GameplayHudWidget.generated.h"
class ABossEncounter;
class APortal;
class AEnemySpawner;
class AGrantMoneyPlayerCharacter;
class UBorder;
class UCanvasPanel;
class UProgressBar;
class UTemporaryEffect;
class UTemporaryEffectComponent;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UHealthComponent;

/**
 * The gameplay HUD: one readable overlay that replaces the old canvas-drawn placeholder (ARunHUD owns it).
 * It is built entirely in C++ from basic panels, bars and text, so it needs no Blueprint asset.
 *
 * Shows, from the existing gameplay classes:
 *  - top left: level, player health bar (current / max), XP progress bar, the dash bar (full = ready,
 *    filling while it recharges; SCRUM-X1), then the active totem/reward
 *    buffs (UTemporaryEffectComponent) — with a remaining time for a timed one, or just its name in gold
 *    for a permanent one — and the upgrades taken so far with their
 *    stacks;
 *  - top centre: the survival clock, the run phase (with "(paused)"), the enemy count, and a brief toast
 *    naming the stat a newly gained buff changed;
 *  - top right: the score (see FRunHudFormat::ComputeScore: XP earned and time survived);
 *  - during the boss fight: the "Boss Arrived" message, any spawn problem and a boss health bar at the bottom.
 *
 * Values are pushed by events and read once when binding, never recomputed every frame:
 * UHealthComponent::OnHealthChanged and UStatsComponent::OnStatChanged (max health, XP), ULevelComponent::OnLevelUp,
 * UUpgradeComponent::OnUpgradeChosen and UTemporaryEffectComponent::OnEffectApplied / OnEffectEnded (also the
 * source of the toast) and ARunController::OnTimeChanged / OnStateChanged. Only what has no event is read in
 * the tick: a buff's counting-down time, the toast's visible time, the pause flag, the boss (it appears and
 * disappears on its own schedule) and the enemy count.
 *
 * UTemporaryEffectComponent is never added ahead of time by the player (see its own header): binding calls
 * UTemporaryEffectComponent::FindOrAdd on the player, the same on-demand call ARewardTotem::Activate makes,
 * so the HUD always has something to listen to without changing the player character.
 *
 * Binding follows the sources, not the other way round: the tick notices a new or missing player pawn (death,
 * respawn, possession change) or run controller and rebinds, removing every old subscription first, so a replaced
 * player leaves no stale listener and one widget never listens twice. The widget ignores the mouse
 * entirely (hit-test invisible), so it can never take focus or clicks from the pause, level-up or result screens.
 */
UCLASS()
class GRANTMONEY_API UGameplayHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Starts listening to Run (and unsubscribes from the previous one). Null just clears. Refreshes the
	// clock, phase and score at once. Safe to call repeatedly.
	void BindRun(ARunController* InRun);

	// Starts listening to Player's components (and unsubscribes from the previous player). Null just clears.
	// Refreshes health, XP, score, buffs and upgrades at once. Safe to call repeatedly.
	void BindPlayer(AGrantMoneyPlayerCharacter* InPlayer);

	// Shows this portal's charge and direction while the run is in its portal phase (SCRUM-X5). The tick
	// finds the level's portal by itself; this is for tests and custom setups. Null just clears.
	void BindPortal(APortal* InPortal);

	ARunController* GetBoundRun() const { return Run.Get(); }
	AGrantMoneyPlayerCharacter* GetBoundPlayer() const { return Player.Get(); }

	// What each readout currently says; the layout is checked by eye, these let tests check the values.
	FString GetHealthText() const;
	FString GetXpText() const;
	FString GetLevelText() const;
	FString GetTimerText() const;
	FString GetPhaseText() const;
	FString GetScoreText() const;
	float GetHealthPercent() const;
	float GetXpPercent() const;
	FString GetDashText() const;
	float GetDashPercent() const;
	int32 GetVisibleBuffRowCount() const { return VisibleBuffRows; }
	int32 GetVisibleUpgradeRowCount() const { return VisibleUpgradeRows; }
	FString GetBuffRowText(int32 Index) const;
	FString GetUpgradeRowText(int32 Index) const;

	// The toast's current text (empty when not showing) and whether it is currently visible.
	FString GetToastText() const;
	bool IsToastVisible() const;

	// Shows Text on the toast line for Seconds (SCRUM-X5: the level's name when it starts, the portal
	// opening, a level twist). A buff toast or a later message simply replaces it.
	void ShowMessageToast(const FString& Text, float Seconds = 3.0f);

	// ShowMessageToast on the first local player's HUD. Does nothing if there is no HUD (a test world).
	static void ShowMessage(const UObject* WorldContextObject, const FString& Text, float Seconds = 3.0f);

	// The level line ("Level 2/3: Desert"), empty when it is hidden.
	FString GetLevelLineText() const;

	// The portal readout (SCRUM-X5): its text, its bar and whether it is showing.
	FString GetPortalText() const;
	float GetPortalPercent() const;
	bool IsPortalPanelVisible() const;

	// Refreshes everything from the bound sources.
	void RefreshAll();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	// Creates the widget tree once. Called from every entry point so it exists however the widget was made.
	void EnsureLayout();

	UTextBlock* MakeText(int32 Size, const FLinearColor& Color, bool bBold, ETextJustify::Type Justification);
	UBorder* MakePanel(UWidget* Content);

	// Builds a progress bar with its label centred on top, returns the wrapper to place in a box.
	UWidget* MakeBar(float Width, float Height, const FLinearColor& Fill, TObjectPtr<UProgressBar>& OutBar, TObjectPtr<UTextBlock>& OutLabel, int32 LabelSize);

	void UnbindRun();
	void UnbindPlayer();

	// Finds a new player pawn or run controller when the bound one is gone or replaced.
	void ResolveSources(float DeltaTime);

	void RefreshHealth();
	void RefreshXp();
	// The dash has no event for its cooldown counting down, so this runs every tick.
	void RefreshDash();
	void RefreshScore();
	void RefreshClock();
	void RefreshPhase();
	void RefreshBuffs();
	void RefreshUpgrades();
	void RefreshBoss();
	// The level line comes from the campaign (UGrantMoneyCampaign), which has no event; it is read when the
	// run is bound and whenever its state changes.
	void RefreshLevelLine();
	// The portal has no events for its charge or the player's distance, so this runs every tick.
	void RefreshPortal();
	void RefreshEnemyCount();
	void RefreshToast(float DeltaTime);

	// Builds and shows the toast naming what Effect changed (a stat and its magnitude for a
	// UStatModifierEffect, otherwise just its display name), then starts its visible-time countdown.
	void ShowToast(const UTemporaryEffect* Effect);

	// Shows exactly Count rows in Box (adding rows as needed, collapsing the rest).
	void EnsureRows(UVerticalBox* Box, TArray<TObjectPtr<UTextBlock>>& Rows, int32 Count);

	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* HealthComponent, float NewHealth, float Delta);

	UFUNCTION()
	void HandleStatChanged(EGrantMoneyStat Stat, float OldValue, float NewValue);

	UFUNCTION()
	void HandleLevelUp(int32 NewLevel, int32 PreviousLevel);

	UFUNCTION()
	void HandleUpgradeChosen();

	UFUNCTION()
	void HandleEffectApplied(UTemporaryEffect* Effect);

	UFUNCTION()
	void HandleEffectEnded(UTemporaryEffect* Effect);

	UFUNCTION()
	void HandleRunTimeChanged(float ElapsedSeconds, float RemainingSeconds);

	UFUNCTION()
	void HandleRunStateChanged(EGrantMoneyRunState OldState, EGrantMoneyRunState NewState);

	void SetTextIfChanged(UTextBlock* Text, const FString& Value) const;

	bool bLayoutBuilt = false;
	bool bWasPaused = false;

	// Real seconds until the tick looks again for a run, boss encounter or spawner that does not exist yet.
	float SourceSearchCooldown = 0.0f;

	// How long the toast stays up after a buff is gained.
	static constexpr float ToastVisibleSeconds = 3.0f;

	// Counts down from ToastVisibleSeconds while the toast is showing; <= 0 means hidden.
	float ToastRemainingSeconds = 0.0f;

	TWeakObjectPtr<ARunController> Run;
	TWeakObjectPtr<AGrantMoneyPlayerCharacter> Player;
	TWeakObjectPtr<ABossEncounter> Encounter;
	TWeakObjectPtr<AEnemySpawner> Spawner;
	TWeakObjectPtr<APortal> Portal;

	int32 VisibleBuffRows = 0;
	int32 VisibleUpgradeRows = 0;

	// Widgets (owned by the widget tree; held here only to update them).
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LevelText;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HealthLabel;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> XpBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> XpLabel;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> DashBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DashLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LevelLineText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TimerText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PhaseText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EnemyCountText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ScoreText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ToastText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> BuffPanel;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> BuffBox;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> BuffRows;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> UpgradePanel;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> UpgradeBox;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> UpgradeRows;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> BossPanel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossNameText;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> BossBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossLabel;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> PortalPanel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PortalText;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> PortalBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PortalLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossMessageText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossDiagnosticText;
};
