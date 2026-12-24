#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "StaticCharacterMotion.h"
#include "GrantMoneyCharacterVisualData.generated.h"

class UAnimationAsset;
class UAnimInstance;
class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;

/**
 * Data-only description of how the player looks and animates. Swapping the
 * mesh or animations means editing an instance of this asset, not C++.
 * AGrantMoneyPlayerCharacter loads /Game/Characters/Player/DA_PlayerVisual
 * (if it exists) and applies it over its built-in Manny defaults.
 *
 * Everything a dedicated player model needs is here (SCRUM-X7), so importing one is an Editor task:
 *  - a rigged model: Skeletal Mesh, plus either single animations per state (Idle, Jog, Jump, Fall, Land,
 *    Dash, Hurt, Death) or an Animation Blueprint class;
 *  - an unrigged model: Static Mesh, which is bobbed, leaned and squashed in code (Static Motion);
 *  - for both: material overrides, placement, an optional target height, and the capsule size.
 * Every field left empty keeps what the character already has.
 */
UCLASS(BlueprintType)
class GRANTMONEY_API UGrantMoneyCharacterVisualData : public UDataAsset
{
	GENERATED_BODY()

public:
	// A rigged model. Soft references so the cooker can see them (unlike plain string paths).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	// An unrigged model, used only when Skeletal Mesh is empty. It cannot play animations; see Static Motion.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<UStaticMesh> StaticMesh;

	// Replaces the model's materials by slot number: entry 0 goes on material slot 0, and so on. An empty
	// entry keeps the model's own material for that slot.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<TSoftObjectPtr<UMaterialInterface>> MaterialOverrides;

	// Animation Blueprint class (e.g. ABP_Manny). Wins over everything else in this category and switches
	// the built-in state logic off. Rigged models only.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftClassPtr<UAnimInstance> AnimClass;

	// Used only when AnimClass is empty. Loops this one animation whatever the player does (a quick way
	// to look at a model). Also switches the built-in state logic off.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimationAsset> PreviewAnimation;

	// The built-in state logic plays one of these at a time, picked from what the player is doing
	// (FPlayerLocomotion::SelectPose). An empty slot falls back: no Fall = Jump, no Jump = Fall, neither =
	// Idle/Jog in the air; no Land, Dash, Hurt or Death = Idle/Jog; no Jog = Idle. The character's own
	// animation for a slot is kept only if it fits this asset's skeleton.

	// Standing still. Loops.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> IdleAnimation;

	// Moving on the ground. Loops.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> JogAnimation;

	// In the air while rising. Plays once and holds its last frame.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> JumpAnimation;

	// In the air while falling. Loops.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> FallAnimation;

	// Just after touching down, for Land Seconds. Plays once.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> LandAnimation;

	// While dashing. Plays once and holds its last frame.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> DashAnimation;

	// While sliding. Plays once and holds its last frame. Empty leans the idle pose back instead.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> SlideAnimation;

	// Just after being hit (and surviving), for Hurt Seconds. Plays once.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> HurtAnimation;

	// When health reaches zero. Plays once and holds. Only seen if Death Screen Delay Seconds gives it time.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States")
	TSoftObjectPtr<UAnimationAsset> DeathAnimation;

	// How long the Land animation (or, for a static mesh, the landing squash) lasts.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States", meta = (ClampMin = "0.0", ClampMax = "2.0", Units = "s"))
	float LandSeconds = 0.2f;

	// The Land animation is cut to this while the player is moving, so that running on does not drag a crouch
	// along. 0 = always Land Seconds.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States", meta = (ClampMin = "0.0", ClampMax = "2.0", Units = "s"))
	float MovingLandSeconds = 0.0f;

	// Landings slower than this show no Land animation. A 50 cm drop lands at about 500, a normal jump at 885.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States", meta = (ClampMin = "0.0", Units = "cm/s"))
	float LandMinFallSpeed = 0.0f;

	// The Fall animation starts once the player falls this fast; until then the Jump animation is held. Above
	// 885 it never shows in a normal jump on flat ground. 0 = as soon as the player goes down.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States", meta = (ClampMin = "0.0", Units = "cm/s"))
	float FallMinSpeed = 0.0f;

	// How long the Hurt animation is shown after a hit.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States", meta = (ClampMin = "0.0", ClampMax = "2.0", Units = "s"))
	float HurtSeconds = 0.3f;

	// Seconds between the player's death and the Game Over screen. The screen pauses the game, so at 0
	// (the default, and the behaviour before this existed) a death animation is never seen. Set it to
	// about the length of the Death animation.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|States", meta = (ClampMin = "0.0", ClampMax = "5.0", Units = "s"))
	float DeathScreenDelaySeconds = 0.0f;

	// Added on top of the "feet at capsule bottom" position.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector MeshOffset = FVector::ZeroVector;

	// The Mannequin faces +Y in mesh space; yaw -90 aligns it with the capsule's +X. A model that faces
	// +X needs 0; a model lying on its back needs a pitch or roll of 90.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FRotator MeshRotation = FRotator(0.0, -90.0, 0.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector MeshScale = FVector::OneVector;

	// If above 0, the model is scaled so that it stands this tall (measured from its bounds, after Mesh
	// Rotation), and Mesh Scale multiplies the result. Takes the guesswork out of a model exported at the
	// wrong size. 0 = use Mesh Scale alone.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0.0", Units = "cm"))
	float FitHeight = 0.0f;

	// Static meshes only: put the model's lowest point on the ground and centre it on the player,
	// wherever its own pivot is. Mesh Offset is added afterwards.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	bool bAlignStaticMeshToFeet = true;

	// Changes the player's collision capsule (the thing enemies touch and walls stop). Leave off unless
	// the model is clearly smaller or larger than the Mannequin (radius 34, half height 88).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capsule")
	bool bOverrideCapsule = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capsule", meta = (EditCondition = "bOverrideCapsule", ClampMin = "5.0", Units = "cm"))
	float CapsuleRadius = 34.0f;

	// Half the capsule's full height. Never less than the radius.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capsule", meta = (EditCondition = "bOverrideCapsule", ClampMin = "5.0", Units = "cm"))
	float CapsuleHalfHeight = 88.0f;

	// How a static mesh is brought to life in code. Ignored for a skeletal mesh.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Static Motion")
	FStaticCharacterMotionSettings StaticMotion;
};
