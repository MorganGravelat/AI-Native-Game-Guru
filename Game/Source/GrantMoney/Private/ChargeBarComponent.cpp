// Fill out your copyright notice in the Description page of Project Settings.

#include "ChargeBarComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Engine basic shapes are 100 cm on every side, centred on their origin.
	constexpr double BarShapeSize = 100.0;

	const FName BarColorParameterName(TEXT("Color"));
}

UChargeBarComponent::UChargeBarComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BarFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;
	BarMaterial = BarFinder.Succeeded() ? BarFinder.Object : nullptr;
}

void UChargeBarComponent::OnRegister()
{
	Super::OnRegister();

	if (!Background)
	{
		Background = MakeStrip(TEXT("ChargeBarBackground"), BackgroundColor);
	}

	if (!Fill)
	{
		Fill = MakeStrip(TEXT("ChargeBarFill"), FillColor);
	}

	UpdateStrips();
}

UStaticMeshComponent* UChargeBarComponent::MakeStrip(const FName& Name, const FLinearColor& Color)
{
	UStaticMeshComponent* Strip = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), Name), RF_Transient);
	Strip->SetStaticMesh(CubeMesh);
	Strip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Strip->SetGenerateOverlapEvents(false);
	Strip->SetCanEverAffectNavigation(false);
	Strip->SetCastShadow(false);
	Strip->SetupAttachment(this);

	if (BarMaterial)
	{
		UMaterialInstanceDynamic* Tinted = UMaterialInstanceDynamic::Create(BarMaterial, this);
		Tinted->SetVectorParameterValue(BarColorParameterName, Color);
		Strip->SetMaterial(0, Tinted);
	}

	Strip->RegisterComponent();
	return Strip;
}

void UChargeBarComponent::SetProgress(float InProgress)
{
	Progress = FMath::Clamp(InProgress, 0.0f, 1.0f);
	UpdateStrips();
}

void UChargeBarComponent::SetBarVisible(bool bShowBar)
{
	bBarVisible = bShowBar;
	UpdateStrips();
}

void UChargeBarComponent::SetFillColor(const FLinearColor& Color)
{
	FillColor = Color;
	if (UMaterialInstanceDynamic* Tinted = Fill ? Cast<UMaterialInstanceDynamic>(Fill->GetMaterial(0)) : nullptr)
	{
		Tinted->SetVectorParameterValue(BarColorParameterName, Color);
	}
}

void UChargeBarComponent::UpdateStrips()
{
	if (!Background || !Fill)
	{
		return;
	}

	Background->SetVisibility(bBarVisible);
	Fill->SetVisibility(bBarVisible && Progress > 0.0f);

	Background->SetRelativeScale3D(FVector(BarThickness / BarShapeSize, BarLength / BarShapeSize, BarTall / BarShapeSize));

	// The fill grows from the left end of the bar, slightly in front of the background and a little
	// shorter in height, so the background shows as a frame around it.
	const double Filled = GetFilledLength();
	Fill->SetRelativeScale3D(FVector((BarThickness + 1.0) / BarShapeSize, FMath::Max(Filled, 0.1) / BarShapeSize, FMath::Max(BarTall - 4.0, 1.0) / BarShapeSize));
	Fill->SetRelativeLocation(FVector(1.0, -BarLength * 0.5 + Filled * 0.5, 0.0));
}

void UChargeBarComponent::FaceCamera()
{
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	if (!Controller || !Controller->PlayerCameraManager)
	{
		return;
	}

	const FVector ToCamera = Controller->PlayerCameraManager->GetCameraLocation() - GetComponentLocation();
	SetWorldRotation(FRotator(0.0, ToCamera.Rotation().Yaw, 0.0));
}
