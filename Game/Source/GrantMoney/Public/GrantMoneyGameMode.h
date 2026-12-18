// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "RunController.h"
#include "GrantMoneyGameMode.generated.h"

class AMapCameraPawn;
class ASkyLightingActor;
class AEnemySpawner;
class ARewardTotemSpawner;
class ABossEncounter;
class ARunController;
class ALevelTwistDirector;
class APortal;
class UGrantMoneyCampaign;
class USoundBase;
struct FGrantMoneyLevelDefinition;

/**
 * Spawns the player character on a safe cell of the level's generated map and
 * has the player possess it. The PlayerStart is only a fallback.
 * The Module 1 camera is spawned as a separate, unpossessed actor, kept as the
 * player's view target, and set to follow the character.
 *
 * It also sets up the timed run: one ARunController and, unless the level has its own, a default
 * AEnemySpawner. The run is started once the map has been built and the player pawn exists.
 * A RunController or EnemySpawner placed in the level is used instead of a default one, so a level
 * can set its own duration, enemy type and spawn numbers. The same goes for the reward totems (SCRUM-39):
 * a default ARewardTotemSpawner scatters them over the map unless the level has its own spawner.
 *
 * Levels and the portal (SCRUM-X5): the run can span several levels (UGrantMoneyCampaign). InitGame builds
 * the campaign's current level; PrepareRun applies the level definition's gameplay values to the run,
 * the spawner and the boss (ApplyLevelDefinition) and starts the level's twist; the carried player
 * progress is put back just before the run starts. When the boss dies on a level that has another after
 * it the run enters PortalPhase: this class spawns the APortal, and when the player goes through it,
 * locks them, fades out, saves their progress and loads the next level.
 *
 * On a loss (the player's HealthComponent reaching zero, see AGrantMoneyPlayerCharacter), it pauses the
 * game and shows the local player's Game Over screen with survival time and XP (SCRUM-44); on a win (the
 * boss dying, see ABossEncounter) it shows the same screen as Victory. A boss encounter is created
 * (or a level's own used) and bound to the run, like the spawner. Restart and
 * Quit are owned entirely by that screen (UGameOverWidget); this class only reacts to the state change.
 */
UCLASS()
class GRANTMONEY_API AGrantMoneyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGrantMoneyGameMode();

	// Always returns PlayerCharacterClass, even if the Blueprint still saves an older DefaultPawnClass.
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	// Applies the selected level (UGrantMoneyLevelSelection) to the level's map actors. Runs before any
	// actor begins play and before the player is spawned, so the map is built as the selected level.
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	// Adds the skybox and global lighting to levels that do not have one.
	virtual void BeginPlay() override;

	// Spawns on the generated map's safe start. Falls back to StartSpot (the PlayerStart) with an error log.
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	// The run's clock and state, or null before the first player has joined.
	ARunController* GetRunController() const { return RunController; }

	// Applies a level definition's gameplay values (SCRUM-X5) to this level's run controller, every
	// enemy spawner and the boss encounter, and starts its twist. Values left at their "leave it alone"
	// defaults change nothing. PrepareRun calls it with the campaign's current level; public for tests.
	void ApplyLevelDefinition(const FGrantMoneyLevelDefinition& Definition);

	// Puts the level's portal in the world, on level ground a moderate walk from the player, and listens
	// for the player going through it. Returns the existing portal if there already is one. Called when
	// the run enters PortalPhase (and by GrantMoney.SpawnPortal). Null if it could not be spawned.
	APortal* SpawnPortal();

	// The level's portal, or null.
	APortal* GetPortal() const { return Portal; }

	// Leaves this level for the next one right now, carrying the player's progress: what going through
	// the portal ends with, and what GrantMoney.NextLevel calls. False (and nothing happens) on the final
	// level or in single-level mode.
	bool TravelToNextLevel();

	// The level's twist director, or null if this level has no twist.
	ALevelTwistDirector* GetTwistDirector() const { return TwistDirector; }

