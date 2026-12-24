// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnvironmentTypes.h"
#include "GameFramework/Actor.h"
#include "PhysicsProp.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** How props answer a push. Pure math, so it can be tested without a world. */
struct GRANTMONEY_API FPropPushMath
{
	// Speed the prop still needs along Direction to move at WantedSpeed. 0 if it already does.
	static float MissingSpeed(const FVector& PropVelocity, const FVector& Direction, float WantedSpeed);

	// Spin (radians per second) that tips something standing over in Direction (level, normalized).
	static FVector ToppleSpin(const FVector& Direction, float DegreesPerSecond);
};

/**
 * A piece of scenery that moves: a boulder that rolls when the player runs into it, or a pillar that falls
 * over. AMapEnvironmentPopulator spawns them for rules with Movement set; everything else stays a cheap
 * instance. It rests asleep, at no cost, until touched.
 *
 * Only the player moves props. Enemies walk around them (they carry AEnemyBase::NoClimbTag), or a crowd
 * would have every pillar down within a minute.
 */
UCLASS()
class GRANTMONEY_API APhysicsProp : public AActor
{
	GENERATED_BODY()

public:
	APhysicsProp();

	// Call before FinishSpawning.
	void Setup(UStaticMesh* Mesh, EEnvironmentMovement InMovement);

	// Someone moves into it: Direction points from them to the prop, Speed is how fast they are going.
	void Push(const FVector& Direction, float Speed);

	// A pillar that has been tipped over, whether or not it has landed.
	bool IsKnockedOver() const { return bKnockedOver; }

	UStaticMeshComponent* GetMesh() const { return Mesh; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
		FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

	// A boulder rolls this much faster than whoever pushes it, so it stays ahead of them.
	UPROPERTY(EditAnywhere, Category = "Physics Prop", meta = (ClampMin = "0.0"))
	float RollSpeedFactor = 1.15f;

	// Fastest a boulder can be sent off by one push (a dash is very fast).
	UPROPERTY(EditAnywhere, Category = "Physics Prop", meta = (ClampMin = "0.0", Units = "cm/s"))
	float MaxRollSpeed = 1800.0f;

	// A slower touch does not tip a pillar. The player starts at 600.
	UPROPERTY(EditAnywhere, Category = "Physics Prop", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockOverSpeed = 400.0f;

	// How hard a pillar is tipped.
	UPROPERTY(EditAnywhere, Category = "Physics Prop", meta = (ClampMin = "0.0"))
	float KnockOverSpin = 40.0f;

	// A fallen pillar slides along at this share of the pusher's speed.
	UPROPERTY(EditAnywhere, Category = "Physics Prop", meta = (ClampMin = "0.0"))
	float DragSpeedFactor = 0.35f;

private:
	// While a pillar falls it passes through characters: they cannot be pushed by physics, so it would
	// come to rest on their heads.
	void StopFalling();

	UPROPERTY(VisibleAnywhere, Category = "Physics Prop")
	TObjectPtr<UStaticMeshComponent> Mesh;

	EEnvironmentMovement Movement = EEnvironmentMovement::Push;
	bool bKnockedOver = false;
	bool bFalling = false;
	float FallSeconds = 0.0f;
};
