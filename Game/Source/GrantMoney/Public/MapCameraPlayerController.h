// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MapCameraPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class UPauseMenuWidget;
class UGameOverWidget;
class UMainMenuWidget;
class UMainMenuHintWidget;
struct FMainMenuLevelEntry;
class ULevelUpWidget;
class UTotemOfferComponent;
class UTotemOfferWidget;
class UUpgradeComponent;
class AMapCameraPawn;
struct FInputActionValue;

/**
 * Registers the map camera input mapping context for the local player and
 * owns the pause menu toggle. It also forwards camera turn, look and zoom
 * input to the view-target camera pawn while a different pawn is possessed.
 *
 * Main menu (SCRUM-X6): it also shows the C++ main menu (UMainMenuWidget) when the game mode is holding
 * the run back for it, and takes the menu's state with it: cursor shown, the player's own input off,
 * the gameplay HUD hidden, the camera slowly circling the player. The menu's choice goes to
 * AGrantMoneyGameMode. From the pause menu and the result screens, the Main Menu shortcut (M by default)
 * goes back to the menu.
 */
UCLASS()
class GRANTMONEY_API AMapCameraPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMapCameraPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	// Defaults to /Game/Input/IMC_MapCamera.
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputMappingContext> MapCameraMappingContext;

	UPROPERTY(EditAnywhere, Category = "Input")
	int32 MappingContextPriority = 0;

	// Defaults to /Game/Input/IA_Pause. Must have Trigger When Paused enabled.
	UPROPERTY(EditAnywhere, Category = "Pause")
	TObjectPtr<UInputAction> PauseAction;

	// Defaults to /Game/UI/WBP_PauseMenu.
	UPROPERTY(EditAnywhere, Category = "Pause")
	TSubclassOf<UPauseMenuWidget> PauseMenuWidgetClass;

	// Defaults to /Game/UI/WBP_GameOver.
	UPROPERTY(EditAnywhere, Category = "GameOver")
	TSubclassOf<UGameOverWidget> GameOverWidgetClass;

	// Optional separate Victory screen (a child of UGameOverWidget with the same widget names). Leave empty to
	// reuse WBP_GameOver, whose optional ResultTitleText then reads "Victory!".
	UPROPERTY(EditAnywhere, Category = "GameOver")
	TSubclassOf<UGameOverWidget> VictoryWidgetClass;

	// Defaults to /Game/UI/WBP_LevelUp.
	UPROPERTY(EditAnywhere, Category = "LevelUp")
	TSubclassOf<ULevelUpWidget> LevelUpWidgetClass;

	// The menu a charged totem opens. Empty uses UTotemOfferWidget itself, which is built in C++.
	UPROPERTY(EditAnywhere, Category = "Totem")
	TSubclassOf<UTotemOfferWidget> TotemOfferWidgetClass;

	// Camera actions forwarded to the view-target camera pawn.
	// Default to /Game/Input/IA_CameraTurn, IA_CameraLookUp and IA_CameraZoom.
	UPROPERTY(EditAnywhere, Category = "Camera|Input")
	TObjectPtr<UInputAction> CameraTurnAction;

	UPROPERTY(EditAnywhere, Category = "Camera|Input")
	TObjectPtr<UInputAction> CameraLookUpAction;

	UPROPERTY(EditAnywhere, Category = "Camera|Input")
	TObjectPtr<UInputAction> CameraZoomAction;

	// The main menu to show. Empty uses UMainMenuWidget itself, which is built in C++; a Blueprint child
	// can change its title, texts, backdrop colour and click sound.
	UPROPERTY(EditAnywhere, Category = "Main Menu")
	TSubclassOf<UMainMenuWidget> MainMenuWidgetClass;

	// How fast the camera circles the player behind the main menu. 0 keeps it still.
	UPROPERTY(EditAnywhere, Category = "Main Menu", meta = (Units = "deg"))
	float MainMenuOrbitDegreesPerSecond = 4.0f;

	// Keys that go back to the main menu from the pause menu and the Game Over / Victory screen. Mapped
	// at runtime, so no input asset is involved. Empty turns the shortcut off.
	UPROPERTY(EditAnywhere, Category = "Main Menu")
	TArray<FKey> MainMenuKeys;

	// Shows "M  -  Main Menu" at the bottom of the screen while the shortcut is available.
	UPROPERTY(EditAnywhere, Category = "Main Menu")
	bool bShowMainMenuHint = true;

