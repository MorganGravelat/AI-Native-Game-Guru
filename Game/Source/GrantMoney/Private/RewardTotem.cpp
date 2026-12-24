// Fill out your copyright notice in the Description page of Project Settings.

#include "RewardTotem.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GrantMoneyAudio.h"
#include "GrantMoneyAudioSubsystem.h"
#include "GrantMoneyPlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "TemporaryEffect.h"
#include "TemporaryEffectComponent.h"
#include "TotemOfferComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Engine basic shapes are 100 cm on every side, centred on their origin.
	constexpr double ShapeSize = 100.0;

	constexpr double PillarDiameter = 60.0;
	constexpr double PillarHeight = 180.0;

	// Where the crystal sits on the stone shrine (from the totem's base): the slot on its front, measured
	// on the model in Blender. The crystal's pivot is its centre.
	const FVector ShrineCrystalSlot(0.0, 18.8, 148.1);

	const FName CrystalGlowParameter(TEXT("Glow"));
	const FName CrystalGlowColorParameter(TEXT("GlowColor"));
	constexpr double BarThickness = 4.0;
	constexpr double BarTall = 14.0;

	// The ground light sits just above the ground, so it does not flicker into it.
	constexpr double GroundGlowLift = 3.0;

	// The bubble's default size: as wide as the default charging range (250 cm), and 0.55 of that tall.
	constexpr double DefaultBubbleDiameter = 2.0 * 250.0 / ShapeSize;
	constexpr double DefaultBubbleHeight = 0.55;

	// Both GlowMaterial (EmissiveMeshMaterial) and BarMaterial (BasicShapeMaterial) expose their colour as
	// a vector parameter named "Color", not "EmissiveColor" as this file used to assume. The wrong name
	// was a silent no-op (UMaterialInstanceDynamic does not warn on an unknown parameter), so every glow
	// here used to keep its master material's flat default look instead of being tinted. Confirmed
	// against the materials' actual exposed parameters.
	const FName GlowColorParameterName(TEXT("Color"));

	void DisableCollision(UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
	}
}

