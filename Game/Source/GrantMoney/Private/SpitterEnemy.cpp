// Fill out your copyright notice in the Description page of Project Settings.

#include "SpitterEnemy.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnemyPlaceholderShapes.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GroundTelegraphAttack.h"
#include "HealthComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "StatsComponent.h"
#include "SteppedAnimInstance.h"

namespace
{
	// The model is shown at twice its imported size (148 cm tall, 192 cm long); the collision matches.
	constexpr double MoleScale = 2.0;
	constexpr float MoleCapsuleRadius = 42.0f * MoleScale;
	constexpr float MoleCapsuleHalfHeight = 40.0f * MoleScale;
	constexpr float MoleMaxHealth = 25.0f;
	constexpr float MoleContactDamage = 5.0f;

	// In its clips the feet sit this far below the model's origin.
	constexpr double MoleFeetLift = 6.0 * MoleScale;

	// Slower than this counts as standing, for the choice of clip.
	constexpr float StandingSpeed = 15.0f;

	// The shell leaves from the barrel's mouth as it sits when dug in and leaning back: forward of and
	// below the capsule centre, about half a metre above the ground. It only fires from there.
	const FVector MouthOffset(20.0 * MoleScale, 0.0, -17.5 * MoleScale);

	// The circle goes on whatever the target stands on: a trace starts this far above its feet...
	constexpr double SurfaceTraceUp = 50.0;
	// ...and goes this far below the map ground.
	constexpr double SurfaceTraceBelowGround = 200.0;

	// Ways to try when straight away is blocked, in order (degrees off straight away).
	const float FleeAngles[] = { 0.0f, 40.0f, -40.0f, 80.0f, -80.0f, 120.0f, -120.0f };

	const FName GlowParameter(TEXT("Glow"));
	const FName GlowColorParameter(TEXT("GlowColor"));

	template <typename AssetType>
	AssetType* FindMoleAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<AssetType> Finder(Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}

