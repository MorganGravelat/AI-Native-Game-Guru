// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "RangedEnemyBase.h"
#include "SpitterEnemy.generated.h"

class AGroundTelegraphAttack;

/**
 * The Spitter (SCRUM-X3): keeps its distance and lobs a shot at where the player is going to be.
 *
 * Each attack: a short aim (ARangedEnemyBase), then a red circle appears on the ground at the predicted
 * spot and fills up over SpitFuseSeconds while a blob arcs toward it. When the circle is full everything in
 * it takes SpitDamage once (AGroundTelegraphAttack). The predicted spot is the player's position plus their
 * velocity x SpitFuseSeconds x SpitLeadStrength, limited to SpitMaxLeadDistance, pulled back onto the
 * playable map and set on the ground there (hills included). A player who keeps running in a straight line
 * runs into it; one who changes direction or stops is safe.
 */
UCLASS()
class GRANTMONEY_API ASpitterEnemy : public ARangedEnemyBase
{
	GENERATED_BODY()

public:
	ASpitterEnemy();

	// Seconds from the circle appearing to the shot landing. Also the time the aim looks ahead.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.1", Units = "s"))
	float SpitFuseSeconds = 1.4f;

	// Radius of the circle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "1.0", Units = "cm"))
	float SpitRadius = 170.0f;

	// Damage to the player if they are in the circle when it fills.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.0"))
	float SpitDamage = 15.0f;

	// How much of the player's movement the aim allows for. 0 = aims at where they are; 1 = at exactly where
	// they will be if they keep going.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float SpitLeadStrength = 0.9f;

	// The aim never leads further than this from the player. 0 = no limit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit", meta = (ClampMin = "0.0", Units = "cm"))
	float SpitMaxLeadDistance = 900.0f;

	// The circle. Make a Blueprint child of AGroundTelegraphAttack to change its look and sounds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spitter|Spit")
	TSubclassOf<AGroundTelegraphAttack> TelegraphClass;

	// Where the next shot would land right now (the lead aim, clamped to the map, on the ground).
	FVector ComputeSpitTarget(const AActor* TargetActor);

	// The most recent circle this spitter made (null once it has gone).
	AGroundTelegraphAttack* GetLastTelegraph() const { return LastTelegraph.Get(); }

protected:
	virtual void FireShot(AActor* TargetActor) override;
	virtual TArray<UStaticMeshComponent*> GetTintedMeshes() const override;
	virtual USceneComponent* GetEmergenceVisual() const override { return VisualRoot; }

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<USceneComponent> VisualRoot;

	// Temporary look: a yellow-green ball with a cone "mouth" pointing forward. Visual only.
	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> MouthMesh;

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<AGroundTelegraphAttack> LastTelegraph;
};
