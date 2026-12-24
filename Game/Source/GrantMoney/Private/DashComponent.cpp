// Fill out your copyright notice in the Description page of Project Settings.

#include "DashComponent.h"

#include "BossLunge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GrantMoneyAudio.h"
#include "HAL/IConsoleManager.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "RunController.h"
#include "RunUiPolicy.h"
#include "StatsComponent.h"
#include "TileMapRenderer.h"

const FName UDashComponent::InvulnerabilitySourceName(TEXT("Dash"));

namespace
{
	const FName DashRootMotionName(TEXT("GrantMoneyDash"));

	// How often (seconds) a dash may look again for a map that was not there last time.
	constexpr float ArenaSearchIntervalSeconds = 2.0f;

#if !UE_BUILD_SHIPPING
	UDashComponent* FindPlayerDash(UWorld* World, const TCHAR* CommandName)
	{
		const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		UDashComponent* Dash = Player ? Player->FindComponentByClass<UDashComponent>() : nullptr;
		if (!Dash)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: the player has no DashComponent."), CommandName);
		}

		return Dash;
	}

	// Dev-only tuning from the PIE console, so the dash can be adjusted while recording without leaving play.
	FAutoConsoleCommandWithWorldAndArgs GDashCooldownCommand(
		TEXT("GrantMoney.DashCooldown"),
		TEXT("Dev only. Sets the player's base dash cooldown and refills the dash. Usage: GrantMoney.DashCooldown <Seconds>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (UDashComponent* Dash = FindPlayerDash(World, TEXT("GrantMoney.DashCooldown")))
			{
				if (Args.Num() > 0)
				{
					Dash->CooldownSeconds = FMath::Max(0.0f, FCString::Atof(*Args[0]));
					Dash->ResetDash();
				}

				UE_LOG(LogTemp, Log, TEXT("GrantMoney.DashCooldown: base %.2f s, effective %.2f s."), Dash->CooldownSeconds, Dash->GetEffectiveCooldownSeconds());
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GDashDistanceCommand(
		TEXT("GrantMoney.DashDistance"),
		TEXT("Dev only. Sets the player's dash distance (cm) and optionally its duration (s). Usage: GrantMoney.DashDistance <Cm> [Seconds]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (UDashComponent* Dash = FindPlayerDash(World, TEXT("GrantMoney.DashDistance")))
			{
				if (Args.Num() > 0)
				{
					Dash->DashDistance = FMath::Max(0.0f, FCString::Atof(*Args[0]));
				}

				if (Args.Num() > 1)
				{
					Dash->DashDurationSeconds = FMath::Max(0.02f, FCString::Atof(*Args[1]));
				}

				UE_LOG(LogTemp, Log, TEXT("GrantMoney.DashDistance: %.0f cm in %.2f s (%.0f cm/s)."), Dash->DashDistance, Dash->DashDurationSeconds, Dash->GetDashSpeed());
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GDashChargesCommand(
		TEXT("GrantMoney.DashCharges"),
		TEXT("Dev only. Sets how many dashes the player can store and optionally the air-dash limit (-1 = unlimited). Usage: GrantMoney.DashCharges <Count> [AirDashes]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (UDashComponent* Dash = FindPlayerDash(World, TEXT("GrantMoney.DashCharges")))
			{
				if (Args.Num() > 0)
				{
					Dash->MaxCharges = FMath::Max(1, FCString::Atoi(*Args[0]));
				}

				if (Args.Num() > 1)
				{
					Dash->MaxAirDashes = FMath::Max(-1, FCString::Atoi(*Args[1]));
				}

				Dash->ResetDash();
				UE_LOG(LogTemp, Log, TEXT("GrantMoney.DashCharges: %d charge(s), %d air dash(es)."), Dash->MaxCharges, Dash->MaxAirDashes);
			}
		}));
#endif
}

UDashComponent::UDashComponent()
{
	// Ticks to run the dash and count the cooldown down. Game time, so it stops while paused.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UDashComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("DashComponent: %s is not a Character, so it cannot dash."), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}

	Stats = OwnerCharacter->FindComponentByClass<UStatsComponent>();
	Health = OwnerCharacter->FindComponentByClass<UHealthComponent>();

	// After the movement component each frame: the frame a dash's time runs out, the movement component has
	// already applied the dash's last slice of travel before this component ends it.
	if (UCharacterMovementComponent* Movement = OwnerCharacter->GetCharacterMovement())
	{
		AddTickPrerequisiteComponent(Movement);
	}
}

void UDashComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelDash();
	SetInvulnerabilityGranted(false);
	Super::EndPlay(EndPlayReason);
}

FDashSettings UDashComponent::MakeSettings() const
{
	FDashSettings Settings;
	Settings.Distance = DashDistance;
	Settings.DurationSeconds = DashDurationSeconds;
	Settings.CooldownSeconds = GetEffectiveCooldownSeconds();
	Settings.MaxCharges = MaxCharges;
	Settings.MaxAirDashes = MaxAirDashes;
	Settings.bInvulnerable = bInvulnerableWhileDashing;
	Settings.InvulnerabilitySeconds = InvulnerabilitySeconds;
	return Settings;
}

float UDashComponent::GetEffectiveCooldownSeconds() const
{
	const float WithModifiers = Stats ? Stats->GetStatFromBase(EGrantMoneyStat::DashCooldown, CooldownSeconds) : CooldownSeconds;

	// The floor never raises a base cooldown a designer deliberately set below it.
	return FDashMath::ClampCooldown(WithModifiers, FMath::Min(MinCooldownSeconds, CooldownSeconds));
}

float UDashComponent::GetDashSpeed() const
{
	return FDashMath::ComputeSpeed(DashDistance, DashDurationSeconds);
}

float UDashComponent::GetReadyFraction() const
{
	return State.GetReadyFraction(MakeSettings());
}

float UDashComponent::GetCooldownRemaining() const
{
	return State.GetCooldownRemaining(MakeSettings());
}

int32 UDashComponent::GetCharges() const
{
	return State.GetCharges(MakeSettings());
}

bool UDashComponent::IsBlocked() const
{
	const UWorld* World = GetWorld();
	if (!World || World->IsPaused() || !OwnerCharacter)
	{
		return true;
	}

	if (Health && Health->IsDead())
	{
		return true;
	}

	const ARunController* Run = ARunController::Find(World);
	return Run && FRunUiPolicy::IsTerminal(Run->GetState());
}

bool UDashComponent::CanDash() const
{
	if (IsBlocked())
	{
		return false;
	}

	const UCharacterMovementComponent* Movement = OwnerCharacter->GetCharacterMovement();
	return Movement && Movement->MovementMode != MOVE_None && State.CanStart(MakeSettings(), Movement->IsFalling());
}

void UDashComponent::SetArenaOverride(const FSpawnArena& InArena)
{
	Arena = InArena;
	bArenaOverridden = true;
	bArenaResolved = Arena.IsValid();
}

const FSpawnArena* UDashComponent::ResolveArena()
{
	if (bArenaResolved)
	{
		return &Arena;
	}

	const UWorld* World = GetWorld();
	if (bArenaOverridden || !World || World->GetRealTimeSeconds() < ArenaSearchCooldown)
	{
		return nullptr;
	}

	for (TActorIterator<ATileMapRenderer> It(World); It; ++It)
	{
		if (It->IsMapReady() && FSpawnArena::FromRenderer(*It, Arena))
		{
			bArenaResolved = true;
			return &Arena;
		}

		break;
	}

	ArenaSearchCooldown = World->GetRealTimeSeconds() + ArenaSearchIntervalSeconds;
	return nullptr;
}

bool UDashComponent::RequestDash(FVector MovementInput)
{
	if (!CanDash())
	{
		return false;
	}

	UCharacterMovementComponent* Movement = OwnerCharacter->GetCharacterMovement();
	const FVector Direction = FDashMath::ResolveDirection(MovementInput, OwnerCharacter->GetActorForwardVector());
	const FDashSettings Settings = MakeSettings();
	const float Speed = GetDashSpeed();
	if (Direction.IsNearlyZero() || Speed <= 0.0f)
	{
		return false;
	}

	// Shorten the dash to stay on the map. A dasher that is somehow already off the playable cells is
	// not limited (it must be able to dash back), and the boundary wall still blocks it.
	float DurationLimit = -1.0f;
	if (bKeepInsidePlayableArea)
	{
		const FSpawnArena* Playable = ResolveArena();
		const FVector Start = OwnerCharacter->GetActorLocation();
		if (Playable && Playable->IsLocationPlayable(Start))
		{
			// Map edge only. Hills (SCRUM-X2) are left to the swept movement: a dash may start in the air
			// above a ledge, and one that runs off a ledge simply falls when it ends.
			const float SafeDistance = FBossLungeMath::ComputeSafeDistance(*Playable, Start, Direction, Settings.Distance, 0.0f, 25.0f, false);
			DurationLimit = FBossLungeMath::ComputeSafeDuration(SafeDistance, Speed, Settings.DurationSeconds);
		}
	}

	if (!State.TryStart(Settings, Movement->IsFalling(), DurationLimit))
	{
		return false;
	}

	DashDirection = Direction;
	bDashShortened = State.ActiveDashDuration < Settings.DurationSeconds - UE_KINDA_SMALL_NUMBER;
	const float ExitSpeed = bDashShortened ? 0.0f : Movement->GetMaxSpeed();

	// A constant-velocity override: movement input and gravity are ignored for the dash's length, and the
	// movement component still sweeps the capsule, so walls stop it.
	TSharedPtr<FRootMotionSource_ConstantForce> Source = MakeShared<FRootMotionSource_ConstantForce>();
	Source->InstanceName = DashRootMotionName;
	Source->AccumulateMode = ERootMotionAccumulateMode::Override;
	Source->Priority = 5;
	Source->Force = Direction * Speed;
	Source->Duration = State.ActiveDashDuration;
	Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Source->FinishVelocityParams.ClampVelocity = ExitSpeed;
	RootMotionSourceId = Movement->ApplyRootMotionSource(Source);

	// Face the way the dash goes; movement input cannot turn the character until it ends.
	OwnerCharacter->SetActorRotation(Direction.Rotation());

	SetInvulnerabilityGranted(State.IsInvulnerable());
	GrantMoneyAudio::Play2D(this, DashSound);
	OnDashStarted.Broadcast(Direction);
	return true;
}

void UDashComponent::StopDashMovement()
{
	if (!OwnerCharacter)
	{
		return;
	}

	UCharacterMovementComponent* Movement = OwnerCharacter->GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	if (RootMotionSourceId != 0)
	{
		// The movement component only cleans the source up on its next move, and would clamp the speed again then. By
		// that time a slide may have taken the dash's speed over. The limit below is the one that counts.
		if (const TSharedPtr<FRootMotionSource> Source = Movement->GetRootMotionSourceByID(RootMotionSourceId))
		{
			Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
		}
		Movement->RemoveRootMotionSourceByID(RootMotionSourceId);
		RootMotionSourceId = 0;
	}

	// Leave the dash at no more than normal top speed (a standstill if it was cut short at the map edge),
	// and never with upward speed from the dash itself.
	const float MaxSpeed = bDashShortened ? 0.0f : Movement->GetMaxSpeed();
	bLastDashCutShort = bDashShortened;
	bDashShortened = false;
	FVector Flat(Movement->Velocity.X, Movement->Velocity.Y, 0.0);
	if (Flat.SizeSquared() > FMath::Square(MaxSpeed))
	{
		Flat = Flat.GetSafeNormal() * MaxSpeed;
	}

	Movement->Velocity = FVector(Flat.X, Flat.Y, FMath::Min(Movement->Velocity.Z, 0.0));
}

void UDashComponent::CancelDash()
{
	if (State.Interrupt(MakeSettings()))
	{
		StopDashMovement();
		bLastDashCutShort = true;
		SetInvulnerabilityGranted(false);
		OnDashEnded.Broadcast();
	}
}

void UDashComponent::ResetDash()
{
	const bool bWasDashing = State.IsDashing();
	if (bWasDashing)
	{
		StopDashMovement();
		bLastDashCutShort = true;
	}

	State.Reset();
	SetInvulnerabilityGranted(false);

	if (bWasDashing)
	{
		OnDashEnded.Broadcast();
	}
}

void UDashComponent::SetInvulnerabilityGranted(bool bGranted)
{
	if (bGranted == bInvulnerabilityGranted)
	{
		return;
	}

	bInvulnerabilityGranted = bGranted;
	if (!Health)
	{
		return;
	}

	if (bGranted)
	{
		Health->AddInvulnerability(InvulnerabilitySourceName);
	}
	else
	{
		Health->RemoveInvulnerability(InvulnerabilitySourceName);
	}
}

void UDashComponent::AdvanceDash(float DeltaSeconds)
{
	if (!OwnerCharacter)
	{
		return;
	}

	const UCharacterMovementComponent* Movement = OwnerCharacter->GetCharacterMovement();
	if (Movement && Movement->IsMovingOnGround())
	{
		State.NotifyGrounded();
	}

	const EDashEvent Event = State.Advance(MakeSettings(), DeltaSeconds);
	SetInvulnerabilityGranted(State.IsInvulnerable());

	if (Event == EDashEvent::DashEnded)
	{
		StopDashMovement();
		OnDashEnded.Broadcast();
	}
}

void UDashComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AdvanceDash(DeltaTime);
}