	float SmoothStep01(float X)
	{
		const float T = FMath::Clamp(X, 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}
}

EMoleState FMoleBehaviour::Next(EMoleState Current, float StateSeconds, float Distance, bool bHasTarget, const FMoleSettings& Settings)
{
	const bool bTooClose = bHasTarget && Distance < Settings.PanicDistance;

	switch (Current)
	{
	case EMoleState::Walking:
		if (!bHasTarget)
		{
			return EMoleState::Walking;
		}
		if (bTooClose)
		{
			return EMoleState::Fleeing;
		}
		return Distance <= Settings.DigDistance ? EMoleState::Digging : EMoleState::Walking;

	case EMoleState::Digging:
		if (bTooClose)
		{
			return EMoleState::Surfacing;
		}
		return StateSeconds >= Settings.DigSeconds ? EMoleState::Burrowed : EMoleState::Digging;

	case EMoleState::Burrowed:
		if (bTooClose || (bHasTarget && Distance > Settings.LeaveDistance))
		{
			return EMoleState::Surfacing;
		}
		return EMoleState::Burrowed;

	case EMoleState::Surfacing:
		if (StateSeconds < Settings.SurfaceSeconds)
		{
			return EMoleState::Surfacing;
		}
		return bHasTarget && Distance < Settings.FleeToDistance ? EMoleState::Fleeing : EMoleState::Walking;

	case EMoleState::Fleeing:
		if (!bHasTarget)
		{
			return EMoleState::Walking;
		}
		// Far enough, or it has run long enough: dig in, unless the player is right on it (then keep running).
		if (Distance >= Settings.FleeToDistance || (StateSeconds >= Settings.MaxFleeSeconds && !bTooClose))
		{
			return Distance <= Settings.DigDistance ? EMoleState::Digging : EMoleState::Walking;
		}
		return EMoleState::Fleeing;
	}

	return Current;
}

float FMoleBehaviour::GetSinkAlpha(EMoleState State, float StateSeconds, const FMoleSettings& Settings, float RiseSeconds)
{
	switch (State)
	{
	case EMoleState::Digging:
		// The head goes down first; the body follows in the second part of the dig.
		return SmoothStep01((StateSeconds / FMath::Max(0.01f, Settings.DigSeconds) - 0.35f) / 0.65f);
	case EMoleState::Burrowed:
		return 1.0f;
	case EMoleState::Surfacing:
		return 1.0f - SmoothStep01(StateSeconds / FMath::Max(0.01f, RiseSeconds));
	default:
		return 0.0f;
	}
}

ASpitterEnemy::ASpitterEnemy()
{
	MoveSpeed = 200.0f;
	PreferredRangeMin = PanicDistance;
	PreferredRangeMax = DigDistance;
	AttackRange = 2500.0f;
	AimSeconds = 0.5f;
	ShotCooldownSeconds = 3.0f;
	FirstShotDelaySeconds = 0.5f;
	AimColor = FLinearColor(1.0f, 0.35f, 0.05f);
	XpOrbValue = 10.0f;

	Stats->SetBaseStat(EGrantMoneyStat::MaxHealth, MoleMaxHealth);
	Stats->SetBaseStat(EGrantMoneyStat::ContactDamage, MoleContactDamage);

	GetCapsuleComponent()->InitCapsuleSize(MoleCapsuleRadius, MoleCapsuleHalfHeight);

	VisualRoot = EnemyPlaceholder::AddVisualRoot(this, RootComponent, MoleCapsuleHalfHeight);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetupAttachment(VisualRoot);
	// The model faces +Y, like the Mannequin.
	Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, MoleFeetLift), FRotator(0.0, -90.0, 0.0));
	Body->SetRelativeScale3D(FVector(MoleScale));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->SetSkeletalMesh(FindMoleAsset<USkeletalMesh>(TEXT("/Game/Characters/Mole/SK_Mole.SK_Mole")));

	IdleAnimation = FindMoleAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Mole/Animations/A_Mole_Idle.A_Mole_Idle"));
	WalkAnimation = FindMoleAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Mole/Animations/A_Mole_Walk.A_Mole_Walk"));
	RunAnimation = FindMoleAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Mole/Animations/A_Mole_Run.A_Mole_Run"));
	DigAnimation = FindMoleAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Mole/Animations/A_Mole_Dig.A_Mole_Dig"));
	BurrowedAnimation = FindMoleAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Mole/Animations/A_Mole_Burrowed.A_Mole_Burrowed"));
	AlertAnimation = FindMoleAsset<UAnimSequenceBase>(TEXT("/Game/Characters/Mole/Animations/A_Mole_Alert.A_Mole_Alert"));

	TelegraphClass = AGroundTelegraphAttack::StaticClass();
}

void ASpitterEnemy::BeginPlay()
{
	Super::BeginPlay();

	BodyMaterial = GetMesh()->GetSkeletalMeshAsset() ? GetMesh()->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(GlowColorParameter, AimColor);
	}

	UpdateVisual(0.0f);
}

FMoleSettings ASpitterEnemy::GetMoleSettings() const
{
	FMoleSettings Settings;
	Settings.PanicDistance = PanicDistance;
	Settings.DigDistance = DigDistance;
	Settings.FleeToDistance = FleeToDistance;
	Settings.LeaveDistance = AttackRange;
	Settings.DigSeconds = DigSeconds;
	Settings.SurfaceSeconds = SurfaceSeconds;
	Settings.MaxFleeSeconds = MaxFleeSeconds;
	return Settings;
}

void ASpitterEnemy::Tick(float DeltaTime)
{
	const bool bActive = !IsEmerging() && !GetHealth()->IsDead();
	if (bActive)
	{
		AdvanceMole(DeltaTime);
	}

	Super::Tick(DeltaTime);

	if (!IsActorBeingDestroyed() && !GetHealth()->IsDead())
	{
		UpdateVisual(DeltaTime);
	}
}

void ASpitterEnemy::AdvanceMole(float DeltaSeconds)
{
	StateSeconds += FMath::Max(0.0f, DeltaSeconds);

	if (!IsValid(GetTarget()))
	{
		AcquireTarget();
	}
	const bool bHasTarget = IsValid(GetTarget());
	const float Distance = bHasTarget ? static_cast<float>(GetFlatOffsetToTarget().Size()) : 0.0f;

	EMoleState NewState = FMoleBehaviour::Next(MoleState, StateSeconds, Distance, bHasTarget, GetMoleSettings());
	// Not half-way up a wall.
	if (NewState == EMoleState::Digging && MoleState != EMoleState::Digging && IsClimbing())
	{
		NewState = MoleState;
	}

	if (NewState != MoleState)
	{
		MoleState = NewState;
		StateSeconds = 0.0f;
		if (MoleState != EMoleState::Walking && MoleState != EMoleState::Fleeing)
		{
			// Digging in or coming out happens on the spot.
			UCharacterMovementComponent* Movement = GetCharacterMovement();
			Movement->Velocity = FVector(0.0, 0.0, Movement->Velocity.Z);
		}
	}

	FleeDirection = MoleState == EMoleState::Fleeing ? FindFleeDirection() : FVector::ZeroVector;
}

