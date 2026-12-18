// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

/**
 * Helpers for the placeholder looks of the Module 4 enemies and their attacks (SCRUM-X3): engine basic
 * shapes with the engine's BasicShapeMaterial, tinted through its "Color" parameter. Visual only, no
 * collision. Everything built here is an ordinary component, so a Blueprint child can swap the mesh and
 * material for real art without touching gameplay.
 */
namespace EnemyPlaceholder
{
	inline const TCHAR* SpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	inline const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	inline const TCHAR* CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	inline const TCHAR* ConePath = TEXT("/Engine/BasicShapes/Cone.Cone");

	// BasicShapeMaterial exposes its colour as a vector parameter with this name.
	inline const FName ColorParameterName(TEXT("Color"));

	// Constructor only. One engine shape (100 cm across at scale 1), attached to Parent.
	inline UStaticMeshComponent* AddShape(AActor* Owner, USceneComponent* Parent, FName Name, const TCHAR* MeshPath,
		const FVector& Scale, const FVector& Location = FVector::ZeroVector, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Mesh = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetRelativeLocationAndRotation(Location, Rotation);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);

		ConstructorHelpers::FObjectFinder<UStaticMesh> MeshFinder(MeshPath);
		if (MeshFinder.Succeeded())
		{
			Mesh->SetStaticMesh(MeshFinder.Object);
		}

		ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (MaterialFinder.Succeeded())
		{
			Mesh->SetMaterial(0, MaterialFinder.Object);
		}

		return Mesh;
	}

	// Constructor only. An empty component at the bottom of the owner's capsule that the shapes hang from.
	// Because it sits on the ground, scaling it (the emergence rise, a crouch) keeps the feet planted.
	inline USceneComponent* AddVisualRoot(AActor* Owner, USceneComponent* Parent, float CapsuleHalfHeight)
	{
		USceneComponent* Root = Owner->CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
		Root->SetupAttachment(Parent);
		Root->SetRelativeLocation(FVector(0.0, 0.0, -CapsuleHalfHeight));
		return Root;
	}

	// Runtime. Gives the mesh its own material instance in Color. Returns null (and changes nothing) if
	// the mesh has no material in slot 0. A material without a "Color" parameter simply ignores the tint.
	inline UMaterialInstanceDynamic* Tint(UStaticMeshComponent* Mesh, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Material = Mesh ? Mesh->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
		if (Material)
		{
			Material->SetVectorParameterValue(ColorParameterName, Color);
		}

		return Material;
	}
}
