// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnemyPickupDrop.h"
#include "EnemySpawnPlacement.h"
#include "GameFramework/Character.h"
#include "EnemyBase.generated.h"

class AXpOrbPickup;
class UContactDamageComponent;
class UEnemyEmergenceComponent;
class UHealthComponent;
class USoundBase;
class UStatsComponent;

/**
 * Reusable base for simple enemies that walk straight at the player.
 * It finds a target, moves toward it, and damages it on contact through a
 * UContactDamageComponent (damage = the ContactDamage stat). There is no navigation mesh,
 * and no AI controller is needed.
 *
 * Pursuit is handled by the standard ACharacter/UCharacterMovementComponent: AddMovementInput toward the
 * target each tick. When a wall or prop blocks the straight line, the enemy walks around it if that is
 * quicker than climbing it (FEnemyRouting, MaxDetourDistance); this is only worked out at the moment it is
 * blocked. Otherwise, and whenever another enemy is in the way, it slides up the face at a steady
 * ClimbSpeed (the movement component's Flying mode, so no gravity while climbing), then carries on over
 * the top toward the target. Anything tagged NoClimbTag, such as the map boundary wall, is never climbed,
 * so climbing cannot take an enemy out of the playable area; against those the movement component's own
 * sliding applies instead. MaxStepHeight and MaxWalkableFloorAngle still configure ordinary walking.
 *
 * Enemies have health (max health = the MaxHealth stat) and take damage from
 * UGameplayStatics::ApplyDamage. On death the enemy stops, reports itself to
 * UCombatEventsSubsystem::OnEnemyKilled, drops its pickups, then is destroyed after DeathCleanupDelay.
 * Override HandleDeath for per-type death effects.
 * Derive from this class and change the properties; override FindTarget or
 * GetMoveDirection to change who is chased or how.
 *
 * A spawner can have the enemy rise out of the ground first (BeginEmergence). While emerging the enemy
 * stands still, does no contact damage and is skipped by automatic weapon targeting (CanBeTargeted).
 */