FVector ASpitterEnemy::FindFleeDirection() const
{
	const FVector Away = -GetFlatOffsetToTarget().GetSafeNormal();
	if (Away.IsNearlyZero())
	{
		return GetActorForwardVector();
	}

	ASpitterEnemy* Self = const_cast<ASpitterEnemy*>(this);
	for (const float Angle : FleeAngles)
	{
		const FVector Direction = Away.RotateAngleAxis(Angle, FVector::UpVector);
		if (Self->CanRetreatAlong(Direction))
		{
			return Direction;
		}
	}
	return FVector::ZeroVector;
}

FVector ASpitterEnemy::GetMoveDirection() const
{
	switch (MoleState)
	{
	case EMoleState::Walking:
		return IsValid(GetTarget()) ? GetFlatOffsetToTarget().GetSafeNormal() : FVector::ZeroVector;
	case EMoleState::Fleeing:
		return FleeDirection;
	default:
		return FVector::ZeroVector;
	}
}

float ASpitterEnemy::GetDesiredMoveSpeed() const
{
	switch (MoleState)
	{
	case EMoleState::Walking:
		return IsValid(GetTarget()) ? MoveSpeed : 0.0f;
	case EMoleState::Fleeing:
		return FleeDirection.IsNearlyZero() ? 0.0f : FleeSpeed;
	default:
		return 0.0f;
	}
}

float ASpitterEnemy::GetFacingTurnRate() const
{
	return MoleState == EMoleState::Burrowed ? BurrowedTurnRate : 0.0f;
}

float ASpitterEnemy::GetBurrowTilt() const
{
	return BurrowTiltPitch * FMoleBehaviour::GetSinkAlpha(MoleState, StateSeconds, GetMoleSettings(), RiseSeconds);
}

float ASpitterEnemy::GetSinkDepth() const
{
	return BurrowDepth * FMoleBehaviour::GetSinkAlpha(MoleState, StateSeconds, GetMoleSettings(), RiseSeconds);
}

void ASpitterEnemy::UpdateVisual(float DeltaSeconds)
{
	USkeletalMeshComponent* Body = GetMesh();

	// Recoil: the body tips back at once and settles over RecoilSeconds.
	float Pitch = 0.0f;
	if (RecoilElapsed >= 0.0f)
	{
		RecoilElapsed += DeltaSeconds;
		const float T = RecoilElapsed / FMath::Max(0.01f, RecoilSeconds);
		Pitch = T < 1.0f ? RecoilPitch * (1.0f - T) * (1.0f - T) : 0.0f;
		if (T >= 1.0f)
		{
			RecoilElapsed = -1.0f;
		}
	}

	// Positive pitch lifts the nose: the lean in the ground, plus the recoil.
	const FQuat Facing = FQuat(FRotator(GetBurrowTilt() + Pitch, 0.0, 0.0)) * FQuat(FRotator(0.0, -90.0, 0.0));
	Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, MoleFeetLift - GetSinkDepth()), Facing);

	const float AimAlpha = GetShotState().bAiming ? GetShotState().GetAimAlpha(GetShotSettings()) : 0.0f;
	if (BodyMaterial)
	{
		BodyMaterial->SetScalarParameterValue(GlowParameter, AimGlow * AimAlpha);
	}

	const float GroundSpeed = static_cast<float>(GetVelocity().Size2D());
	const bool bMoving = GroundSpeed > StandingSpeed;
	switch (MoleState)
	{
	case EMoleState::Walking:
		if (bMoving)
		{
			Play(WalkAnimation, true, FMath::Clamp(GroundSpeed / FMath::Max(1.0f, WalkAnimationSpeed), 0.5f, 2.0f));
		}
		else
		{
			Play(IdleAnimation, true, 1.0f);
		}
		break;
	case EMoleState::Digging:
		Play(DigAnimation, false, DigAnimation ? DigAnimation->GetPlayLength() / FMath::Max(0.05f, DigSeconds) : 1.0f);
		break;
	case EMoleState::Burrowed:
		Play(BurrowedAnimation, true, 1.0f);
		break;
	case EMoleState::Surfacing:
		Play(AlertAnimation, false, AlertAnimation ? AlertAnimation->GetPlayLength() / FMath::Max(0.05f, SurfaceSeconds) : 1.0f);
		break;
	case EMoleState::Fleeing:
		if (bMoving)
		{
			Play(RunAnimation, true, FMath::Clamp(GroundSpeed / FMath::Max(1.0f, RunAnimationSpeed), 0.5f, 2.0f));
		}
		else
		{
			Play(IdleAnimation, true, 1.0f);
		}
		break;
	}
}

