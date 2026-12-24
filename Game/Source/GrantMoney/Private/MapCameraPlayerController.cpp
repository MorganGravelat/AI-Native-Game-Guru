// Fill out your copyright notice in the Description page of Project Settings.


#include "MapCameraPlayerController.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Components/Button.h"
#include "GameOverWidget.h"
#include "GrantMoneyCampaign.h"
#include "GrantMoneyGameMode.h"
#include "GrantMoneyLevelSelection.h"
#include "GrantMoneyPlayerCharacter.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "LevelUpWidget.h"
#include "MainMenuLogic.h"
#include "MainMenuWidget.h"
#include "MapCameraPawn.h"
#include "PauseMenuWidget.h"
#include "RunController.h"
#include "RunHUD.h"
#include "RunHudFormat.h"
#include "RunUiPolicy.h"
#include "TotemOfferComponent.h"
#include "TotemOfferWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "UpgradeComponent.h"

namespace
{
	// The keys Context maps to Action, in mapping order. Read from the context itself, so it works before
	// the input system has rebuilt its mappings (which happens a frame after the context is added).
	TArray<FKey> KeysMappedIn(const UInputMappingContext* Context, const UInputAction* Action)
	{
		TArray<FKey> Keys;
		if (Context && Action)
		{
			for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
			{
				if (Mapping.Action == Action)
				{
					Keys.AddUnique(Mapping.Key);
				}
			}
		}
		return Keys;
	}
}

AMapCameraPlayerController::AMapCameraPlayerController()
{
	MainMenuKeys = { EKeys::M, EKeys::Gamepad_Special_Left };

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> ContextFinder(TEXT("/Game/Input/IMC_MapCamera.IMC_MapCamera"));

	if (ContextFinder.Succeeded())
	{
		MapCameraMappingContext = ContextFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> PauseActionFinder(TEXT("/Game/Input/IA_Pause.IA_Pause"));
	static ConstructorHelpers::FClassFinder<UPauseMenuWidget> PauseMenuFinder(TEXT("/Game/UI/WBP_PauseMenu"));
	static ConstructorHelpers::FClassFinder<UGameOverWidget> GameOverFinder(TEXT("/Game/UI/WBP_GameOver"));
	static ConstructorHelpers::FClassFinder<ULevelUpWidget> LevelUpFinder(TEXT("/Game/UI/WBP_LevelUp"));
	static ConstructorHelpers::FObjectFinder<UInputAction> TurnActionFinder(TEXT("/Game/Input/IA_CameraTurn.IA_CameraTurn"));
	static ConstructorHelpers::FObjectFinder<UInputAction> LookUpActionFinder(TEXT("/Game/Input/IA_CameraLookUp.IA_CameraLookUp"));
	static ConstructorHelpers::FObjectFinder<UInputAction> ZoomActionFinder(TEXT("/Game/Input/IA_CameraZoom.IA_CameraZoom"));

	if (PauseActionFinder.Succeeded())
	{
		PauseAction = PauseActionFinder.Object;
	}

	if (PauseMenuFinder.Succeeded())
	{
		PauseMenuWidgetClass = PauseMenuFinder.Class;
	}

	if (GameOverFinder.Succeeded())
	{
		GameOverWidgetClass = GameOverFinder.Class;
	}

	if (LevelUpFinder.Succeeded())
	{
		LevelUpWidgetClass = LevelUpFinder.Class;
	}

	if (TurnActionFinder.Succeeded()) { CameraTurnAction = TurnActionFinder.Object; }
	if (LookUpActionFinder.Succeeded()) { CameraLookUpAction = LookUpActionFinder.Object; }
	if (ZoomActionFinder.Succeeded()) { CameraZoomAction = ZoomActionFinder.Object; }
}

void AMapCameraPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		// Mouse drives yaw/pitch, so capture it and hide the cursor.
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());

		// The game mode decided, when this player joined, whether the run waits for the main menu
		// (SCRUM-X6). The menu is shown from here rather than from there because this BeginPlay would
		// otherwise put the input mode straight back to game-only.
		const UWorld* World = GetWorld();
		const AGrantMoneyGameMode* GameMode = World ? World->GetAuthGameMode<AGrantMoneyGameMode>() : nullptr;
		if (GameMode && GameMode->IsMainMenuBlocking())
		{
			ShowMainMenu();
		}
	}
}

void AMapCameraPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (bMainMenuShowing)
	{
		TickMainMenu(DeltaTime);
	}
}

void AMapCameraPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (!MapCameraMappingContext)
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: IMC_MapCamera is not set."));
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(MapCameraMappingContext, MappingContextPriority);
	}

	// Pause lives on the controller, not the Pawn, so it keeps working if the Pawn changes.
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);

	if (!EnhancedInput)
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: InputComponent is not an EnhancedInputComponent."));
		return;
	}

	if (PauseAction)
	{
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AMapCameraPlayerController::TogglePauseMenu);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: IA_Pause is not set."));
	}

	// Camera input also lives on the controller, because the camera pawn is not possessed.
	if (CameraTurnAction)
	{
		EnhancedInput->BindAction(CameraTurnAction, ETriggerEvent::Triggered, this, &AMapCameraPlayerController::HandleCameraTurn);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: IA_CameraTurn is not set."));
	}

	if (CameraLookUpAction)
	{
		EnhancedInput->BindAction(CameraLookUpAction, ETriggerEvent::Triggered, this, &AMapCameraPlayerController::HandleCameraLookUp);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: IA_CameraLookUp is not set."));
	}

	if (CameraZoomAction)
	{
		EnhancedInput->BindAction(CameraZoomAction, ETriggerEvent::Triggered, this, &AMapCameraPlayerController::HandleCameraZoom);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: IA_CameraZoom is not set."));
	}

	// "Back to the main menu" (SCRUM-X6): a runtime action, like the player's jump and dash, so no input
	// asset is needed. It must trigger while paused: both screens it works on pause the game.
	if (!MainMenuShortcutAction)
	{
		MainMenuShortcutAction = NewObject<UInputAction>(this, TEXT("IA_MainMenu_Runtime"), RF_Transient);
		MainMenuShortcutAction->bTriggerWhenPaused = true;
	}

	if (!MainMenuShortcutContext)
	{
		MainMenuShortcutContext = NewObject<UInputMappingContext>(this, NAME_None, RF_Transient);
		for (const FKey& Key : MainMenuKeys)
		{
			if (Key.IsValid())
			{
				MainMenuShortcutContext->MapKey(MainMenuShortcutAction, Key);
			}
		}
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (!Subsystem->HasMappingContext(MainMenuShortcutContext))
		{
			Subsystem->AddMappingContext(MainMenuShortcutContext, MappingContextPriority + 2);
		}
	}

	EnhancedInput->BindAction(MainMenuShortcutAction, ETriggerEvent::Started, this, &AMapCameraPlayerController::HandleMainMenuShortcut);
}

AMapCameraPawn* AMapCameraPlayerController::GetForwardedCameraPawn() const
{
	AMapCameraPawn* CameraPawn = Cast<AMapCameraPawn>(GetViewTarget());

	// A possessed camera pawn binds and handles its own input.
	return (CameraPawn && CameraPawn != GetPawn()) ? CameraPawn : nullptr;
}

void AMapCameraPlayerController::HandleCameraTurn(const FInputActionValue& Value)
{
	// The menu owns the mouse, and the camera is circling by itself.
	if (bMainMenuShowing)
	{
		return;
	}

	if (AMapCameraPawn* CameraPawn = GetForwardedCameraPawn())
	{
		CameraPawn->AddCameraYaw(Value.Get<float>());
	}
}

void AMapCameraPlayerController::HandleCameraLookUp(const FInputActionValue& Value)
{
	// The menu owns the mouse, and the camera is circling by itself.
	if (bMainMenuShowing)
	{
		return;
	}

	if (AMapCameraPawn* CameraPawn = GetForwardedCameraPawn())
	{
		CameraPawn->AddCameraPitch(Value.Get<float>());
	}
}

void AMapCameraPlayerController::HandleCameraZoom(const FInputActionValue& Value)
{
	// The menu owns the mouse, and the camera is circling by itself.
	if (bMainMenuShowing)
	{
		return;
	}

	if (AMapCameraPawn* CameraPawn = GetForwardedCameraPawn())
	{
		CameraPawn->AddCameraZoom(Value.Get<float>());
	}
}

void AMapCameraPlayerController::TogglePauseMenu()
{
	const bool bPauseMenuOpen = IsValid(PauseMenuWidget) && PauseMenuWidget->IsInViewport();

	if (bPauseMenuOpen)
	{
		ResumeFromPauseMenu();
	}
	else if (FRunUiPolicy::CanOpenPauseMenu(IsRunFinished(), IsChoiceShowing(), bMainMenuShowing))
	{
		OpenPauseMenu();
	}
}

