// Fill out your copyright notice in the Description page of Project Settings.


#include "GrantMoneyGameMode.h"

#include "DifficultyProjectSettings.h"
#include "TimerManager.h"
#include "BossEncounter.h"
#include "Components/CapsuleComponent.h"
#include "GrantMoneyAudio.h"
#include "GrantMoneyAudioSubsystem.h"
#include "GrantMoneyCampaign.h"
#include "GrantMoneyLevelSelection.h"
#include "EnemySpawner.h"
#include "EnemyBase.h"
#include "EnemySpawnPlacement.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayHudWidget.h"
#include "LevelTwistDirector.h"
#include "Portal.h"
#include "PortalLogic.h"
#include "RunHudFormat.h"
#include "RunUiPolicy.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "MainMenuLogic.h"
#include "MapArrays.h"
#include "Misc/App.h"
#include "MapCameraPawn.h"
#include "MapCameraPlayerController.h"
#include "PlayerSpawnResolver.h"
#include "RewardTotemSpawner.h"
#include "RunHUD.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "SkyLightingActor.h"
#include "UObject/ConstructorHelpers.h"
#include "TileMapRenderer.h"

namespace
{
	// Gap between the bottom of the capsule and the tile surface, so the start is not touching the ground slab.
	constexpr float SpawnGroundClearance = 5.0f;

	// How often, and for how long, to wait for the map to be built before giving up on starting the run.
	constexpr float RunReadyPollSeconds = 0.1f;
	constexpr int32 RunReadyMaxChecks = 100;
}

AGrantMoneyGameMode::AGrantMoneyGameMode()
{
	PlayerCharacterClass = AGrantMoneyPlayerCharacter::StaticClass();
	CameraPawnClass = AMapCameraPawn::StaticClass();
	static ConstructorHelpers::FClassFinder<ASkyLightingActor> SkyBlueprint(TEXT("/Game/Blueprints/BP_SkyLighting"));
	SkyLightingClass = SkyBlueprint.Succeeded() ? SkyBlueprint.Class.Get() : ASkyLightingActor::StaticClass();
	RunControllerClass = ARunController::StaticClass();
	EnemySpawnerClass = AEnemySpawner::StaticClass();
	RewardTotemSpawnerClass = ARewardTotemSpawner::StaticClass();
	BossEncounterClass = ABossEncounter::StaticClass();
	PortalClass = APortal::StaticClass();
	TwistDirectorClass = ALevelTwistDirector::StaticClass();
	MainMusic = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Music/Main_Theme.Main_Theme"));
	VictorySound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Player/Victory.Victory"));
	GameOverSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Player/GameOver.GameOver"));
	DefaultPawnClass = PlayerCharacterClass;
	HUDClass = ARunHUD::StaticClass();
}

void AGrantMoneyGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// The campaign (SCRUM-X5) first agrees with the level selection, then the selection is applied to the
	// map actors. With nothing selected nothing is applied and the level plays as set up in the Editor.
	if (UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(this))
	{
		Campaign->PrepareWorld(GetWorld());
	}
	else if (const UGrantMoneyLevelSelection* Selection = UGrantMoneyLevelSelection::Get(this))
	{
		Selection->ApplyToWorld(GetWorld());
	}
}

bool AGrantMoneyGameMode::GetLevelDefinition(FGrantMoneyLevelDefinition& OutDefinition) const
{
	const UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(this);
	return Campaign && Campaign->GetCurrentDefinition(OutDefinition);
}

TSoftObjectPtr<USoundBase> AGrantMoneyGameMode::GetLevelMusic() const
{
	FGrantMoneyLevelDefinition Definition;
	return (GetLevelDefinition(Definition) && !Definition.Music.IsNull()) ? Definition.Music : MainMusic;
}

void AGrantMoneyGameMode::BeginPlay()
{
	Super::BeginPlay();

	SwitchMusic(GetCurrentMusic());

	// The level's sky colours (SCRUM-X5), for whichever sky lighting actor the level ends up with.
	FGrantMoneyLevelDefinition Definition;
	const bool bHasDefinition = GetLevelDefinition(Definition);

	UWorld* World = GetWorld();
	if (!World || !SkyLightingClass)
	{
		return;
	}

	// A sky lighting actor placed in the level overrides the default one.
	for (TActorIterator<ASkyLightingActor> It(World); It; ++It)
	{
		if (bHasDefinition)
		{
			It->ApplyTint(Definition.Sky);
		}
		return;
	}

	// Lights and atmospheres placed by hand would stack with the default sky, so say so.
	if (TActorIterator<ASkyAtmosphere>(World) || TActorIterator<ADirectionalLight>(World) || TActorIterator<ASkyLight>(World))
	{
		UE_LOG(LogTemp, Warning, TEXT("GrantMoneyGameMode: the level already has a sky atmosphere or light; the default sky lighting adds to it."));
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ASkyLightingActor* Sky = World->SpawnActor<ASkyLightingActor>(SkyLightingClass, FTransform::Identity, SpawnParams))
	{
		if (bHasDefinition)
		{
			Sky->ApplyTint(Definition.Sky);
		}

		UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: spawned default sky lighting."));
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: default sky lighting could not be spawned."));
	}
}

