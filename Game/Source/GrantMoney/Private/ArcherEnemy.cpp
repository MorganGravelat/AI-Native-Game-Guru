// Fill out your copyright notice in the Description page of Project Settings.

#include "ArcherEnemy.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "FireballProjectile.h"
#include "HealthComponent.h"
#include "StatsComponent.h"
#include "SteppedAnimInstance.h"

namespace
{
	constexpr float ArcherCapsuleRadius = 28.0f;
	constexpr float ArcherCapsuleHalfHeight = 75.0f;
	constexpr float ArcherMaxHealth = 20.0f;
	constexpr float ArcherContactDamage = 5.0f;

	// Fireballs leave from just in front of the body so they do not start inside it.
	constexpr double ArrowSpawnForward = 40.0;

	// The death animation lasts 1.5 s; the body lies there a moment longer.
	constexpr float WizardDeathSeconds = 2.0f;

	// The flame in the hand at the end of the wind-up, against the flying one's 0.9.
	constexpr double HandFlameScale = 0.45;

	const FName ThrowingHandBone(TEXT("RightHand"));
	const FName GlowParameter(TEXT("Glow"));
	const FName GlowColorParameter(TEXT("GlowColor"));

	template <typename AssetType>
	AssetType* FindWizardAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<AssetType> Finder(Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}
}

AArcherEnemy::AArcherEnemy()
{
	MoveSpeed = 200.0f;
	PreferredRangeMin = 650.0f;
	PreferredRangeMax = 1050.0f;
	AttackRange = 1250.0f;
	AimSeconds = 0.6f;
	ShotCooldownSeconds = 2.2f;
	FirstShotDelaySeconds = 0.8f;
	AimColor = FLinearColor(1.0f, 0.25f, 0.03f);
	XpOrbValue = 8.0f;
	DeathCleanupDelay = WizardDeathSeconds;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, ArcherMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, ArcherContactDamage);

	GetCapsuleComponent()->InitCapsuleSize(ArcherCapsuleRadius, ArcherCapsuleHalfHeight);

	VisualRoot = EnemyPlaceholder::AddVisualRoot(this, RootComponent, ArcherCapsuleHalfHeight);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetupAttachment(VisualRoot);
	// The model faces +Y, like the Mannequin.
	Body->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0.0, -90.0, 0.0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	// There can be many of these: no animation work off screen, and less of it far away.
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->SetSkeletalMesh(FindWizardAsset<USkeletalMesh>(TEXT("/Game/Characters/DarkWizard/SK_DarkWizard.SK_DarkWizard")));

	IdleAnimation = FindWizardAsset<UAnimSequenceBase>(TEXT("/Game/Characters/DarkWizard/Animations/A_Wizard_Idle.A_Wizard_Idle"));
	WalkAnimation = FindWizardAsset<UAnimSequenceBase>(TEXT("/Game/Characters/DarkWizard/Animations/A_Wizard_Walk.A_Wizard_Walk"));
	RunAnimation = FindWizardAsset<UAnimSequenceBase>(TEXT("/Game/Characters/DarkWizard/Animations/A_Wizard_Run.A_Wizard_Run"));
	CastAnimation = FindWizardAsset<UAnimSequenceBase>(TEXT("/Game/Characters/DarkWizard/Animations/A_Wizard_Cast.A_Wizard_Cast"));
	DeathAnimation = FindWizardAsset<UAnimSequenceBase>(TEXT("/Game/Characters/DarkWizard/Animations/A_Wizard_Death.A_Wizard_Death"));

	HandFlame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandFlame"));
	HandFlame->SetupAttachment(Body, ThrowingHandBone);
	HandFlame->SetStaticMesh(FindWizardAsset<UStaticMesh>(TEXT("/Game/Characters/DarkWizard/Fireball/SM_Fireball.SM_Fireball")));
	HandFlame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HandFlame->SetGenerateOverlapEvents(false);
	HandFlame->SetCanEverAffectNavigation(false);
	HandFlame->SetCastShadow(false);
	HandFlame->SetVisibility(false);

	ProjectileClass = AFireballProjectile::StaticClass();
}

void AArcherEnemy::BeginPlay()
{
	Super::BeginPlay();

	BodyMaterial = GetMesh()->GetSkeletalMeshAsset() ? GetMesh()->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(GlowColorParameter, AimColor);
	}

	PlayPose(EWizardPose::Idle, 1.0f);
}

void AArcherEnemy::Tick(float DeltaTime)
{
	// The shot may leave inside Super::Tick, so the pose is chosen afterwards.
	Super::Tick(DeltaTime);

	if (!IsActorBeingDestroyed() && !GetHealth()->IsDead())
	{
		UpdatePose(DeltaTime);
	}
}

EWizardPose AArcherEnemy::SelectPose(bool bAiming, float InSecondsSinceShot, float GroundSpeed) const
{
	constexpr float StandingSpeed = 15.0f;
	const float ClipSeconds = CastAnimation ? CastAnimation->GetPlayLength() : 0.0f;
	const bool bMoving = GroundSpeed > StandingSpeed;

	// A standing wizard finishes the whole gesture; one that has to move only the follow-through.
	const float CastTailSeconds = bMoving ? CastFollowThroughSeconds : FMath::Max(0.0f, ClipSeconds - CastReleaseSeconds);
	if (bAiming || (InSecondsSinceShot >= 0.0f && InSecondsSinceShot < CastTailSeconds))
	{
		return EWizardPose::Cast;
	}

	if (!bMoving)
	{
		return EWizardPose::Idle;
	}

	return GroundSpeed > RunAboveSpeed ? EWizardPose::Run : EWizardPose::Walk;
}