bool AMapCameraPlayerController::IsLevelUpShowing() const
{
	return IsValid(LevelUpWidget) && LevelUpWidget->IsInViewport();
}

bool AMapCameraPlayerController::IsChoiceShowing() const
{
	return IsLevelUpShowing() || (IsValid(TotemOfferWidget) && TotemOfferWidget->IsInViewport());
}

bool AMapCameraPlayerController::IsRunFinished() const
{
	if (bResultShown)
	{
		return true;
	}

	const ARunController* Run = ARunController::Find(GetWorld());
	return Run && FRunUiPolicy::IsTerminal(Run->GetState());
}

void AMapCameraPlayerController::ResumeFromPauseMenu()
{
	if (FRunUiPolicy::CanResumeFromPauseMenu(IsRunFinished(), IsChoiceShowing()))
	{
		ClosePauseMenu();
	}
}

void AMapCameraPlayerController::ShowGameOver(float SurvivalSeconds, float Experience)
{
	ShowRunResultLines(false, FRunHudFormat::FormatResultTimeLine(SurvivalSeconds, 1, 1, 0, false), FRunHudFormat::FormatResultXpLine(Experience, SurvivalSeconds, 1));
}

void AMapCameraPlayerController::ShowVictory(float SurvivalSeconds, float Experience)
{
	ShowRunResultLines(true, FRunHudFormat::FormatResultTimeLine(SurvivalSeconds, 1, 1, 1, true), FRunHudFormat::FormatResultXpLine(Experience, SurvivalSeconds, 1));
}

void AMapCameraPlayerController::ShowRunResultLines(bool bWon, const FString& TimeLine, const FString& XpLine)
{
	if (bWon)
	{
		// WBP_GameOver doubles as the Victory screen unless a dedicated class is assigned.
		ShowRunResult(VictoryWidgetClass ? VictoryWidgetClass : GameOverWidgetClass, FText::FromString(TEXT("Victory!")), TimeLine, XpLine);
	}
	else
	{
		ShowRunResult(GameOverWidgetClass, FText::FromString(TEXT("Game Over")), TimeLine, XpLine);
	}
}

void AMapCameraPlayerController::ShowRunResult(TSubclassOf<UGameOverWidget> WidgetClass, const FText& Title, const FString& TimeLine, const FString& XpLine)
{
	if (!WidgetClass)
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: the result screen class (WBP_GameOver) is not set."));
		return;
	}

	// The run just ended. From here on nothing but Restart and Quit may change the pause or the input mode.
	bResultShown = true;

	// A pause menu or a level-up choice open over the result screen would be confusing, and either could
	// otherwise hand control back to the game.
	ClosePauseMenu();
	if (IsValid(LevelUpWidget))
	{
		LevelUpWidget->RemoveFromParent();
	}
	if (IsValid(TotemOfferWidget))
	{
		TotemOfferWidget->RemoveFromParent();
	}

	// A run ends once, so this is created once; a repeated call just refreshes the text.
	if (!IsValid(GameOverWidget))
	{
		GameOverWidget = CreateWidget<UGameOverWidget>(this, WidgetClass);
	}

	if (!GameOverWidget)
	{
		return;
	}

	GameOverWidget->SetResultLines(TimeLine, XpLine, Title);

	if (!GameOverWidget->IsInViewport())
	{
		GameOverWidget->AddToViewport(ResultZOrder);
	}

	// Same mechanism the pause menu uses: pausing also freezes the player's movement and weapon timer,
	// every enemy's pursuit and contact damage, spawning, and pickups flying in, because none of those
	// tick or run timers while the world is paused.
	UGameplayStatics::SetGamePaused(this, true);
	bShowMouseCursor = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(GameOverWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	UpdateMainMenuHint();
}

