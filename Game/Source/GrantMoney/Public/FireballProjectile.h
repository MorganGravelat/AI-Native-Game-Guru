// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyProjectile.h"
#include "FireballProjectile.generated.h"

/**
 * The dark wizard's fireball (SCRUM-X13): the straight enemy shot (AEnemyProjectile) shown as a low poly flame
 * that flies head first, spins around its flight and flickers in size. Only the look is new. What it hits, how
 * it is dodged and when it disappears are all AEnemyProjectile.
 */
UCLASS()
class GRANTMONEY_API AFireballProjectile : public AEnemyProjectile
{
	GENERATED_BODY()

public:
	AFireballProjectile();

	virtual void Tick(float DeltaSeconds) override;

	// Size of the flame. At 1 it is about 95 cm long and 50 cm thick. HitRadius decides what it hits.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Visual", meta = (ClampMin = "0.05"))
	float FlameScale = 0.9f;

	// How fast the flame turns around its line of flight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Visual", meta = (Units = "deg"))
	float SpinDegreesPerSecond = 420.0f;

	// How much the flame grows and shrinks, as a fraction of its size. 0 = steady.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Visual", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float FlickerAmount = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Visual", meta = (ClampMin = "0.0"))
	float FlickersPerSecond = 7.0f;

	// The flame's rotation (its head along +X) and scale after Seconds of flight.
	FTransform ComputeFlamePose(float Seconds) const;

	UStaticMeshComponent* GetFlameMesh() const { return FlameMesh; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> FlameMesh;

private:
	float FlameSeconds = 0.0f;
};