ARewardTotem::ARewardTotem()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetCanBeDamaged(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BubbleFinder(TEXT("/Game/Environment/Shrine/M_ShrineBubble.M_ShrineBubble"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GroundGlowFinder(TEXT("/Game/Environment/Shrine/M_ShrineGroundGlow.M_ShrineGroundGlow"));
	BubbleMaterial = BubbleFinder.Succeeded() ? BubbleFinder.Object : nullptr;
	GroundGlowMaterial = GroundGlowFinder.Succeeded() ? GroundGlowFinder.Object : nullptr;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BarFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UStaticMesh* Cylinder = CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr;
	UStaticMesh* Cube = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;
	GlowMaterial = GlowFinder.Succeeded() ? GlowFinder.Object : nullptr;
	BarMaterial = BarFinder.Succeeded() ? BarFinder.Object : nullptr;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	TotemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TotemMesh"));
	TotemMesh->SetupAttachment(SceneRoot);
	TotemMesh->SetStaticMesh(Cylinder);
	TotemMesh->SetRelativeScale3D(FVector(PillarDiameter / ShapeSize, PillarDiameter / ShapeSize, PillarHeight / ShapeSize));
	TotemMesh->SetRelativeLocation(FVector(0.0, 0.0, PillarHeight * 0.5));
	TotemMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	TotemMesh->SetGenerateOverlapEvents(false);
	PillarMesh = Cylinder;

	// The stone shrine is the default look. It is set here too, so a Blueprint's viewport shows it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShrineFinder(TEXT("/Game/Environment/Shrine/SM_Shrine.SM_Shrine"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CrystalFinder(TEXT("/Game/Environment/Shrine/SM_ShrineCrystal.SM_ShrineCrystal"));
	CustomMesh = ShrineFinder.Succeeded() ? ShrineFinder.Object : nullptr;
	if (CustomMesh)
	{
		TotemMesh->SetStaticMesh(CustomMesh);
		TotemMesh->SetRelativeScale3D(FVector::OneVector);
		TotemMesh->SetRelativeLocation(FVector(0.0, 0.0, -CustomMesh->GetBoundingBox().Min.Z));
	}

	Crystal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crystal"));
	// On the stone, so it moves and grows with it.
	Crystal->SetupAttachment(TotemMesh);
	Crystal->SetStaticMesh(CrystalFinder.Succeeded() ? CrystalFinder.Object : nullptr);
	Crystal->SetRelativeLocation(ShrineCrystalSlot);
	DisableCollision(Crystal);

	CrystalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CrystalLight"));
	CrystalLight->SetupAttachment(Crystal);
	CrystalLight->SetIntensityUnits(ELightUnits::Candelas);
	CrystalLight->SetIntensity(0.0f);
	CrystalLight->SetCastShadows(false);
	CrystalLight->SetVisibility(false);

	// The sphere is centred on the base, so only its top half shows. Its scale is the bubble's size, and
	// nothing in code changes it, so it can be scaled and moved in the viewport.
	Bubble = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bubble"));
	Bubble->SetupAttachment(SceneRoot);
	Bubble->SetStaticMesh(SphereFinder.Succeeded() ? SphereFinder.Object : nullptr);
	Bubble->SetRelativeScale3D(FVector(DefaultBubbleDiameter, DefaultBubbleDiameter, DefaultBubbleDiameter * DefaultBubbleHeight));
	DisableCollision(Bubble);

	// On the bubble, so it is as wide (the plane and the sphere are both 100 cm across) and follows it.
	RangeDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RangeDisc"));
	RangeDisc->SetupAttachment(Bubble);
	RangeDisc->SetStaticMesh(PlaneFinder.Succeeded() ? PlaneFinder.Object.Get() : Cylinder);
	RangeDisc->SetRelativeLocation(FVector(0.0, 0.0, GroundGlowLift / (DefaultBubbleDiameter * DefaultBubbleHeight)));
	DisableCollision(RangeDisc);

	BarPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BarPivot"));
	BarPivot->SetupAttachment(SceneRoot);

	BarBackground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarBackground"));
	BarBackground->SetupAttachment(BarPivot);
	BarBackground->SetStaticMesh(Cube);
	DisableCollision(BarBackground);

	BarFill = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarFill"));
	BarFill->SetupAttachment(BarPivot);
	BarFill->SetStaticMesh(Cube);
	DisableCollision(BarFill);

	ActivatorClass = AGrantMoneyPlayerCharacter::StaticClass();

	// The default reward: a small, permanent +10% move speed. Two totems of the same StackKey are a
	// no-op (already permanent), not a second application.
	UStatModifierEffect* SpeedBoost = CreateDefaultSubobject<UStatModifierEffect>(TEXT("MoveSpeedBoost"));
	SpeedBoost->Stat = EGrantMoneyStat::MoveSpeed;
	SpeedBoost->ModifierOp = EGrantMoneyStatModifierOp::Multiplicative;
	SpeedBoost->Magnitude = 0.1f;
	SpeedBoost->bPermanent = true;

	// A permanent reward would otherwise glow on the player for the rest of the run.
	SpeedBoost->bShowAura = false;
	SpeedBoost->StackKey = TEXT("Totem.MoveSpeed");
	SpeedBoost->DisplayName = NSLOCTEXT("GrantMoney", "SwiftTotemBuff", "Swiftness");
	Effects.Add(SpeedBoost);
}

void ARewardTotem::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyCustomLook();
	ApplyRangeLook();
	BarPivot->SetRelativeLocation(FVector(0.0, 0.0, BarHeight * ShrineSize));
}

void ARewardTotem::ApplyRangeLook()
{
	// Only the lift: the bubble's own scale and place are left as set. The ground light's position is in the
	// bubble's (scaled) space, so its 3 cm lift is divided by the bubble's height.
	const double BubbleZ = FMath::Max(FMath::Abs(Bubble->GetRelativeScale3D().Z), 0.01);
	const FVector Disc = RangeDisc->GetRelativeLocation();
	RangeDisc->SetRelativeLocation(FVector(Disc.X, Disc.Y, GroundGlowLift / BubbleZ));
}

float ARewardTotem::GetBubbleRadius() const
{
	return Bubble ? static_cast<float>(Bubble->GetRelativeScale3D().X * ShapeSize * 0.5) : 0.0f;
}

void ARewardTotem::BeginPlay()
{
	Super::BeginPlay();

	ApplyRangeLook();

	BarPivot->SetRelativeLocation(FVector(0.0, 0.0, BarHeight * ShrineSize));
	BarBackground->SetRelativeScale3D(FVector(BarThickness / ShapeSize, BarLength / ShapeSize, BarTall / ShapeSize));
	MakeBarSegment(BarBackground, BarBackgroundColor);
	MakeBarSegment(BarFill, BarColor);

	// A custom totem keeps its own materials; only the default pillar is tinted.
	const bool bCustomLook = ApplyCustomLook();
	TotemGlow = (bTintTotemMesh && !bCustomLook) ? MakeGlow(TotemMesh, ReadyColor) : nullptr;
	DiscGlow = MakeSoftGlow(RangeDisc, GroundGlowMaterial);
	BubbleGlow = MakeSoftGlow(Bubble, BubbleMaterial);

	// The crystal only belongs on a custom totem (the shrine); its glow follows the bar.
	Crystal->SetVisibility(CustomMesh != nullptr && Crystal->GetStaticMesh() != nullptr);
	CrystalMaterial = Crystal->IsVisible() ? Crystal->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	// A soft, wide, dim light: it tints the surroundings instead of lighting a bright spot.
	CrystalLight->SetAttenuationRadius(CrystalLightRadius * ShrineSize);
	CrystalLight->SetSourceRadius(CrystalLightSoftness * ShrineSize);
	CrystalLight->SetSoftSourceRadius(CrystalLightSoftness * 2.0f * ShrineSize);
	CrystalLight->SetSpecularScale(CrystalLightShine);

	SetState(ERewardTotemState::Ready);
	UpdateBar();
}

bool ARewardTotem::ApplyCustomLook()
{
	if (CustomMesh)
	{
		TotemMesh->SetStaticMesh(CustomMesh);
		TotemMesh->SetRelativeScale3D(GetTotemScale());

		// Sit the mesh's lowest point on the totem's base (the ground), whatever its pivot.
		const double BottomZ = CustomMesh->GetBoundingBox().Min.Z * GetTotemScale().Z;
		TotemMesh->SetRelativeLocation(FVector(0.0, 0.0, -BottomZ));
	}
	else if (PillarMesh)
	{
		// The glowing pillar (the constructor shows the shrine).
		TotemMesh->SetStaticMesh(PillarMesh);
		TotemMesh->SetRelativeScale3D(FVector(PillarDiameter / ShapeSize, PillarDiameter / ShapeSize, PillarHeight / ShapeSize) * ShrineSize);
		TotemMesh->SetRelativeLocation(FVector(0.0, 0.0, PillarHeight * 0.5 * ShrineSize));
	}

	if (CustomMaterial)
	{
		for (int32 Slot = 0; Slot < FMath::Max(1, TotemMesh->GetNumMaterials()); ++Slot)
		{
			TotemMesh->SetMaterial(Slot, CustomMaterial);
		}
	}

	return CustomMesh != nullptr || CustomMaterial != nullptr;
}

void ARewardTotem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AdvanceCharge(DeltaSeconds);
	UpdateCrystal();
	UpdateBubble();

	if (IsBarVisible())
	{
		FaceBarToCamera();
	}
}