UClass* AGrantMoneyGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	return PlayerCharacterClass ? PlayerCharacterClass.Get() : Super::GetDefaultPawnClassForController_Implementation(InController);
}

APawn* AGrantMoneyGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	// Keep the start spot's yaw (PlayerStart, or World Settings when the level has none) so the camera faces the same way.
	const double StartYaw = StartSpot ? StartSpot->GetActorRotation().Yaw : 0.0;

	FVector SpawnLocation;
	if (FindSafeSpawnLocation(GetDefaultPawnClassForController(NewPlayer), SpawnLocation))
	{
		return SpawnDefaultPawnAtTransform(NewPlayer, FTransform(FRotator(0.0, StartYaw, 0.0), SpawnLocation));
	}

	if (!StartSpot)
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: no safe start and no start spot; %s is not spawned."), *GetNameSafe(NewPlayer));
		return nullptr;
	}

	UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: no safe start on the generated map; falling back to %s."), *GetNameSafe(StartSpot));
	return Super::SpawnDefaultPawnFor_Implementation(NewPlayer, StartSpot);
}

bool AGrantMoneyGameMode::FindSafeSpawnLocation(UClass* PawnClass, FVector& OutLocation) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// The level's renderer decides which map is played, so the spawn follows the same map selection.
	ATileMapRenderer* Renderer = nullptr;
	int32 RendererCount = 0;
	for (TActorIterator<ATileMapRenderer> It(World); It; ++It)
	{
		if (!Renderer)
		{
			Renderer = *It;
		}
		++RendererCount;
	}

	if (!Renderer)
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: the level has no TileMapRenderer, so there is no generated map to spawn on."));
		return false;
	}

	if (RendererCount > 1)
	{
		UE_LOG(LogTemp, Warning, TEXT("GrantMoneyGameMode: %d TileMapRenderers in the level; spawning on %s."), RendererCount, *GetNameSafe(Renderer));
	}

	FGrantMoneyMapData MapData;
	if (!FMapArrays::GetMap(Renderer->LevelToRender, MapData) || !MapData.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: level %d (from %s) is not a valid registered map."), Renderer->LevelToRender, *GetNameSafe(Renderer));
		return false;
	}

	const TArray<FIntPoint> SafeCells = FPlayerSpawnResolver::FindSafeStartCells(MapData);
	if (SafeCells.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: level %d has no playable cell surrounded by playable cells."), Renderer->LevelToRender);
		return false;
	}

	// Test with the pawn's own capsule; fall back to the default ACharacter capsule size.
	float CapsuleRadius = 34.0f;
	float CapsuleHalfHeight = 88.0f;
	if (const ACharacter* CharacterDefaults = PawnClass ? Cast<ACharacter>(PawnClass->GetDefaultObject()) : nullptr)
	{
		CharacterDefaults->GetCapsuleComponent()->GetScaledCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	}

	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GrantMoneySafeSpawn), false);

	// Map data keeps the start away from walls; the overlap test catches props placed in the level.
	for (int32 Index = 0; Index < SafeCells.Num(); ++Index)
	{
		const FIntPoint& Cell = SafeCells[Index];
		// The surface, not the tile plane: on terrain (SCRUM-X2) the start cell can be raised.
		const FVector Location = Renderer->GetCellSurfaceLocation(Cell) + FVector(0.0, 0.0, CapsuleHalfHeight + SpawnGroundClearance);

		if (World->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Pawn, Capsule, QueryParams))
		{
			continue;
		}

		UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: safe start on level %d at cell (%d, %d), %s (%d blocked candidates skipped)."),
			Renderer->LevelToRender, Cell.X, Cell.Y, *Location.ToString(), Index);
		OutLocation = Location;
		return true;
	}

	UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: all %d safe cells on level %d are blocked."), SafeCells.Num(), Renderer->LevelToRender);
	return false;
}

void AGrantMoneyGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Possessing the character must not move the view onto the character, which has no camera.
	NewPlayer->bAutoManageActiveCameraTarget = false;

	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	APawn* PlayerPawn = NewPlayer->GetPawn();
	if (!PlayerPawn)
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: no pawn was spawned for %s."), *GetNameSafe(NewPlayer));
		return;
	}

	if (!IsValid(CameraPawn) && CameraPawnClass)
	{
		// Start on the character, which may not be at the PlayerStart. Its yaw is the PlayerStart's yaw.
		const FTransform StartTransform = PlayerPawn->GetActorTransform();
		const FTransform SpawnTransform(FRotator(0.0, StartTransform.Rotator().Yaw, 0.0), StartTransform.GetLocation());

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		CameraPawn = GetWorld()->SpawnActor<AMapCameraPawn>(CameraPawnClass, SpawnTransform, SpawnParams);
	}

	if (IsValid(CameraPawn))
	{
		NewPlayer->SetViewTarget(CameraPawn);

		// The Module 1 camera becomes the gameplay camera: same arm, pitch, yaw and zoom, now tracking the player.
		CameraPawn->SetFollowTarget(PlayerPawn);

		UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: camera %s now follows %s."), *GetNameSafe(CameraPawn), *GetNameSafe(PlayerPawn));
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: camera pawn could not be spawned; falling back to the character's view."));
		NewPlayer->bAutoManageActiveCameraTarget = true;
		NewPlayer->AutoManageActiveCameraTarget(PlayerPawn);
	}

	// A Blueprint game mode can still save an older HUD class; the run readout must show regardless.
	if (!NewPlayer->GetHUD() || !NewPlayer->GetHUD()->IsA<ARunHUD>())
	{
		NewPlayer->ClientSetHUD(ARunHUD::StaticClass());
	}

	// The main menu (SCRUM-X6) is decided before the run is prepared, because PrepareRun starts the run
	// at once when the map is already built.
	if (!IsValid(RunController) && ShouldShowMainMenuFor(NewPlayer))
	{
		BeginMainMenuGate();

		// Normally the player controller has not begun play yet and shows the menu from its own
		// BeginPlay. A player who joins a world that is already playing is shown it from here.
		AMapCameraPlayerController* MenuPlayer = Cast<AMapCameraPlayerController>(NewPlayer);
		if (MenuPlayer && MenuPlayer->HasActorBegunPlay())
		{
			MenuPlayer->ShowMainMenu();
		}
	}

	PrepareRun();
}

void AGrantMoneyGameMode::PrepareRun()
{
	UWorld* World = GetWorld();
	if (!World || IsValid(RunController))
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// A controller placed in the level wins, so a level can set its own duration.
	for (TActorIterator<ARunController> It(World); It; ++It)
	{
		RunController = *It;
		break;
	}

	if (!IsValid(RunController) && RunControllerClass)
	{
		RunController = World->SpawnActor<ARunController>(RunControllerClass, FTransform::Identity, SpawnParams);
	}

	if (!IsValid(RunController))
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: no run controller could be created, so the run will not start."));
		return;
	}

	RunController->OnStateChanged.AddUniqueDynamic(this, &AGrantMoneyGameMode::HandleRunStateChanged);

	// The same for the spawner. The spawner finds the run controller by itself.
	bool bHasSpawner = false;
	for (TActorIterator<AEnemySpawner> It(World); It; ++It)
	{
		bHasSpawner = true;
		break;
	}

	if (!bHasSpawner && EnemySpawnerClass)
	{
		World->SpawnActor<AEnemySpawner>(EnemySpawnerClass, FTransform::Identity, SpawnParams);
	}

	// And the reward totems: the spawner waits for the map to be built, then places them once.
	bool bHasTotemSpawner = false;
	for (TActorIterator<ARewardTotemSpawner> It(World); It; ++It)
	{
		bHasTotemSpawner = true;
		break;
	}

	if (!bHasTotemSpawner && RewardTotemSpawnerClass)
	{
		World->SpawnActor<ARewardTotemSpawner>(RewardTotemSpawnerClass, FTransform::Identity, SpawnParams);
	}

	// And for the boss encounter: one placed in the level wins, so a level can pick its own boss.
	ABossEncounter* Encounter = ABossEncounter::Find(World);
	if (!Encounter && BossEncounterClass)
	{
		Encounter = World->SpawnActor<ABossEncounter>(BossEncounterClass, FTransform::Identity, SpawnParams);
	}

	if (Encounter)
	{
		Encounter->BindToRunController(RunController);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("GrantMoneyGameMode: no boss encounter, so the run has no boss to win."));
	}

	// The level's own rules (SCRUM-X5): what the boss's death means here, and the level definition's
	// duration, enemy mix, difficulty, boss and twist.
	if (const UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(this))
	{
		RunController->bBossDefeatOpensPortal = !Campaign->IsFinalLevel();

		FGrantMoneyLevelDefinition Definition;
		if (Campaign->GetCurrentDefinition(Definition))
		{
			// The developer's own numbers, from Project Settings > Game > Difficulty.
			GetDefault<UDifficultyProjectSettings>()->Difficulty.ApplyTo(Definition);
			ApplyLevelDefinition(Definition);
		}
	}

	// Wait for the map to be built (the TileMapRenderer builds it at BeginPlay) before the clock starts.
	RunReadyChecks = 0;
	World->GetTimerManager().SetTimer(RunReadyTimer, this, &AGrantMoneyGameMode::CheckRunReady, RunReadyPollSeconds, true);
	CheckRunReady();
}

