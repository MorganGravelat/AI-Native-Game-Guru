#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyCharacterVisualData.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "RunController.h"
#include "StarterWeaponComponent.h"
#include "SteppedAnimInstance.h"
#include "Tests/AutomationCommon.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

// The player model slot (SCRUM-X7): a visual data asset applied to the real player character in a test
// world. The assets are engine placeholders (a cube, the engine's skeletal cube) and the project's own
// Manny animations, so nothing here needs the model the developer has yet to import.

namespace PlayerVisualTest
{
    const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
    const TCHAR* ShapeMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
    const TCHAR* SkeletalCubePath = TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube");
    const TCHAR* MannyIdlePath = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle");
    const TCHAR* MannyJogPath = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd");

    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        AGrantMoneyPlayerCharacter* Player = nullptr;

        bool Create(FAutomationTestBase& Test, const FVector& Location = FVector(0.0, 0.0, 500.0))
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(Location), Params);
            if (!Test.TestNotNull(TEXT("Player spawned"), Player))
            {
                return false;
            }

            // These tests are about applying an asset to the built-in look, whatever the project's own
            // DA_PlayerVisual has already put on the player.
            Player->SetVisualData(nullptr);

            // Frozen and disarmed: with no ground the capsule would fall, and nothing here is about combat.
            Player->GetCharacterMovement()->DisableMovement();
            Player->GetStarterWeapon()->TargetRange = 0.0f;
            return true;
        }

        void Tick(float Seconds)
        {
            for (float Remaining = Seconds; Remaining > 0.0f; Remaining -= 0.05f)
            {
                WorldWrapper.TickTestWorld(0.05f);
            }
        }

        // World Z of the bottom of the player's capsule: where the feet are.
        double FeetZ() const
        {
            return Player->GetActorLocation().Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        }

        UWorld* World() const { return WorldWrapper.GetTestWorld(); }
    };

    UGrantMoneyCharacterVisualData* MakeData()
    {
        return NewObject<UGrantMoneyCharacterVisualData>(GetTransientPackage());
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerVisualMissingAssetTest,
    "GrantMoney.Visual.PlayerVisualData.MissingAssetKeepsTheBuiltInLook",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerVisualMissingAssetTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    // A player whose VisualData points at an asset that does not exist, whatever DA_PlayerVisual is or
    // is not in the project. The slot is set before BeginPlay, which is when it is read.
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.bDeferConstruction = true;
    AGrantMoneyPlayerCharacter* Player = WorldWrapper.GetTestWorld()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform::Identity, Params);
    if (!TestNotNull(TEXT("Player spawned"), Player))
    {
        return false;
    }

    const FSoftObjectProperty* VisualDataProperty = CastField<FSoftObjectProperty>(AGrantMoneyPlayerCharacter::StaticClass()->FindPropertyByName(TEXT("VisualData")));
    if (!TestNotNull(TEXT("The player has a VisualData slot"), VisualDataProperty))
    {
        return false;
    }

    // The default the developer is told to create the asset at.
    const FSoftObjectPtr DefaultSlot = VisualDataProperty->GetPropertyValue_InContainer(GetDefault<AGrantMoneyPlayerCharacter>());
    TestEqual(TEXT("The slot defaults to DA_PlayerVisual"), DefaultSlot.ToString(), FString(TEXT("/Game/Characters/Player/DA_PlayerVisual.DA_PlayerVisual")));

    VisualDataProperty->SetPropertyValue_InContainer(Player, FSoftObjectPtr(FSoftObjectPath(TEXT("/Game/Characters/Player/DA_ThisAssetDoesNotExist.DA_ThisAssetDoesNotExist"))));
    Player->GetCharacterMovement()->DisableMovement();
    Player->FinishSpawning(FTransform::Identity);

    const AGrantMoneyPlayerCharacter* Defaults = GetDefault<AGrantMoneyPlayerCharacter>();
    TestNull(TEXT("Nothing was applied"), Player->GetAppliedVisualData());
    TestTrue(TEXT("The mesh is still the built-in one"), Player->GetMesh()->GetSkeletalMeshAsset() == Defaults->GetMesh()->GetSkeletalMeshAsset());
    TestNotNull(TEXT("which is a real mesh (Manny)"), Player->GetMesh()->GetSkeletalMeshAsset());
    TestTrue(TEXT("The built-in idle/jog logic is still in charge"), Player->IsUsingBuiltInLocomotion());
    TestFalse(TEXT("There is no static mesh visual"), Player->IsUsingStaticMeshVisual());
    TestNotNull(TEXT("Idle is still Manny's"), Player->GetAnimationForPose(EPlayerLocomotionPose::Idle));
    TestNotNull(TEXT("Jog is still Manny's"), Player->GetAnimationForPose(EPlayerLocomotionPose::Jog));
    TestEqual(TEXT("The capsule is the default size"), Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Defaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    TestEqual(TEXT("The Game Over screen is not delayed"), Player->DeathScreenDelaySeconds, 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerVisualStaticMeshTest,
    "GrantMoney.Visual.PlayerVisualData.StaticMeshReplacesTheSkeletalMeshAndCanBeUndone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerVisualStaticMeshTest::RunTest(const FString& Parameters)
{
    PlayerVisualTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AGrantMoneyPlayerCharacter* Player = Scene.Player;
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, PlayerVisualTest::CubePath);
    UMaterialInterface* ShapeMaterial = LoadObject<UMaterialInterface>(nullptr, PlayerVisualTest::ShapeMaterialPath);
    if (!TestNotNull(TEXT("Engine cube"), Cube) || !TestNotNull(TEXT("Engine shape material"), ShapeMaterial))
    {
        return false;
    }

    const double FeetBefore = Scene.FeetZ();
    const float DefaultRadius = Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const float DefaultHalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    USkeletalMesh* Manny = Player->GetMesh()->GetSkeletalMeshAsset();

    // An unrigged model: the engine cube (100 cm, origin at its centre) fitted to 180 cm, on a smaller capsule.
    UGrantMoneyCharacterVisualData* Data = PlayerVisualTest::MakeData();
    Data->StaticMesh = Cube;
    Data->MaterialOverrides.Add(ShapeMaterial);
    Data->MeshRotation = FRotator::ZeroRotator;
    Data->FitHeight = 180.0f;
    Data->bOverrideCapsule = true;
    Data->CapsuleRadius = 40.0f;
    Data->CapsuleHalfHeight = 60.0f;
    Data->StaticMotion.BlendSpeed = 0.0f;
    Player->SetVisualData(Data);

    TestTrue(TEXT("The asset is the applied one"), Player->GetAppliedVisualData() == Data);
    TestTrue(TEXT("The player is shown as a static mesh"), Player->IsUsingStaticMeshVisual());
    TestFalse(TEXT("The built-in animation logic is off"), Player->IsUsingBuiltInLocomotion());
    TestFalse(TEXT("The skeletal mesh is hidden"), Player->GetMesh()->IsVisible());

    const UStaticMeshComponent* Visual = Player->GetStaticVisualMesh();
    const USceneComponent* Pivot = Player->GetStaticVisualPivot();
    if (!TestNotNull(TEXT("Static mesh component"), Visual) || !TestNotNull(TEXT("Pivot"), Pivot))
    {
        return false;
    }

    TestTrue(TEXT("It shows the cube"), Visual->GetStaticMesh() == Cube);
    TestTrue(TEXT("with the override material in slot 0"), Visual->GetMaterial(0) == ShapeMaterial);
    TestTrue(TEXT("It is only a picture: no collision"), Visual->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TestTrue(TEXT("It hangs from the pivot"), Visual->GetAttachParent() == Pivot);
    TestTrue(TEXT("and the pivot from the capsule"), Pivot->GetAttachParent() == Player->GetCapsuleComponent());

    // The capsule changed size and everything that asks the player how big it is sees the new size.
    TestEqual(TEXT("Capsule radius from the asset"), Player->GetCapsuleComponent()->GetScaledCapsuleRadius(), 40.0f, 1.e-3f);
    TestEqual(TEXT("Capsule half height from the asset"), Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), 60.0f, 1.e-3f);
    TestEqual(TEXT("Contact and slam ranges read the same radius"), Player->GetSimpleCollisionRadius(), 40.0f, 1.e-3f);
    TestEqual(TEXT("The feet did not move when the capsule shrank"), static_cast<float>(Scene.FeetZ()), static_cast<float>(FeetBefore), 1.e-2f);

    // Placement: the pivot at the feet, the cube scaled to 180 cm and standing on the pivot.
    TestEqual(TEXT("The pivot is at the capsule's bottom"), static_cast<float>(Pivot->GetRelativeLocation().Z), -60.0f, 1.e-3f);
    TestTrue(TEXT("A 100 cm cube fitted to 180 cm is scaled by 1.8"), Visual->GetRelativeScale3D().Equals(FVector(1.8), 1.e-3));
    TestEqual(TEXT("Its lowest point is on the ground: centre 90 cm up"), static_cast<float>(Visual->GetRelativeLocation().Z), 90.0f, 1.e-2f);
    TestEqual(TEXT("So the model's bottom is at the player's feet"), static_cast<float>(Visual->GetComponentLocation().Z - 90.0), static_cast<float>(Scene.FeetZ()), 1.e-2f);

    // Standing still in a ticking world the procedural motion leaves it at rest.
    Scene.Tick(0.3f);
    TestTrue(TEXT("At rest: the pivot is not scaled"), Pivot->GetRelativeScale3D().Equals(FVector::OneVector, 1.e-3));
    TestEqual(TEXT("At rest: the pivot is not lifted"), static_cast<float>(Pivot->GetRelativeLocation().Z), -60.0f, 1.e-2f);

    // Dying flattens it (the death pose of a model with no animations).
    Player->DeathScreenDelaySeconds = 1.0f;
    Player->GetHealth()->ApplyDamage(100000.0f);
    Scene.Tick(0.1f);
    TestEqual(TEXT("Dead: the pivot is squashed flat"), static_cast<float>(Pivot->GetRelativeScale3D().Z), 1.0f - Data->StaticMotion.DeathSquash, 1.e-3f);

    // A second asset on top of the first: rotated and not fitted. Pitching the cube 90 degrees swaps its
    // height and depth, and the bounds used for standing it on the ground must be the rotated ones.
    UGrantMoneyCharacterVisualData* Tall = PlayerVisualTest::MakeData();
    Tall->StaticMesh = Cube;
    Tall->MeshRotation = FRotator(90.0, 0.0, 0.0);
    Tall->MeshScale = FVector(1.0, 1.0, 3.0);
    Player->SetVisualData(Tall);
    const UStaticMeshComponent* TallVisual = Player->GetStaticVisualMesh();
    if (TestNotNull(TEXT("The second asset has its own static mesh"), TallVisual))
    {
        TestTrue(TEXT("The old component was replaced, not kept"), TallVisual != Visual);
        TestEqual(TEXT("Lying on its side the stretched cube is 100 cm high: centre 50 cm up"), static_cast<float>(TallVisual->GetRelativeLocation().Z), 50.0f, 1.e-2f);
        TestEqual(TEXT("With no capsule override the capsule is the default again"), Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), DefaultHalfHeight, 1.e-3f);
        TestEqual(TEXT("and the feet still have not moved"), static_cast<float>(Scene.FeetZ()), static_cast<float>(FeetBefore), 1.e-2f);
    }

    // Trusting the model's own pivot instead.
    UGrantMoneyCharacterVisualData* Raw = PlayerVisualTest::MakeData();
    Raw->StaticMesh = Cube;
    Raw->bAlignStaticMeshToFeet = false;
    Raw->MeshOffset = FVector(0.0, 0.0, 12.0);
    Player->SetVisualData(Raw);
    if (TestNotNull(TEXT("Third asset"), Player->GetStaticVisualMesh()))
    {
        TestTrue(TEXT("Alignment off: the model sits at the offset alone"), Player->GetStaticVisualMesh()->GetRelativeLocation().Equals(FVector(0.0, 0.0, 12.0), 1.e-3));
    }

    // And back to the built-in look.
    Player->SetVisualData(nullptr);
    TestNull(TEXT("Nothing applied"), Player->GetAppliedVisualData());
    TestFalse(TEXT("No static mesh visual"), Player->IsUsingStaticMeshVisual());
    TestNull(TEXT("The pivot is gone"), Player->GetStaticVisualPivot());
    TestTrue(TEXT("The skeletal mesh is visible again"), Player->GetMesh()->IsVisible());
    TestTrue(TEXT("and is Manny again"), Player->GetMesh()->GetSkeletalMeshAsset() == Manny);
    TestTrue(TEXT("The built-in animation logic is back"), Player->IsUsingBuiltInLocomotion());
    TestEqual(TEXT("Capsule radius restored"), Player->GetCapsuleComponent()->GetScaledCapsuleRadius(), DefaultRadius, 1.e-3f);
    TestEqual(TEXT("Capsule half height restored"), Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), DefaultHalfHeight, 1.e-3f);
    TestEqual(TEXT("Feet where they started"), static_cast<float>(Scene.FeetZ()), static_cast<float>(FeetBefore), 1.e-2f);
    TestEqual(TEXT("Manny hangs from the capsule's bottom again"), static_cast<float>(Player->GetMesh()->GetRelativeLocation().Z), -DefaultHalfHeight, 1.e-3f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerVisualSkeletalTest,
    "GrantMoney.Visual.PlayerVisualData.SkeletalMeshPlacementAnimationsAndTimings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerVisualSkeletalTest::RunTest(const FString& Parameters)
{
    PlayerVisualTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AGrantMoneyPlayerCharacter* Player = Scene.Player;
    UAnimationAsset* MannyIdle = LoadObject<UAnimationAsset>(nullptr, PlayerVisualTest::MannyIdlePath);
    UAnimationAsset* MannyJog = LoadObject<UAnimationAsset>(nullptr, PlayerVisualTest::MannyJogPath);
    USkeletalMesh* SkeletalCube = LoadObject<USkeletalMesh>(nullptr, PlayerVisualTest::SkeletalCubePath);
    USkeletalMesh* Manny = Player->GetMesh()->GetSkeletalMeshAsset();
    if (!TestNotNull(TEXT("Manny idle"), MannyIdle) || !TestNotNull(TEXT("Manny jog"), MannyJog) || !TestNotNull(TEXT("Engine skeletal cube"), SkeletalCube) || !TestNotNull(TEXT("Manny"), Manny))
    {
        return false;
    }

    // Before anything is applied: only idle and jog.
    FPlayerAnimationSlots Slots = Player->GetAnimationSlots();
    TestTrue(TEXT("Built in: jog"), Slots.bJog);
    TestFalse(TEXT("Built in: no fall, land, hurt or death"), Slots.bFall || Slots.bLand || Slots.bHurt || Slots.bDeath);

    // The same mesh with more states filled, a size and a placement. (The two Manny animations stand in
    // for the hurt and death animations the project does not have yet.)
    UGrantMoneyCharacterVisualData* Data = PlayerVisualTest::MakeData();
    Data->HurtAnimation = MannyJog;
    Data->DeathAnimation = MannyIdle;
    Data->FallAnimation = MannyIdle;
    Data->HurtSeconds = 0.4f;
    Data->LandSeconds = 0.35f;
    Data->DeathScreenDelaySeconds = 0.5f;
    Data->MeshOffset = FVector(0.0, 0.0, 4.0);
    Data->MeshRotation = FRotator(0.0, -90.0, 0.0);
    Data->MeshScale = FVector(1.1);
    Player->SetVisualData(Data);

    const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    TestTrue(TEXT("Still Manny: the asset named no mesh"), Player->GetMesh()->GetSkeletalMeshAsset() == Manny);
    TestFalse(TEXT("Not a static mesh"), Player->IsUsingStaticMeshVisual());
    TestTrue(TEXT("The built-in state logic runs the asset's animations"), Player->IsUsingBuiltInLocomotion());
    TestEqual(TEXT("Placed at the feet plus the offset"), static_cast<float>(Player->GetMesh()->GetRelativeLocation().Z), -HalfHeight + 4.0f, 1.e-3f);
    TestTrue(TEXT("Scaled by the asset"), Player->GetMesh()->GetRelativeScale3D().Equals(FVector(1.1), 1.e-4));

    Slots = Player->GetAnimationSlots();
    TestTrue(TEXT("Hurt, death and fall are filled from the asset"), Slots.bHurt && Slots.bDeath && Slots.bFall);
    TestTrue(TEXT("Idle and jog are kept: they fit this skeleton"), Slots.bJog && Player->GetAnimationForPose(EPlayerLocomotionPose::Idle) == MannyIdle);
    TestFalse(TEXT("Empty slots stay empty"), Slots.bLand || Slots.bJump || Slots.bDash);
    TestTrue(TEXT("The hurt slot holds what the asset gave"), Player->GetAnimationForPose(EPlayerLocomotionPose::Hurt) == MannyJog);
    TestEqual(TEXT("Death screen delay from the asset"), Player->DeathScreenDelaySeconds, 0.5f);

    // A hit shows the hurt pose for Hurt Seconds, then the player is back to idle.
    Scene.Tick(0.1f);
    TestTrue(TEXT("Standing: idle"), Player->GetCurrentPose() == EPlayerLocomotionPose::Idle);
    Player->GetHealth()->ApplyDamage(5.0f);
    Scene.Tick(0.1f);
    TestTrue(TEXT("Just hit: hurt"), Player->GetCurrentPose() == EPlayerLocomotionPose::Hurt);
    Scene.Tick(0.5f);
    TestTrue(TEXT("After Hurt Seconds: idle again"), Player->GetCurrentPose() == EPlayerLocomotionPose::Idle);

    // Fitting: Manny is scaled so that he stands 120 cm tall.
    UGrantMoneyCharacterVisualData* Small = PlayerVisualTest::MakeData();
    Small->FitHeight = 120.0f;
    Player->SetVisualData(Small);
    const float MannyHeight = static_cast<float>(Manny->GetBounds().GetBox().GetSize().Z);
    if (TestTrue(TEXT("Manny has a height to measure"), MannyHeight > 1.0f))
    {
        TestEqual(TEXT("Fit Height scales the mesh to that height"), static_cast<float>(Player->GetMesh()->GetRelativeScale3D().Z) * MannyHeight, 120.0f, 0.1f);
    }
    TestEqual(TEXT("A new asset starts from the built-in look: no death delay left over"), Player->DeathScreenDelaySeconds, 0.0f);
    TestFalse(TEXT("and no hurt animation left over"), Player->GetAnimationSlots().bHurt);

    // Another rig: Manny's idle and jog were made for Manny's skeleton and must not be pushed onto it.
    UGrantMoneyCharacterVisualData* OtherRig = PlayerVisualTest::MakeData();
    OtherRig->SkeletalMesh = SkeletalCube;
    Player->SetVisualData(OtherRig);
    TestTrue(TEXT("The mesh is the asset's"), Player->GetMesh()->GetSkeletalMeshAsset() == SkeletalCube);
    TestNull(TEXT("Manny's idle is dropped for another skeleton"), Player->GetAnimationForPose(EPlayerLocomotionPose::Idle));
    TestFalse(TEXT("and so is his jog"), Player->GetAnimationSlots().bJog);
    Scene.Tick(0.2f);
    TestTrue(TEXT("With no animations at all the logic still settles on idle"), Player->GetCurrentPose() == EPlayerLocomotionPose::Idle);

    // A skeletal mesh wins over a static mesh when an asset names both.
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, PlayerVisualTest::CubePath);
    OtherRig->StaticMesh = Cube;
    Player->SetVisualData(OtherRig);
    TestFalse(TEXT("Both named: the skeletal mesh is used"), Player->IsUsingStaticMeshVisual());

    Player->SetVisualData(nullptr);
    TestTrue(TEXT("Back to Manny"), Player->GetMesh()->GetSkeletalMeshAsset() == Manny);
    TestTrue(TEXT("with his idle"), Player->GetAnimationForPose(EPlayerLocomotionPose::Idle) == MannyIdle);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerDeathDelayTest,
    "GrantMoney.Visual.PlayerVisualData.DeathScreenDelayHoldsTheLossBackForTheDeathPose",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerDeathDelayTest::RunTest(const FString& Parameters)
{
    // No delay (the default): the run is lost in the same instant, as it always was.
    {
        PlayerVisualTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        ARunController* Run = Scene.World()->SpawnActor<ARunController>();
        Run->StartDelaySeconds = 0.0f;
        Run->SetPlayerHealthComponent(Scene.Player->GetHealth());
        Run->StartRun();

        TestEqual(TEXT("The default delay is 0"), Scene.Player->DeathScreenDelaySeconds, 0.0f);
        Scene.Player->GetHealth()->ApplyDamage(100000.0f);
        TestTrue(TEXT("No delay: Lost at once"), Run->GetState() == EGrantMoneyRunState::Lost);
        TestFalse(TEXT("and never 'dying'"), Scene.Player->IsDying());
    }

    // With a delay and a death animation.
    {
        PlayerVisualTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        ARunController* Run = Scene.World()->SpawnActor<ARunController>();
        Run->StartDelaySeconds = 0.0f;
        Run->SetPlayerHealthComponent(Scene.Player->GetHealth());
        Run->StartRun();

        UGrantMoneyCharacterVisualData* Data = PlayerVisualTest::MakeData();
        Data->DeathAnimation = LoadObject<UAnimationAsset>(nullptr, PlayerVisualTest::MannyIdlePath);
        Data->DeathScreenDelaySeconds = 0.6f;
        Scene.Player->SetVisualData(Data);

        Scene.Player->GetHealth()->ApplyDamage(100000.0f);
        TestTrue(TEXT("The player is dead"), Scene.Player->GetHealth()->IsDead());
        TestTrue(TEXT("and dying"), Scene.Player->IsDying());
        TestTrue(TEXT("The run is not lost yet"), Run->GetState() == EGrantMoneyRunState::Active);
        TestTrue(TEXT("A dying player cannot jump or dash"), Scene.Player->IsMovementAbilityBlocked());

        Scene.Tick(0.3f);
        TestTrue(TEXT("Half way: still not lost"), Run->GetState() == EGrantMoneyRunState::Active);
        TestTrue(TEXT("The death pose is showing"), Scene.Player->GetCurrentPose() == EPlayerLocomotionPose::Death);

        // The boss dying in this window must not turn a death into a win.
        TestFalse(TEXT("A dead player cannot win"), Run->RequestWin());

        Scene.Tick(0.5f);
        TestTrue(TEXT("After the delay: Lost"), Run->GetState() == EGrantMoneyRunState::Lost);
        TestFalse(TEXT("No longer dying"), Scene.Player->IsDying());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerVisualProjectAssetTest,
    "GrantMoney.Visual.PlayerVisualData.TheProjectsOwnLookIsComplete",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerVisualProjectAssetTest::RunTest(const FString& Parameters)
{
    // DA_PlayerVisual (SCRUM-X13): the main character with its own idle, run and slide.
    const UGrantMoneyCharacterVisualData* Data = LoadObject<UGrantMoneyCharacterVisualData>(nullptr, TEXT("/Game/Characters/Player/DA_PlayerVisual.DA_PlayerVisual"));
    if (!TestNotNull(TEXT("DA_PlayerVisual is there"), Data))
    {
        return false;
    }

    const USkeletalMesh* Model = Data->SkeletalMesh.LoadSynchronous();
    if (!TestNotNull(TEXT("with a rigged model"), Model))
    {
        return false;
    }

    PlayerVisualTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }
    Scene.Player->SetVisualData(Data);
    TestTrue(TEXT("On the player it has the stepped retro look"), Scene.Player->GetMesh()->GetAnimInstance() && Scene.Player->GetMesh()->GetAnimInstance()->IsA<USteppedAnimInstance>());

    for (const TSoftObjectPtr<UAnimationAsset>& Slot : { Data->IdleAnimation, Data->JogAnimation, Data->SlideAnimation, Data->JumpAnimation, Data->FallAnimation, Data->LandAnimation })
    {
        const UAnimationAsset* Animation = Slot.LoadSynchronous();
        if (TestNotNull(TEXT("Idle, run, slide, jump, fall and landing are filled"), Animation))
        {
            TestTrue(FString::Printf(TEXT("%s fits the model"), *Animation->GetName()), Animation->GetSkeleton() == Model->GetSkeleton());
        }
    }

    const UAnimationAsset* Land = Data->LandAnimation.LoadSynchronous();
    TestTrue(TEXT("The landing is shown to its end"), Land && FMath::Abs(Data->LandSeconds - Land->GetPlayLength()) < 0.05f);
    TestTrue(TEXT("A normal jump never becomes a long fall"), Data->FallMinSpeed > Scene.Player->GetCharacterMovement()->JumpZVelocity);

    // In the air: a push-off jump, then the long fall once it is fast enough, and the landing on touching down.
    AGrantMoneyPlayerCharacter* Player = Scene.Player;
    UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
    Player->SetActorTickEnabled(false);
    Movement->SetComponentTickEnabled(false);
    Movement->SetMovementMode(MOVE_Falling);
    Movement->Velocity = FVector(0.0, 0.0, -200.0);
    Player->Tick(0.05f);
    TestTrue(TEXT("Just off an edge: no change yet"), Player->GetCurrentPose() == EPlayerLocomotionPose::Idle);
    Player->Tick(0.1f);
    TestTrue(TEXT("Then the air pose"), Player->GetCurrentPose() == EPlayerLocomotionPose::Jump);
    Movement->Velocity = FVector(0.0, 0.0, -1200.0);
    Player->Tick(0.05f);
    TestTrue(TEXT("Fast: the long fall"), Player->GetCurrentPose() == EPlayerLocomotionPose::Fall);
    Player->Landed(FHitResult());
    Movement->SetMovementMode(MOVE_Walking);
    Movement->Velocity = FVector::ZeroVector;
    Player->Tick(0.05f);
    TestTrue(TEXT("Down: the landing"), Player->GetCurrentPose() == EPlayerLocomotionPose::Land);
    Player->Tick(0.6f);
    TestTrue(TEXT("and then he stands"), Player->GetCurrentPose() == EPlayerLocomotionPose::Idle);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
