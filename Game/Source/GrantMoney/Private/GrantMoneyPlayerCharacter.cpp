// Fill out your copyright notice in the Description page of Project Settings.


#include "GrantMoneyPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimationAsset.h"
#include "AutoAttackComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "ChainLightningComponent.h"
#include "CombatDamageSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DamageNumberComponent.h"
#include "DashComponent.h"
#include "DashStrikeComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "GrantMoneyCharacterVisualData.h"
#include "GrantMoneyAudio.h"
#include "HAL/IConsoleManager.h"
#include "HealthComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "LevelComponent.h"
#include "MapCameraPlayerController.h"
#include "Math/RotationMatrix.h"
#include "OrbitBladesComponent.h"
#include "PickupComponent.h"
#include "RunController.h"
#include "RunUiPolicy.h"
#include "ShockwaveComponent.h"
#include "StarterWeaponComponent.h"
#include "StatsComponent.h"
#include "UpgradeComponent.h"

namespace
{
	// Starting max health. Designers can override it on the Stats component.
	constexpr float DefaultMaxHealth = 100.0f;

#if !UE_BUILD_SHIPPING
	// Dev-only way to end the run as a loss without waiting on real combat: "GrantMoney.DamagePlayer 1000"
	// in the PIE console. Goes through UGameplayStatics::ApplyDamage, the same path contact damage uses.
	// An optional delay (seconds) is useful to line the hit up with a specific moment, e.g. well after the
	// run's Starting state so the loss is not silently refused.
	FAutoConsoleCommandWithWorldAndArgs GDamagePlayerCommand(
		TEXT("GrantMoney.DamagePlayer"),
		TEXT("Dev only. Damages the first player's pawn. Usage: GrantMoney.DamagePlayer [Amount=1000] [DelaySeconds=0]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World)
			{
				return;
			}

			const float Amount = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 1000.0f;
			const float DelaySeconds = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.0f;

			auto ApplyPlayerDamage = [World, Amount]()
			{
				AActor* Player = UGameplayStatics::GetPlayerPawn(World, 0);
				if (!Player)
				{
					UE_LOG(LogTemp, Warning, TEXT("GrantMoney.DamagePlayer: no player pawn."));
					return;
				}

				UGameplayStatics::ApplyDamage(Player, Amount, nullptr, nullptr, UDamageType::StaticClass());
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.DamagePlayer: applied %.1f damage to %s."), Amount, *Player->GetName());
			};

			if (DelaySeconds > 0.0f)
			{
				FTimerHandle Handle;
				World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(ApplyPlayerDamage), DelaySeconds, false);
			}
			else
			{
				ApplyPlayerDamage();
			}
		}));

	// Dev-only jump tuning from the PIE console: "GrantMoney.JumpHeight 220 2.0" = a 220 cm jump at gravity
	// scale 2.0. With no arguments it just logs the current numbers.
	FAutoConsoleCommandWithWorldAndArgs GJumpHeightCommand(
		TEXT("GrantMoney.JumpHeight"),
		TEXT("Dev only. Sets the player's jump height (cm) and optionally the gravity scale. Usage: GrantMoney.JumpHeight <Cm> [GravityScale]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyPlayerCharacter* Player = World ? Cast<AGrantMoneyPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
			if (!Player)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.JumpHeight: no player character."));
				return;
			}

			if (Args.Num() > 0)
			{
				Player->JumpHeight = FMath::Max(0.0f, FCString::Atof(*Args[0]));
			}

			if (Args.Num() > 1)
			{
				Player->JumpGravityScale = FMath::Max(0.1f, FCString::Atof(*Args[1]));
			}

			Player->ApplyJumpSettings();
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.JumpHeight: %.0f cm at gravity scale %.2f (launch %.0f cm/s, %.2f s in the air, %.0f cm forward at top speed)."),
				Player->JumpHeight, Player->JumpGravityScale, Player->GetCharacterMovement()->JumpZVelocity, Player->GetJumpAirTime(), Player->GetJumpDistance());
		}));
#endif
}