void AMapCameraPlayerController::ShowLevelUpChoice(UUpgradeComponent* InUpgrades)
{
	// A finished run is final: a late choice (for example XP collected on the frame the player died) must
	// neither cover the result screen nor take its input.
	if (!FRunUiPolicy::CanShowLevelUp(IsRunFinished()))
	{
		return;
	}

	if (!LevelUpWidgetClass)
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: WBP_LevelUp class is not set."));
		return;
	}

	// A level-up choice forces a decision; a pause menu open over it would be confusing.
	ClosePauseMenu();

	if (!IsValid(LevelUpWidget))
	{
		LevelUpWidget = CreateWidget<ULevelUpWidget>(this, LevelUpWidgetClass);
	}

	if (!LevelUpWidget)
	{
		return;
	}

	// A totem menu opened in the same frame waits its turn (HideLevelUpChoice brings it back).
	if (IsValid(TotemOfferWidget))
	{
		TotemOfferWidget->RemoveFromParent();
	}

	// Every call, not only the first: the player (and with it the upgrade component) can be replaced
	// while this controller and its widget live on, and the widget must never answer a stale component.
	LevelUpWidget->SetUpgradeComponent(InUpgrades);

	// Each call (including the second, third, ... of several queued choices) re-reads the component's
	// current options, since they can differ from one choice to the next.
	LevelUpWidget->RefreshOptions();

	if (!LevelUpWidget->IsInViewport())
	{
		LevelUpWidget->AddToViewport(LevelUpZOrder);
	}

	// Same mechanism as the pause menu and the Game Over screen: pausing also suspends combat, the run
	// timer and any timer-driven temporary effect, since none of those tick or run timers while paused.
	UGameplayStatics::SetGamePaused(this, true);
	bShowMouseCursor = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(LevelUpWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void AMapCameraPlayerController::HideLevelUpChoice()
{
	if (IsValid(LevelUpWidget))
	{
		LevelUpWidget->RemoveFromParent();
	}

	// If the run finished meanwhile the result screen owns the pause and the input mode; resuming here
	// would restart combat behind it.
	const bool bTotemOfferWaiting = TotemOfferSource.IsValid() && TotemOfferSource->IsOfferActive();
	if (!FRunUiPolicy::ShouldReturnToGameplayAfterLevelUp(IsRunFinished(), bTotemOfferWaiting))
	{
		// Refused if the run is finished.
		if (bTotemOfferWaiting)
		{
			ShowTotemOffer(TotemOfferSource.Get());
		}
		return;
	}

	UGameplayStatics::SetGamePaused(this, false);
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
}

void AMapCameraPlayerController::ShowTotemOffer(UTotemOfferComponent* InOffers)
{
	TotemOfferSource = InOffers;
	if (!InOffers || !FRunUiPolicy::CanShowTotemOffer(IsRunFinished(), IsLevelUpShowing()))
	{
		return;
	}

	ClosePauseMenu();

	if (!IsValid(TotemOfferWidget))
	{
		TotemOfferWidget = CreateWidget<UTotemOfferWidget>(this, TotemOfferWidgetClass ? TotemOfferWidgetClass.Get() : UTotemOfferWidget::StaticClass());
	}

	if (!TotemOfferWidget)
	{
		return;
	}

	TotemOfferWidget->SetOfferComponent(InOffers);
	if (!TotemOfferWidget->IsInViewport())
	{
		TotemOfferWidget->AddToViewport(TotemOfferZOrder);
	}

	UGameplayStatics::SetGamePaused(this, true);
	bShowMouseCursor = true;

	// Focus goes to the menu, not to a card: see UTotemOfferWidget.
	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(TotemOfferWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
}

void AMapCameraPlayerController::HideTotemOffer()
{
	if (IsValid(TotemOfferWidget))
	{
		TotemOfferWidget->RemoveFromParent();
	}

	if (IsRunFinished() || IsLevelUpShowing())
	{
		return;
	}

	UGameplayStatics::SetGamePaused(this, false);
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
}

void AMapCameraPlayerController::OpenPauseMenu()
{
	if (!PauseMenuWidgetClass)
	{
		UE_LOG(LogTemp, Error, TEXT("MapCameraPlayerController: WBP_PauseMenu class is not set."));
		return;
	}

	if (!IsValid(PauseMenuWidget))
	{
		PauseMenuWidget = CreateWidget<UPauseMenuWidget>(this, PauseMenuWidgetClass);
	}

	if (!PauseMenuWidget)
	{
		return;
	}

	PauseMenuWidget->AddToViewport(PauseMenuZOrder);
	UGameplayStatics::SetGamePaused(this, true);
	bShowMouseCursor = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(PauseMenuWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	UpdateMainMenuHint();
}

void AMapCameraPlayerController::ClosePauseMenu()
{
	// Nothing to undo if the menu is not open; in particular this must not unpause a game that a
	// level-up choice or the result screen is holding paused.
	if (!IsValid(PauseMenuWidget) || !PauseMenuWidget->IsInViewport())
	{
		return;
	}

	PauseMenuWidget->RemoveFromParent();
	UGameplayStatics::SetGamePaused(this, false);
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());

	UpdateMainMenuHint();
}

// ---------------------------------------------------------------------------------------------------------------
// Main menu (SCRUM-X6)
// ---------------------------------------------------------------------------------------------------------------

void AMapCameraPlayerController::ShowMainMenu()
{
	if (!IsLocalPlayerController())
	{
		return;
	}

	// Nothing else may be open under the menu.
	ClosePauseMenu();

	if (!IsValid(MainMenuWidget))
	{
		MainMenuWidget = CreateWidget<UMainMenuWidget>(this, MainMenuWidgetClass ? MainMenuWidgetClass.Get() : UMainMenuWidget::StaticClass());
		if (!MainMenuWidget)
		{
			return;
		}

		MainMenuWidget->OnLevelChosen.AddUObject(this, &AMapCameraPlayerController::HandleMainMenuLevelChosen);
		MainMenuWidget->OnQuitChosen.AddUObject(this, &AMapCameraPlayerController::HandleMainMenuQuitChosen);
	}

	// The level list comes from the level definitions, in the campaign's order.
	TArray<FMainMenuLevelEntry> Entries;
	if (const UGrantMoneyLevelSelection* Selection = UGrantMoneyLevelSelection::Get(this))
	{
		const UGrantMoneyCampaign* Campaign = UGrantMoneyCampaign::Get(this);
		Entries = FMainMenuLogic::BuildLevelEntries(Selection->GetDefinitions(), Campaign ? Campaign->GetLevelOrder() : UGrantMoneyCampaign::MakeDefaultLevelOrder());
	}

	MainMenuWidget->SetLevelEntries(Entries);
	MainMenuWidget->SetControlsHint(BuildControlsHint());
	MainMenuWidget->SetIsEnabled(true);

	if (!MainMenuWidget->IsInViewport())
	{
		MainMenuWidget->AddToViewport(MainMenuZOrder);
	}

	MainMenuWidget->ShowRootPanel();
	bMainMenuShowing = true;

	// The same state TickMainMenu keeps: applied at once so not even one frame of play slips through.
	TickMainMenu(0.0f);

	bShowMouseCursor = true;

	// Game and UI, like the other screens: the buttons get the keyboard and gamepad, and the console key
	// still reaches the game. Focus starts on Play.
	FInputModeGameAndUI InputMode;
	const UButton* DefaultButton = MainMenuWidget->GetDefaultButton();
	const TSharedPtr<SWidget> ButtonWidget = DefaultButton ? DefaultButton->GetCachedWidget() : nullptr;
	InputMode.SetWidgetToFocus(ButtonWidget.IsValid() ? ButtonWidget : TSharedPtr<SWidget>(MainMenuWidget->TakeWidget()));
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);

	UpdateMainMenuHint();
}

void AMapCameraPlayerController::HideMainMenu()
{
	if (!bMainMenuShowing)
	{
		return;
	}

	bMainMenuShowing = false;

	if (IsValid(MainMenuWidget))
	{
		MainMenuWidget->RemoveFromParent();
	}

	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->EnableInput(this);
	}

	if (ARunHUD* RunHud = Cast<ARunHUD>(GetHUD()))
	{
		RunHud->SetGameplayHudVisible(true);
	}

	// The camera goes back to where the player left it, so the run always starts from the same view.
	if (bHasCameraRotationBeforeMenu)
	{
		if (AMapCameraPawn* CameraPawn = GetForwardedCameraPawn())
		{
			CameraPawn->SetActorRotation(CameraRotationBeforeMenu);
		}

		bHasCameraRotationBeforeMenu = false;
	}

	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
}