bool AGrantMoneyGameMode::IsRunReady(FString& OutReason) const
{
	const UWorld* World = GetWorld();
	const ATileMapRenderer* Renderer = nullptr;
	for (TActorIterator<ATileMapRenderer> It(World); It; ++It)
	{
		Renderer = *It;
		break;
	}

	if (!Renderer)
	{
		OutReason = TEXT("the level has no TileMapRenderer");
		return false;
	}

	if (!Renderer->IsMapReady())
	{
		OutReason = TEXT("the map has not been built");
		return false;
	}

	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!IsValid(PlayerPawn))
	{
		OutReason = TEXT("the player has no pawn");
		return false;
	}

	// Carried progress (SCRUM-X5) is put on the player just before the run starts, and its components
	// only accept it once they have begun play.
	if (!PlayerPawn->HasActorBegunPlay())
	{
		OutReason = TEXT("the player has not begun play");
		return false;
	}

	return true;
}

void AGrantMoneyGameMode::ApplyLevelDefinition(const FGrantMoneyLevelDefinition& Definition)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The run this game mode prepared, or the level's own if PrepareRun has not run yet.
	ARunController* Run = IsValid(RunController) ? RunController.Get() : ARunController::Find(World);
	if (Run && Definition.RunDurationSeconds > 0.0f)
	{
		Run->RunDurationSeconds = Definition.RunDurationSeconds;
	}

	if (Definition.RewardTotemCount > 0)
	{
		for (TActorIterator<ARewardTotemSpawner> It(World); It; ++It)
		{
			It->TotemCount = Definition.RewardTotemCount;
		}
	}

	for (TActorIterator<AEnemySpawner> It(World); It; ++It)
	{
		AEnemySpawner* Spawner = *It;

		// An empty roster means "this level has no opinion": the spawner keeps its own.
		if (!Definition.Roster.IsEmpty())
		{
			Spawner->SetRoster(Definition.Roster);
			Spawner->RandomizeEnemyOrder();
		}

		if (Definition.DifficultyRampSeconds > 0.0f)
		{
			Spawner->DifficultyRampSeconds = Definition.DifficultyRampSeconds;
			Spawner->bMatchRoundTimer = false;
		}

		Spawner->EnemyHealthMultiplier = Definition.EnemyHealthMultiplier;
		Spawner->EnemyHealthGrowth = Definition.EnemyHealthGrowth;
		Spawner->EnemyDamageMultiplier = Definition.EnemyDamageMultiplier;
		Spawner->MaxActiveEnemiesAtStart = FMath::Max(0, FMath::RoundToInt32(Spawner->MaxActiveEnemiesAtStart * Definition.EnemyCapMultiplier));
		Spawner->MaxActiveEnemiesAtEnd = FMath::Max(0, FMath::RoundToInt32(Spawner->MaxActiveEnemiesAtEnd * Definition.EnemyCapMultiplier));

		const float SpawnSpeed = FMath::Max(0.1f, Definition.SpawnSpeedMultiplier);
		Spawner->SpawnIntervalAtStart /= SpawnSpeed;
		Spawner->SpawnIntervalAtEnd /= SpawnSpeed;

		if (Definition.EnemySpawnMinDistance > 0.0f)
		{
			Spawner->MinSpawnDistance = Definition.EnemySpawnMinDistance;
		}

		if (Definition.EnemySpawnMaxDistance > 0.0f)
		{
			Spawner->MaxSpawnDistance = Definition.EnemySpawnMaxDistance;
		}

		if (Definition.bSpawnWithClearPath)
		{
			// The extra rule rejects more random spots, so each enemy gets more tries.
			Spawner->bRequireClearPathToPlayer = true;
			Spawner->MaxPlacementAttempts = FMath::Max(Spawner->MaxPlacementAttempts, 24);
		}
	}

	if (ABossEncounter* Encounter = ABossEncounter::Find(World))
	{
		if (Definition.BossClass)
		{
			Encounter->BossClass = Definition.BossClass;
		}

		if (!Definition.BossDisplayName.IsEmpty())
		{
			Encounter->BossDisplayName = Definition.BossDisplayName.ToString();
		}

		Encounter->BossHealthMultiplier = Definition.BossHealthMultiplier;
		Encounter->BossDamageMultiplier = Definition.EnemyDamageMultiplier;
		Encounter->bTintBoss = Definition.bTintBoss;
		Encounter->BossColor = Definition.BossColor;
	}

	if (Definition.Twist.Type != EGrantMoneyLevelTwist::None && TwistDirectorClass && !IsValid(TwistDirector))
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TwistDirector = World->SpawnActor<ALevelTwistDirector>(TwistDirectorClass, FTransform::Identity, SpawnParams);
	}

	if (IsValid(TwistDirector))
	{
		TwistDirector->Configure(Definition.Twist, Definition.EnemyDamageMultiplier);
	}

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: level '%s': %d roster entries, enemy health x%.2f, damage x%.2f, cap x%.2f, boss health x%.2f, twist %d."),
		*Definition.Id.ToString(), Definition.Roster.Num(), Definition.EnemyHealthMultiplier, Definition.EnemyDamageMultiplier,
		Definition.EnemyCapMultiplier, Definition.BossHealthMultiplier, static_cast<int32>(Definition.Twist.Type));
}