AGrantMoneyPlayerCharacter::AGrantMoneyPlayerCharacter()
{
	// Ticks for coyote time / jump buffering and to choose the built-in locomotion animation.
	PrimaryActorTick.bCanEverTick = true;

	JumpKeys = { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom };
	DashKeys = { EKeys::LeftShift, EKeys::Gamepad_FaceButton_Right };

	HurtSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Player/PlayerHit.PlayerHit"));
	LevelUpSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Player/LevelUp.LevelUp"));

	// Movement is relative to the camera, so the controller's rotation must not turn the character.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Face the direction of travel.
	GetCharacterMovement()->bOrientRotationToMovement = true;

	// Combat. Health reads MaxHealth from Stats, so health buffs are stat modifiers.
	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, DefaultMaxHealth);
	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// Max-health stat boosts raise only the player's maximum; they do not heal (SCRUM-53).
	Health->bHealOnMaxHealthGain = false;

	// MoveSpeed starts at whatever MaxWalkSpeed the movement component already defaults to, so this
	// does not hardcode (or need to match) the engine's own default; a Move Speed upgrade (SCRUM-36)
	// then raises it via the usual stat modifier path (see HandleStatChanged).
	Stats->SetBaseStat(EGrantMoneyStat::MoveSpeed, GetCharacterMovement()->MaxWalkSpeed);

	// The player starts every run armed. The weapon starts firing when play begins.
	StarterWeapon = CreateDefaultSubobject<UStarterWeaponComponent>(TEXT("StarterWeapon"));

	// XP starts at zero every run and only grows. Orbs add to it through the stat's base value.
	Stats->SetBaseStat(EGrantMoneyStat::Experience, 0.0f);
	Pickups = CreateDefaultSubobject<UPickupComponent>(TEXT("Pickups"));

	// Turns Experience into a level, and that level into upgrade choices (SCRUM-36).
	LevelComponent = CreateDefaultSubobject<ULevelComponent>(TEXT("LevelComponent"));
	UpgradeComponent = CreateDefaultSubobject<UUpgradeComponent>(TEXT("UpgradeComponent"));

	// Dash (SCRUM-X1). Its cooldown picks up DashCooldown stat modifiers from Stats.
	Dash = CreateDefaultSubobject<UDashComponent>(TEXT("Dash"));

	// Critical hits (SCRUM-X4). No crit chance until the Keen Edge upgrade adds some; a critical hit
	// doubles the damage. Both are ordinary base stats, so they can be retuned per Blueprint or instance.
	Stats->SetBaseStat(EGrantMoneyStat::CritChance, 0.0f);
	Stats->SetBaseStat(EGrantMoneyStat::CritMultiplier, FCombatDamageMath::DefaultCritMultiplier);

	// The extra automatic attacks (SCRUM-X4). All start locked; their upgrades raise the level stats they read.
	OrbitBlades = CreateDefaultSubobject<UOrbitBladesComponent>(TEXT("OrbitBlades"));
	Shockwave = CreateDefaultSubobject<UShockwaveComponent>(TEXT("Shockwave"));
	ChainLightning = CreateDefaultSubobject<UChainLightningComponent>(TEXT("ChainLightning"));
	DashStrike = CreateDefaultSubobject<UDashStrikeComponent>(TEXT("DashStrike"));
	DamageNumbers = CreateDefaultSubobject<UDamageNumberComponent>(TEXT("DamageNumbers"));

	static ConstructorHelpers::FObjectFinder<UInputAction> MoveActionFinder(TEXT("/Game/Input/IA_CameraMove.IA_CameraMove"));

	if (MoveActionFinder.Succeeded())
	{
		MoveAction = MoveActionFinder.Object;
	}

	// Optional data-asset override, resolved at BeginPlay. A soft path does not
	// log an error if the asset has not been created yet.
	VisualData = TSoftObjectPtr<UGrantMoneyCharacterVisualData>(
		FSoftObjectPath(TEXT("/Game/Characters/Player/DA_PlayerVisual.DA_PlayerVisual")));

	// Use the inherited character mesh only for rendering. The capsule remains the
	// sole collision shape, and the offset aligns Manny's feet with its base.
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	CharacterMesh->SetRelativeLocation(FVector(0.0, 0.0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	CharacterMesh->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetGenerateOverlapEvents(false);
	CharacterMesh->SetCanEverAffectNavigation(false);

	// Built-in defaults: Manny mesh with a single-node idle/jog animation.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MannyFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));

	if (MannyFinder.Succeeded())
	{
		CharacterMesh->SetSkeletalMesh(MannyFinder.Object);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("GrantMoneyPlayerCharacter: Manny mesh is not available at /Game/Characters/Mannequins/Meshes/SKM_Manny_Simple."));
	}

	static ConstructorHelpers::FObjectFinder<UAnimationAsset> IdleFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));

	if (IdleFinder.Succeeded())
	{
		IdleAnimation = IdleFinder.Object;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("GrantMoneyPlayerCharacter: Idle animation is not available at /Game/Characters/Mannequins/Anims/Unarmed/MM_Idle."));
	}

	static ConstructorHelpers::FObjectFinder<UAnimationAsset> JogFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));

	if (JogFinder.Succeeded())
	{
		JogAnimation = JogFinder.Object;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("GrantMoneyPlayerCharacter: Jog animation is not available at /Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd."));
	}

	CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
}

void AGrantMoneyPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	Health->OnDeath.AddUniqueDynamic(this, &AGrantMoneyPlayerCharacter::HandleHealthDepleted);
	Health->OnHealthChanged.AddUniqueDynamic(this, &AGrantMoneyPlayerCharacter::HandleHealthChanged);
	LevelComponent->OnLevelUp.AddUniqueDynamic(this, &AGrantMoneyPlayerCharacter::HandleLevelGained);
	UpgradeComponent->OnChoiceReady.AddUniqueDynamic(this, &AGrantMoneyPlayerCharacter::HandleUpgradeChoiceReady);
	UpgradeComponent->OnChoicesResolved.AddUniqueDynamic(this, &AGrantMoneyPlayerCharacter::HandleUpgradeChoicesResolved);
	Stats->OnStatChanged.AddUniqueDynamic(this, &AGrantMoneyPlayerCharacter::HandleStatChanged);

	// In case a Blueprint default or save data set MoveSpeed to something other than what the
	// constructor read from the movement component.
	GetCharacterMovement()->MaxWalkSpeed = Stats->GetStat(EGrantMoneyStat::MoveSpeed);

	ApplyJumpSettings();
	ApplyVisualData();

	if (bUseBuiltInLocomotion)
	{
		PlayLocomotionAnimation(IdleAnimation);
	}
}

void AGrantMoneyPlayerCharacter::SetAutoAttacksEnabled(bool bEnabled)
{
	// The starter weapon is timer driven and has no switch of its own: with no range it finds no target.
	StarterWeapon->TargetRange = bEnabled ? GetDefault<UStarterWeaponComponent>()->TargetRange : 0.0f;

	TInlineComponentArray<UAutoAttackComponent*> Attacks(this);
	for (UAutoAttackComponent* Attack : Attacks)
	{
		Attack->bEnabled = bEnabled;
	}
}

void AGrantMoneyPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveAbilityMappingContext();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Jump and dash (SCRUM-X1)
// ---------------------------------------------------------------------------------------------------------------

bool AGrantMoneyPlayerCharacter::IsMovementAbilityBlocked() const
{
	const UWorld* World = GetWorld();
	if (!World || World->IsPaused() || (Health && Health->IsDead()))
	{
		return true;
	}

	const ARunController* Run = ARunController::Find(World);
	return Run && FRunUiPolicy::IsTerminal(Run->GetState());
}

float AGrantMoneyPlayerCharacter::GetJumpGravity() const
{
	return FMath::Abs(GetCharacterMovement()->GetGravityZ());
}

float AGrantMoneyPlayerCharacter::GetJumpAirTime() const
{
	return FJumpMath::AirTime(GetCharacterMovement()->JumpZVelocity, GetJumpGravity());
}

float AGrantMoneyPlayerCharacter::GetJumpDistance() const
{
	return FJumpMath::HorizontalDistance(GetCharacterMovement()->MaxWalkSpeed, GetCharacterMovement()->JumpZVelocity, GetJumpGravity());
}