void ARewardTotem::AdvanceCharge(float DeltaSeconds)
{
	if (State == ERewardTotemState::Spent)
	{
		return;
	}

	if (State == ERewardTotemState::Cooldown)
	{
		CooldownRemaining -= DeltaSeconds;
		if (CooldownRemaining <= 0.0f)
		{
			SetState(ERewardTotemState::Ready);
		}
		return;
	}

	APawn* Activator = FindActivator();
	bFilling = Activator != nullptr;
	const float Step = DeltaSeconds / FMath::Max(ChargeSeconds, UE_KINDA_SMALL_NUMBER);
	ChargeProgress = FMath::Clamp(ChargeProgress + (Activator ? Step : -Step * DrainRate), 0.0f, 1.0f);
	UpdateBar();

	if (Activator && ChargeProgress >= 1.0f && Activate(Activator) == 0)
	{
		// Nothing could be applied, so the totem stays usable; start the bar again.
		ChargeProgress = 0.0f;
		UpdateBar();
	}
}

APawn* ARewardTotem::FindActivator() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	if (!Bubble)
	{
		return nullptr;
	}

	const FTransform BubbleTransform = Bubble->GetComponentTransform();
	APawn* Closest = nullptr;
	float DeepestIn = -1.0f;

	for (TActorIterator<APawn> It(World, ActivatorClass ? ActivatorClass.Get() : APawn::StaticClass()); It; ++It)
	{
		APawn* Pawn = *It;
		if (!IsValid(Pawn) || Pawn->IsActorBeingDestroyed())
		{
			continue;
		}

		// Any part of the pawn counts, so its own width is added.
		float Depth = 0.0f;
		if (IsTouchingBubble(BubbleTransform, Pawn->GetActorLocation(), Pawn->GetSimpleCollisionRadius(), Depth) && Depth > DeepestIn)
		{
			Closest = Pawn;
			DeepestIn = Depth;
		}
	}

	return Closest;
}