void AGrantMoneyGameMode::CheckRunReady()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!IsValid(RunController) || RunController->HasStarted())
	{
		World->GetTimerManager().ClearTimer(RunReadyTimer);
		return;
	}

	// The main menu holds the run back (SCRUM-X6). The timer keeps polling, without counting towards the
	// give-up limit, so the run starts on the first check after the menu is dismissed.
	if (!FRunUiPolicy::CanStartRun(bMainMenuBlocking))
	{
		// GrantMoney.SkipMainMenu 1 typed while the menu is up: the same as pressing Play. A menu that
		// was asked for while the variable was already 1 (GrantMoney.MainMenu) is not closed by it.
		const bool bSkip = FMainMenuLogic::IsSkipRequested();
		if (!bSkip)
		{
			bMenuGateIgnoresSkip = false;
		}
		else if (!bMenuGateIgnoresSkip)
		{
			ApplyMainMenuChoice(NAME_None, true);
		}
		return;
	}

	FString Reason;
	if (IsRunReady(Reason))
	{
		World->GetTimerManager().ClearTimer(RunReadyTimer);

		// Lets RequestWin refuse victory once this player is dead, so a simultaneous boss kill and
		// player death always resolves to Lost (see ARunController's class comment).
		AActor* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
		if (PlayerPawn)
		{
			RunController->SetPlayerHealthComponent(PlayerPawn->FindComponentByClass<UHealthComponent>());
		}

		// A level reached through a portal (SCRUM-X5): the new player gets back the level, upgrades, buffs
		// and health they left the last level with, then the level says its name.
		if (UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(this))
		{
			if (Campaign->RestorePlayer(PlayerPawn))
			{
				UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: carried progress restored on %s."), *GetNameSafe(PlayerPawn));
			}

			Campaign->NotifyLevelStarted();
			UGameplayHudWidget::ShowMessage(this, FRunHudFormat::FormatLevelIntro(Campaign->GetLevelNumber(), Campaign->GetLevelCount(), Campaign->GetCurrentLevelDisplayName()), 4.0f);
		}

		RunController->StartRun();
		return;
	}

	if (++RunReadyChecks >= RunReadyMaxChecks)
	{
		World->GetTimerManager().ClearTimer(RunReadyTimer);
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: the run was not started: %s after %.0f s."), *Reason, RunReadyChecks * RunReadyPollSeconds);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Main menu (SCRUM-X6)
// ---------------------------------------------------------------------------------------------------------------

namespace
{
	// The name the menu's "cannot be hurt" goes under on the player's health component.
	const FName MainMenuInvulnerability(TEXT("MainMenu"));
}

UGrantMoneyCampaign* AGrantMoneyGameMode::GetMenuCampaign() const
{
	return MenuCampaignOverride ? MenuCampaignOverride.Get() : UGrantMoneyCampaign::Get(this);
}

bool AGrantMoneyGameMode::ShouldShowMainMenuFor(const APlayerController* Player) const
{
	FMainMenuStartContext Context;
	Context.bEnabledOnGameMode = bShowMainMenuOnStart;
	Context.bSkipRequested = FMainMenuLogic::IsSkipRequested();

	// The "already dismissed" flag lives on the game instance. A world without one has no session and
	// nothing to return the menu's choice to, so it gets no menu.
	const UGrantMoneyCampaign* Campaign = GetMenuCampaign();
	if (Campaign)
	{
		Context.Session = Campaign->GetMenuSession();
	}

	Context.bHasMenuCapablePlayer = Campaign && Player && Player->IsLocalController() && Player->IsA<AMapCameraPlayerController>();

	// Tests and headless runs must go straight into the run: there is nobody to press Play.
	Context.bHeadless = GIsAutomationTesting || IsRunningCommandlet() || IsRunningDedicatedServer() || !FApp::CanEverRender();

	return FMainMenuLogic::ShouldShowOnStart(Context);
}

void AGrantMoneyGameMode::BeginMainMenuGate()
{
	if (bMainMenuBlocking)
	{
		return;
	}

	bMainMenuBlocking = true;
	bMenuGateIgnoresSkip = FMainMenuLogic::IsSkipRequested();

	// Nothing spawns before the run starts, but a developer command could still hurt the player.
	if (const AActor* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (UHealthComponent* Health = PlayerPawn->FindComponentByClass<UHealthComponent>())
		{
			Health->AddInvulnerability(MainMenuInvulnerability);
		}
	}

	// If the world is already playing its level music, the menu's own music takes over.
	if (HasActorBegunPlay() && !MenuMusic.IsNull())
	{
		SwitchMusic(MenuMusic);
	}

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: the run waits for the main menu."));
}

void AGrantMoneyGameMode::EndMainMenuGate()
{
	if (!bMainMenuBlocking)
	{
		return;
	}

	bMainMenuBlocking = false;

	if (const AActor* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (UHealthComponent* Health = PlayerPawn->FindComponentByClass<UHealthComponent>())
		{
			Health->RemoveInvulnerability(MainMenuInvulnerability);
		}
	}

	if (AMapCameraPlayerController* PC = Cast<AMapCameraPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->HideMainMenu();
	}

	if (!MenuMusic.IsNull())
	{
		SwitchMusic(GetLevelMusic());
	}

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: main menu dismissed; the run may start."));

	// Usually the map and the player have been ready for a while, so the run starts right here. If not,
	// make sure something is still polling for it.
	UWorld* World = GetWorld();
	if (World && IsValid(RunController) && !RunController->HasStarted())
	{
		RunReadyChecks = 0;
		if (!World->GetTimerManager().IsTimerActive(RunReadyTimer))
		{
			World->GetTimerManager().SetTimer(RunReadyTimer, this, &AGrantMoneyGameMode::CheckRunReady, RunReadyPollSeconds, true);
		}

		CheckRunReady();
	}
}

EMainMenuStartResult AGrantMoneyGameMode::ApplyMainMenuChoice(FName LevelId, bool bCampaign)
{
	if (!bMainMenuBlocking)
	{
		return EMainMenuStartResult::Refused;
	}

	UGrantMoneyCampaign* Campaign = GetMenuCampaign();

	// What is loaded behind the menu is what the campaign says: InitGame built the world from it.
	const bool bNeedsTravel = Campaign && !LevelId.IsNone()
		&& FMainMenuLogic::NeedsTravel(Campaign->GetCurrentLevelId(), Campaign->IsCampaign(), LevelId, bCampaign);

	if (bNeedsTravel)
	{
		const bool bStarted = bCampaign ? Campaign->StartCampaignAt(LevelId) : Campaign->StartSingleLevel(LevelId);
		if (!bStarted)
		{
			UE_LOG(LogTemp, Warning, TEXT("GrantMoneyGameMode: the main menu chose '%s', which is not a known level."), *LevelId.ToString());
			return EMainMenuStartResult::Refused;
		}

		// Dismissed for the session, so the chosen level opens straight into its run. This world stays
		// held back: it is about to be replaced.
		Campaign->GetMenuSession().MarkDismissed();
		UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: main menu chose '%s' (%s); the map must be loaded again."), *LevelId.ToString(), bCampaign ? TEXT("campaign") : TEXT("on its own"));
		return EMainMenuStartResult::NeedsTravel;
	}

	if (Campaign)
	{
		Campaign->GetMenuSession().MarkDismissed();
	}

	EndMainMenuGate();
	return EMainMenuStartResult::StartedHere;
}

EMainMenuStartResult AGrantMoneyGameMode::StartRunFromMainMenu(FName LevelId, bool bCampaign)
{
	const EMainMenuStartResult Result = ApplyMainMenuChoice(LevelId, bCampaign);
	if (Result == EMainMenuStartResult::NeedsTravel)
	{
		UGrantMoneyCampaign::Travel(this);
	}

	return Result;
}

bool AGrantMoneyGameMode::PrepareReturnToMainMenu()
{
	UGrantMoneyCampaign* Campaign = GetMenuCampaign();
	if (!Campaign)
	{
		return false;
	}

	// The menu always comes up over the campaign's first level, with nothing carried: Play then needs
	// no second load.
	Campaign->GetMenuSession().RequestMenu();
	Campaign->StartCampaign();
	return true;
}

void AGrantMoneyGameMode::ReturnToMainMenu()
{
	if (!PrepareReturnToMainMenu())
	{
		UE_LOG(LogTemp, Warning, TEXT("GrantMoneyGameMode: there is no campaign (no game instance), so there is no main menu to return to."));
		return;
	}

	// The pause menu and the result screens pause the game; a paused world must be released before it is replaced.
	UGameplayStatics::SetGamePaused(this, false);
	UGrantMoneyCampaign::Travel(this);
}

TSoftObjectPtr<USoundBase> AGrantMoneyGameMode::GetCurrentMusic() const
{
	return (bMainMenuBlocking && !MenuMusic.IsNull()) ? MenuMusic : GetLevelMusic();
}

void AGrantMoneyGameMode::SwitchMusic(const TSoftObjectPtr<USoundBase>& Music)
{
	if (UGrantMoneyAudioSubsystem* Audio = UGrantMoneyAudioSubsystem::Get(this))
	{
		Audio->MusicDuckVolume = MusicDuckVolume;
		Audio->MusicDuckFadeSeconds = MusicDuckFadeSeconds;
		Audio->PlayMusic(Music, MusicFadeSeconds);
	}
}

void AGrantMoneyGameMode::HandleRunStateChanged(EGrantMoneyRunState OldState, EGrantMoneyRunState NewState)
{
	// The boss's arrival sound and music are handled by ABossEncounter, which takes the music over from here.

	if (NewState == EGrantMoneyRunState::PortalPhase)
	{
		// The boss is dead but the level is not over (SCRUM-X5): the level music comes back and the portal appears.
		SwitchMusic(GetLevelMusic());
		if (SpawnPortal())
		{
			UGameplayHudWidget::ShowMessage(this, TEXT("A portal has opened  -  stand in its circle to charge it"), 5.0f);
		}
		return;
	}

	// LevelComplete is driven by HandlePortalEntered, which asked for it; only Won and Lost end on a result screen.
	if (!FRunUiPolicy::ShowsResultScreen(NewState))
	{
		return;
	}

	const bool bWon = NewState == EGrantMoneyRunState::Won;

	// The music gives way to the result sound, which plays even though the game is about to be paused.
	SwitchMusic(TSoftObjectPtr<USoundBase>());
	GrantMoneyAudio::Play2D(this, bWon ? VictorySound : GameOverSound);

	ShowRunResult(bWon);
}

void AGrantMoneyGameMode::ShowRunResult(bool bWon)
{
	AMapCameraPlayerController* PC = Cast<AMapCameraPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	if (!PC)
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: no MapCameraPlayerController to show the result screen on."));
		return;
	}

	const AGrantMoneyPlayerCharacter* PlayerCharacter = Cast<AGrantMoneyPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const float Experience = PlayerCharacter ? PlayerCharacter->GetExperience() : 0.0f;
	const float LevelSeconds = IsValid(RunController) ? RunController->GetElapsedSeconds() : 0.0f;

	// A run of several levels reports its totals (SCRUM-X5); a single level reads exactly as in Module 3.
	float TotalSeconds = LevelSeconds;
	int32 LevelNumber = 1;
	int32 LevelCount = 1;
	int32 LevelsCleared = bWon ? 1 : 0;
	if (UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(this))
	{
		TotalSeconds = Campaign->GetProgress().GetTotalSurvivalSeconds(LevelSeconds);
		if (bWon)
		{
			Campaign->RecordLevelCleared(LevelSeconds);
		}

		LevelNumber = Campaign->GetLevelNumber();
		LevelCount = Campaign->GetLevelCount();
		LevelsCleared = Campaign->GetLevelsCleared();
	}

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: run %s on level %d/%d at %.1f s survived in total, %.0f XP; showing the %s screen."),
		bWon ? TEXT("won") : TEXT("lost"), LevelNumber, LevelCount, TotalSeconds, Experience, bWon ? TEXT("Victory") : TEXT("Game Over"));

	PC->ShowRunResultLines(bWon,
		FRunHudFormat::FormatResultTimeLine(TotalSeconds, LevelNumber, LevelCount, LevelsCleared, bWon),
		FRunHudFormat::FormatResultXpLine(Experience, TotalSeconds, LevelCount));
}

