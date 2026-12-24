// Fill out your copyright notice in the Description page of Project Settings.

#include "GroundTelegraphAttack.h"

#include "EnemyBase.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "GrantMoneyAudio.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// The engine cylinder is 100 cm across and 100 cm tall at scale 1.
	constexpr double TelegraphShapeSize = 100.0;

	// Thickness of the discs, and how far each floats above the ground so they do not flicker against it
	// or each other (cm).
	constexpr double DiscThickness = 2.0;
	constexpr double RingLift = 2.0;
	constexpr double FillLift = 3.5;

	// The fill never starts at nothing, so the centre of the circle is visible from the first frame.
	constexpr float MinFillAlpha = 0.04f;

	constexpr double LobVisualDiameter = 35.0;
}

AGroundTelegraphAttack::AGroundTelegraphAttack()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetCanBeDamaged(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	const FVector DiscScale(1.0, 1.0, DiscThickness / TelegraphShapeSize);
	RingMesh = EnemyPlaceholder::AddShape(this, Root, TEXT("RingMesh"), EnemyPlaceholder::CylinderPath, DiscScale, FVector(0.0, 0.0, RingLift));
	FillMesh = EnemyPlaceholder::AddShape(this, Root, TEXT("FillMesh"), EnemyPlaceholder::CylinderPath, DiscScale, FVector(0.0, 0.0, FillLift));
	LobMesh = EnemyPlaceholder::AddShape(this, Root, TEXT("LobMesh"), EnemyPlaceholder::SpherePath, FVector(LobVisualDiameter / TelegraphShapeSize));

	for (UStaticMeshComponent* Mesh : { RingMesh.Get(), FillMesh.Get(), LobMesh.Get() })
	{
		Mesh->SetCastShadow(false);
		Mesh->SetVisibility(false);
	}
}

void AGroundTelegraphAttack::Begin(const FVector& InGroundPoint, bool bInShowLob, const FVector& InLobStart)
{
	GroundPoint = InGroundPoint;
	LobStart = InLobStart;
	bShowLob = bInShowLob;
	bBegun = true;
	FlashElapsed = 0.0f;
	DamagedCount = 0;
	KnockedBackCount = 0;
	State.Start(FuseSeconds);

	OwnerEnemy = Cast<AEnemyBase>(GetOwner());
	bHadOwnerEnemy = OwnerEnemy.IsValid();

	SetActorLocationAndRotation(GroundPoint, FRotator::ZeroRotator);

	RingMaterial = EnemyPlaceholder::Tint(RingMesh, RingColor);
	FillMaterial = EnemyPlaceholder::Tint(FillMesh, FillColor);
	EnemyPlaceholder::Tint(LobMesh, FillColor);

	RingMesh->SetVisibility(true);
	FillMesh->SetVisibility(true);
	LobMesh->SetVisibility(bShowLob);
	UpdateVisual();

	GrantMoneyAudio::PlayAtLocation(this, WarningSound, GroundPoint);
}

void AGroundTelegraphAttack::MoveTo(const FVector& InGroundPoint)
{
	if (bBegun && !State.bDetonated)
	{
		GroundPoint = InGroundPoint;
		SetActorLocation(GroundPoint);
	}
}

void AGroundTelegraphAttack::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

bool AGroundTelegraphAttack::ShouldCancel() const
{
	if (bCancelIfOwnerDies && bHadOwnerEnemy)
	{
		const AEnemyBase* Enemy = OwnerEnemy.Get();
		if (!Enemy || Enemy->IsActorBeingDestroyed() || Enemy->GetHealth()->IsDead())
		{
			return true;
		}
	}

	return AEnemyBase::IsRunOver(GetWorld());
}

void AGroundTelegraphAttack::Advance(float DeltaSeconds)
{
	if (!bBegun || IsActorBeingDestroyed())
	{
		return;
	}

	if (State.bDetonated)
	{
		// Landed: flash for a moment, then go.
		FlashElapsed += FMath::Max(0.0f, DeltaSeconds);
		if (FlashElapsed >= ImpactFlashSeconds)
		{
			Destroy();
		}
		return;
	}

	if (ShouldCancel())
	{
		Cancel();
		return;
	}

	// Detonate marks the state itself, so the fuse is only advanced here, never asked to detonate.
	State.Advance(DeltaSeconds, false);
	UpdateVisual();

	if (bDetonateWhenFull && State.IsFull())
	{
		Detonate();
	}
}

void AGroundTelegraphAttack::Cancel()
{
	bBegun = false;
	Destroy();
}