bool ARewardTotem::IsTouchingBubble(const FTransform& BubbleTransform, const FVector& Point, float Margin, float& OutDepth)
{
	OutDepth = 0.0f;

	// The point in the bubble's own space, then back to cm along its (possibly stretched) width and depth.
	const FVector Scale = BubbleTransform.GetScale3D().GetAbs();
	const FVector Local = BubbleTransform.InverseTransformPosition(Point);
	const double SphereRadius = ShapeSize * 0.5;
	const double RadiusX = Scale.X * SphereRadius + FMath::Max(Margin, 0.0f);
	const double RadiusY = Scale.Y * SphereRadius + FMath::Max(Margin, 0.0f);
	if (RadiusX <= UE_KINDA_SMALL_NUMBER || RadiusY <= UE_KINDA_SMALL_NUMBER)
	{
		return false;
	}

	// An ellipse on the ground: 1 at its edge.
	const double X = Local.X * Scale.X / RadiusX;
	const double Y = Local.Y * Scale.Y / RadiusY;
	const double Edge = FMath::Sqrt(X * X + Y * Y);
	OutDepth = static_cast<float>(FMath::Clamp(1.0 - Edge, 0.0, 1.0));
	return Edge <= 1.0;
}

int32 ARewardTotem::Activate(AActor* Activator)
{
	if (State != ERewardTotemState::Ready || !IsValid(Activator))
	{
		return 0;
	}

	int32 Applied = 0;
	UTotemOfferComponent* Offers = bOfferChoice ? Activator->FindComponentByClass<UTotemOfferComponent>() : nullptr;
	if (Offers && Offers->IsOfferActive())
	{
		// Another totem's menu is still open; this one stays usable.
		return 0;
	}

	if (Offers && Offers->BeginOffer())
	{
		Applied = 1;
	}
	else
	{
		UTemporaryEffectComponent* EffectRunner = UTemporaryEffectComponent::FindOrAdd(Activator);
		for (const UTemporaryEffect* Template : Effects)
		{
			Applied += (EffectRunner && EffectRunner->ApplyEffect(Template)) ? 1 : 0;
		}
	}

	if (Applied == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("RewardTotem: %s could not give %s any of its %d effects, so it was not used up."),
			*GetName(), *GetNameSafe(Activator), Effects.Num());
		return 0;
	}

	UE_LOG(LogTemp, Log, TEXT("RewardTotem: %s activated by %s (%d effects)."), *GetName(), *GetNameSafe(Activator), Applied);

	if (ActivationSound)
	{
		// As a UI sound: the menu has just paused the game, which silences ordinary ones.
		GrantMoneyAudio::Play2D(this, TSoftObjectPtr<USoundBase>(ActivationSound.Get()));
	}

	if (ActivationEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ActivationEffect, GetActorLocation());
	}

	ChargeProgress = 0.0f;
	bFilling = false;
	if (bSingleUse)
	{
		SetState(ERewardTotemState::Spent);
	}
	else
	{
		CooldownRemaining = CooldownSeconds;
		SetState(ERewardTotemState::Cooldown);
	}
	UpdateBar();

	OnActivated.Broadcast(this, Activator);
	return Applied;
}

bool ARewardTotem::IsBarVisible() const
{
	return BarPivot && BarPivot->IsVisible();
}