void AGrantMoneyPlayerCharacter::ApplyJumpSettings()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->GravityScale = JumpGravityScale;
	Movement->AirControl = JumpAirControl;

	// After GravityScale: GetJumpGravity reads it.
	Movement->JumpZVelocity = FJumpMath::ZVelocityForHeight(JumpHeight, GetJumpGravity());
}

FJumpAssistSettings AGrantMoneyPlayerCharacter::MakeJumpAssistSettings() const
{
	FJumpAssistSettings Settings;
	Settings.CoyoteSeconds = CoyoteTimeSeconds;
	Settings.BufferSeconds = JumpBufferSeconds;
	return Settings;
}

bool AGrantMoneyPlayerCharacter::RequestJump()
{
	if (IsMovementAbilityBlocked())
	{
		return false;
	}

	const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
	if (!JumpAssist.Press(MakeJumpAssistSettings(), bGrounded, !Dash->IsDashing()))
	{
		return false;
	}

	// The engine refuses a first jump while falling unless CanJumpWhileFalling says otherwise.
	bCoyoteJumpPending = !bGrounded;
	Jump();
	return true;
}

bool AGrantMoneyPlayerCharacter::RequestDash()
{
	if (IsMovementAbilityBlocked())
	{
		return false;
	}

	// This frame's input if it has already been added, otherwise the last one the movement component used.
	FVector Input = GetPendingMovementInputVector();
	if (Input.IsNearlyZero())
	{
		Input = GetLastMovementInputVector();
	}

	return Dash->RequestDash(Input);
}

bool AGrantMoneyPlayerCharacter::ApplyKnockback(FVector LaunchVelocity, bool bIgnoreDashInvulnerability)
{
	if (IsMovementAbilityBlocked() || LaunchVelocity.IsNearlyZero())
	{
		return false;
	}

	if (Dash->IsDashInvulnerable() && !bIgnoreDashInvulnerability)
	{
		return false;
	}

	// A dash overrides velocity for its whole length, so it has to end before a launch can take effect.
	Dash->CancelDash();
	JumpAssist.ClearBuffer();
	LaunchCharacter(LaunchVelocity, true, true);
	return true;
}

bool AGrantMoneyPlayerCharacter::CanJumpWhileFalling() const
{
	return bCoyoteJumpPending;
}

void AGrantMoneyPlayerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();

	bCoyoteJumpPending = false;
	JumpAssist.NotifyJumped();
	GrantMoneyAudio::Play2D(this, JumpSound);
}

void AGrantMoneyPlayerCharacter::Landed(const FHitResult& Hit)
{
	// Read before Super: landing may zero the vertical speed.
	const float FallSpeed = -GetCharacterMovement()->Velocity.Z;

	Super::Landed(Hit);

	bCoyoteJumpPending = false;
	if (FallSpeed >= LandSoundMinFallSpeed)
	{
		GrantMoneyAudio::Play2D(this, LandSound);
	}
}

UInputMappingContext* AGrantMoneyPlayerCharacter::BuildAbilityMappingContext(UObject* Outer, UInputAction* InJumpAction, const TArray<FKey>& InJumpKeys, UInputAction* InDashAction, const TArray<FKey>& InDashKeys)
{
	UInputMappingContext* Context = NewObject<UInputMappingContext>(Outer ? Outer : GetTransientPackage(), NAME_None, RF_Transient);

	auto MapKeys = [Context](UInputAction* Action, const TArray<FKey>& Keys)
	{
		if (!Action)
		{
			return;
		}

		for (const FKey& Key : Keys)
		{
			if (Key.IsValid())
			{
				Context->MapKey(Action, Key);
			}
		}
	};

	MapKeys(InJumpAction, InJumpKeys);
	MapKeys(InDashAction, InDashKeys);
	return Context;
}