UCLASS()
class GRANTMONEY_API AEnemyBase : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyBase();

	virtual void Tick(float DeltaTime) override;

	// Walk speed in cm/s. Applied every frame, so it can be tuned while playing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement", meta = (ClampMin = "0.0", Units = "cm/s"))
	float MoveSpeed = 200.0f;

	// The enemy stops walking when the distance on the ground plane between its centre
	// and the target's centre is at or below this. Both capsule radii count toward it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement", meta = (ClampMin = "0.0", Units = "cm"))
	float StopDistance = 100.0f;

	// Within this distance beyond StopDistance the enemy eases off, reaching zero speed at StopDistance.
	// Prevents stop-and-go stutter when the target moves away slowly. 0 turns this off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement", meta = (ClampMin = "0.0", Units = "cm"))
	float SlowdownDistance = 50.0f;

	// Speed (cm/s) at which the enemy slides up a wall, prop or other enemy blocking its straight path to
	// the target, before carrying on over the top (SCRUM-29). Any height is climbed, at this steady rate,
	// except surfaces tagged NoClimbTag. 0 turns climbing off. Applied every frame, so it can be tuned
	// while playing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Traversal", meta = (ClampMin = "0.0", Units = "cm/s"))
	float ClimbSpeed = 80.0f;

	// Furthest to the side (cm) the enemy goes to get around a wall or prop instead of climbing it. It only
	// goes around when the extra walking takes less time than the climb. 0 = always climb.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Traversal", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxDetourDistance = 600.0f;

	// Tallest bump the enemy simply walks over (an instant step, like stairs for a player), applied to
	// GetCharacterMovement()->MaxStepHeight. Kept small so real obstacles are climbed at ClimbSpeed
	// instead; this only smooths over seams and tiny lips. Must stay well under the boundary wall's height.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Traversal", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxStepHeight = 10.0f;

	// Steepest surface this enemy can stand and walk on without sliding back down — applied to
	// GetCharacterMovement()->WalkableFloorAngle (SCRUM-29). Raised a little above the engine's own
	// default so an enemy stays put when slightly off-centre on the rounded top of a capsule it has just
	// stepped onto, instead of sliding straight back off, while staying far short of a near-vertical wall.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Traversal", meta = (ClampMin = "0.0", ClampMax = "89.0", Units = "deg"))
	float MaxWalkableFloorAngle = 58.0f;

	// Actor or component tag that enemies never climb. The map boundary wall carries it, so climbing can
	// never take an enemy out of the playable area. Add it to any actor (Actor > Tags) or component
	// (Component Tags) in the Editor to make that obstacle unclimbable too.
	static const FName NoClimbTag;

	// True while the enemy is sliding up an obstacle.
	UFUNCTION(BlueprintPure, Category = "Enemy|Traversal")
	bool IsClimbing() const { return bIsClimbing; }

	// True while the enemy is walking to the corner of an obstacle it is going around.
	UFUNCTION(BlueprintPure, Category = "Enemy|Traversal")
	bool IsGoingAround() const { return bHasRoute; }

	// Most enemies that may work out a way around in one frame. The rest wait a frame, so a whole crowd
	// reaching a wall together never causes a hitch.
	static constexpr int32 MaxRoutePlansPerFrame = 8;

	// The climbing rule on its own: true if a blocking surface with this normal, hit while moving along
	// MoveDirection (flat), is a wall to climb rather than ground to walk on. It must be too steep to walk
	// on (normal Z below WalkableFloorZ), not an overhang, and face the movement roughly head-on, so
	// glancing contacts along a wall or another enemy's side are slid past instead.
	static bool IsClimbableSurface(const FVector& SurfaceNormal, const FVector& MoveDirection, float WalkableFloorZ);

	// The current target, or null if none has been found yet.
	AActor* GetTarget() const { return Target; }

	// Chases this actor instead of the first player's pawn (a decoy, a test stand-in). Null goes back to
	// the player. Takes effect straight away.
	void SetTargetOverride(AActor* InTarget);

	// Uses this arena instead of the level's TileMapRenderer for everything that must stay on the map or
	// needs the ground height (the boss lunge, the Brute's leap, the Spitter's aim, the Flyer's hover).
	// For tests and custom setups.
	void SetArenaOverride(const FSpawnArena& InArena);

	// True if Actor is something an enemy attack may hurt: it has a living UHealthComponent and is not an
	// enemy itself. Every enemy projectile and area attack uses this one rule, so enemies never hurt each
	// other.
	static bool CanEnemyAttackHurt(const AActor* Actor);

	// Makes this enemy tougher or weaker for the level it is on (SCRUM-X5): its max health and its touch
	// damage are multiplied (as stat modifiers, so nothing is overwritten) and it is healed to the new
	// maximum; DamageMultiplier is also remembered for attacks that do not use the ContactDamage stat
	// (see GetAttackDamageScale). The one place level difficulty reaches an enemy: the spawner and the
	// boss encounter call it right after spawning. Only the first call does anything.
	void ApplyDifficultyScaling(float HealthMultiplier, float DamageMultiplier);

	// What an attack with its own damage number (an arrow, a spit, a slam) multiplies it by. 1 until
	// ApplyDifficultyScaling says otherwise.
	float GetAttackDamageScale() const { return AttackDamageScale; }

	bool HasDifficultyScaling() const { return bDifficultyScalingApplied; }

	// True once the run has ended (won, lost or the level cleared). Enemy projectiles and telegraphs remove themselves then.
	static bool IsRunOver(const UWorld* World);

	// Where the enemy died (world transform), captured at the start of death handling, before it
	// stops and is removed. A drop system reads it from UCombatEventsSubsystem::OnEnemyKilled to
	// spawn items at this spot. Identity until the enemy dies.
	const FTransform& GetDeathTransform() const { return DeathTransform; }

	// Starts the emergence presentation (see UEnemyEmergenceComponent) on GetEmergenceVisual().
	// Until it finishes the enemy does not chase, does not hurt anyone, and cannot be targeted by weapons.
	// A spawner calls this right after spawning; enemies that are never told to emerge behave as before.
	// Does nothing if the enemy is dead or already emerging.
	void BeginEmergence();

	// Left far behind the player: shrinks into the ground, then waits there unseen (IsSunk) until RiseAt puts
	// it somewhere else. All that time it counts as emerging, so it neither chases, hurts nor can be hit.
	// Its health and everything else about it stay as they are. It can rise again SecondsAway from now.
	void BeginSinking(float SecondsAway = 0.0f);

	// False while it should not be interrupted: dead, emerging, or in the middle of a special move.
	virtual bool CanSink() const;

	// Shrunk away and waiting to be moved.
	bool IsSunk() const;

	// Sunk, and its time underground is over.
	bool IsReadyToRise() const;

	// Seconds it has been climbing, short breaks included. 0 when it is not.
	float GetClimbSeconds() const;

	// Moves a sunk enemy to this capsule centre and has it rise out of the ground there.
	void RiseAt(const FVector& CapsuleCentre, const FRotator& Facing);

	// True from BeginEmergence until the animation finishes (or the enemy dies), and from BeginSinking until
	// the enemy has risen again.
	UFUNCTION(BlueprintPure, Category = "Enemy|Emergence")
	bool IsEmerging() const { return bIsEmerging; }

	// True if automatic weapons may choose this enemy: it is alive, not being removed and not emerging.
	UFUNCTION(BlueprintPure, Category = "Enemy|Combat")
	virtual bool CanBeTargeted() const;

	// The health a hit on this enemy lowers: its own, unless it is part of something bigger (a piece of the
	// split boss). Damage numbers read it to tell whether a hit counted.
	virtual UHealthComponent* GetHitHealth() const { return Health; }

	// How much of a player attack's knockback this enemy takes (SCRUM-X4): 1 = all of it, 0.5 = half the
	// launch speed, 0 = cannot be shoved at all (the boss).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float KnockbackScale = 1.0f;

	// Shoves this enemy with LaunchVelocity x KnockbackScale (cm/s, replaces its current velocity), the
	// one way player attacks should push enemies around. Returns false, and does nothing, if the enemy is
	// dead, still emerging, immune (KnockbackScale 0) or the scaled velocity is zero. An enemy knocked
	// off a wall it was climbing simply starts the climb again when it gets back to it. Subclasses can
	// refuse while they are busy (a Brute mid-leap).
	UFUNCTION(BlueprintCallable, Category = "Enemy|Combat")
	virtual bool ApplyKnockback(FVector LaunchVelocity);

	UEnemyEmergenceComponent* GetEmergence() const { return Emergence; }

	// Seconds a dead enemy stays in the level (stopped, no collision) before it is destroyed,
	// e.g. for a death animation. 0 destroys it straight away.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat", meta = (ClampMin = "0.0", Units = "s"))
	float DeathCleanupDelay = 0.0f;

	// When true, one XpOrbClass orb is dropped at the death location, every time. Off by default;
	// enemy types turn it on in their constructor (slimes do).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Drops")
	bool bDropsXpOrb = false;

	// The guaranteed orb. Its XpValue says how much XP it gives. Defaults to AXpOrbPickup.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Drops")
	TSubclassOf<AXpOrbPickup> XpOrbClass;

	// XP the guaranteed orb gives. 0 keeps the orb class's own XpValue (5 on AXpOrbPickup).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Drops", meta = (ClampMin = "0.0"))
	float XpOrbValue = 0.0f;

	// When true, drops always appear on the ground under the enemy, on flat levels too. For enemies that
	// die in the air (the Flyer), so a pickup never hangs out of reach.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Drops")
	bool bDropPickupsOnGround = false;

	// Extra pickups with their own drop chances (for example a rare power-up). Each entry is rolled
	// on its own and never affects the guaranteed XP orb above.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Drops")
	TArray<FEnemyPickupDrop> BonusPickupDrops;

	// Played where the enemy stands each time it is hurt but not killed. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Audio")
	TSoftObjectPtr<USoundBase> HitSound;

	// Played where the enemy dies. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Audio")
	TSoftObjectPtr<USoundBase> DeathSound;
	UStatsComponent* GetStats() const { return Stats; }
	UHealthComponent* GetHealth() const { return Health; }
	UContactDamageComponent* GetContactDamage() const { return ContactDamage; }

