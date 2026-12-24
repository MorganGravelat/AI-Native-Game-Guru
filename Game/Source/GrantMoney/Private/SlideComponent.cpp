// Fill out your copyright notice in the Description page of Project Settings.

#include "SlideComponent.h"

#include "DashComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SlideProjectSettings.h"

USlideComponent::USlideComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void USlideComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlideComponent: %s is not a Character, so it cannot slide."), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}

	// Before the movement component each frame, so it moves with the velocity set here.
	OwnerCharacter->GetCharacterMovement()->AddTickPrerequisiteComponent(this);

	Dash = OwnerCharacter->FindComponentByClass<UDashComponent>();
	if (Dash)
	{
		Dash->OnDashStarted.AddUniqueDynamic(this, &USlideComponent::HandleDashStarted);
		Dash->OnDashEnded.AddUniqueDynamic(this, &USlideComponent::HandleDashEnded);
	}
}

void USlideComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelSlide();
	Super::EndPlay(EndPlayReason);
}

const FSlideSettings& USlideComponent::GetSettings() const
{
	return SettingsOverride.IsSet() ? SettingsOverride.GetValue() : GetDefault<USlideProjectSettings>()->Slide;
}

void USlideComponent::HandleDashStarted(FVector Direction)
{
	SpeedBeforeDash = OwnerCharacter ? static_cast<float>(OwnerCharacter->GetCharacterMovement()->Velocity.Size2D()) : 0.0f;
	DashOfferRemaining = 0.0f;
}

void USlideComponent::HandleDashEnded()
{
	// A dash that was stopped early (a knockback, the edge of the map) leaves nothing to carry on.
	if (!OwnerCharacter || !Dash || Dash->WasLastDashCutShort())
	{
		return;
	}

	const FSlideSettings& Settings = GetSettings();
	DashOfferSpeed = FMath::Min(Settings.MaxSpeed, FMath::Max(SpeedBeforeDash, Dash->GetDashSpeed() * Settings.DashCarry));
	DashOfferDirection = Dash->GetDashDirection();
	DashOfferRemaining = Settings.DashCarryWindow;

	UCharacterMovementComponent* Movement = OwnerCharacter->GetCharacterMovement();
	if (!bHeld || DashOfferSpeed <= Movement->Velocity.Size2D())
	{
		return;
	}

	// The key is already down: carry on at once. In the air it is speed being carried, as after a jump out of a slide.
	Movement->Velocity = FVector(DashOfferDirection.X * DashOfferSpeed, DashOfferDirection.Y * DashOfferSpeed, Movement->Velocity.Z);
	State.Reset();
	State.bCarryingMomentum = true;
	bAllowed = true;
	SetMovementOverride(true, false);
}

void USlideComponent::SetInput(bool bInHeld, bool bInAllowed)
{
	bHeld = bInHeld;
	bAllowed = bInAllowed;
}

void USlideComponent::CancelSlide()
{
	State.Reset();
	DashOfferRemaining = 0.0f;
	SetMovementOverride(false, false);
}

void USlideComponent::SetMovementOverride(bool bNoBraking, bool bNoInput)
{
	UCharacterMovementComponent* Movement = OwnerCharacter ? OwnerCharacter->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}

	const bool bWanted = bNoBraking || bNoInput;
	if (bWanted && !bOverridden)
	{
		NormalAcceleration = Movement->MaxAcceleration;
		NormalBrakingFrictionFactor = Movement->BrakingFrictionFactor;
		NormalBrakingDeceleration = Movement->BrakingDecelerationWalking;
	}

	if (bWanted || bOverridden)
	{
		Movement->MaxAcceleration = bNoInput ? 0.0f : NormalAcceleration;
		Movement->BrakingFrictionFactor = bNoBraking ? 0.0f : NormalBrakingFrictionFactor;
		Movement->BrakingDecelerationWalking = bNoBraking ? 0.0f : NormalBrakingDeceleration;
	}

	bOverridden = bWanted;
}

void USlideComponent::AdvanceSlide(float DeltaSeconds)
{
	UCharacterMovementComponent* Movement = OwnerCharacter ? OwnerCharacter->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}

	const FSlideSettings& Settings = GetSettings();
	BoostCooldownRemaining = FMath::Max(0.0f, BoostCooldownRemaining - DeltaSeconds);
	DashOfferRemaining = FMath::Max(0.0f, DashOfferRemaining - DeltaSeconds);

	const float GroundSpeed = static_cast<float>(Movement->Velocity.Size2D());
	const bool bWasSliding = State.bSliding;
	const bool bWasCarrying = State.bCarryingMomentum;
	State.Advance(Settings, DeltaSeconds, bHeld, bAllowed, Movement->IsMovingOnGround(), GroundSpeed);

	if (State.bSliding && !bWasSliding)
	{
		if (DashOfferRemaining > 0.0f && DashOfferSpeed > GroundSpeed)
		{
			// Pressed just after a dash.
			Movement->Velocity = FVector(DashOfferDirection.X * DashOfferSpeed, DashOfferDirection.Y * DashOfferSpeed, Movement->Velocity.Z);
		}
		else if (!bWasCarrying && BoostCooldownRemaining <= 0.0f && GroundSpeed > UE_KINDA_SMALL_NUMBER)
		{
			const double Scale = FSlideMath::ComputeStartSpeed(Settings, GroundSpeed, Movement->GetMaxSpeed()) / GroundSpeed;
			Movement->Velocity = FVector(Movement->Velocity.X * Scale, Movement->Velocity.Y * Scale, Movement->Velocity.Z);
			BoostCooldownRemaining = Settings.StartBoostCooldown;
		}
		DashOfferRemaining = 0.0f;
	}

	if (State.bSliding)
	{
		// This frame's input if it has been added already, else what the movement component used last.
		FVector Input = OwnerCharacter->GetPendingMovementInputVector();
		if (Input.IsNearlyZero())
		{
			Input = OwnerCharacter->GetLastMovementInputVector();
		}

		const FHitResult& Floor = Movement->CurrentFloor.HitResult;
		const FVector FloorNormal = Movement->CurrentFloor.bBlockingHit ? FVector(Floor.ImpactNormal) : FVector::UpVector;
		const FVector Flat = FSlideMath::ComputeVelocity(Settings, Movement->Velocity, FloorNormal, Input, DeltaSeconds);
		Movement->Velocity = FVector(Flat.X, Flat.Y, Movement->Velocity.Z);

		// With input acceleration off the movement component no longer turns the character.
		if (!Flat.IsNearlyZero(1.0))
		{
			OwnerCharacter->SetActorRotation(FRotator(0.0, Flat.Rotation().Yaw, 0.0));
		}
	}

	// Carried speed only matters above the running speed: an ordinary landing stops as it always did.
	const bool bCoasting = State.bCarryingMomentum && Movement->Velocity.Size2D() > Movement->GetMaxSpeed();
	SetMovementOverride(State.bSliding || bCoasting, State.bSliding);
}

void USlideComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AdvanceSlide(DeltaTime);
}
