// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BossSplit.h"
#include "SlimeEnemy.h"
#include "BossSlimeFragment.generated.h"

class ABossSlimeEnemy;

enum class EBossFragmentPhase : uint8
{
	// Flying on a fixed arc from the slam to its landing spot.
	Scattering,
	// Sitting where it landed.
	Landed,
	// Racing back to the rally point.
	Crawling,
	// Stuck on the way back, so leaping over everything to the rally point.
	Leaping,
	// Melting into the boss that grows out of the pieces. Removes itself at the end.
	Absorbing
};

/**
 * One of the small copies the boss splits into when it slams down (ABossSlimeEnemy spawns and drives them).
 * It has no life of its own: damage it takes goes to the boss's health, it never dies, drops or counts as a kill.
 *
 * Crawling heads for the rally point instead of the player, and hurts the player on touch on the way. The way
 * back is straight over everything: a cliff or prop in between is climbed with the normal enemy climbing, only
 * much faster (ClimbSpeed). If the straight way would leave the map it goes round (FBossSplitMath::FindWaypoint).
 * Player knockback can throw it (off a cliff, for example) and it simply comes back. Something it may not climb
 * (a pushable boulder, an overhang) would hold it up, so a piece that stops getting anywhere leaps over everything
 * to the rally point (FBossFragmentProgress, SCRUM-X13).
 * Pieces do not block each other, other enemies or the player, so a crowd cannot hold one up.
 */
UCLASS(NotPlaceable)
class GRANTMONEY_API ABossSlimeFragment : public ASlimeEnemy
{
	GENERATED_BODY()

public:
	ABossSlimeFragment();

	virtual void Tick(float DeltaTime) override;

	// Passed on to the boss's health.
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// The boss's health: that is what a hit on this piece lowers.
	virtual UHealthComponent* GetHitHealth() const override;

	virtual bool CanBeTargeted() const override;
	virtual bool ApplyKnockback(FVector LaunchVelocity) override;

	// Ground speed while crawling back.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Fragment", meta = (ClampMin = "1.0", Units = "cm/s"))
	float CrawlSpeed = 1000.0f;

	// How long a piece may make no headway before it leaps (s), and how high the leap goes above its higher end (cm).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Fragment", meta = (ClampMin = "0.05", Units = "s"))
	float StuckSeconds = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Fragment", meta = (ClampMin = "0.0", Units = "cm"))
	float StuckLeapHeight = 300.0f;

	// How many times this piece has leapt since it started back.
	int32 GetLeaps() const { return Leaps; }

	// Makes it a copy of the boss at Scale: same mesh, materials and proportions. Call between a deferred spawn
	// and FinishSpawning (the slime reads its resting pose at BeginPlay).
	void InitFromBoss(ABossSlimeEnemy* InBoss, const UStaticMeshComponent* BossMesh, float BossCapsuleRadius, float Scale, float TouchDamage);

	// Flies from Start to End (capsule centres) in Seconds.
	void BeginScatter(const FVector& Start, const FVector& End, float ApexHeight, float Seconds);
	void BeginCrawl(const FVector& InRallyPoint);

	// Shrinks into the rally point over Seconds, then destroys itself.
	void BeginAbsorb(const FVector& InRallyPoint, float Seconds);

	EBossFragmentPhase GetPhase() const { return Phase; }
	FVector GetFeetLocation() const;

protected:
	virtual FVector GetMoveDirection() const override;
	virtual float GetDesiredMoveSpeed() const override;
	virtual bool CanDealContactDamage() const override;

private:
	void Land();
	void UpdateWaypoint(float DeltaTime);
	void UpdateProgress(float DeltaTime);
	void BeginLeap();
	void BeginFlight(const FVector& Start, const FVector& End, float ApexHeight, float Seconds);

	EBossFragmentPhase Phase = EBossFragmentPhase::Landed;
	float PhaseElapsed = 0.0f;
	float PhaseSeconds = 0.0f;
	float ScatterApexHeight = 0.0f;
	FVector MoveStart = FVector::ZeroVector;
	FVector MoveEnd = FVector::ZeroVector;

	// Where the boss re-forms (on the ground), and where to head for now to get there.
	FVector RallyPoint = FVector::ZeroVector;
	FVector Waypoint = FVector::ZeroVector;
	float WaypointAge = 0.0f;

	FBossFragmentProgress Progress;
	int32 Leaps = 0;

	UPROPERTY(Transient)
	TWeakObjectPtr<ABossSlimeEnemy> Boss;
};