void ARewardTotem::SetState(ERewardTotemState NewState)
{
	State = NewState;
	ApplyColors();
	UpdateCrystal();
	UpdateBubble();

	// A spent totem has nothing left to do but keep its crystal breathing.
	const bool bCrystalBreathes = Crystal && Crystal->IsVisible() && CrystalPulseDepth > 0.0f;
	SetActorTickEnabled(State != ERewardTotemState::Spent || bCrystalBreathes);
}

float ARewardTotem::ComputeCrystalAlpha(ERewardTotemState InState, float Progress)
{
	// Once used it stays fully lit.
	return InState == ERewardTotemState::Ready ? FMath::Clamp(Progress, 0.0f, 1.0f) : 1.0f;
}

void ARewardTotem::UpdateCrystal()
{
	if (!Crystal || !Crystal->IsVisible())
	{
		if (CrystalLight)
		{
			CrystalLight->SetVisibility(false);
		}
		return;
	}

	const float Alpha = GetCrystalAlpha();

	// It breathes more the more it is charged, and not at all with an empty bar.
	const float Pulse = GetCurrentPulse();
	const FLinearColor Color = ComputeCrystalColor(Alpha);
	if (CrystalMaterial)
	{
		CrystalMaterial->SetScalarParameterValue(CrystalGlowParameter, FMath::Lerp(CrystalMinGlow, CrystalMaxGlow, Alpha) * Pulse);
		CrystalMaterial->SetVectorParameterValue(CrystalGlowColorParameter, Color);
	}

	const float Intensity = CrystalLightIntensity * Alpha * Pulse;
	CrystalLight->SetLightColor(Color);
	CrystalLight->SetIntensity(Intensity);
	CrystalLight->SetVisibility(Intensity > UE_KINDA_SMALL_NUMBER);
}

float ARewardTotem::ComputeCrystalPulse(float TimeSeconds, float PeriodSeconds, float Depth)
{
	// A smooth rise and fall (a cosine), brightest at the start of each breath.
	const float Phase = TimeSeconds / FMath::Max(PeriodSeconds, 0.1f);
	const float Dim = 0.5f * (1.0f - FMath::Cos(2.0f * UE_PI * Phase));
	return 1.0f - FMath::Clamp(Depth, 0.0f, 1.0f) * Dim;
}

FLinearColor ARewardTotem::ComputeCrystalColor(float Alpha) const
{
	// Through the hues between them (cool blue, violet, rose, then gold), not through grey.
	return FLinearColor::LerpUsingHSV(CrystalStartColor, CrystalGlowColor, FMath::Clamp(Alpha, 0.0f, 1.0f));
}

float ARewardTotem::ComputeChargeSoundTime(float Progress, float ChargeSeconds)
{
	return FMath::Clamp(Progress, 0.0f, 1.0f) * FMath::Max(ChargeSeconds, 0.0f);
}

void ARewardTotem::UpdateChargeSound()
{
	const bool bCharging = State == ERewardTotemState::Ready && bFilling && ChargeProgress < 1.0f;
	if (bCharging == bHoldingChargeFeedback)
	{
		return;
	}

	// Only the moment charging starts or stops matters. A sound shorter than the charge simply ends rather
	// than being started over every frame.
	bHoldingChargeFeedback = bCharging;

	if (UGrantMoneyAudioSubsystem* Audio = UGrantMoneyAudioSubsystem::Get(this))
	{
		if (bCharging)
		{
			Audio->AcquireMusicDuck(this);
		}
		else
		{
			Audio->ReleaseMusicDuck(this);
		}
	}

	if (!ChargeSound)
	{
		return;
	}

	if (bCharging)
	{
		// Picks the sound up at the point matching the bar, so stepping back on after a partial drain continues
		// from there, and a fully drained bar starts it from the beginning.
		ChargeAudio = UGameplayStatics::SpawnSoundAtLocation(this, ChargeSound, GetActorLocation(), FRotator::ZeroRotator,
			1.0f, 1.0f, ComputeChargeSoundTime(ChargeProgress, ChargeSeconds));
	}
	else
	{
		if (IsValid(ChargeAudio))
		{
			ChargeAudio->FadeOut(0.1f, 0.0f);
		}

		ChargeAudio = nullptr;
	}
}

void ARewardTotem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Stops the music duck and the charge sound if the totem goes away mid-charge.
	bFilling = false;
	UpdateChargeSound();

	Super::EndPlay(EndPlayReason);
}