void AMapCameraPlayerController::TickMainMenu(float DeltaTime)
{
	// The player stands still behind the menu: no moving, jumping or dashing.
	APawn* ControlledPawn = GetPawn();
	if (ControlledPawn && ControlledPawn->InputEnabled())
	{
		ControlledPawn->DisableInput(this);
	}

	ARunHUD* RunHud = Cast<ARunHUD>(GetHUD());
	if (RunHud && RunHud->IsGameplayHudVisible())
	{
		RunHud->SetGameplayHudVisible(false);
	}

	if (AMapCameraPawn* CameraPawn = GetForwardedCameraPawn())
	{
		if (!bHasCameraRotationBeforeMenu)
		{
			CameraRotationBeforeMenu = CameraPawn->GetActorRotation();
			bHasCameraRotationBeforeMenu = true;
		}

		if (!FMath::IsNearlyZero(MainMenuOrbitDegreesPerSecond) && DeltaTime > 0.0f)
		{
			CameraPawn->AddActorWorldRotation(FRotator(0.0f, MainMenuOrbitDegreesPerSecond * DeltaTime, 0.0f));
		}
	}
}

FString AMapCameraPlayerController::BuildControlsHint() const
{
	TArray<FKey> MoveKeys;
	TArray<FKey> JumpKeys;
	TArray<FKey> DashKeys;
	TArray<FKey> SlideKeys;

	// The live player if there is one, else the class defaults: the keys are the same.
	const AGrantMoneyPlayerCharacter* PlayerCharacter = Cast<AGrantMoneyPlayerCharacter>(GetPawn());
	if (!PlayerCharacter)
	{
		PlayerCharacter = GetDefault<AGrantMoneyPlayerCharacter>();
	}

	if (PlayerCharacter)
	{
		MoveKeys = KeysMappedIn(MapCameraMappingContext, PlayerCharacter->GetMoveAction());
		JumpKeys = PlayerCharacter->GetJumpKeys();
		DashKeys = PlayerCharacter->GetDashKeys();
		SlideKeys = PlayerCharacter->GetSlideKeys();
	}

	return FMainMenuLogic::FormatControlsHint(MoveKeys, JumpKeys, DashKeys, KeysMappedIn(MapCameraMappingContext, PauseAction), SlideKeys);
}

