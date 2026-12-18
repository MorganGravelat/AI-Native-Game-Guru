// Fill out your copyright notice in the Description page of Project Settings.

#include "DamageNumberComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "CombatDamageSubsystem.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// The number pops in this much oversized and settles over the first part of its life...
	constexpr float PopScale = 1.35f;
	constexpr float PopEndAlpha = 0.2f;

	// ...then shrinks to this over the last part.
	constexpr float FadeStartAlpha = 0.65f;
	constexpr float EndScale = 0.4f;
}

FString FDamageNumberMath::FormatDamage(float Damage, bool bCritical)
{
	const int32 Rounded = Damage > 0.0f ? FMath::Max(1, FMath::RoundToInt32(Damage)) : 0;
	return bCritical ? FString::Printf(TEXT("%d!"), Rounded) : FString::FromInt(Rounded);
}

float FDamageNumberMath::GetRiseAt(float Alpha, float RiseDistance)
{
	// Ease out: 1 - (1 - a)^2.
	const float Clamped = FMath::Clamp(Alpha, 0.0f, 1.0f);
	return FMath::Max(0.0f, RiseDistance) * (1.0f - FMath::Square(1.0f - Clamped));
}

float FDamageNumberMath::GetScaleAt(float Alpha)
{
	const float Clamped = FMath::Clamp(Alpha, 0.0f, 1.0f);
	if (Clamped < PopEndAlpha)
	{
		return FMath::Lerp(PopScale, 1.0f, Clamped / PopEndAlpha);
	}

	if (Clamped > FadeStartAlpha)
	{
		return FMath::Lerp(1.0f, EndScale, (Clamped - FadeStartAlpha) / (1.0f - FadeStartAlpha));
	}

	return 1.0f;
}

FRotator FDamageNumberMath::GetFacingRotation(const FRotator& CameraRotation)
{
	// Text reads from its +X side, so its +X has to point back along the camera's view direction.
	FRotator Facing = (-CameraRotation.Vector()).Rotation();
	Facing.Roll = 0.0;
	return Facing;
}

ADamageNumber::ADamageNumber()
{
	// Ticks only while a number is showing.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetCanBeDamaged(false);

	TextComponent = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Text"));
	RootComponent = TextComponent;
	TextComponent->SetHorizontalAlignment(EHTA_Center);
	TextComponent->SetVerticalAlignment(EVRTA_TextCenter);
	TextComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextComponent->SetGenerateOverlapEvents(false);
	TextComponent->SetCanEverAffectNavigation(false);
	TextComponent->SetCastShadow(false);
	TextComponent->SetVisibility(false);
}

void ADamageNumber::Play(const FVector& Location, const FString& Text, const FColor& Color, float WorldSize, float LifetimeSeconds, float RiseDistance)
{
	StartLocation = Location;
	Elapsed = 0.0f;
	Lifetime = FMath::Max(LifetimeSeconds, 0.05f);
	Rise = FMath::Max(0.0f, RiseDistance);
	BaseWorldSize = FMath::Max(1.0f, WorldSize);
	bPlaying = true;

	TextComponent->SetText(FText::FromString(Text));
	TextComponent->SetTextRenderColor(Color);
	TextComponent->SetWorldSize(BaseWorldSize);
	TextComponent->SetVisibility(true);
	SetActorTickEnabled(true);

	ApplyPose();
}

void ADamageNumber::Finish()
{
	bPlaying = false;
	TextComponent->SetVisibility(false);
	SetActorTickEnabled(false);
}

void ADamageNumber::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bPlaying)
	{
		return;
	}

	Elapsed += DeltaSeconds;
	if (Elapsed >= Lifetime)
	{
		Finish();
		return;
	}

	ApplyPose();
}

void ADamageNumber::ApplyPose()
{
	const float Alpha = Lifetime > 0.0f ? Elapsed / Lifetime : 1.0f;

	FRotator Facing = GetActorRotation();
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Facing = FDamageNumberMath::GetFacingRotation(Camera->GetCameraRotation());
	}

	SetActorLocationAndRotation(StartLocation + FVector(0.0, 0.0, static_cast<double>(FDamageNumberMath::GetRiseAt(Alpha, Rise))), Facing);

	// Scaling the actor only moves a transform; changing the text's world size would rebuild the text mesh every frame.
	SetActorScale3D(FVector(static_cast<double>(FDamageNumberMath::GetScaleAt(Alpha))));
}

