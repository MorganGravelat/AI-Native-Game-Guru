// Fill out your copyright notice in the Description page of Project Settings.

#include "EnemyProjectile.h"

#include "EnemyBase.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GrantMoneyAudio.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// Twice the size of a real arrow, to be seen in a crowd. Shaft: 13 cm thick, 130 cm long. The engine cylinder's
	// axis is Z, so it is pitched to lie along X.
	const FVector ShaftScale(0.13, 0.13, 1.3);
	const FVector TipScale(0.42, 0.42, 0.5);
	constexpr double TipForwardOffset = 80.0;

	// Long frames are split so a shot never moves further than this in one sweep (cm).
	constexpr double MaxSweepLength = 200.0;
}

AEnemyProjectile::AEnemyProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetCanBeDamaged(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// -90 pitch turns the shapes' Z axis to point along the actor's forward (X) axis.
	const FRotator AlongFlight(-90.0, 0.0, 0.0);
	ShaftMesh = EnemyPlaceholder::AddShape(this, Root, TEXT("ShaftMesh"), EnemyPlaceholder::CylinderPath, ShaftScale, FVector::ZeroVector, AlongFlight);
	TipMesh = EnemyPlaceholder::AddShape(this, Root, TEXT("TipMesh"), EnemyPlaceholder::ConePath, TipScale, FVector(TipForwardOffset, 0.0, 0.0), AlongFlight);
	ShaftMesh->SetCastShadow(false);
	TipMesh->SetCastShadow(false);
}

void AEnemyProjectile::BeginPlay()
{
	Super::BeginPlay();

	EnemyPlaceholder::Tint(ShaftMesh, Color);
	EnemyPlaceholder::Tint(TipMesh, Color);
}

void AEnemyProjectile::Launch(const FVector& InDirection, float InSpeed, float InDamage, float InLifetimeSeconds)
{
	const FVector Heading = InDirection.GetSafeNormal();
	Direction = Heading.IsNearlyZero() ? GetActorForwardVector() : Heading;
	Speed = FMath::Max(0.0f, InSpeed);
	Damage = FMath::Max(0.0f, InDamage);
	LifetimeSeconds = FMath::Max(0.0f, InLifetimeSeconds);
	Age = 0.0f;
	EndReason = EEnemyProjectileEnd::Flying;

	OwnerEnemy = Cast<AEnemyBase>(GetOwner());
	bHadOwnerEnemy = OwnerEnemy.IsValid();

	SetActorRotation(Direction.Rotation());
}

void AEnemyProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

void AEnemyProjectile::End(EEnemyProjectileEnd Reason)
{
	EndReason = Reason;
	Destroy();
}

void AEnemyProjectile::Advance(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || EndReason != EEnemyProjectileEnd::Flying || IsActorBeingDestroyed())
	{
		return;
	}

	if (bCancelIfOwnerDies && bHadOwnerEnemy)
	{
		const AEnemyBase* Enemy = OwnerEnemy.Get();
		if (!Enemy || Enemy->IsActorBeingDestroyed() || Enemy->GetHealth()->IsDead())
		{
			End(EEnemyProjectileEnd::Cancelled);
			return;
		}
	}

	if (AEnemyBase::IsRunOver(World))
	{
		End(EEnemyProjectileEnd::Cancelled);
		return;
	}

	const float Delta = FMath::Max(0.0f, DeltaSeconds);
	double Remaining = static_cast<double>(Speed) * Delta;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(EnemyProjectile), false, this);
	QueryParams.AddIgnoredActor(GetOwner());
	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_Pawn);
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectTypes.AddObjectTypesToQuery(ECC_PhysicsBody);

	while (Remaining > UE_KINDA_SMALL_NUMBER)
	{
		const double StepLength = FMath::Min(Remaining, MaxSweepLength);
		Remaining -= StepLength;

		const FVector Start = GetActorLocation();
		const FVector Finish = Start + Direction * StepLength;

		TArray<FHitResult> Hits;
		World->SweepMultiByObjectType(Hits, Start, Finish, FQuat::Identity, ObjectTypes, FCollisionShape::MakeSphere(HitRadius), QueryParams);
		Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

		for (const FHitResult& Hit : Hits)
		{
			AActor* HitActor = Hit.GetActor();
			const UPrimitiveComponent* HitComponent = Hit.GetComponent();
			if (!HitActor || !HitComponent)
			{
				continue;
			}

			// Other enemies are flown through, alive or dead.
			if (HitActor->IsA<AEnemyBase>())
			{
				continue;
			}

			if (AEnemyBase::CanEnemyAttackHurt(HitActor))
			{
				SetActorLocation(Start + Direction * Hit.Distance);
				AActor* Causer = GetOwner() ? GetOwner() : this;
				UGameplayStatics::ApplyDamage(HitActor, Damage, nullptr, Causer, UDamageType::StaticClass());
				GrantMoneyAudio::PlayAtLocation(this, HitSound, GetActorLocation());
				UE_LOG(LogTemp, Log, TEXT("EnemyProjectile: %s's shot hit %s for %.1f."), *GetNameSafe(GetOwner()), *HitActor->GetName(), Damage);
				End(EEnemyProjectileEnd::HitTarget);
				return;
			}

			// Level geometry: static or a movable prop, and solid to pawns. Triggers and pickups are not.
			const ECollisionChannel HitType = HitComponent->GetCollisionObjectType();
			if ((HitType == ECC_WorldStatic || HitType == ECC_PhysicsBody) && HitComponent->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
			{
				SetActorLocation(Start + Direction * Hit.Distance);
				End(EEnemyProjectileEnd::Blocked);
				return;
			}
		}

		SetActorLocation(Finish);
	}

	Age += Delta;
	if (Age >= LifetimeSeconds)
	{
		End(EEnemyProjectileEnd::Expired);
	}
}