APortal* AGrantMoneyGameMode::SpawnPortal()
{
	if (IsValid(Portal))
	{
		return Portal;
	}

	UWorld* World = GetWorld();
	if (!World || !PortalClass)
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: no PortalClass, so the portal cannot appear."));
		return nullptr;
	}

	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Origin = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;

	// Fallback: under the player, if the map gives no better answer.
	FVector Location = Origin;

	FSpawnArena Arena;
	if (FSpawnArena::FromRenderer(ATileMapRenderer::Find(World), Arena))
	{
		Location.Z = Arena.GetGroundZAt(Origin);

		// Room for the whole charging zone where the map has it; a smaller footprint on a cramped map.
		const float ZoneRadius = PortalClass->GetDefaultObject<APortal>()->ChargeRadius;
		TArray<FVector> Candidates;
		FPortalPlacement::GatherCandidates(Arena, Origin, ZoneRadius, Candidates);
		if (Candidates.IsEmpty())
		{
			FPortalPlacement::GatherCandidates(Arena, Origin, 100.0f, Candidates);
		}

		// Skip spots where a prop or a totem stands. A few tries is plenty: most of the map is open ground.
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GrantMoneyPortalSpawn), false);
		for (int32 Attempt = 0; Attempt < 16 && !Candidates.IsEmpty(); ++Attempt)
		{
			FVector Candidate;
			if (!FPortalPlacement::Choose(Candidates, Origin, PortalMinDistance, PortalMaxDistance, FMath::FRand(), Candidate))
			{
				break;
			}

			if (!World->OverlapAnyTestByObjectType(Candidate + FVector(0.0, 0.0, 130.0), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(80.0f), QueryParams))
			{
				Location = Candidate;
				break;
			}

			Candidates.RemoveSingleSwap(Candidate);
		}
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Portal = World->SpawnActor<APortal>(PortalClass, FTransform(Location), SpawnParams);
	if (!IsValid(Portal))
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyGameMode: the portal could not be spawned."));
		return nullptr;
	}

	Portal->OnEntered.AddUniqueDynamic(this, &AGrantMoneyGameMode::HandlePortalEntered);
	UE_LOG(LogTemp, Log, TEXT("GrantMoneyGameMode: portal spawned at %s, %.0f cm from the player."), *Location.ToCompactString(), FVector::Dist2D(Location, Origin));
	return Portal;
}

