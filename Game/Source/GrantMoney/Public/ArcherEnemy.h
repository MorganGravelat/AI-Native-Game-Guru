// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "RangedEnemyBase.h"
#include "ArcherEnemy.generated.h"

class AEnemyProjectile;

/**
 * The Archer (SCRUM-X3): walks to a comfortable range, stops, aims for a moment (turning red), and fires
 * a straight arrow at the player. The arrow is slow enough to sidestep, does not home, stops against walls
 * and hills, and disappears after ArrowLifetimeSeconds (AEnemyProjectile). If the player closes in, the
 * archer backs away slowly. All of the movement and the aim/fire loop is ARangedEnemyBase.
 */
UCLASS()
class GRANTMONEY_API AArcherEnemy : public ARangedEnemyBase
{
	GENERATED_BODY()

public:
	AArcherEnemy();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Arrow", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ArrowSpeed = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Arrow", meta = (ClampMin = "0.0"))
	float ArrowDamage = 10.0f;

	// Seconds an arrow that hits nothing flies before it disappears.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Arrow", meta = (ClampMin = "0.1", Units = "s"))
	float ArrowLifetimeSeconds = 3.0f;

	// 0 (the default) aims at where the player is when the arrow leaves, so sidestepping always works.
	// Above 0 the archer aims ahead of a moving player: 1 = exactly where they will be if they keep going.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Arrow", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ArrowLeadStrength = 0.0f;

	// The arrow. Make a Blueprint child of AEnemyProjectile to change its look and sound.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Arrow")
	TSubclassOf<AEnemyProjectile> ProjectileClass;

	// The point the next arrow would be aimed at right now.
	FVector ComputeAimPoint(const AActor* TargetActor) const;

	// The most recent arrow this archer fired (null once it has gone).
	AEnemyProjectile* GetLastProjectile() const { return LastProjectile.Get(); }

protected:
	virtual void FireShot(AActor* TargetActor) override;
	virtual TArray<UStaticMeshComponent*> GetTintedMeshes() const override;
	virtual USceneComponent* GetEmergenceVisual() const override { return VisualRoot; }

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<USceneComponent> VisualRoot;

	// Temporary look: a tall thin blue cylinder with a small head and a bar for a bow. Visual only.
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> BowMesh;

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemyProjectile> LastProjectile;
};
