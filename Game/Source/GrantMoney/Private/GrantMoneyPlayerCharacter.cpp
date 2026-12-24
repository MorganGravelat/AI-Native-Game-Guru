// Fill out your copyright notice in the Description page of Project Settings.


#include "GrantMoneyPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimationAsset.h"
#include "AnimationStyleSettings.h"
#include "AutoAttackComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "ChainLightningComponent.h"
#include "CombatDamageSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DamageNumberComponent.h"
#include "DashComponent.h"
#include "DashStrikeComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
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
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "OrbitBladesComponent.h"
#include "PickupComponent.h"
#include "RunController.h"
#include "RunUiPolicy.h"
#include "ShockwaveComponent.h"
#include "SlideComponent.h"
#include "StarterWeaponComponent.h"
#include "StatsComponent.h"
#include "SteppedAnimInstance.h"
#include "TimerManager.h"
#include "TotemOfferComponent.h"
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

	// Dev-only look swap from the PIE console (SCRUM-X7), for comparison shots:
	// "GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual" applies that visual data asset,
	// "GrantMoney.PlayerVisual none" goes back to the built-in Manny. With no argument it logs what is applied.
	FAutoConsoleCommandWithWorldAndArgs GPlayerVisualCommand(
		TEXT("GrantMoney.PlayerVisual"),
		TEXT("Dev only. Swaps the player's visual data asset. Usage: GrantMoney.PlayerVisual <AssetPath|none>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AGrantMoneyPlayerCharacter* Player = World ? Cast<AGrantMoneyPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
			if (!Player)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.PlayerVisual: no player character."));
				return;
			}

			if (Args.Num() < 1)
			{
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.PlayerVisual: %s is applied (%s). Usage: GrantMoney.PlayerVisual <AssetPath|none>"),
					Player->GetAppliedVisualData() ? *Player->GetAppliedVisualData()->GetPathName() : TEXT("the built-in look"),
					Player->IsUsingStaticMeshVisual() ? TEXT("static mesh") : TEXT("skeletal mesh"));
				return;
			}

			if (Args[0].Equals(TEXT("none"), ESearchCase::IgnoreCase) || Args[0].Equals(TEXT("default"), ESearchCase::IgnoreCase))
			{
				Player->SetVisualData(nullptr);
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.PlayerVisual: back to the built-in look."));
				return;
			}

			const UGrantMoneyCharacterVisualData* Data = LoadObject<UGrantMoneyCharacterVisualData>(nullptr, *Args[0]);
			if (!Data)
			{
				UE_LOG(LogTemp, Warning, TEXT("GrantMoney.PlayerVisual: '%s' is not a Grant Money Character Visual Data asset. Use the path from the Content Browser's Copy Reference, for example /Game/Characters/Player/DA_PlayerVisual."), *Args[0]);
				return;
			}

			Player->SetVisualData(Data);
			UE_LOG(LogTemp, Log, TEXT("GrantMoney.PlayerVisual: applied %s (%s)."), *Data->GetPathName(), Player->IsUsingStaticMeshVisual() ? TEXT("static mesh") : TEXT("skeletal mesh"));
		}));
#endif
}