protected:
	virtual void BeginPlay() override;

	// Runs once when health reaches zero. Stops the enemy, drops its pickups, reports the kill, and schedules destruction.
	// Override to add per-type death effects; call Super to keep the cleanup and the kill event.
	virtual void HandleDeath(AActor* Killer);

	// Spawns the guaranteed XP orb (if bDropsXpOrb) and each bonus drop that passes its chance roll,
	// all at the death location. Called once from HandleDeath, which health runs only once per enemy.
	virtual void SpawnPickupDrops();

	// Current health. Max health is the MaxHealth stat.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UHealthComponent> Health;

	// Enemy stats: MaxHealth, ContactDamage (how hard a touch hurts) and AttackInterval (seconds
	// between hits, default 1). Override per enemy type; buffs and difficulty scaling add modifiers.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UStatsComponent> Stats;

	// Damages the target while touching it, using the stats above. Reach is set on the component.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UContactDamageComponent> ContactDamage;

	// Returns the actor to chase, or null if there is none. Defaults to the first player's pawn (or the
	// actor given to SetTargetOverride).
	virtual AActor* FindTarget() const;

	// The target's velocity on the ground plane (cm/s), for attacks that aim ahead of it. Zero with no target.
	virtual FVector GetTargetVelocity() const;

	// False while this enemy's touch should not hurt (the Brute in mid-leap, a Flyer still overhead).
	// Checked every tick before contact damage is tried.
	virtual bool CanDealContactDamage() const { return true; }

	// Finds the playable area (the override, else the level's built map) and remembers it. False, with one
	// logged warning, while there is no built map.
	bool ResolveArena();

	// The arena found by ResolveArena. Only valid after it returned true.
	const FSpawnArena& GetArena() const { return Arena; }

	// World height of the ground under a location: from the arena (hills included) when there is one,
	// else a downward trace against the level, else FallbackZ.
	double FindGroundZ(const FVector& Location, double FallbackZ);

	// Where a leap at the current target comes down (a ground point): StandOff plus both bodies' radii short of
	// the target, at most MaxRange away, and pulled back until the whole body fits on the map. False if there is
	// no target or it is not between MinRange and MaxRange away. Shared by the Brute's leap and the boss's slam.
	bool PlanLeapLanding(float MinRange, float MaxRange, float StandOff, FVector& OutLandingGroundPoint);

	// The distance between this enemy's centre and the target's at which StandOff is left between their bodies.
	float GetBodyGap(float StandOff) const;

	// Where a slam's landing spot (a ground point) has moved to after DeltaSeconds of following the target at
	// SpeedFraction of the target's normal running speed: the speed it starts a level with, whatever upgrades it
	// has since. Stops StopShort away from the target and keeps a body of Radius on the map.
	FVector ChaseLanding(const FVector& GroundPoint, float SpeedFraction, float StopShort, float Radius, float DeltaSeconds);

	// The end of a leap's arc for a landing spot that moves. Its height follows quickly rather than at once, so
	// the leaper does not jump in the air as the spot crosses the edge of a cliff.
	static FVector FollowLanding(const FVector& ArcEnd, const FVector& GroundPoint, float HalfHeight, float DeltaSeconds);

	// The component that rises out of the ground during emergence, or null for no visual (emergence then
	// takes no time). Enemy types return their mesh here; a replacement mesh only needs to be returned from here.
	virtual USceneComponent* GetEmergenceVisual() const { return nullptr; }

	// Called just before the visual starts to shrink: put it in its normal pose if something else animates it.
	virtual void PrepareToSink() {}

	// Timing and starting shape of the emergence. Edit Duration and FlattenedScale on it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Emergence")
	TObjectPtr<UEnemyEmergenceComponent> Emergence;

	// Sets Target from FindTarget. Returns true if a valid target is held afterwards.
	bool AcquireTarget();

	// Flat (no vertical part) offset from this enemy to the target, or zero if there is no target.
	FVector GetFlatOffsetToTarget() const;

	// Flat (no vertical part) unit direction toward the target, or zero when already within StopDistance.
	virtual FVector GetMoveDirection() const;

	// Speed (cm/s) applied this frame: MoveSpeed, eased down within SlowdownDistance of StopDistance.
	// Override for special movement (the boss lunge returns its charge speed).
	virtual float GetDesiredMoveSpeed() const;

	void MoveTowardTarget();

	// Sweeps the capsule a short way along Direction. True, with OutHit filled, when something climbable
	// blocks it: a surface that passes IsClimbableSurface, is not the target and is not tagged NoClimbTag.
	bool FindClimbableObstacle(const FVector& Direction, FHitResult& OutHit) const;

	// Where this enemy's pickups appear: where it died, moved onto the ground under it on a level with
	// terrain (SCRUM-X2).
	FVector GetPickupDropLocation() const;

	// False while this enemy must stay off walls, whatever is in front of it. Climbing turns gravity
	// off, so a fast special move (the boss's dash) that hit an obstacle would be carried up its face and
	// thrown into the air. An enemy already on a wall lets go as soon as this turns false.
	virtual bool CanClimbNow() const { return true; }

	// Starts or stops climbing. bBlocked: a climbable obstacle is directly ahead and is to be climbed.
	void UpdateClimbing(const FVector& Direction, bool bBlocked);

	// Stops climbing. With a Direction, the enemy leaves the wall moving that way, so it carries on over
	// the top instead of dropping back down in front of the obstacle.
	void StopClimbing(const FVector& Direction);

