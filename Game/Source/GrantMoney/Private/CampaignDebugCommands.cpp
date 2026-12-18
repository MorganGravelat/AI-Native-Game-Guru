// Fill out your copyright notice in the Description page of Project Settings.

// NO-TEST: dev-only console command glue (parses arguments and forwards to already-tested calls:
// UGrantMoneyCampaign, UGrantMoneyLevelSelection::ResolveLevelName, ARunController::RequestPortalPhase,
// APortal::SetChargeProgress, ALevelTwistDirector::TriggerNow). Compiled out of shipping builds.

#if !UE_BUILD_SHIPPING

#include "BossEncounter.h"
#include "EnemyBase.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GrantMoneyCampaign.h"
#include "GrantMoneyGameMode.h"
#include "GrantMoneyLevelSelection.h"
#include "HAL/IConsoleManager.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "LevelTwistDirector.h"
#include "MapArrays.h"
#include "Portal.h"
#include "RunController.h"

namespace
{
	UGrantMoneyCampaign* GetCampaignForCommand(UWorld* World, const TCHAR* Command)
	{
		UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(World);
		if (!Campaign)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: only works while the game is running (Play In Editor)."), Command);
		}
		return Campaign;
	}

	AGrantMoneyGameMode* GetGameModeForCommand(UWorld* World, const TCHAR* Command)
	{
		AGrantMoneyGameMode* GameMode = World ? Cast<AGrantMoneyGameMode>(World->GetAuthGameMode()) : nullptr;
		if (!GameMode)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: only works while the game is running (Play In Editor)."), Command);
		}
		return GameMode;
	}

	// "Grassy Plains" typed as two console arguments is one name.
	FString JoinArgs(const TArray<FString>& Args)
	{
		return FString::Join(Args, TEXT(" "));
	}

	// "GrantMoney.StartCampaign": a new run from level 1, as the main menu's Play will do.
	FAutoConsoleCommandWithWorldAndArgs GStartCampaignCommand(
		TEXT("GrantMoney.StartCampaign"),
		TEXT("Dev only. Starts a new three-level campaign run from Grassy Plains with nothing carried, and reloads the map."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (UGrantMoneyCampaign* Campaign = GetCampaignForCommand(World, TEXT("GrantMoney.StartCampaign")))
			{
				Campaign->StartCampaign();
				UGrantMoneyCampaign::Travel(World);
			}
		}));

	// "GrantMoney.NextLevel": skips the boss and the portal and goes straight to the next level with everything carried.
	FAutoConsoleCommandWithWorldAndArgs GNextLevelCommand(
		TEXT("GrantMoney.NextLevel"),
		TEXT("Dev only. Goes to the campaign's next level now, carrying the player's level, upgrades, buffs and health."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyGameMode* GameMode = GetGameModeForCommand(World, TEXT("GrantMoney.NextLevel"));
			if (GameMode && !GameMode->TravelToNextLevel())
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.NextLevel: there is no next level (the final level, or a single-level run). Use GrantMoney.StartCampaign first."));
			}
		}));

	// "GrantMoney.SetLevel Hell": starts a run on that level. A campaign level keeps the campaign going
	// from there; any other level is played on its own.
	FAutoConsoleCommandWithWorldAndArgs GSetLevelCommand(
		TEXT("GrantMoney.SetLevel"),
		TEXT("Dev only. GrantMoney.SetLevel <Plains|Desert|Hell|Highlands|map number>: reloads the map as that level with nothing carried. Plains, Desert and Hell continue the campaign from there; Highlands or a bare map number is played on its own. 0 = back to the map as set up in the Editor."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			UGrantMoneyCampaign* Campaign = GetCampaignForCommand(World, TEXT("GrantMoney.SetLevel"));
			UGrantMoneyLevelSelection* Selection = UGrantMoneyLevelSelection::Get(World);
			if (!Campaign || !Selection || Args.Num() < 1)
			{
				UE_LOG(LogTemp, Warning, TEXT("Usage: GrantMoney.SetLevel <Plains|Desert|Hell|Highlands|map number> (0 = as set up in the Editor)."));
				return;
			}

			const FString Wanted = JoinArgs(Args);
			const FName LevelId = Selection->ResolveLevelName(Wanted);
			if (Wanted == TEXT("0"))
			{
				// Nothing selected is the campaign's first level.
				Campaign->StartCampaign();
			}
			else if (!LevelId.IsNone())
			{
				if (!Campaign->StartCampaignAt(LevelId))
				{
					Campaign->StartSingleLevel(LevelId);
				}
			}
			else
			{
				// A registered map with no level definition (TileGen map 2): still playable, on its own.
				FGrantMoneyMapData MapData;
				const int32 MapLevel = Wanted.IsNumeric() ? FCString::Atoi(*Wanted) : 0;
				if (MapLevel <= 0 || !FMapArrays::GetMap(MapLevel, MapData))
				{
					UE_LOG(LogTemp, Warning, TEXT("GrantMoney.SetLevel: '%s' is not a level name or a registered map number."), *Wanted);
					return;
				}

				Selection->ClearSelection();
				Selection->SelectMapLevel(MapLevel);
			}

			UGrantMoneyCampaign::Travel(World);
		}));

	// "GrantMoney.SingleLevel Plains": the Module 3 flow, where the boss's death is Victory.
	FAutoConsoleCommandWithWorldAndArgs GSingleLevelCommand(
		TEXT("GrantMoney.SingleLevel"),
		TEXT("Dev only. GrantMoney.SingleLevel <Plains|Desert|Hell|Highlands>: reloads the map as that level on its own. No portal appears: the boss's death is Victory, as in Module 3."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			UGrantMoneyCampaign* Campaign = GetCampaignForCommand(World, TEXT("GrantMoney.SingleLevel"));
			const UGrantMoneyLevelSelection* Selection = UGrantMoneyLevelSelection::Get(World);
			const FName LevelId = (Selection && Args.Num() > 0) ? Selection->ResolveLevelName(JoinArgs(Args)) : NAME_None;
			if (!Campaign || !Campaign->StartSingleLevel(LevelId))
			{
				UE_LOG(LogTemp, Warning, TEXT("Usage: GrantMoney.SingleLevel <Plains|Desert|Hell|Highlands>."));
				return;
			}

			UGrantMoneyCampaign::Travel(World);
		}));

	// "GrantMoney.CampaignStatus": where the run is, in the log.
	FAutoConsoleCommandWithWorldAndArgs GCampaignStatusCommand(
		TEXT("GrantMoney.CampaignStatus"),
		TEXT("Dev only. Logs the run's mode, level, levels cleared, carried time and whether player progress is being carried."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (const UGrantMoneyCampaign* Campaign = GetCampaignForCommand(World, TEXT("GrantMoney.CampaignStatus")))
			{
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.CampaignStatus: %s, level %d/%d '%s' (%s), %d cleared, %.0f s carried, final level %s, carried player %s (level %d, %d upgrades)."),
					Campaign->IsCampaign() ? TEXT("campaign") : TEXT("single level"), Campaign->GetLevelNumber(), Campaign->GetLevelCount(),
					*Campaign->GetCurrentLevelId().ToString(), *Campaign->GetCurrentLevelDisplayName().ToString(), Campaign->GetLevelsCleared(),
					Campaign->GetCarriedSurvivalSeconds(), Campaign->IsFinalLevel() ? TEXT("yes") : TEXT("no"),
					Campaign->HasCarriedPlayer() ? TEXT("yes") : TEXT("no"), Campaign->GetSnapshot().Level, Campaign->GetSnapshot().Upgrades.Num());
			}
		}));

	// "GrantMoney.SpawnPortal": the portal phase now, without fighting the boss.
	FAutoConsoleCommandWithWorldAndArgs GSpawnPortalCommand(
		TEXT("GrantMoney.SpawnPortal"),
		TEXT("Dev only. Ends the boss fight (or the survival timer) now and starts the portal phase: the portal appears and the swarm begins."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyGameMode* GameMode = GetGameModeForCommand(World, TEXT("GrantMoney.SpawnPortal"));
			ARunController* Run = ARunController::Find(World);
			if (!GameMode || !Run || !Run->HasStarted())
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.SpawnPortal: the run has not started yet."));
				return;
			}

			// Through the legal transitions, so everything that listens to the run hears them in order.
			Run->AdvanceRun(Run->StartDelaySeconds);
			Run->AdvanceRun(Run->RunDurationSeconds);
			Run->RequestPortalPhase();

			if (Run->GetState() != EGrantMoneyRunState::PortalPhase)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.SpawnPortal: the run is %s, so no portal can appear."), *ARunController::GetStateLabel(Run->GetState()));
				return;
			}

			const APortal* Portal = GameMode->SpawnPortal();
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.SpawnPortal: %s."), Portal ? *FString::Printf(TEXT("portal at %s"), *Portal->GetActorLocation().ToCompactString()) : TEXT("the portal could not be spawned"));
		}));

	// "GrantMoney.PortalCharge 0.9": sets the charge, to show the last seconds of charging or the open portal.
	FAutoConsoleCommandWithWorldAndArgs GPortalChargeCommand(
		TEXT("GrantMoney.PortalCharge"),
		TEXT("Dev only. GrantMoney.PortalCharge <0..1>: sets the portal's charge. 1 opens it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			APortal* Portal = APortal::Find(World);
			if (!Portal || Args.Num() < 1)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.PortalCharge <0..1>: needs a portal in the level (kill the boss, or GrantMoney.SpawnPortal)."));
				return;
			}

			Portal->SetChargeProgress(FCString::Atof(*Args[0]));
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.PortalCharge: the portal is at %.0f%%%s."), Portal->GetChargeProgress() * 100.0f, Portal->IsOpen() ? TEXT(" and open") : TEXT(""));
		}));

	// "GrantMoney.KillBoss": the boss dies now, through the normal damage path.
	FAutoConsoleCommandWithWorldAndArgs GKillBossCommand(
		TEXT("GrantMoney.KillBoss"),
		TEXT("Dev only. Kills the boss now (use GrantMoney.SkipToBoss first if it has not arrived)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const ABossEncounter* Encounter = ABossEncounter::Find(World);
			AEnemyBase* Boss = Encounter ? Encounter->GetBoss() : nullptr;
			if (!Boss || !Boss->GetHealth() || Boss->GetHealth()->IsDead())
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.KillBoss: there is no living boss. Use GrantMoney.SkipToBoss and wait for it to appear."));
				return;
			}

			UGameplayStatics::ApplyDamage(Boss, Boss->GetHealth()->GetMaxHealth() * 10.0f + 1000.0f, nullptr, nullptr, UDamageType::StaticClass());
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.KillBoss: done."));
		}));

	// "GrantMoney.LevelTwist 0": no more Flyer swarms or eruptions, to record a level without its twist.
	FAutoConsoleCommandWithWorldAndArgs GLevelTwistCommand(
		TEXT("GrantMoney.LevelTwist"),
		TEXT("Dev only. GrantMoney.LevelTwist <0|1>: turns the level twists (Desert's Flyer swarms, Hell's eruptions) off or on."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 1)
			{
				UE_LOG(LogTemp, Warning, TEXT("Usage: GrantMoney.LevelTwist <0|1>."));
				return;
			}

			ALevelTwistDirector::SetTwistsGloballyEnabled(FCString::Atoi(*Args[0]) != 0);
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.LevelTwist: level twists are %s."), ALevelTwistDirector::AreTwistsGloballyEnabled() ? TEXT("on") : TEXT("off"));
		}));

	// "GrantMoney.TwistNow": one swarm or one eruption right away, to record it without waiting.
	FAutoConsoleCommandWithWorldAndArgs GTwistNowCommand(
		TEXT("GrantMoney.TwistNow"),
		TEXT("Dev only. Fires this level's twist now (a Flyer swarm in the Desert, fire eruptions in Hell)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			ALevelTwistDirector* Director = ALevelTwistDirector::Find(World);
			if (!Director)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.TwistNow: this level has no twist (Grassy Plains and Highlands have none)."));
				return;
			}

			UE_LOG(LogTemp, Log, TEXT("GrantMoney.TwistNow: made %d."), Director->TriggerNow());
		}));
}

#endif