void AArcherEnemy::UpdatePose(float DeltaSeconds)
{
	const bool bAiming = GetShotState().bAiming;
	if (bAiming)
	{
		SecondsSinceShot = -1.0f;
	}
	else if (SecondsSinceShot >= 0.0f)
	{
		SecondsSinceShot += DeltaSeconds;
	}

	const float GroundSpeed = static_cast<float>(GetVelocity().Size2D());
	const EWizardPose NewPose = SelectPose(bAiming, SecondsSinceShot, GroundSpeed);

	float PlayRate = 1.0f;
	switch (NewPose)
	{
	case EWizardPose::Walk:
		PlayRate = FMath::Clamp(GroundSpeed / FMath::Max(1.0f, WalkAnimationSpeed), 0.5f, 2.0f);
		break;
	case EWizardPose::Run:
		PlayRate = FMath::Clamp(GroundSpeed / FMath::Max(1.0f, RunAnimationSpeed), 0.5f, 2.0f);
		break;
	case EWizardPose::Cast:
		PlayRate = bAiming ? CastReleaseSeconds / FMath::Max(0.05f, AimSeconds) : 1.0f;
		break;
	default:
		break;
	}

	// A new wind-up always starts the cast from its beginning, even straight after the last one.
	if (bAiming && !bWasAiming)
	{
		bPosePlaying = false;
	}
	bWasAiming = bAiming;

	PlayPose(NewPose, PlayRate);
	ApplyWindUp(bAiming ? GetShotState().GetAimAlpha(GetShotSettings()) : 0.0f);
}

void AArcherEnemy::PlayPose(EWizardPose NewPose, float PlayRate)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (bPosePlaying && NewPose == Pose)
	{
		Body->SetPlayRate(PlayRate);
		return;
	}

	Pose = NewPose;
	bPosePlaying = true;

	UAnimSequenceBase* Animation = nullptr;
	switch (NewPose)
	{
	case EWizardPose::Idle:  Animation = IdleAnimation; break;
	case EWizardPose::Walk:  Animation = WalkAnimation; break;
	case EWizardPose::Run:   Animation = RunAnimation; break;
	case EWizardPose::Cast:  Animation = CastAnimation; break;
	case EWizardPose::Death: Animation = DeathAnimation; break;
	}

	USteppedAnimInstance::Play(Body, Animation, NewPose != EWizardPose::Cast && NewPose != EWizardPose::Death, PlayRate, NewPose == EWizardPose::Cast);
}

void AArcherEnemy::ApplyWindUp(float Alpha)
{
	if (BodyMaterial)
	{
		BodyMaterial->SetScalarParameterValue(GlowParameter, AimGlow * Alpha);
	}

	const bool bShowFlame = Alpha > UE_KINDA_SMALL_NUMBER;
	HandFlame->SetVisibility(bShowFlame);
	if (bShowFlame)
	{
		HandFlame->SetRelativeScale3D(FVector(HandFlameScale * Alpha));
	}
}

void AArcherEnemy::HandleDeath(AActor* Killer)
{
	Super::HandleDeath(Killer);

	ApplyWindUp(0.0f);
	PlayPose(EWizardPose::Death, 1.0f);
}

FVector AArcherEnemy::ComputeAimPoint(const AActor* TargetActor) const
{
	if (!IsValid(TargetActor))
	{
		return GetActorLocation() + GetActorForwardVector() * 100.0;
	}

	const FVector TargetLocation = TargetActor->GetActorLocation();
	if (ArrowLeadStrength <= 0.0f || ArrowSpeed <= UE_KINDA_SMALL_NUMBER)
	{
		return TargetLocation;
	}

	// Time for the fireball to cover the current distance: good enough for a lead that is meant to be dodged.
	const float FlightSeconds = static_cast<float>(FVector::Dist(GetActorLocation(), TargetLocation)) / ArrowSpeed;
	return FLeadAimMath::PredictPosition(TargetLocation, GetTargetVelocity(), FlightSeconds, ArrowLeadStrength, 0.0f);
}

void AArcherEnemy::FireShot(AActor* TargetActor)
{
	UWorld* World = GetWorld();
	if (!World || !ProjectileClass)
	{
		return;
	}

	const FVector Direction = (ComputeAimPoint(TargetActor) - GetActorLocation()).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FVector Start = GetActorLocation() + Direction * ArrowSpawnForward;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyProjectile* Fireball = World->SpawnActor<AEnemyProjectile>(ProjectileClass, FTransform(Direction.Rotation(), Start), SpawnParams);
	if (!Fireball)
	{
		return;
	}

	Fireball->Launch(Direction, ArrowSpeed, ArrowDamage * GetAttackDamageScale(), ArrowLifetimeSeconds);
	LastProjectile = Fireball;
	SecondsSinceShot = 0.0f;

	// The throw is on screen in the same frame, wherever the held poses were.
	if (USteppedAnimInstance* Animation = Pose == EWizardPose::Cast ? Cast<USteppedAnimInstance>(GetMesh()->GetAnimInstance()) : nullptr)
	{
		Animation->ShowPoseAt(CastReleaseSeconds);
	}

	UE_LOG(LogTemp, Log, TEXT("ArcherEnemy: %s throws a fireball."), *GetName());
}
