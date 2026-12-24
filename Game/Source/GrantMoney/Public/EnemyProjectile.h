// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyProjectile.generated.h"

class AEnemyBase;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

// Why an enemy projectile stopped flying.
UENUM(BlueprintType)
enum class EEnemyProjectileEnd : uint8
{
	// Still in the air.
	Flying,
	// It hit something it can hurt (the player).
	HitTarget,
	// A wall, a hill or a prop was in the way.
	Blocked,
	// Its lifetime ran out.
	Expired,
	// Its owner died or the run ended.
	Cancelled
};

/**
 * A straight-flying enemy shot, such as the Archer's arrow (SCRUM-X3). No homing, no gravity. It damages
 * the first thing it touches that AEnemyBase::CanEnemyAttackHurt accepts (the player; never another enemy,
 * which it flies through), stops dead against level geometry (anything static that blocks pawns: walls,
 * hills, props), and removes itself after LifetimeSeconds. It also disappears if the enemy that fired it
 * dies (bCancelIfOwnerDies) or the run is won or lost.
 *
 * It moves itself with a swept sphere every tick (Advance) instead of using overlap events, so a fast shot
 * cannot tunnel through a thin wall and tests can step it exactly. Damage goes through
 * UGameplayStatics::ApplyDamage with the firing enemy as the causer, so the player's dash immunity blocks
 * it like any other damage.
 *
 * Spawn it with Owner set to the firing enemy, then call Launch.
 */
UCLASS()
class GRANTMONEY_API AEnemyProjectile : public AActor
{
	GENERATED_BODY()

public:
	AEnemyProjectile();

	virtual void Tick(float DeltaSeconds) override;

	// Sets the flight. Direction does not need to be normalised.
	void Launch(const FVector& Direction, float InSpeed, float InDamage, float InLifetimeSeconds);

	// Moves the shot by game time and handles whatever it touches on the way. Tick calls this; tests call
	// it directly.
	void Advance(float DeltaSeconds);

	// Radius of the swept sphere that decides what the shot touches.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float HitRadius = 14.0f;

	// When true (the default) the shot disappears if the enemy that fired it dies.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	bool bCancelIfOwnerDies = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Visual")
	FLinearColor Color = FLinearColor(1.0f, 0.01f, 0.01f);

	// Played where the shot hits a target. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Audio")
	TSoftObjectPtr<USoundBase> HitSound;

	float GetSpeed() const { return Speed; }
	float GetDamage() const { return Damage; }
	const FVector& GetDirection() const { return Direction; }
	EEnemyProjectileEnd GetEndReason() const { return EndReason; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USceneComponent> Root;

	// Temporary look: a thick shaft with a big cone tip, pointing along the flight. Visual only: HitRadius, which is
	// smaller, decides what it hits.
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> ShaftMesh;

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> TipMesh;

private:
	void End(EEnemyProjectileEnd Reason);

	FVector Direction = FVector::ForwardVector;
	float Speed = 800.0f;
	float Damage = 10.0f;
	float LifetimeSeconds = 3.0f;
	float Age = 0.0f;
	bool bHadOwnerEnemy = false;
	EEnemyProjectileEnd EndReason = EEnemyProjectileEnd::Flying;

	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemyBase> OwnerEnemy;
};