void AMapCameraPlayerController::HandleMainMenuLevelChosen(const FMainMenuLevelEntry& Entry)
{
	UWorld* World = GetWorld();
	AGrantMoneyGameMode* GameMode = World ? World->GetAuthGameMode<AGrantMoneyGameMode>() : nullptr;
	if (!GameMode)
	{
		// No game mode to hold a run back (a custom setup): the menu just goes away.
		HideMainMenu();
		return;
	}

	// StartedHere closes the menu through the game mode. NeedsTravel leaves it up for the moment the map
	// takes to reload, but dead, so a second click cannot choose again.
	if (GameMode->StartRunFromMainMenu(Entry.LevelId, Entry.bCampaign) == EMainMenuStartResult::NeedsTravel && IsValid(MainMenuWidget))
	{
		MainMenuWidget->SetIsEnabled(false);
	}
}

void AMapCameraPlayerController::HandleMainMenuQuitChosen()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

bool AMapCameraPlayerController::CanReturnToMainMenu() const
{
	const bool bPauseMenuOpen = IsValid(PauseMenuWidget) && PauseMenuWidget->IsInViewport();
	return FRunUiPolicy::CanReturnToMainMenu(bPauseMenuOpen, bResultShown, bMainMenuShowing);
}

void AMapCameraPlayerController::ReturnToMainMenu()
{
	if (!CanReturnToMainMenu())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (AGrantMoneyGameMode* GameMode = World ? World->GetAuthGameMode<AGrantMoneyGameMode>() : nullptr)
	{
		GameMode->ReturnToMainMenu();
	}
}

void AMapCameraPlayerController::HandleMainMenuShortcut()
{
	ReturnToMainMenu();
}

void AMapCameraPlayerController::UpdateMainMenuHint()
{
	const FString Hint = FMainMenuLogic::FormatReturnHint(MainMenuKeys);
	const bool bWanted = bShowMainMenuHint && !Hint.IsEmpty() && CanReturnToMainMenu() && IsLocalPlayerController();

	if (!bWanted)
	{
		if (IsValid(MainMenuHintWidget))
		{
			MainMenuHintWidget->RemoveFromParent();
		}
		return;
	}

	if (!IsValid(MainMenuHintWidget))
	{
		MainMenuHintWidget = CreateWidget<UMainMenuHintWidget>(this, UMainMenuHintWidget::StaticClass());
	}

	if (MainMenuHintWidget)
	{
		MainMenuHintWidget->SetHint(Hint);
		if (!MainMenuHintWidget->IsInViewport())
		{
			MainMenuHintWidget->AddToViewport(MainMenuHintZOrder);
		}
	}
}