void ARewardTotem::UpdateBar()
{
	UpdateChargeSound();

	const bool bShow = State == ERewardTotemState::Ready && ChargeProgress > 0.0f;
	BarPivot->SetVisibility(bShow, true);
	if (!bShow)
	{
		return;
	}

	// The fill grows from the left end of the bar, slightly in front of the background.
	const double Filled = BarLength * ChargeProgress;
	BarFill->SetRelativeScale3D(FVector((BarThickness + 1.0) / ShapeSize, FMath::Max(Filled, 0.1) / ShapeSize, (BarTall - 4.0) / ShapeSize));
	BarFill->SetRelativeLocation(FVector(1.0, -BarLength * 0.5 + Filled * 0.5, 0.0));
}

void ARewardTotem::FaceBarToCamera()
{
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Controller || !Controller->PlayerCameraManager)
	{
		return;
	}

	const FVector ToCamera = Controller->PlayerCameraManager->GetCameraLocation() - BarPivot->GetComponentLocation();
	BarPivot->SetWorldRotation(FRotator(0.0, ToCamera.Rotation().Yaw, 0.0));
}

void ARewardTotem::ApplyColors()
{
	const FLinearColor Color = State == ERewardTotemState::Spent ? SpentColor
		: State == ERewardTotemState::Cooldown ? FLinearColor::LerpUsingHSV(SpentColor, ReadyColor, 0.3f)
		: ReadyColor;

	if (TotemGlow)
	{
		TotemGlow->SetVectorParameterValue(GlowColorParameterName, Color);
	}

	RangeDisc->SetVisibility(State != ERewardTotemState::Spent);
	Bubble->SetVisibility(State != ERewardTotemState::Spent);
}

UMaterialInstanceDynamic* ARewardTotem::MakeSoftGlow(UStaticMeshComponent* Mesh, UMaterialInterface* Material)
{
	UMaterialInterface* Base = Material ? Material : GlowMaterial.Get();
	if (!Base || !Mesh)
	{
		return nullptr;
	}

	UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(Base, this);
	Mesh->SetMaterial(0, Glow);
	return Glow;
}

FLinearColor ARewardTotem::ComputeBubbleColor(float Alpha, float Pulse) const
{
	const float Clamped = FMath::Clamp(Alpha, 0.0f, 1.0f);
	return ComputeCrystalColor(Clamped) * (FMath::Lerp(BubbleIdleGlow, BubbleChargedGlow, Clamped) * Pulse);
}

float ARewardTotem::GetCurrentPulse() const
{
	const UWorld* World = GetWorld();
	return ComputeCrystalPulse(World ? World->GetTimeSeconds() : 0.0f, CrystalPulseSeconds, CrystalPulseDepth * GetCrystalAlpha());
}

void ARewardTotem::UpdateBubble()
{
	if (!Bubble || !Bubble->IsVisible())
	{
		return;
	}

	const FLinearColor Color = ComputeBubbleColor(GetCrystalAlpha(), GetCurrentPulse());
	if (BubbleGlow)
	{
		BubbleGlow->SetVectorParameterValue(GlowColorParameterName, Color);
	}
	if (DiscGlow)
	{
		DiscGlow->SetVectorParameterValue(GlowColorParameterName, Color * GroundGlowStrength);
	}
}

UMaterialInstanceDynamic* ARewardTotem::MakeGlow(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
	if (!GlowMaterial || !Mesh)
	{
		return nullptr;
	}

	UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(GlowMaterial, this);
	Glow->SetVectorParameterValue(GlowColorParameterName, Color);
	Mesh->SetMaterial(0, Glow);
	return Glow;
}

UMaterialInstanceDynamic* ARewardTotem::MakeBarSegment(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
	if (!BarMaterial || !Mesh)
	{
		return nullptr;
	}

	// BasicShapeMaterial ("Color", Opaque, Lit): unlike GlowMaterial it actually occludes, so the bar's
	// two segments read as solid blocks instead of both show-through glows over whatever is behind them.
	UMaterialInstanceDynamic* Segment = UMaterialInstanceDynamic::Create(BarMaterial, this);
	Segment->SetVectorParameterValue(GlowColorParameterName, Color);
	Mesh->SetMaterial(0, Segment);
	return Segment;
}