int32 AGroundTelegraphAttack::Detonate()
{
	if (!bBegun || !State.MarkDetonated())
	{
		return 0;
	}

	GrantMoneyAudio::PlayAtLocation(this, ImpactSound, GroundPoint);

	// The landing look: the whole circle in the impact colour, the shot gone.
	FillMesh->SetRelativeScale3D(FVector(Radius * 2.0 / TelegraphShapeSize, Radius * 2.0 / TelegraphShapeSize, DiscThickness / TelegraphShapeSize));
	if (FillMaterial)
	{
		FillMaterial->SetVectorParameterValue(EnemyPlaceholder::ColorParameterName, ImpactColor);
	}
	LobMesh->SetVisibility(false);

	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}

	// Everything pawn-like near the circle; the exact rule (centre inside the circle, feet near its height)
	// is FGroundTelegraphState::IsInside.
	const float QueryHalfHeight = FMath::Max(MaxHeightAbove, MaxDepthBelow) + 200.0f;
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GroundTelegraphAttack), false, this);
	World->OverlapMultiByObjectType(Overlaps, GroundPoint, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeBox(FVector(Radius + 100.0, Radius + 100.0, QueryHalfHeight)), QueryParams);

	TSet<AActor*> Seen;
	const AActor* OwnerActor = GetOwner();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!IsValid(Target) || Target == OwnerActor || Seen.Contains(Target))
		{
			continue;
		}
		Seen.Add(Target);

		float TargetRadius = 0.0f;
		float TargetHalfHeight = 0.0f;
		Target->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
		const FVector TargetLocation = Target->GetActorLocation();
		if (!FGroundTelegraphState::IsInside(GroundPoint, Radius, TargetLocation, TargetLocation.Z - TargetHalfHeight, MaxHeightAbove, MaxDepthBelow))
		{
			continue;
		}

		const bool bIsEnemy = Target->IsA<AEnemyBase>();
		bool bAffected = false;

		if (bIsEnemy)
		{
			// Never damaged. Shoved only if asked.
			bAffected = bKnockbackEnemies && ApplyKnockbackTo(Target);
			KnockedBackCount += bAffected ? 1 : 0;
		}
		else if (AEnemyBase::CanEnemyAttackHurt(Target))
		{
			// Knockback first: a hit that kills should not then try to throw a dead player.
			if (ApplyKnockbackTo(Target))
			{
				++KnockedBackCount;
				bAffected = true;
			}

			if (Damage > 0.0f)
			{
				AActor* Causer = GetOwner() ? GetOwner() : this;
				UGameplayStatics::ApplyDamage(Target, Damage, nullptr, Causer, UDamageType::StaticClass());
				++DamagedCount;
				bAffected = true;
			}
		}

		Seen.Add(Target);
		if (bAffected)
		{
			UE_LOG(LogTemp, Log, TEXT("GroundTelegraphAttack: %s caught %s (damage %.1f, knockback %.0f cm/s)."), *GetNameSafe(GetOwner()), *Target->GetName(), Damage, KnockbackSpeed);
		}
	}

	if (ImpactFlashSeconds <= 0.0f)
	{
		Destroy();
	}

	return DamagedCount + KnockedBackCount;
}

bool AGroundTelegraphAttack::ApplyKnockbackTo(AActor* Target) const
{
	if (KnockbackSpeed <= 0.0f && KnockbackUpSpeed <= 0.0f)
	{
		return false;
	}

	const FVector OwnerForward = GetOwner() ? GetOwner()->GetActorForwardVector() : FVector::ForwardVector;
	const FVector Launch = FLeapMath::ComputeKnockbackVelocity(GroundPoint, Target->GetActorLocation(), KnockbackSpeed, KnockbackUpSpeed, OwnerForward);

	// The player has its own entry point: it ends a dash, and a dash that grants immunity dodges this.
	if (AGrantMoneyPlayerCharacter* Player = Cast<AGrantMoneyPlayerCharacter>(Target))
	{
		return Player->ApplyKnockback(Launch, bKnockbackIgnoresDash);
	}

	// Enemies too: it respects their weight and any move they refuse to be knocked out of, and takes an enemy
	// that was climbing properly off its wall. A plain launch would leave it thinking it still climbs.
	if (AEnemyBase* Enemy = Cast<AEnemyBase>(Target))
	{
		return Enemy->ApplyKnockback(Launch);
	}

	if (ACharacter* Character = Cast<ACharacter>(Target))
	{
		Character->LaunchCharacter(Launch, true, true);
		return true;
	}

	return false;
}

void AGroundTelegraphAttack::UpdateVisual()
{
	const double FullScale = Radius * 2.0 / TelegraphShapeSize;
	const double ThicknessScale = DiscThickness / TelegraphShapeSize;
	RingMesh->SetRelativeScale3D(FVector(FullScale, FullScale, ThicknessScale));

	const float Alpha = State.GetFillAlpha();
	const double FillScale = FullScale * FMath::Max(MinFillAlpha, Alpha);
	FillMesh->SetRelativeScale3D(FVector(FillScale, FillScale, ThicknessScale));

	if (bShowLob)
	{
		LobMesh->SetWorldLocation(FLeapMath::ComputeArcPosition(LobStart, GroundPoint, LobApexHeight, Alpha));
	}
}
