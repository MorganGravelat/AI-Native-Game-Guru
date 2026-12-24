// Fill out your copyright notice in the Description page of Project Settings.

#include "AutoAttackComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnemyBase.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "HealthComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RunController.h"
#include "RunUiPolicy.h"
#include "StatsComponent.h"

namespace
{
	// How often (seconds) an attack looks again for a run controller that was not there last time.
	constexpr double RunControllerSearchIntervalSeconds = 1.0;

	// BasicShapeMaterial tints through "Color", EmissiveMeshMaterial through "EmissiveColor". Setting a
	// parameter a material does not have is harmless, so both are always set.
	const FName ColorParameterName(TEXT("Color"));
	const FName EmissiveColorParameterName(TEXT("EmissiveColor"));
}

UAutoAttackComponent::UAutoAttackComponent()
{
	// Ticks only while unlocked (see RefreshLevel), and never while the game is paused.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UAutoAttackComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AActor* Owner = GetOwner())
	{
		Stats = Owner->FindComponentByClass<UStatsComponent>();
		Health = Owner->FindComponentByClass<UHealthComponent>();
	}

	if (Stats)
	{
		Stats->OnStatChanged.AddUniqueDynamic(this, &UAutoAttackComponent::HandleOwnerStatChanged);
	}

	RefreshLevel();
}

void UAutoAttackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bWasActive)
	{
		bWasActive = false;
		OnAttackDeactivated();
	}

	if (Stats)
	{
		Stats->OnStatChanged.RemoveDynamic(this, &UAutoAttackComponent::HandleOwnerStatChanged);
	}

	for (USceneComponent* Visual : Visuals)
	{
		if (IsValid(Visual))
		{
			Visual->DestroyComponent();
		}
	}
	Visuals.Reset();

	Super::EndPlay(EndPlayReason);
}

void UAutoAttackComponent::HandleOwnerStatChanged(EGrantMoneyStat Stat, float OldValue, float NewValue)
{
	if (Stat == LevelStat)
	{
		RefreshLevel();
	}
}

void UAutoAttackComponent::SetBaseLevel(int32 NewBaseLevel)
{
	BaseLevel = FMath::Max(0, NewBaseLevel);
	RefreshLevel();
}

void UAutoAttackComponent::RefreshLevel()
{
	const float Raw = Stats ? Stats->GetStatFromBase(LevelStat, static_cast<float>(BaseLevel)) : static_cast<float>(BaseLevel);

	// Rounded down, with a small tolerance so a sum such as 0.1 x 10 still counts as a whole level.
	const int32 NewLevel = FMath::Clamp(FMath::FloorToInt32(Raw + UE_KINDA_SMALL_NUMBER), 0, FMath::Max(1, MaxLevel));
	const int32 OldLevel = CachedLevel;
	CachedLevel = NewLevel;

	// A locked attack costs nothing per frame. While unlocked it keeps ticking even when disabled or
	// blocked, because that tick is what notices the change and hides the visuals.
	SetComponentTickEnabled(NewLevel > 0 || bWasActive);

	if (NewLevel != OldLevel)
	{
		OnLevelChanged(OldLevel, NewLevel);
	}
}

const ARunController* UAutoAttackComponent::ResolveRunController() const
{
	if (const ARunController* Run = CachedRunController.Get())
	{
		return Run;
	}

	const UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() < NextRunControllerSearchTime)
	{
		return nullptr;
	}

	NextRunControllerSearchTime = World->GetTimeSeconds() + RunControllerSearchIntervalSeconds;
	CachedRunController = ARunController::Find(World);
	return CachedRunController.Get();
}

bool UAutoAttackComponent::IsAttackBlocked() const
{
	const UWorld* World = GetWorld();
	if (!World || World->IsPaused() || !GetOwner())
	{
		return true;
	}

	if (Health && Health->IsDead())
	{
		return true;
	}

	const ARunController* Run = ResolveRunController();
	return Run && FRunUiPolicy::IsTerminal(Run->GetState());
}

bool UAutoAttackComponent::IsAttackActive() const
{
	return bEnabled && CachedLevel > 0 && !IsAttackBlocked();
}

void UAutoAttackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bActive = IsAttackActive();
	if (bActive != bWasActive)
	{
		bWasActive = bActive;
		if (bActive)
		{
			OnAttackActivated();
		}
		else
		{
			OnAttackDeactivated();
		}
	}

	if (bActive)
	{
		TickAttack(DeltaTime);
	}
	else if (CachedLevel <= 0)
	{
		// Locked again (a level modifier was removed) and already deactivated: nothing left to watch for.
		SetComponentTickEnabled(false);
	}
}

float UAutoAttackComponent::ComputeDamage(float AttackDamage) const
{
	float FlatBonus = 0.0f;
	float PercentBonus = 0.0f;
	UCombatDamageSubsystem::GetDamageBonuses(GetOwner(), FlatBonus, PercentBonus);
	return FCombatDamageMath::ComputeAttackDamage(AttackDamage, FlatBonus, DamageBonusShare, PercentBonus);
}

float UAutoAttackComponent::ComputeInterval(float IntervalSeconds, float MinIntervalSeconds) const
{
	const float WithModifiers = Stats ? Stats->GetStatFromBase(EGrantMoneyStat::AttackInterval, IntervalSeconds) : IntervalSeconds;
	return FMath::Max(WithModifiers, FMath::Max(0.0f, MinIntervalSeconds));
}

FCombatDamageResult UAutoAttackComponent::DealDamageTo(AActor* Target, float AttackDamage)
{
	return UCombatDamageSubsystem::DealDamage(GetOwner(), Target, ComputeDamage(AttackDamage));
}

void UAutoAttackComponent::GatherTargets(TArray<AEnemyBase*>& OutTargets) const
{
	OutTargets.Reset();

	const AActor* Owner = GetOwner();
	const UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	const double OwnerZ = Owner->GetActorLocation().Z;
	for (TActorIterator<AEnemyBase> It(World); It; ++It)
	{
		AEnemyBase* Enemy = *It;

		// CanBeTargeted also rules out enemies that are still rising out of the ground.
		if (!IsValid(Enemy) || !Enemy->CanBeTargeted() || Enemy->GetHealth() == nullptr)
		{
			continue;
		}

		if (VerticalReach > 0.0f && FMath::Abs(Enemy->GetActorLocation().Z - OwnerZ) > static_cast<double>(VerticalReach))
		{
			continue;
		}

		OutTargets.Add(Enemy);
	}
}

float UAutoAttackComponent::GetTargetRadius(const AActor* Target)
{
	if (!Target)
	{
		return 0.0f;
	}

	float Radius = 0.0f;
	float HalfHeight = 0.0f;
	Target->GetSimpleCollisionCylinder(Radius, HalfHeight);
	return FMath::Max(0.0f, Radius);
}

UMaterialInstanceDynamic* UAutoAttackComponent::TintVisual(UMeshComponent* MeshComponent, UMaterialInterface* Material, const FLinearColor& Color)
{
	if (!MeshComponent)
	{
		return nullptr;
	}

	if (Material)
	{
		MeshComponent->SetMaterial(0, Material);
	}

	UMaterialInstanceDynamic* Instance = MeshComponent->GetMaterial(0) ? MeshComponent->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	if (Instance)
	{
		Instance->SetVectorParameterValue(ColorParameterName, Color);
		Instance->SetVectorParameterValue(EmissiveColorParameterName, Color);
	}

	return Instance;
}

void UAutoAttackComponent::TrackVisual(USceneComponent* Visual)
{
	if (Visual)
	{
		Visuals.Add(Visual);
	}
}

UStaticMeshComponent* UAutoAttackComponent::CreateVisualMesh(UStaticMesh* Mesh, UMaterialInterface* Material, const FLinearColor& Color)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Mesh)
	{
		return nullptr;
	}

	UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
	Visual->SetMobility(EComponentMobility::Movable);
	Visual->SetStaticMesh(Mesh);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetGenerateOverlapEvents(false);
	Visual->SetCanEverAffectNavigation(false);
	Visual->SetCastShadow(false);

	// Not attached to anything: its transform is a world transform, so the owner turning or moving does
	// not drag it along. Whoever made it places it every tick.
	Visual->RegisterComponent();
	Visual->SetVisibility(false);

	TintVisual(Visual, Material, Color);
	TrackVisual(Visual);
	return Visual;
}
