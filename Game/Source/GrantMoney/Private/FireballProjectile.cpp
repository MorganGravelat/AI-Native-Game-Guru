// Fill out your copyright notice in the Description page of Project Settings.

#include "FireballProjectile.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// The imported flame's round head points along +Y; this turns it to the actor's forward (+X).
	const FRotator FlameHeadForward(0.0, -90.0, 0.0);
}

AFireballProjectile::AFireballProjectile()
{
	// The arrow's shapes step aside.
	for (UStaticMeshComponent* ArrowShape : { ShaftMesh.Get(), TipMesh.Get() })
	{
		ArrowShape->SetStaticMesh(nullptr);
		ArrowShape->SetVisibility(false);
	}

	FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlameMesh"));
	FlameMesh->SetupAttachment(Root);
	FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameMesh->SetGenerateOverlapEvents(false);
	FlameMesh->SetCanEverAffectNavigation(false);
	FlameMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FlameFinder(TEXT("/Game/Characters/DarkWizard/Fireball/SM_Fireball.SM_Fireball"));
	if (FlameFinder.Succeeded())
	{
		FlameMesh->SetStaticMesh(FlameFinder.Object);
	}
	FlameMesh->SetRelativeTransform(ComputeFlamePose(0.0f));
}

void AFireballProjectile::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	FlameMesh->SetRelativeTransform(ComputeFlamePose(0.0f));
}

FTransform AFireballProjectile::ComputeFlamePose(float Seconds) const
{
	const FQuat Spin(FVector::ForwardVector, FMath::DegreesToRadians(static_cast<double>(SpinDegreesPerSecond) * Seconds));
	const double Flicker = 1.0 + FlickerAmount * FMath::Sin(UE_DOUBLE_TWO_PI * FlickersPerSecond * Seconds);
	return FTransform(Spin * FlameHeadForward.Quaternion(), FVector::ZeroVector, FVector(FlameScale * Flicker));
}

void AFireballProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsActorBeingDestroyed())
	{
		FlameSeconds += DeltaSeconds;
		FlameMesh->SetRelativeTransform(ComputeFlamePose(FlameSeconds));
	}
}
