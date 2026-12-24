// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ChargeBarComponent.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * A progress bar that floats in the world and turns to face the camera (SCRUM-X5): a background strip
 * with a fill that grows from its left end. It is the reward totem's charge bar (SCRUM-39) made into a
 * component, so anything that charges can show one by adding it and calling SetProgress; the portal does.
 * Built from two engine cubes with the opaque BasicShapeMaterial, so it needs no assets.
 *
 * The component's own location is the centre of the bar. It only draws: no collision, no shadows.
 */
UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class GRANTMONEY_API UChargeBarComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UChargeBarComponent();

	// 0 = empty, 1 = full. Clamped.
	UFUNCTION(BlueprintCallable, Category = "Charge Bar")
	void SetProgress(float InProgress);

	UFUNCTION(BlueprintPure, Category = "Charge Bar")
	float GetProgress() const { return Progress; }

	// Shows or hides both strips.
	UFUNCTION(BlueprintCallable, Category = "Charge Bar")
	void SetBarVisible(bool bShowBar);

	bool IsBarVisible() const { return bBarVisible; }

	// Changes the fill colour (for example when a charge completes).
	void SetFillColor(const FLinearColor& Color);

	// Turns the bar to face the first player's camera (yaw only, so it stays upright). Call each frame
	// while it is visible.
	void FaceCamera();

	// Length of the filled part in cm at the current progress.
	float GetFilledLength() const { return BarLength * Progress; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Charge Bar", meta = (ClampMin = "1.0", Units = "cm"))
	float BarLength = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Charge Bar", meta = (ClampMin = "1.0", Units = "cm"))
	float BarTall = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Charge Bar", meta = (ClampMin = "0.5", Units = "cm"))
	float BarThickness = 4.0f;

	// Plain 0..1 colours: the bar material is opaque and lit, not a glow.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Charge Bar")
	FLinearColor FillColor = FLinearColor(0.85f, 0.05f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Charge Bar")
	FLinearColor BackgroundColor = FLinearColor::White;

protected:
	virtual void OnRegister() override;

private:
	UStaticMeshComponent* MakeStrip(const FName& Name, const FLinearColor& Color);
	void UpdateStrips();

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BarMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Background;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Fill;

	float Progress = 0.0f;
	bool bBarVisible = true;
};