protected:
	// Finds the level's TileMapRenderer and returns the first safe cell where PawnClass fits without blocking overlaps.
	// Logs the reason and returns false on failure.
	bool FindSafeSpawnLocation(UClass* PawnClass, FVector& OutLocation) const;

	// Makes sure the level has a run controller and a spawner, then starts the run as soon as it is ready.
	void PrepareRun();

	// True when the level's map has been built and the player has a pawn. OutReason says what is missing.
	bool IsRunReady(FString& OutReason) const;

	// Polls IsRunReady and starts the run once.
	void CheckRunReady();

	// Bound to RunController->OnStateChanged. On Lost, pauses the game and shows the Game Over screen
	// with the player's survival time and XP (SCRUM-44); on Won (the boss died) it does the same with the
	// Victory screen. Does nothing for every other transition.
	UFUNCTION()
	void HandleRunStateChanged(EGrantMoneyRunState OldState, EGrantMoneyRunState NewState);

	// Defaults to AGrantMoneyPlayerCharacter.
	UPROPERTY(EditDefaultsOnly, Category = "Classes")
	TSubclassOf<APawn> PlayerCharacterClass;

	// Defaults to AMapCameraPawn.
	UPROPERTY(EditDefaultsOnly, Category = "Classes")
	TSubclassOf<AMapCameraPawn> CameraPawnClass;

	// Defaults to ASkyLightingActor. Spawned only when the level has no ASkyLightingActor. Null disables it.
	UPROPERTY(EditDefaultsOnly, Category = "Classes")
	TSubclassOf<ASkyLightingActor> SkyLightingClass;

	// Defaults to ARunController (3 minute run). Spawned only when the level has no ARunController. Make a
	// Blueprint child to change the duration for every level, or place one in a level to change it for that level.
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	TSubclassOf<ARunController> RunControllerClass;

	// Defaults to AEnemySpawner (slimes). Spawned only when the level has no AEnemySpawner. Null disables it.
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	TSubclassOf<AEnemySpawner> EnemySpawnerClass;

	// Defaults to ARewardTotemSpawner (3 totems). Spawned only when the level has no ARewardTotemSpawner. Null disables it.
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	TSubclassOf<ARewardTotemSpawner> RewardTotemSpawnerClass;

	// Defaults to ABossEncounter (one slime boss when the run enters BossPhase). Spawned only when the level has
	// no ABossEncounter. Null disables the boss, so the run can then only end in a loss.
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	TSubclassOf<ABossEncounter> BossEncounterClass;

	// Defaults to APortal. Spawned when the run enters PortalPhase. Null = no portal (the run then stays
	// in PortalPhase, so only set this to a real class).
	UPROPERTY(EditDefaultsOnly, Category = "Portal")
	TSubclassOf<APortal> PortalClass;

	// The portal appears between these distances from the player (ground plane), where the map allows.
	UPROPERTY(EditDefaultsOnly, Category = "Portal", meta = (ClampMin = "0.0", Units = "cm"))
	float PortalMinDistance = 700.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Portal", meta = (ClampMin = "0.0", Units = "cm"))
	float PortalMaxDistance = 1300.0f;

	// Seconds between the player entering the portal and the next level loading: the screen fades to
	// black over this time while the player is locked and cannot be hurt.
	UPROPERTY(EditDefaultsOnly, Category = "Portal", meta = (ClampMin = "0.0", Units = "s"))
	float PortalTransitionSeconds = 1.2f;

	// Defaults to ALevelTwistDirector. Spawned only on a level whose definition has a twist.
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	TSubclassOf<ALevelTwistDirector> TwistDirectorClass;

	// Looping music from the start of the level. Turn on Looping in the Sound Wave asset or it plays once.
	// Empty for none.
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	TSoftObjectPtr<USoundBase> MainMusic;

	// Played when the run is won, after the music fades out. Empty for none.
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	TSoftObjectPtr<USoundBase> VictorySound;

	// Played when the run is lost, after the music fades out. Empty for none.
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	TSoftObjectPtr<USoundBase> GameOverSound;

	// Seconds the music takes to fade in, out, or across to the boss music.
	UPROPERTY(EditDefaultsOnly, Category = "Audio", meta = (ClampMin = "0.0", Units = "s"))
	float MusicFadeSeconds = 1.5f;

	// How loud the music is while the pause menu, the level-up screen or a charging totem is holding it down,
	// as a fraction of normal (0.6 = 40% quieter).
	UPROPERTY(EditDefaultsOnly, Category = "Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MusicDuckVolume = 0.6f;

	// Seconds the music takes to go down to that volume and back.
	UPROPERTY(EditDefaultsOnly, Category = "Audio", meta = (ClampMin = "0.0", Units = "s"))
	float MusicDuckFadeSeconds = 0.4f;

private:
	// Fades out whatever music is playing and starts Music (if set) in its place.
	void SwitchMusic(const TSoftObjectPtr<USoundBase>& Music);

	// The campaign's current level definition. False in a world with no campaign or for an undefined level.
	bool GetLevelDefinition(FGrantMoneyLevelDefinition& OutDefinition) const;

	// The level's own music if its definition has one, else MainMusic.
	TSoftObjectPtr<USoundBase> GetLevelMusic() const;

	// Bound to the portal's OnEntered: locks the player, makes them invulnerable, fades the screen and
	// schedules FinishLevelTransition.
	UFUNCTION()
	void HandlePortalEntered(APortal* EnteredPortal, AActor* Traveller);

	// Loads the next level, or shows Victory if there is none.
	void FinishLevelTransition();

	// Pauses on the Victory or Game Over screen with the run's totals.
	void ShowRunResult(bool bWon);

	UPROPERTY(Transient)
	TObjectPtr<APortal> Portal;

	UPROPERTY(Transient)
	TObjectPtr<ALevelTwistDirector> TwistDirector;

	FTimerHandle PortalTransitionTimer;

	UPROPERTY(Transient)
	TObjectPtr<AMapCameraPawn> CameraPawn;

	UPROPERTY(Transient)
	TObjectPtr<ARunController> RunController;

	FTimerHandle RunReadyTimer;
	int32 RunReadyChecks = 0;
};
