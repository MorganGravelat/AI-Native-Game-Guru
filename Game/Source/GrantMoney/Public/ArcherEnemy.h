// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "RangedEnemyBase.h"
#include "ArcherEnemy.generated.h"

class AEnemyProjectile;
class UAnimSequenceBase;

// What the dark wizard's body is doing.
UENUM(BlueprintType)
enum class EWizardPose : uint8
{
	Idle,
	Walk,
	Run,
	Cast,
	Death
};

/**
 * The dark wizard (SCRUM-X13), in the place of the first Archer (SCRUM-X3) and still called ArcherEnemy in code, so
 * every level roster and setting keeps working. It walks to a comfortable range, stops, winds up a spell for
 * AimSeconds while a flame grows in its hand, and throws a fireball straight at the player. The fireball is slow
 * enough to sidestep, does not home, stops against walls and hills, and disappears after ArrowLifetimeSeconds. If
 * the player closes in, the wizard backs away slowly. All of the movement and the aim/fire loop is ARangedEnemyBase.
 *
 * The animation only follows the gameplay: the cast is played at whatever speed makes its throw land on the shot.
 */
UCLASS()
class GRANTMONEY_API AArcherEnemy : public ARangedEnemyBase
{
	GENERATED_BODY()

public:
	AArcherEnemy();

	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Fireball", meta = (DisplayName = "Fireball Speed", ClampMin = "1.0", Units = "cm/s"))
	float ArrowSpeed = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Fireball", meta = (DisplayName = "Fireball Damage", ClampMin = "0.0"))
	float ArrowDamage = 10.0f;

	// Seconds a fireball that hits nothing flies before it disappears.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Fireball", meta = (DisplayName = "Fireball Lifetime Seconds", ClampMin = "0.1", Units = "s"))
	float ArrowLifetimeSeconds = 3.0f;

	// 0 (the default) aims at where the player is when the fireball leaves, so sidestepping always works.
	// Above 0 the wizard aims ahead of a moving player: 1 = exactly where they will be if they keep going.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Fireball", meta = (DisplayName = "Fireball Lead Strength", ClampMin = "0.0", ClampMax = "1.0"))
	float ArrowLeadStrength = 0.0f;

	// The shot. Make a Blueprint child of FireballProjectile to change its look and sound.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Fireball")
	TSubclassOf<AEnemyProjectile> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation")
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation")
	TObjectPtr<UAnimSequenceBase> WalkAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation")
	TObjectPtr<UAnimSequenceBase> RunAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation")
	TObjectPtr<UAnimSequenceBase> CastAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation")
	TObjectPtr<UAnimSequenceBase> DeathAnimation;

	// Where in the cast animation the hand lets go. The wind-up before it is stretched to last AimSeconds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation", meta = (ClampMin = "0.01", Units = "s"))
	float CastReleaseSeconds = 1.0f;

	// After the throw the cast is shown at least this long before walking may take over.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float CastFollowThroughSeconds = 0.35f;

	// Faster than this, the wizard runs instead of walking.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation", meta = (ClampMin = "0.0", Units = "cm/s"))
	float RunAboveSpeed = 260.0f;

	// The ground speeds the two animations were made for; their play rate follows the real speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkAnimationSpeed = 130.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archer|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float RunAnimationSpeed = 330.0f;

	// How strongly the body glows (in AimColor) at the end of the wind-up. 0 = not at all.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranged|Visual", meta = (ClampMin = "0.0"))
	float AimGlow = 0.35f;

	// The point the next fireball would be aimed at right now.
	FVector ComputeAimPoint(const AActor* TargetActor) const;

	// The most recent fireball this wizard threw (null once it has gone).
	AEnemyProjectile* GetLastProjectile() const { return LastProjectile.Get(); }

	EWizardPose GetPose() const { return Pose; }
	UStaticMeshComponent* GetHandFlame() const { return HandFlame; }

	// The pose for this moment. SecondsSinceShot is negative before the first shot. Pure, for tests.
	EWizardPose SelectPose(bool bAiming, float SecondsSinceShot, float GroundSpeed) const;

protected:
	virtual void BeginPlay() override;
	virtual void FireShot(AActor* TargetActor) override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual USceneComponent* GetEmergenceVisual() const override { return VisualRoot; }

	// Sits at the feet; the body hangs from it, so rising out of the ground scales the whole wizard.
	UPROPERTY(VisibleAnywhere, Category = "Archer")
	TObjectPtr<USceneComponent> VisualRoot;

	// The flame that grows in the throwing hand during the wind-up. Visual only.
	UPROPERTY(VisibleAnywhere, Category = "Archer")
	TObjectPtr<UStaticMeshComponent> HandFlame;

private:
	void UpdatePose(float DeltaSeconds);
	void PlayPose(EWizardPose NewPose, float PlayRate);

	// Glow and hand flame, 0 to 1.
	void ApplyWindUp(float Alpha);

	EWizardPose Pose = EWizardPose::Idle;
	bool bPosePlaying = false;
	bool bWasAiming = false;
	float SecondsSinceShot = -1.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	UPROPERTY(Transient)
	TWeakObjectPtr<AEnemyProjectile> LastProjectile;
};