AGrantMoneyPlayerCharacter::AGrantMoneyPlayerCharacter()
{
	// Ticks for coyote time / jump buffering and to choose the built-in locomotion animation.
	PrimaryActorTick.bCanEverTick = true;

	JumpKeys = { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom };
	DashKeys = { EKeys::LeftShift, EKeys::Gamepad_FaceButton_Right };
	SlideKeys = { EKeys::LeftControl, EKeys::Gamepad_LeftShoulder };

	HurtSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Player/PlayerHit.PlayerHit"));
	LevelUpSound = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Player/LevelUp.LevelUp"));

	// Movement is relative to the camera, so the controller's rotation must not turn the character.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Face the direction of travel.
	GetCharacterMovement()->bOrientRotationToMovement = true;

	// APhysicsProp decides how it is pushed; the engine's own push would come on top.
	GetCharacterMovement()->bEnablePhysicsInteraction = false;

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
	TotemOffers = CreateDefaultSubobject<UTotemOfferComponent>(TEXT("TotemOffers"));

	// Dash (SCRUM-X1). Its cooldown picks up DashCooldown stat modifiers from Stats.
	Dash = CreateDefaultSubobject<UDashComponent>(TEXT("Dash"));
	Slide = CreateDefaultSubobject<USlideComponent>(TEXT("Slide"));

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
	TotemOffers->OnOfferOpened.AddUObject(this, &AGrantMoneyPlayerCharacter::HandleTotemOfferOpened);
	TotemOffers->OnOfferClosed.AddUObject(this, &AGrantMoneyPlayerCharacter::HandleTotemOfferClosed);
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

// ---------------------------------------------------------------------------------------------------------------
// Player model (SCRUM-X7)
// ---------------------------------------------------------------------------------------------------------------

namespace
{
	// The model's box as it stands on the player: turned by Rotation and sized by Scale.
	FBox PlayerVisualBounds(const FBox& LocalBox, const FRotator& Rotation, const FVector& Scale)
	{
		return LocalBox.IsValid ? LocalBox.TransformBy(FTransform(Rotation, FVector::ZeroVector, Scale)) : LocalBox;
	}

	template <typename ComponentType>
	void ApplyPlayerMaterialOverrides(ComponentType* Component, const TArray<TSoftObjectPtr<UMaterialInterface>>& Overrides)
	{
		for (int32 Slot = 0; Slot < Overrides.Num(); ++Slot)
		{
			if (UMaterialInterface* Material = Overrides[Slot].LoadSynchronous())
			{
				Component->SetMaterial(Slot, Material);
			}
		}
	}
}

void AGrantMoneyPlayerCharacter::SetPlayerCapsuleSize(float Radius, float HalfHeight)
{
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float OldHalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	// A capsule is never shorter than it is wide.
	Capsule->SetCapsuleSize(FMath::Max(1.0f, Radius), FMath::Max(HalfHeight, Radius), true);

	// The capsule grows and shrinks around its centre; move the centre so the feet stay on the ground
	// instead of sinking into it or being left hanging above it.
	const float NewHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	if (!FMath::IsNearlyEqual(OldHalfHeight, NewHalfHeight))
	{
		AddActorWorldOffset(FVector(0.0, 0.0, NewHalfHeight - OldHalfHeight), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AGrantMoneyPlayerCharacter::RemoveStaticMeshVisual()
{
	if (StaticVisualMesh)
	{
		StaticVisualMesh->DestroyComponent();
		StaticVisualMesh = nullptr;
	}

	if (StaticVisualPivot)
	{
		StaticVisualPivot->DestroyComponent();
		StaticVisualPivot = nullptr;
	}

	StaticMotionState = FStaticCharacterMotionState();
}

void AGrantMoneyPlayerCharacter::ResetVisualToClassDefaults()
{
	const AGrantMoneyPlayerCharacter* Defaults = GetClass()->GetDefaultObject<AGrantMoneyPlayerCharacter>();
	const USkeletalMeshComponent* DefaultMesh = Defaults->GetMesh();
	USkeletalMeshComponent* CharacterMesh = GetMesh();

	RemoveStaticMeshVisual();

	// The capsule first: the mesh hangs from its bottom.
	float DefaultRadius = 0.0f;
	float DefaultHalfHeight = 0.0f;
	Defaults->GetCapsuleComponent()->GetScaledCapsuleSize(DefaultRadius, DefaultHalfHeight);
	SetPlayerCapsuleSize(DefaultRadius, DefaultHalfHeight);

	if (CharacterMesh->GetAnimationMode() == EAnimationMode::AnimationBlueprint)
	{
		CharacterMesh->SetAnimInstanceClass(nullptr);
	}

	CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	CharacterMesh->EmptyOverrideMaterials();
	CharacterMesh->SetSkeletalMesh(DefaultMesh->GetSkeletalMeshAsset());
	CharacterMesh->SetRelativeLocation(DefaultMesh->GetRelativeLocation());
	CharacterMesh->SetRelativeRotation(DefaultMesh->GetRelativeRotation());
	CharacterMesh->SetRelativeScale3D(DefaultMesh->GetRelativeScale3D());
	CharacterMesh->SetVisibility(true);
	CacheInitialMeshOffset(CharacterMesh->GetRelativeLocation(), CharacterMesh->GetRelativeRotation());

	IdleAnimation = Defaults->IdleAnimation;
	JogAnimation = Defaults->JogAnimation;
	JumpAnimation = Defaults->JumpAnimation;
	FallAnimation = Defaults->FallAnimation;
	LandAnimation = Defaults->LandAnimation;
	DashAnimation = Defaults->DashAnimation;
	SlideAnimation = Defaults->SlideAnimation;
	SlidePoseAlpha = 0.0f;
	HurtAnimation = Defaults->HurtAnimation;
	DeathAnimation = Defaults->DeathAnimation;
	LandPoseSeconds = Defaults->LandPoseSeconds;
	Landing = Defaults->Landing;
	FallPoseMinSpeed = Defaults->FallPoseMinSpeed;
	HurtPoseSeconds = Defaults->HurtPoseSeconds;
	DeathScreenDelaySeconds = Defaults->DeathScreenDelaySeconds;

	AppliedVisualData = nullptr;
	bUseBuiltInLocomotion = true;
	CurrentAnimation = nullptr;
	CurrentPose = EPlayerLocomotionPose::Idle;
}

void AGrantMoneyPlayerCharacter::SetVisualData(const UGrantMoneyCharacterVisualData* Data)
{
	ResetVisualToClassDefaults();

	if (Data)
	{
		ApplyVisualDataAsset(Data);
	}

	// Start the new look in its idle pose instead of whatever the old one was playing.
	if (bUseBuiltInLocomotion)
	{
		PlayLocomotionAnimation(IdleAnimation);
	}
}

void AGrantMoneyPlayerCharacter::ApplyStaticMeshVisual(const UGrantMoneyCharacterVisualData* Data, UStaticMesh* LoadedMesh)
{
	// The skeletal mesh steps aside: an unrigged model has nothing for it to animate.
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	CharacterMesh->SetVisibility(false);
	CharacterMesh->Stop();
	bUseBuiltInLocomotion = false;
	CurrentAnimation = nullptr;

	RemoveStaticMeshVisual();

	// A pivot at the feet. The procedural motion scales and tips the pivot, so the feet stay planted
	// wherever the model's own origin is.
	// Unique names: a second asset applied before the old components have been collected must get new
	// objects, not the destroyed ones brought back to life under the same name.
	StaticVisualPivot = NewObject<USceneComponent>(this, MakeUniqueObjectName(this, USceneComponent::StaticClass(), TEXT("StaticVisualPivot")));
	StaticVisualPivot->SetupAttachment(GetCapsuleComponent());
	StaticVisualPivot->SetRelativeLocation(FVector(0.0, 0.0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	StaticVisualPivot->RegisterComponent();
	AddInstanceComponent(StaticVisualPivot);

	StaticVisualMesh = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("StaticVisualMesh")));
	StaticVisualMesh->SetupAttachment(StaticVisualPivot);
	StaticVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaticVisualMesh->SetGenerateOverlapEvents(false);
	StaticVisualMesh->SetCanEverAffectNavigation(false);
	StaticVisualMesh->SetStaticMesh(LoadedMesh);

	// Size: the optional target height first, then the asset's own scale on top.
	const FBox LocalBox = LoadedMesh->GetBounds().GetBox();
	const float StandingHeight = static_cast<float>(PlayerVisualBounds(LocalBox, Data->MeshRotation, FVector::OneVector).GetSize().Z);
	const FVector Scale = Data->MeshScale * FStaticCharacterMotion::ComputeFitScale(StandingHeight, Data->FitHeight);

	// Place: lowest point on the ground and centred on the player, unless the asset says to trust the pivot.
	const FVector Location = Data->bAlignStaticMeshToFeet
		? FStaticCharacterMotion::ComputeAlignedLocation(PlayerVisualBounds(LocalBox, Data->MeshRotation, Scale), true, true, Data->MeshOffset)
		: Data->MeshOffset;

	StaticVisualMesh->SetRelativeLocation(Location);
	StaticVisualMesh->SetRelativeRotation(Data->MeshRotation);
	StaticVisualMesh->SetRelativeScale3D(Scale);
	StaticVisualMesh->RegisterComponent();
	AddInstanceComponent(StaticVisualMesh);

	ApplyPlayerMaterialOverrides(StaticVisualMesh.Get(), Data->MaterialOverrides);

	StaticMotionSettings = Data->StaticMotion;
	StaticMotionState = FStaticCharacterMotionState();
}

void AGrantMoneyPlayerCharacter::UpdateStaticVisual(float DeltaSeconds)
{
	const FPlayerLocomotionInput Locomotion = MakeLocomotionInput();

	FStaticCharacterMotionInput Input;
	Input.bOnGround = Locomotion.bOnGround;
	// No footsteps in a slide.
	Input.GroundSpeed = Locomotion.bSliding ? 0.0f : Locomotion.GroundSpeed;
	Input.VerticalSpeed = Locomotion.VerticalSpeed;
	Input.bDashing = Locomotion.bDashing;
	Input.bDead = Locomotion.bDead;
	Input.LandAlpha = LandPoseSeconds > 0.0f ? FMath::Clamp(LandPoseRemaining / LandPoseSeconds, 0.0f, 1.0f) : 0.0f;

	FStaticCharacterMotion::Advance(StaticMotionState, StaticMotionSettings, Input, DeltaSeconds);

	const FStaticCharacterPose& Pose = StaticMotionState.Pose;
	StaticVisualPivot->SetRelativeLocation(FVector(SlideFeetForward * SlidePoseAlpha, 0.0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + Pose.ZOffset));

	// Leaning forward is a negative pitch; a slide leans back.
	StaticVisualPivot->SetRelativeRotation(FRotator(-Pose.LeanDegrees + SlideLeanDegrees * SlidePoseAlpha, 0.0, 0.0));
	StaticVisualPivot->SetRelativeScale3D(Pose.Scale);
}

FPlayerLocomotionInput AGrantMoneyPlayerCharacter::MakeLocomotionInput() const
{
	const UCharacterMovementComponent* Movement = GetCharacterMovement();

	FPlayerLocomotionInput Input;
	Input.bOnGround = !Movement->IsFalling();
	Input.VerticalSpeed = static_cast<float>(GetVelocity().Z);
	Input.GroundSpeed = static_cast<float>(GetVelocity().Size2D());
	Input.bDashing = Dash->IsDashing();
	Input.bSliding = Slide->IsSliding();
	Input.bDead = Health->IsDead();
	FPlayerLandingSettings LandingNow = Landing;
	LandingNow.LandSeconds = LandPoseSeconds;
	Input.bLanding = LandPoseRemaining > 0.0f && LandingNow.IsShown(LandPoseSeconds - LandPoseRemaining, LastLandingSpeed, Input.GroundSpeed > JogSpeedThreshold);
	Input.FallPoseMinSpeed = FallPoseMinSpeed;
	Input.bHurt = HurtPoseRemaining > 0.0f;
	Input.JogSpeedThreshold = JogSpeedThreshold;
	return Input;
}

FPlayerAnimationSlots AGrantMoneyPlayerCharacter::GetAnimationSlots() const
{
	FPlayerAnimationSlots Slots;
	Slots.bJog = JogAnimation != nullptr;
	Slots.bJump = JumpAnimation != nullptr;
	Slots.bFall = FallAnimation != nullptr;
	Slots.bLand = LandAnimation != nullptr;
	Slots.bDash = DashAnimation != nullptr;
	Slots.bSlide = SlideAnimation != nullptr;
	Slots.bHurt = HurtAnimation != nullptr;
	Slots.bDeath = DeathAnimation != nullptr;
	return Slots;
}

UAnimationAsset* AGrantMoneyPlayerCharacter::GetAnimationForPose(EPlayerLocomotionPose Pose) const
{
	switch (Pose)
	{
	case EPlayerLocomotionPose::Idle:  return IdleAnimation;
	case EPlayerLocomotionPose::Jog:   return JogAnimation;
	case EPlayerLocomotionPose::Jump:  return JumpAnimation;
	case EPlayerLocomotionPose::Dash:  return DashAnimation;
	case EPlayerLocomotionPose::Slide: return SlideAnimation;
	case EPlayerLocomotionPose::Fall:  return FallAnimation;
	case EPlayerLocomotionPose::Land:  return LandAnimation;
	case EPlayerLocomotionPose::Hurt:  return HurtAnimation;
	case EPlayerLocomotionPose::Death: return DeathAnimation;
	}

	return nullptr;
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
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DeathTimer);
	}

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
	Slide->CancelSlide();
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

	bJumpedIntoAir = true;
	if (CurrentAnimation && CurrentAnimation == JumpAnimation)
	{
		// Already hanging in the air (a coyote jump, or a hop straight off a landing): push off again.
		CurrentAnimation = nullptr;
	}
}

void AGrantMoneyPlayerCharacter::Landed(const FHitResult& Hit)
{
	// Read before Super: landing may zero the vertical speed.
	const float FallSpeed = -GetCharacterMovement()->Velocity.Z;

	Super::Landed(Hit);

	bCoyoteJumpPending = false;

	// The landing pose (an animation, or a squash for a static mesh) starts now.
	LandPoseRemaining = LandPoseSeconds;
	LastLandingSpeed = FallSpeed;
	bJumpedIntoAir = false;

	if (FallSpeed >= LandSoundMinFallSpeed)
	{
		GrantMoneyAudio::Play2D(this, LandSound);
	}
}

UInputMappingContext* AGrantMoneyPlayerCharacter::BuildAbilityMappingContext(UObject* Outer, UInputAction* InJumpAction, const TArray<FKey>& InJumpKeys, UInputAction* InDashAction, const TArray<FKey>& InDashKeys,
	UInputAction* InSlideAction, const TArray<FKey>& InSlideKeys)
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
	MapKeys(InSlideAction, InSlideKeys);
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

	// Held rather than pressed: UpdateSlideInput reads its value every frame.
	if (!SlideAction)
	{
		SlideAction = NewObject<UInputAction>(this, TEXT("IA_Slide_Runtime"), RF_Transient);
	}

	if (!AbilityMappingContext)
	{
		AbilityMappingContext = BuildAbilityMappingContext(this, JumpAction, JumpKeys, DashAction, DashKeys, SlideAction, SlideKeys);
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
	// The Game Over screen pauses the game the moment the run is lost, which would freeze a death
	// animation on its first frame. With a delay set, the loss waits that long (SCRUM-X7): the player is
	// dead, stands still and stops attacking, and the death pose plays out. 0 is the original behaviour.
	UWorld* World = GetWorld();
	if (DeathScreenDelaySeconds > 0.0f && World && !bDying)
	{
		bDying = true;

		// Stop where they are, but let a death in mid-air still fall to the ground.
		Dash->CancelDash();
		JumpAssist.ClearBuffer();
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		Movement->Velocity.X = 0.0;
		Movement->Velocity.Y = 0.0;
		SetAutoAttacksEnabled(false);

		World->GetTimerManager().SetTimer(DeathTimer, this, &AGrantMoneyPlayerCharacter::FinishDeath, DeathScreenDelaySeconds, false);
		return;
	}

	FinishDeath();
}

void AGrantMoneyPlayerCharacter::FinishDeath()
{
	bDying = false;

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
		HurtPoseRemaining = HurtPoseSeconds;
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

void AGrantMoneyPlayerCharacter::HandleTotemOfferOpened()
{
	if (AMapCameraPlayerController* PC = Cast<AMapCameraPlayerController>(GetController()))
	{
		PC->ShowTotemOffer(TotemOffers);
	}
}

void AGrantMoneyPlayerCharacter::HandleTotemOfferClosed()
{
	if (AMapCameraPlayerController* PC = Cast<AMapCameraPlayerController>(GetController()))
	{
		PC->HideTotemOffer();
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

	UpdateSlideInput();

	LandPoseRemaining = FMath::Max(0.0f, LandPoseRemaining - DeltaSeconds);
	HurtPoseRemaining = FMath::Max(0.0f, HurtPoseRemaining - DeltaSeconds);

	UpdateSlidePose(DeltaSeconds);

	// An unrigged model has no animations to choose from: it is moved in code instead.
	if (StaticVisualMesh)
	{
		UpdateStaticVisual(DeltaSeconds);
		return;
	}

	if (!bUseBuiltInLocomotion)
	{
		return;
	}

	// Running over a ramp's edge leaves the ground for a moment. Whatever was showing stays, instead of
	// flickering to the air pose and back.
	constexpr float BriefAirSeconds = 0.1f;
	AirSeconds = Movement->IsFalling() ? AirSeconds + DeltaSeconds : 0.0f;
	const bool bBriefHop = AirSeconds > 0.0f && AirSeconds < BriefAirSeconds && !bJumpedIntoAir;
	if (bBriefHop && CurrentAnimation && JumpAnimation && !bDashing && !Health->IsDead() && HurtPoseRemaining <= 0.0f)
	{
		return;
	}

	CurrentPose = FPlayerLocomotion::SelectPose(MakeLocomotionInput(), GetAnimationSlots());
	PlayLocomotionAnimation(GetAnimationForPose(CurrentPose), FPlayerLocomotion::IsLoopingPose(CurrentPose));
}

void AGrantMoneyPlayerCharacter::UpdateSlideInput()
{
	// Read as a value, not as press and release events: a key let go while the level-up choice has the game
	// paused would otherwise leave the player sliding.
	bool bHeld = false;
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const UEnhancedPlayerInput* PlayerInput = PlayerController ? Cast<UEnhancedPlayerInput>(PlayerController->PlayerInput) : nullptr;
	if (PlayerInput && SlideAction)
	{
		bHeld = PlayerInput->GetActionValue(SlideAction).Get<bool>();
	}

	Slide->SetInput(bHeld || bSlideRequested, !Dash->IsDashing() && !IsMovementAbilityBlocked());
}

void AGrantMoneyPlayerCharacter::UpdateSlidePose(float DeltaSeconds)
{
	constexpr float SlidePoseBlendSpeed = 14.0f;
	const float Target = Slide->IsSliding() ? 1.0f : 0.0f;
	if (SlidePoseAlpha == Target && Target == 0.0f)
	{
		return;
	}

	SlidePoseAlpha = FMath::FInterpTo(SlidePoseAlpha, Target, DeltaSeconds, SlidePoseBlendSpeed);

	// A static model is posed by UpdateStaticVisual; a slide animation or an Animation Blueprint does its own.
	if (StaticVisualMesh || SlideAnimation || !bUseBuiltInLocomotion)
	{
		return;
	}

	// The mesh's origin is at the feet, so tipping it back lowers the body and leaves the feet on the ground.
	const FQuat Lean = FRotator(SlideLeanDegrees * SlidePoseAlpha, 0.0, 0.0).Quaternion();
	GetMesh()->SetRelativeLocationAndRotation(GetBaseTranslationOffset() + FVector(SlideFeetForward * SlidePoseAlpha, 0.0, 0.0), Lean * GetBaseRotationOffset());
}

void AGrantMoneyPlayerCharacter::PlayLocomotionAnimation(UAnimationAsset* Animation, bool bLooping)
{
	// Restart only when the desired animation actually changes.
	if (!Animation || Animation == CurrentAnimation)
	{
		return;
	}

	// Getting up from a slide is the biggest change of shape there is, so it gets longer.
	const UAnimationStyleSettings* Style = GetDefault<UAnimationStyleSettings>();
	float BlendSeconds = Style->BlendSeconds;
	if (CurrentAnimation && CurrentAnimation == SlideAnimation)
	{
		BlendSeconds = Style->SlideExitBlendSeconds;
	}
	else if (Animation == FallAnimation || (CurrentAnimation && CurrentAnimation == LandAnimation))
	{
		BlendSeconds = Style->FallBlendSeconds;
	}

	CurrentAnimation = Animation;
	USteppedAnimInstance* Instance = USteppedAnimInstance::Play(GetMesh(), Animation, bLooping, 1.0f, false, BlendSeconds);

	// Off an edge without jumping: straight to the hanging pose at the end, with no push-off.
	if (Instance && Animation == JumpAnimation && !bJumpedIntoAir)
	{
		Instance->ShowPoseAt(Instance->GetLength());
	}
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

	ApplyVisualDataAsset(Data);
}

void AGrantMoneyPlayerCharacter::ApplyVisualDataAsset(const UGrantMoneyCharacterVisualData* Data)
{
	if (!Data)
	{
		return;
	}

	AppliedVisualData = Data;

	// The capsule first: the model is placed against its bottom.
	if (Data->bOverrideCapsule)
	{
		SetPlayerCapsuleSize(Data->CapsuleRadius, Data->CapsuleHalfHeight);
	}

	LandPoseSeconds = Data->LandSeconds;
	Landing.MovingLandSeconds = Data->MovingLandSeconds;
	Landing.MinFallSpeed = Data->LandMinFallSpeed;
	FallPoseMinSpeed = Data->FallMinSpeed;
	HurtPoseSeconds = Data->HurtSeconds;
	DeathScreenDelaySeconds = Data->DeathScreenDelaySeconds;

	USkeletalMesh* LoadedMesh = Data->SkeletalMesh.LoadSynchronous();

	// An unrigged model, when there is no rigged one.
	if (!LoadedMesh)
	{
		if (UStaticMesh* LoadedStaticMesh = Data->StaticMesh.LoadSynchronous())
		{
			ApplyStaticMeshVisual(Data, LoadedStaticMesh);
			return;
		}
	}

	USkeletalMeshComponent* CharacterMesh = GetMesh();

	if (LoadedMesh)
	{
		// Whatever was playing was made for the old mesh.
		if (CharacterMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
		{
			CharacterMesh->SetAnimation(nullptr);
		}

		CharacterMesh->SetSkeletalMesh(LoadedMesh);
	}

	// Size: the optional target height first, then the asset's own scale on top.
	float FitScale = 1.0f;
	if (const USkeletalMesh* ShownMesh = CharacterMesh->GetSkeletalMeshAsset())
	{
		const float StandingHeight = static_cast<float>(PlayerVisualBounds(ShownMesh->GetBounds().GetBox(), Data->MeshRotation, FVector::OneVector).GetSize().Z);
		FitScale = FStaticCharacterMotion::ComputeFitScale(StandingHeight, Data->FitHeight);
	}

	// Feet at the capsule's base, plus any per-asset adjustment.
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	CharacterMesh->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight) + Data->MeshOffset);
	CharacterMesh->SetRelativeRotation(Data->MeshRotation);
	CharacterMesh->SetRelativeScale3D(Data->MeshScale * FitScale);

	// ACharacter remembers where its mesh sits; keep that in step with the new placement.
	CacheInitialMeshOffset(CharacterMesh->GetRelativeLocation(), CharacterMesh->GetRelativeRotation());

	ApplyPlayerMaterialOverrides(CharacterMesh, Data->MaterialOverrides);

	// The state animations: the asset's where it has one. One of the character's own is kept only if
	// it was made for the skeleton now shown, so Manny's jog is never pushed onto another rig.
	const USkeleton* ShownSkeleton = CharacterMesh->GetSkeletalMeshAsset() ? CharacterMesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	auto Resolve = [this, ShownSkeleton](TObjectPtr<UAnimationAsset>& Slot, const TSoftObjectPtr<UAnimationAsset>& FromData, const TCHAR* SlotName)
	{
		if (UAnimationAsset* Loaded = FromData.LoadSynchronous())
		{
			Slot = Loaded;
		}
		else if (Slot && ShownSkeleton && Slot->GetSkeleton() != ShownSkeleton)
		{
			UE_LOG(LogTemp, Log, TEXT("GrantMoneyPlayerCharacter: the built-in %s animation (%s) is for another skeleton and is not used with this model."), SlotName, *Slot->GetName());
			Slot = nullptr;
		}
	};

	Resolve(IdleAnimation, Data->IdleAnimation, TEXT("Idle"));
	Resolve(JogAnimation, Data->JogAnimation, TEXT("Jog"));
	Resolve(JumpAnimation, Data->JumpAnimation, TEXT("Jump"));
	Resolve(FallAnimation, Data->FallAnimation, TEXT("Fall"));
	Resolve(LandAnimation, Data->LandAnimation, TEXT("Land"));
	Resolve(DashAnimation, Data->DashAnimation, TEXT("Dash"));
	Resolve(SlideAnimation, Data->SlideAnimation, TEXT("Slide"));
	Resolve(HurtAnimation, Data->HurtAnimation, TEXT("Hurt"));
	Resolve(DeathAnimation, Data->DeathAnimation, TEXT("Death"));
	CurrentAnimation = nullptr;

	// An Animation Blueprint or a preview animation replaces the built-in state logic.
	if (UClass* LoadedAnimClass = Data->AnimClass.LoadSynchronous())
	{
		bUseBuiltInLocomotion = false;
		CharacterMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		CharacterMesh->SetAnimInstanceClass(LoadedAnimClass);
	}
	else if (UAnimationAsset* LoadedAnim = Data->PreviewAnimation.LoadSynchronous())
	{
		bUseBuiltInLocomotion = false;
		USteppedAnimInstance::Play(CharacterMesh, LoadedAnim, true);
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
	// A dead player does not walk. Only reachable while DeathScreenDelaySeconds is running: without the
	// delay the game is paused the moment the player dies.
	if (Health->IsDead())
	{
		return;
	}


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