public:
	// Shows the main menu (creating it the first time) over the live level: cursor on, the pawn's input
	// off, the gameplay HUD hidden. The game mode calls this when it is holding the run back for the
	// menu; nothing here pauses the world. Safe to call again.
	void ShowMainMenu();

	// Takes the menu away and gives the game back to the player: pawn input on, HUD shown, cursor captured,
	// the camera back where it was before it started circling.
	void HideMainMenu();

	bool IsMainMenuShowing() const { return bMainMenuShowing; }
	UMainMenuWidget* GetMainMenuWidget() const { return MainMenuWidget; }

	// True while "back to the main menu" is offered: the pause menu is open or a result screen is showing.
	bool CanReturnToMainMenu() const;

	// Ends this run and goes back to the main menu (a fresh campaign on its first level, map reloaded),
	// if CanReturnToMainMenu. What the shortcut and an optional Main Menu button on those screens call.
	void ReturnToMainMenu();

	// "Move: W A S D    Jump: Space Bar    Dash: Left Shift    Pause: ..." from the keys actually mapped.
	FString BuildControlsHint() const;

	// Opens the pause menu if it is closed, closes it if it is open. Does nothing once the run is
	// finished (Won, Lost or a result screen showing) or while a level-up choice is active: there is
	// nothing to pause for in either case, and the other screen owns the cursor and input mode.
	void TogglePauseMenu();

	// What the pause menu's Resume button calls: closes the menu and unpauses, unless the run has finished
	// or a level-up choice needs the pause, in which case nothing changes.
	void ResumeFromPauseMenu();

	// True once the run is Won or Lost, or the Game Over / Victory screen has been shown. From then on only
	// Restart and Quit leave the paused result screen.
	bool IsRunFinished() const;

	// Closes the pause menu if it is open, shows the Game Over screen with SurvivalSeconds and
	// Experience, pauses the game (same mechanism as the pause menu: it also stops the player's
	// movement, weapon timer, every enemy's pursuit and contact damage, spawning and pickup attraction,
	// since none of those tick or run timers while the world is paused), and sets the cursor and input
	// mode the same way the pause menu does. Safe to call more than once; later calls just refresh the text.
	void ShowGameOver(float SurvivalSeconds, float Experience);

	// The same screen and flow for a win (Restart / Quit, game paused, cursor shown) with a "Victory!" title.
	void ShowVictory(float SurvivalSeconds, float Experience);

	// Either result screen with its two lines already written (SCRUM-X5: a run of several levels shows
	// its totals in them). bWon picks the Victory screen and title.
	void ShowRunResultLines(bool bWon, const FString& TimeLine, const FString& XpLine);

	// Closes the pause menu if it is open, then shows (creating it the first time) the level-up choice
	// screen for InUpgrades, refreshing it with InUpgrades->GetCurrentOptions(), and pauses the game —
	// the same mechanism as ShowGameOver, which is how "suspend combat, the run timer and
	// temporary-effect durations while choosing" is satisfied with no bespoke freeze logic. Safe to call
	// again while already showing (for example the second of several queued choices): it just refreshes.
	void ShowLevelUpChoice(UUpgradeComponent* InUpgrades);

	// Hides the level-up choice screen (if showing) and unpauses, unless the run has finished meanwhile, in
	// which case the result screen keeps the pause and the input mode. Called once the whole queue of
	// pending choices has been answered (UUpgradeComponent::OnChoicesResolved).
	void HideLevelUpChoice();

	// Pauses and shows the totem menu for InOffers (SCRUM-X10). If a level-up choice is on screen the menu
	// waits and HideLevelUpChoice shows it.
	void ShowTotemOffer(UTotemOfferComponent* InOffers);

	// Hides the totem menu and resumes, unless the run has finished or a level-up choice needs the pause.
	void HideTotemOffer();

private:
	bool IsLevelUpShowing() const;

	// A level-up choice or a totem menu is on screen: a forced decision the pause menu may not cover.
	bool IsChoiceShowing() const;

	void OpenPauseMenu();
	void ClosePauseMenu();

	// Shared by ShowGameOver, ShowVictory and ShowRunResultLines.
	void ShowRunResult(TSubclassOf<UGameOverWidget> WidgetClass, const FText& Title, const FString& TimeLine, const FString& XpLine);

	void HandleCameraTurn(const FInputActionValue& Value);
	void HandleCameraLookUp(const FInputActionValue& Value);
	void HandleCameraZoom(const FInputActionValue& Value);

	void HandleMainMenuLevelChosen(const FMainMenuLevelEntry& Entry);
	void HandleMainMenuQuitChosen();
	void HandleMainMenuShortcut();

	// Shows or hides the "M  -  Main Menu" line to match CanReturnToMainMenu.
	void UpdateMainMenuHint();

	// Keeps the things the menu switches off switched off, even if they appear after it (a pawn possessed
	// late, a HUD created late), and circles the camera.
	void TickMainMenu(float DeltaTime);

	// Viewport layers: the gameplay HUD sits at 0 (ARunHUD), and each screen that takes over input sits above it.
	static constexpr int32 PauseMenuZOrder = 50;
	static constexpr int32 TotemOfferZOrder = 55;
	static constexpr int32 LevelUpZOrder = 60;
	static constexpr int32 ResultZOrder = 70;
	static constexpr int32 MainMenuHintZOrder = 75;
	static constexpr int32 MainMenuZOrder = 80;

	bool bMainMenuShowing = false;

	// The camera's rotation when the menu came up, put back when it goes.
	FRotator CameraRotationBeforeMenu = FRotator::ZeroRotator;
	bool bHasCameraRotationBeforeMenu = false;

	UPROPERTY(Transient)
	TObjectPtr<UMainMenuWidget> MainMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<UMainMenuHintWidget> MainMenuHintWidget;

	// Runtime input for the Main Menu shortcut; no assets.
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MainMenuShortcutAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MainMenuShortcutContext;

	// Set when a result screen is requested; never cleared, because a finished run cannot continue.
	bool bResultShown = false;

	// The view-target camera pawn, or null if the view target is not a camera pawn
	// or is the possessed pawn (which then handles its own input).
	AMapCameraPawn* GetForwardedCameraPawn() const;

	// Created once and reused. The menu is open only while it is in the viewport.
	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenuWidget;

	// Created once and reused, the same way. Never removed once shown: the run is over, and the only
	// ways out are Restart (reloads the level) and Quit.
	UPROPERTY(Transient)
	TObjectPtr<UGameOverWidget> GameOverWidget;

	// Created once and reused. Shown only while UUpgradeComponent has an active choice.
	UPROPERTY(Transient)
	TObjectPtr<ULevelUpWidget> LevelUpWidget;

	// Created once and reused.
	UPROPERTY(Transient)
	TObjectPtr<UTotemOfferWidget> TotemOfferWidget;

	// Whose menu to show; it counts as waiting while its offer is active.
	TWeakObjectPtr<UTotemOfferComponent> TotemOfferSource;
};