void AGrantMoneyPlayerCharacter::AddAbilityMappingContext()
{
	// Plain press actions (bool, no triggers): Started fires once when a mapped key goes down. A runtime
	// action does not trigger while the game is paused, which is exactly what jump and dash want.
	if (!JumpAction)
	{
		JumpAction = NewObject<UInputAction>(this, TEXT("IA_Jump_Runtime"), RF_Transient);
	}

	if (!DashAction)
	{
		DashAction = NewObject<UInputAction>(this, TEXT("IA_Dash_Runtime"), RF_Transient);
	}

	if (!AbilityMappingContext)
	{
		AbilityMappingContext = BuildAbilityMappingContext(this, JumpAction, JumpKeys, DashAction, DashKeys);
	}

	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
	{
		if (!Subsystem->HasMappingContext(AbilityMappingContext))
		{
			Subsystem->AddMappingContext(AbilityMappingContext, AbilityMappingPriority);
		}
	}
}

void AGrantMoneyPlayerCharacter::RemoveAbilityMappingContext()
{
	if (!AbilityMappingContext)
	{
		return;
	}

	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
	{
		Subsystem->RemoveMappingContext(AbilityMappingContext);
	}
}

void AGrantMoneyPlayerCharacter::HandleJumpPressed(const FInputActionValue& Value)
{
	RequestJump();
}

void AGrantMoneyPlayerCharacter::HandleDashPressed(const FInputActionValue& Value)
{
	RequestDash();
}

float AGrantMoneyPlayerCharacter::GetExperience() const
{
	return Stats ? Stats->GetStat(EGrantMoneyStat::Experience) : 0.0f;
}

void AGrantMoneyPlayerCharacter::HandleHealthDepleted(UHealthComponent* DepletedHealth, AActor* DamageCauser)
{
	if (ARunController* Run = ARunController::Find(GetWorld()))
	{
		// No-op (returns false) if the run is already over or was never started; a state can be lost only
		// once, and GrantMoneyGameMode::HandleRunStateChanged reacts to that single transition.
		Run->RequestLoss();
	}
}

void AGrantMoneyPlayerCharacter::HandleHealthChanged(UHealthComponent* ChangedHealth, float NewHealth, float Delta)
{
	// Dying is covered by the game over sound instead.
	if (Delta < 0.0f && NewHealth > 0.0f)
	{
		GrantMoneyAudio::Play2D(this, HurtSound);
	}
}

void AGrantMoneyPlayerCharacter::HandleLevelGained(int32 NewLevel, int32 PreviousLevel)
{
	GrantMoneyAudio::Play2D(this, LevelUpSound);
	UpgradeComponent->NotifyLevelGained();
}

void AGrantMoneyPlayerCharacter::HandleUpgradeChoiceReady()
{
	if (AMapCameraPlayerController* PC = Cast<AMapCameraPlayerController>(GetController()))
	{
		PC->ShowLevelUpChoice(UpgradeComponent);
	}
}

void AGrantMoneyPlayerCharacter::HandleUpgradeChoicesResolved()
{
	if (AMapCameraPlayerController* PC = Cast<AMapCameraPlayerController>(GetController()))
	{
		PC->HideLevelUpChoice();
	}
}

void AGrantMoneyPlayerCharacter::HandleStatChanged(EGrantMoneyStat Stat, float OldValue, float NewValue)
{
	if (Stat == EGrantMoneyStat::MoveSpeed)
	{
		GetCharacterMovement()->MaxWalkSpeed = NewValue;
	}
}

void AGrantMoneyPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bGrounded = Movement->IsMovingOnGround();
	const bool bDashing = Dash->IsDashing();

	// The engine dropped a coyote jump it could not perform: do not leave the permission lying around.
	if (bCoyoteJumpPending && !bPressedJump)
	{
		bCoyoteJumpPending = false;
	}

	// A jump pressed just before landing (or during a dash) happens as soon as it can.
	if (JumpAssist.Advance(MakeJumpAssistSettings(), DeltaSeconds, bGrounded, !bDashing && !IsMovementAbilityBlocked()))
	{
		Jump();
	}

	if (!bUseBuiltInLocomotion)
	{
		return;
	}

	switch (FPlayerLocomotion::SelectPose(bDashing, Movement->IsFalling(), GetVelocity().Size2D(), JogSpeedThreshold, DashAnimation != nullptr, JumpAnimation != nullptr))
	{
	case EPlayerLocomotionPose::Dash: PlayLocomotionAnimation(DashAnimation, false); break;
	case EPlayerLocomotionPose::Jump: PlayLocomotionAnimation(JumpAnimation, false); break;
	case EPlayerLocomotionPose::Jog:  PlayLocomotionAnimation(JogAnimation); break;
	case EPlayerLocomotionPose::Idle: PlayLocomotionAnimation(IdleAnimation); break;
	}
}