void ASpitterEnemy::Play(UAnimSequenceBase* Animation, bool bLoop, float PlayRate)
{
	if (!Animation)
	{
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	if (PlayingAnimation == Animation)
	{
		Body->SetPlayRate(PlayRate);
		return;
	}

	PlayingAnimation = Animation;
	USteppedAnimInstance::Play(Body, Animation, bLoop, PlayRate);
}

FVector ASpitterEnemy::ComputeSpitTarget(const AActor* TargetActor)
{
	if (!IsValid(TargetActor))
	{
		return GetActorLocation();
	}

	// Aim at the ground under the target, not its centre.
	float TargetRadius = 0.0f;
	float TargetHalfHeight = 0.0f;
	TargetActor->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
	const FVector TargetFeet = TargetActor->GetActorLocation() - FVector(0.0, 0.0, TargetHalfHeight);

	const FVector Predicted = FLeadAimMath::PredictPosition(TargetFeet, GetTargetVelocity(), SpitFuseSeconds, SpitLeadStrength, SpitMaxLeadDistance);

	FVector Result = Predicted;
	if (ResolveArena())
	{
		// Never off the map; and on a hill the circle sits on the hill.
		Result = FLeadAimMath::ClampToArena(GetArena(), TargetFeet, Predicted, SpitRadius * 0.5f);
	}
	else
	{
		Result.Z = FindGroundZ(Predicted, TargetFeet.Z);
	}

	// On top of whatever the target stands on (a rock, a wall top), so the circle is not hidden inside it
	// and still catches them. The trace starts a little above their feet: nothing over their head counts.
	if (UWorld* World = GetWorld())
	{
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MoleSurfaceTrace), false, this);
		Params.AddIgnoredActor(TargetActor);

		const double StartZ = FMath::Max(TargetFeet.Z, Result.Z) + SurfaceTraceUp;
		FHitResult Hit;
		if (World->LineTraceSingleByObjectType(Hit, FVector(Result.X, Result.Y, StartZ), FVector(Result.X, Result.Y, Result.Z - SurfaceTraceBelowGround), Objects, Params))
		{
			Result.Z = Hit.ImpactPoint.Z;
		}
	}

	return Result;
}

void ASpitterEnemy::FireShot(AActor* TargetActor)
{
	UWorld* World = GetWorld();
	if (!World || !TelegraphClass)
	{
		return;
	}

	const FVector GroundPoint = ComputeSpitTarget(TargetActor);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGroundTelegraphAttack* Telegraph = World->SpawnActor<AGroundTelegraphAttack>(TelegraphClass, FTransform(GroundPoint), SpawnParams);
	if (!Telegraph)
	{
		return;
	}

	Telegraph->Radius = SpitRadius;
	Telegraph->FuseSeconds = SpitFuseSeconds;
	Telegraph->Damage = SpitDamage * GetAttackDamageScale();
	Telegraph->Begin(GroundPoint, true, GetActorLocation() + GetActorRotation().RotateVector(MouthOffset));
	LastTelegraph = Telegraph;
	RecoilElapsed = 0.0f;

	UE_LOG(LogTemp, Log, TEXT("SpitterEnemy: mole %s fires at %s (lands in %.1f s)."), *GetName(), *GroundPoint.ToCompactString(), SpitFuseSeconds);
}