UDamageNumberComponent::UDamageNumberComponent()
{
	// Event driven: the numbers animate themselves.
	PrimaryComponentTick.bCanEverTick = false;
}

void UDamageNumberComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UCombatDamageSubsystem* Damage = UCombatDamageSubsystem::Get(this))
	{
		DamageDealtHandle = Damage->OnDamageDealt.AddUObject(this, &UDamageNumberComponent::HandleDamageDealt);
	}
}

void UDamageNumberComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCombatDamageSubsystem* Damage = UCombatDamageSubsystem::Get(this))
	{
		Damage->OnDamageDealt.Remove(DamageDealtHandle);
	}
	DamageDealtHandle.Reset();

	for (ADamageNumber* Number : Numbers)
	{
		if (IsValid(Number))
		{
			Number->Destroy();
		}
	}
	Numbers.Reset();

	Super::EndPlay(EndPlayReason);
}

void UDamageNumberComponent::HandleDamageDealt(AActor* Attacker, AActor* Target, float Damage, bool bCritical, const FVector& Location)
{
	// Only the owner's own hits: an enemy that one day deals damage this way gets no numbers from here.
	if (Attacker && Attacker == GetOwner())
	{
		ShowNumber(Location, Damage, bCritical);
	}
}

void UDamageNumberComponent::SetShowDamageNumbers(bool bShow)
{
	bShowDamageNumbers = bShow;
	if (bShow)
	{
		return;
	}

	for (ADamageNumber* Number : Numbers)
	{
		if (IsValid(Number))
		{
			Number->Finish();
		}
	}
}

int32 UDamageNumberComponent::GetActiveNumberCount() const
{
	int32 Count = 0;
	for (const ADamageNumber* Number : Numbers)
	{
		Count += IsValid(Number) && Number->IsPlaying() ? 1 : 0;
	}

	return Count;
}

ADamageNumber* UDamageNumberComponent::AcquireNumber()
{
	Numbers.RemoveAll([](const ADamageNumber* Number) { return !IsValid(Number); });

	ADamageNumber* Oldest = nullptr;
	for (ADamageNumber* Number : Numbers)
	{
		if (!Number->IsPlaying())
		{
			return Number;
		}

		if (!Oldest || Number->GetElapsedSeconds() > Oldest->GetElapsedSeconds())
		{
			Oldest = Number;
		}
	}

	UWorld* World = GetWorld();
	if (World && Numbers.Num() < FMath::Max(1, MaxActiveNumbers))
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;

		if (ADamageNumber* Number = World->SpawnActor<ADamageNumber>(ADamageNumber::StaticClass(), FTransform::Identity, Params))
		{
			if (UTextRenderComponent* Text = Number->GetTextComponent())
			{
				if (TextMaterial)
				{
					Text->SetTextMaterial(TextMaterial);
				}

				if (TextFont)
				{
					Text->SetFont(TextFont);
				}
			}

			Numbers.Add(Number);
			return Number;
		}
	}

	// The pool is full and every number is showing: the one closest to finishing is cut short.
	return Oldest;
}

ADamageNumber* UDamageNumberComponent::ShowNumber(const FVector& Location, float Damage, bool bCritical)
{
	if (!bShowDamageNumbers || Damage < MinDamageToShow)
	{
		return nullptr;
	}

	ADamageNumber* Number = AcquireNumber();
	if (!Number)
	{
		return nullptr;
	}

	// Cosmetic only, so the global random functions are fine: this never affects gameplay or a test's rolls.
	const FVector Jitter(FMath::FRandRange(-HorizontalJitter, HorizontalJitter), FMath::FRandRange(-HorizontalJitter, HorizontalJitter), 0.0);
	const FVector Start = Location + Jitter + FVector(0.0, 0.0, static_cast<double>(StartHeightOffset));

	Number->Play(Start, FDamageNumberMath::FormatDamage(Damage, bCritical), bCritical ? CriticalColor : NormalColor,
		bCritical ? CriticalSize : NormalSize, LifetimeSeconds, RiseDistance);
	return Number;
}