void AGrantMoneyPlayerCharacter::PlayLocomotionAnimation(UAnimationAsset* Animation, bool bLooping)
{
	// Restart only when the desired animation actually changes.
	if (!Animation || Animation == CurrentAnimation)
	{
		return;
	}

	CurrentAnimation = Animation;
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->PlayAnimation(Animation, bLooping);
}

void AGrantMoneyPlayerCharacter::ApplyVisualData()
{
	// No data asset: keep the built-in Manny defaults.
	if (VisualData.IsNull())
	{
		return;
	}

	const UGrantMoneyCharacterVisualData* Data = VisualData.LoadSynchronous();
	if (!Data)
	{
		UE_LOG(LogTemp, Log, TEXT("GrantMoneyPlayerCharacter: %s not found. Using built-in Manny defaults."), *VisualData.ToString());
		return;
	}

	USkeletalMeshComponent* CharacterMesh = GetMesh();

	if (USkeletalMesh* LoadedMesh = Data->SkeletalMesh.LoadSynchronous())
	{
		CharacterMesh->SetSkeletalMesh(LoadedMesh);
	}

	// Feet at the capsule's base, plus any per-asset adjustment.
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	CharacterMesh->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight) + Data->MeshOffset);
	CharacterMesh->SetRelativeRotation(Data->MeshRotation);
	CharacterMesh->SetRelativeScale3D(Data->MeshScale);

	// An Animation Blueprint or a preview animation replaces the built-in idle/jog logic.
	if (UClass* LoadedAnimClass = Data->AnimClass.LoadSynchronous())
	{
		bUseBuiltInLocomotion = false;
		CharacterMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		CharacterMesh->SetAnimInstanceClass(LoadedAnimClass);
	}
	else if (UAnimationAsset* LoadedAnim = Data->PreviewAnimation.LoadSynchronous())
	{
		bUseBuiltInLocomotion = false;
		CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		CharacterMesh->PlayAnimation(LoadedAnim, true);
	}
}

void AGrantMoneyPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	UE_LOG(LogTemp, Log, TEXT("GrantMoneyPlayerCharacter: %s possessed by %s."), *GetName(), *GetNameSafe(NewController));
}

void AGrantMoneyPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyPlayerCharacter: Input component is not an EnhancedInputComponent."));
		return;
	}

	// Jump and dash need no assets: the actions and their context are made here.
	AddAbilityMappingContext();
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &AGrantMoneyPlayerCharacter::HandleJumpPressed);
	EnhancedInput->BindAction(DashAction, ETriggerEvent::Started, this, &AGrantMoneyPlayerCharacter::HandleDashPressed);

	if (!MoveAction)
	{
		UE_LOG(LogTemp, Error, TEXT("GrantMoneyPlayerCharacter: MoveAction (IA_CameraMove) is not set."));
		return;
	}

	// The mapping context is added by the PlayerController.
	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AGrantMoneyPlayerCharacter::HandleMove);
}

void AGrantMoneyPlayerCharacter::HandleMove(const FInputActionValue& Value)
{
	// X is right, Y is forward.
	FVector2D Input = Value.Get<FVector2D>();

	// Cap at 1 so diagonals are not faster than straight movement.
	if (Input.SizeSquared() > 1.0)
	{
		Input.Normalize();
	}

	// Use whatever camera is currently the view, without knowing its class.
	FRotator ViewRotation = GetActorRotation();

	if (const APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (PlayerController->PlayerCameraManager)
		{
			ViewRotation = PlayerController->PlayerCameraManager->GetCameraRotation();
		}
	}

	// Yaw only, so a pitched camera does not tilt movement off the ground plane.
	const FRotationMatrix YawMatrix(FRotator(0.0, ViewRotation.Yaw, 0.0));

	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Input.Y);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Input.X);
}