void AGrantMoneyGameMode::HandlePortalEntered(APortal* EnteredPortal, AActor* Traveller)
{
	// LevelComplete is final and can only follow PortalPhase, so this runs once per level, and never for
	// a player who died in the same tick.
	if (!IsValid(RunController) || !RunController->RequestLevelComplete())
	{
		return;
	}

	// The player is on their way: nothing may hurt them or move them until the next level loads.
	if (Traveller)
	{
		if (UHealthComponent* Health = Traveller->FindComponentByClass<UHealthComponent>())
		{
			Health->AddInvulnerability(TEXT("Portal"));
		}

		if (ACharacter* Character = Cast<ACharacter>(Traveller))
		{
			Character->GetCharacterMovement()->StopMovementImmediately();
			Character->GetCharacterMovement()->DisableMovement();
		}
	}

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetIgnoreMoveInput(true);
		if (PC->PlayerCameraManager && PortalTransitionSeconds > 0.0f)
		{
			PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, PortalTransitionSeconds, FLinearColor::Black, false, true);
		}
	}

	UWorld* World = GetWorld();
	if (World && PortalTransitionSeconds > 0.0f)
	{
		World->GetTimerManager().SetTimer(PortalTransitionTimer, this, &AGrantMoneyGameMode::FinishLevelTransition, PortalTransitionSeconds, false);
	}
	else
	{
		FinishLevelTransition();
	}
}

void AGrantMoneyGameMode::FinishLevelTransition()
{
	if (TravelToNextLevel())
	{
		return;
	}

	// A portal on a level with nothing after it (only possible with GrantMoney.SpawnPortal): the run ends
	// here as a win, on a screen that is not faded out.
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StopCameraFade();
		}
	}

	SwitchMusic(TSoftObjectPtr<USoundBase>());
	GrantMoneyAudio::Play2D(this, VictorySound);
	ShowRunResult(true);
}

bool AGrantMoneyGameMode::TravelToNextLevel()
{
	UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(this);
	if (!Campaign || Campaign->IsFinalLevel())
	{
		return false;
	}

	// The player first, then the move: AdvanceToNextLevel keeps what was captured for the next level's player.
	Campaign->CapturePlayer(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Campaign->AdvanceToNextLevel(IsValid(RunController) ? RunController->GetElapsedSeconds() : 0.0f))
	{
		return false;
	}

	UGrantMoneyCampaign::Travel(this);
	return true;
}