private:
	// The direction to walk this tick: toward the corner while going around something, else Direction.
	FVector FollowRoute(const FVector& Direction);

	// Called when Obstacle blocks the way. True if it is to be climbed. False if the enemy goes around it
	// (InOutDirection then points at the corner) or has to wait a frame for its turn to plan.
	bool ShouldClimbObstacle(const FHitResult& Obstacle, FVector& InOutDirection);

	// Bound to Health->OnDeath; forwards to HandleDeath.
	UFUNCTION()
	void HandleHealthDepleted(UHealthComponent* DepletedHealth, AActor* DamageCauser);

	// Bound to Health->OnHealthChanged. Plays HitSound when health went down and the enemy is still alive.
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* ChangedHealth, float NewHealth, float Delta);

	// Bound to Emergence->OnFinished. Turns pursuit and contact damage on.
	UFUNCTION()
	void HandleEmergenceFinished(UEnemyEmergenceComponent* FinishedEmergence);

	bool bIsEmerging = false;

	// From BeginSinking until RiseAt. bIsEmerging is on as well.
	bool bIsSinking = false;

	// World time from which it may rise again.
	double RiseTime = 0.0;

	// World times of the start of this climb and of the last moment on the wall.
	double ClimbStartTime = 0.0;
	double LastClimbTime = -100.0;

	bool bIsClimbing = false;

	// Going around an obstacle: the corner to reach, the way walked to it, and the direction it wanted to go
	// when this was planned. Dropped at RouteEndTime (world seconds) if the corner was never reached.
	bool bHasRoute = false;
	FVector RouteCorner = FVector::ZeroVector;
	FVector RouteLeg = FVector::ZeroVector;
	FVector RouteWantedDirection = FVector::ZeroVector;
	double RouteEndTime = 0.0;

	// Until then (world seconds) it climbs what is in front of it without planning again.
	double ClimbUntilTime = 0.0;

	// Detours taken shortly after one another, and when the last began: in a dead end it climbs out.
	int32 DetoursInARow = 0;
	double LastDetourTime = 0.0;

	// Set by ApplyDifficultyScaling.
	float AttackDamageScale = 1.0f;
	bool bDifficultyScalingApplied = false;

	// bOrientRotationToMovement from before the climb. It is off while climbing, since Flying mode would
	// otherwise pitch the enemy to face straight up the wall.
	bool bOrientedToMovementBeforeClimb = true;

	// Not saved or shown as an editable value; found again every run.
	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Enemy|Debug")
	TObjectPtr<AActor> Target;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> TargetOverride;

	// Stops the "no target" warning from repeating every frame.
	bool bLoggedMissingTarget = false;

	FSpawnArena Arena;
	bool bArenaOverridden = false;
	bool bArenaResolved = false;
	bool bLoggedNoArena = false;

	// Set once, when the enemy dies.
	FTransform DeathTransform;
};
