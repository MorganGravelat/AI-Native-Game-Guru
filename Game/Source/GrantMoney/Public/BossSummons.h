// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BossSlimeEnemy.h"
#include "BossSummons.generated.h"

/**
 * The half-size boss that three mini slimes can merge into. It has the boss's dash, three to a combo, and its slam,
 * which hurts and throws like the main boss's but never splits it.
 */
UCLASS()
class GRANTMONEY_API ABossHalfSlime : public ABossSlimeEnemy
{
	GENERATED_BODY()

public:
	ABossHalfSlime();
};

/**
 * A small copy of the boss that rains down when the giant boss hits the ground. A little faster than a slime, with the
 * boss's dash, one at a time. Now and then, when three of them are close together, they merge into one HalfBossClass
 * (the swarm's boss limits how often: MaxHalfBosses and SwarmMergeGapSeconds there).
 */
UCLASS()
class GRANTMONEY_API ABossMiniSlime : public ABossSlimeEnemy
{
	GENERATED_BODY()

public:
	ABossMiniSlime();

	virtual void Tick(float DeltaTime) override;
	virtual bool CanBeTargeted() const override;

	// How close two others must be to merge with this one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Merge", meta = (ClampMin = "0.0", Units = "cm"))
	float MergeRadius = 300.0f;

	// Each mini slime looks around this often, and if two others are close enough merges with this chance (0 to 1).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Merge", meta = (ClampMin = "0.1", Units = "s"))
	float MergeCheckSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Merge", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MergeChance = 0.12f;

	// Seconds the three take to flow together while the half boss grows out of them, pulsing. Nothing can hurt them
	// meanwhile. Longer = easier to notice.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Merge", meta = (ClampMin = "0.0", Units = "s"))
	float MergeSeconds = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Merge")
	TSubclassOf<ABossSlimeEnemy> HalfBossClass;

	// Falls onto GroundPoint from Height above it at a steady speed, after DelaySeconds out of sight (below 0 = already
	// on its way). Until it lands it does nothing and cannot be hit.
	void BeginRain(const FVector& GroundPoint, float Height, float DelaySeconds, float FallSeconds);

	// Merges with the two nearest mini slimes within MergeRadius, whatever the chance says. Returns the half boss, or
	// null if there are not two others free to merge.
	ABossSlimeEnemy* TryMerge();

	bool IsRaining() const { return Phase == EPhase::Raining; }

protected:
	virtual void BeginPlay() override;

private:
	enum class EPhase : uint8
	{
		Raining,
		Fighting
	};

	// Free to take part in a merge: on the ground and not in the middle of a dash.
	bool CanMerge() const;

	EPhase Phase = EPhase::Fighting;
	float PhaseElapsed = 0.0f;
	float RainDelay = 0.0f;
	float RainSeconds = 0.0f;
	float MergeCheckRemaining = 0.0f;
	FVector MoveStart = FVector::ZeroVector;
	FVector MoveEnd = FVector::ZeroVector;
};
