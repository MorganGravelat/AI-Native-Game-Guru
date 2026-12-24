// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BossLunge.h"
#include "BossSkyFall.h"
#include "BossSplit.h"
#include "EnemyAttackMath.h"
#include "EnemySpawnPlacement.h"
#include "SlimeEnemy.h"
#include "BossSlimeEnemy.generated.h"

class ABossMiniSlime;
class ABossSlimeFragment;
class AGroundTelegraphAttack;
class ASkyLightingActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/**
 * The prototype boss: a large, differently coloured slime with one extra behaviour, a telegraphed lunge.
 * Health, contact damage (and its hit cadence), targeting, death, drops, emergence and walking all come from
 * AEnemyBase / ASlimeEnemy; this class only supplies boss defaults and the lunge. Make a Blueprint child to
 * retune any of it, or point ABossEncounter::BossClass at a different class.
 *
 * Lunge (see FBossLungeState for the phases): while the target is within Lunge.TriggerRange the boss stops,
 * tints toward TelegraphColor, swells and draws a red line along the path for Lunge.WindupSeconds, then
 * charges that line at Lunge.Speed for up to Lunge.DurationSeconds. That is one dash of a combo of
 * LungeComboCount: after each dash it stops, re-aims at where the target is now, telegraphs again for
 * LungeComboWindupSeconds and dashes again. After the last dash it chases normally until
 * Lunge.CooldownSeconds have passed. Each dash's direction is fixed when its windup starts, so the player can
 * still step aside; LungeLeadStrength blends that direction between aiming straight at the target (0) and
 * leading it based on its current velocity (1, the full FBossLungeMath::ComputeInterceptDirection solve for
 * where it will be once the dash actually launches) — the default (0.6) leads enough to punish running in a
 * straight line without being unavoidable. A stationary or outrunning target just gets the straight-line aim.
 * Every dash is cut short so that its footprint never leaves the playable map cells (FBossLungeMath::ComputeSafeDistance), a combo ends early
 * if there is no room for the next dash, and if no map is available the boss does not lunge. Contact damage
 * during a lunge is the normal contact damage, so hits still obey AttackInterval.
 *
 * Slam (the Brute's leap, see FBruteLeapState): between lunge combos, every SlamCooldownSeconds, the boss
 * crouches while a red circle fills at its landing spot and follows the player at SlamChaseSpeed, leaps into it, hurts the player and throws the player
 * and every enemy in the circle outward (enemies are never hurt). On landing it splits into FragmentCount small copies (ABossSlimeFragment) that fly
 * wide apart, then race back to the landing spot, hurting the player on touch (FBossSplitState). Once they are
 * all back the boss grows out of them. While split the boss itself stays at the landing spot, hidden and
 * untouchable, and keeps the one health bar: hits on the pieces lower it.
 *
 * Sky fall (FBossSkyFallState): once, at half health, the boss flies up, grows until it fills the sky and falls
 * face first on the player, its circle following them at SkyChaseSpeed until the blackout, whistling, while the level darkens and the screen goes black. With the impact the
 * picture comes back on mini slimes (ABossMiniSlime) raining down all over the map. The boss itself is gone for
 * good: the second half of the fight is the swarm. This actor stays, hidden and untouchable, to keep the health bar,
 * which shows how much of the swarm is left: each mini slime is an equal slice of it, and a half boss is worth the
 * three it was made of. When the last of them dies, so does the boss.
 *
 * The mini slimes and the half-size boss they can merge into are this class too, with other numbers (bSummoned).
 */
UCLASS()
class GRANTMONEY_API ABossSlimeEnemy : public ASlimeEnemy
{
	GENERATED_BODY()

public:
	ABossSlimeEnemy();

	virtual void Tick(float DeltaTime) override;

	// Not while it is split: the pieces are the targets then.
	virtual bool CanBeTargeted() const override;

	// How big this one is compared with the main boss. Copies made with SpawnCopy are resized by it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss")
	float BodySize = 1.0f;

	// True for the small copies: no sky fall, and the GrantMoney.BossHealth override does not apply.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss")
	bool bSummoned = false;

	// Further than this from the player (along the ground), the boss sinks into the ground and comes up again
	// close by, between Catch Up Min and Max Distance, instead of slowly walking back (SCRUM-X13). Never in the
	// middle of an attack. The halves and the swarm slimes of phase 2 do the same. 0 = it always walks.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Catch Up", meta = (ClampMin = "0.0", Units = "cm"))
	float CatchUpDistance = 2200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Catch Up", meta = (ClampMin = "0.0", Units = "cm"))
	float CatchUpMinDistance = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Catch Up", meta = (ClampMin = "0.0", Units = "cm"))
	float CatchUpMaxDistance = 1100.0f;

	// How long the sinking, and then the rising, each take. Quicker than its arrival, so the chase barely stops.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Catch Up", meta = (ClampMin = "0.05", Units = "s"))
	float CatchUpSinkSeconds = 0.5f;

	// Times it has caught up this way.
	int32 GetCatchUps() const { return CatchUps; }

	// Once, when its health falls to this fraction, the boss flies up, grows giant and falls on the player. 0 = never.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SkyFallHealthFraction = 0.5f;

	// How many times its own size it becomes. The boss is 1.8 m wide, so 25 is 45 m.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "1.0"))
	float GiantScale = 25.0f;

	// How high it flies.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "cm"))
	float SkyHeight = 12000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "s"))
	float SkyRiseSeconds = 1.8f;

	// How long the fall takes. Replaced by the length of the whistle sound when there is one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "s"))
	float SkyFallSeconds = 3.5f;

	// How long the giant takes to tilt over, from upright to face down on the player, while it starts to fall. Never more
	// than half of the fall. 0 = at once.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "s"))
	float SkyTiltSeconds = 1.3f;

	// How long the screen stays black before the impact, and how long the picture takes to come back.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "s"))
	float SkyBlackoutSeconds = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "s"))
	float SkyFadeInSeconds = 2.5f;

	// How fast the circle follows the player during the fall, as a part of their normal running speed (see
	// SlamChaseSpeed). It stops when the screen goes black. 0 = it stays where it appeared.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float SkyChaseSpeed = 0.6f;

	// The impact: a circle marked on the ground from the start of the fall. Run out of it, or dash as it lands.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "1.0", Units = "cm"))
	float SkyImpactRadius = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0"))
	float SkyImpactDamage = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SkyImpactKnockbackSpeed = 1400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Sky Fall", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SkyImpactKnockbackUpSpeed = 600.0f;

	// After the sky fall the boss itself is gone and its remaining health bar is this many mini slimes, raining down all
	// over the map. Each is an equal slice of it: kill them all and the boss is dead. With no class or a count of 0
	// there is no swarm and the boss comes back instead.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm")
	TSubclassOf<ABossMiniSlime> MiniClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0", ClampMax = "200"))
	int32 MiniCount = 80;

	// They land at random within this distance of the player (a TileGen map is 6400 across), at least MiniSpacing apart
	// and MiniKeepClear away from the player.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0.0", Units = "cm"))
	float MiniRainRadius = 5000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0.0", Units = "cm"))
	float MiniSpacing = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0.0", Units = "cm"))
	float MiniKeepClear = 500.0f;

	// How high they start and how long they take to come down. Higher and longer = easier to see coming.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0.0", Units = "cm"))
	float MiniRainHeight = 4500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0.0", Units = "s"))
	float MiniRainFallSeconds = 5.0f;

	// The first ones do not all start at once, but spread over this time.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0.0", Units = "s"))
	float MiniRainSpreadSeconds = 4.0f;

	// With so many together, merging needs limits: this many half bosses at once, and this long between two merges.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0"))
	int32 MaxHalfBosses = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Swarm", meta = (ClampMin = "0.0", Units = "s"))
	float SwarmMergeGapSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam")
	bool bCanSlam = true;

	// The target must be between these distances for a slam. The boss never leaps further than the maximum.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "cm"))
	float SlamMinRange = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "cm"))
	float SlamMaxRange = 1400.0f;

	// Seconds crouched, with the landing circle showing, before take-off. Together with the flight it has to be long
	// enough to outrun a circle of SlamRadius that follows at SlamChaseSpeed (tested).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "s"))
	float SlamWindupSeconds = 1.3f;

	// Ground speed of the leap; the flight time is the distance divided by this, between the two limits below.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "1.0", Units = "cm/s"))
	float SlamLeapSpeed = 1000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.05", Units = "s"))
	float SlamMinAirSeconds = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.05", Units = "s"))
	float SlamMaxAirSeconds = 1.4f;

	// How high above the straight line the leap peaks.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "cm"))
	float SlamApexHeight = 600.0f;

	// Seconds standing still once the slam is over and the boss is whole again.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "s"))
	float SlamRecoverSeconds = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "s"))
	float SlamCooldownSeconds = 12.0f;

	// Seconds of fighting before the first slam.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "s"))
	float FirstSlamDelaySeconds = 6.0f;

	// Radius of the slam circle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "1.0", Units = "cm"))
	float SlamRadius = 500.0f;

	// How fast the circle follows the player until the boss lands, as a part of the player's normal running speed
	// (the one they start a level with; upgrades do not count). 0 = it stays where it appeared.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float SlamChaseSpeed = 0.6f;

	// Damage the slam does to the player (times the level's enemy damage). Enemies in the circle are only thrown,
	// never hurt. A dash that grants immunity avoids it. 0 = knockback only, as for the Brute.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0"))
	float SlamDamage = 25.0f;

	// How hard the player and the enemies in the circle are thrown outward, and upward. Heavy enemies go less far.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SlamKnockbackSpeed = 1400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SlamKnockbackUpSpeed = 650.0f;

	// The landing circle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Slam")
	TSubclassOf<AGroundTelegraphAttack> TelegraphClass;

	// Pieces the boss splits into when it lands. 0 = a plain slam without the split.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0", ClampMax = "12"))
	int32 FragmentCount = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split")
	TSubclassOf<ABossSlimeFragment> FragmentClass;

	// Size of a piece compared with the boss.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float FragmentScale = 0.5f;

	// How far from the slam the pieces land. Less where the map ends sooner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.0", Units = "cm"))
	float ScatterDistance = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.0", Units = "cm"))
	float ScatterApexHeight = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.0", Units = "s"))
	float ScatterSeconds = 0.7f;

	// Seconds the pieces sit still before they run back: the player's warning.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.0", Units = "s"))
	float FragmentPauseSeconds = 0.35f;

	// Damage of one touch by a piece running back (each piece at most once a second).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.0"))
	float FragmentDamage = 10.0f;

	// The boss re-forms after this long even if a piece has not made it back.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.1", Units = "s"))
	float MaxCrawlSeconds = 6.0f;

	// Seconds the boss takes to grow out of the gathered pieces.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Split", meta = (ClampMin = "0.0", Units = "s"))
	float ReformSeconds = 0.9f;

	// Timing, speed and trigger range of the lunge. Editable in the Details panel on a placed or Blueprint boss.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "s"))
	float LungeWindupSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "cm/s"))
	float LungeSpeed = 1400.0f;

	// Longest charge. It is shortened when the playable area ends sooner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "s"))
	float LungeDurationSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "s"))
	float LungeCooldownSeconds = 4.0f;

	// Dashes per combo (1 = a single lunge). After each dash the boss re-aims at where you are and dashes again.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "1"))
	int32 LungeComboCount = 6;

	// Telegraph time before every dash after the first one of a combo.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "s"))
	float LungeComboWindupSeconds = 0.25f;

	// The windup starts when the target is this close (ground plane, centre to centre).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "cm"))
	float LungeTriggerRange = 700.0f;

	// A lunge that could only go this far (because of a map edge) is not started at all.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "cm"))
	float MinLungeDistance = 150.0f;

	// Extra radius added to the capsule when checking that a lunge stays on playable cells.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "cm"))
	float LungeBoundsPadding = 10.0f;

	// Blends each dash's direction between aiming at the target's exact position (0) and the full computed
	// lead (1, see the class comment). 0.6 leads enough to punish running away in a straight line while
	// still giving a window to juke during the telegraph. Edit this directly to retune the feel.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LungeLeadStrength = 0.6f;

	// The same blend for the first dash of each combo only. 0 (the default) aims that dash straight at where the
	// target is when its windup starts: the first windup is the longest, so a lead computed that far ahead is
	// mostly a guess. The re-aimed dashes after it use LungeLeadStrength.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FirstDashLeadStrength = 0.0f;

	// How much heavier the boss is while it dashes: its gravity is multiplied by this for the length of
	// each dash, so if the dash leaves the ground it drops straight back. 1 = no change.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "1.0", ClampMax = "20.0"))
	float LungeGravityScale = 6.0f;

	// While a dash is in the air the boss is driven down at this speed or faster, and it never rises. Stops
	// a dash that runs off a ledge or hits an obstacle from sailing through the air. 0 = gravity only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Lunge", meta = (ClampMin = "0.0", Units = "cm/s"))
	float LungeFallSpeed = 1500.0f;

	// Body colour, and the colour it fades to during the windup. Applied to ColorParameterName of
	// BodyMaterialBase; values above 1 glow brighter.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Visual")
	FLinearColor BodyColor = FLinearColor(0.7f, 0.1f, 1.6f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Visual")
	FLinearColor TelegraphColor = FLinearColor(3.0f, 0.1f, 0.1f);

	// The material the body is tinted through (a dynamic copy is made per boss). Defaults to the engine's
	// emissive material, the same one the pickups use. Replace it, and ColorParameterName, to use another.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Visual")
	TObjectPtr<UMaterialInterface> BodyMaterialBase;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Visual")
	FName ColorParameterName = TEXT("EmissiveColor");

	// How much flatter (and wider) the body gets by the end of a lunge windup, as a fraction of its height.
	// The body then springs taller and thinner for the charge. Needs bSquishWhileMoving on. Walking is
	// the normal slime squish (SquishAmount and SquishFrequency).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Visual", meta = (ClampMin = "0.0", ClampMax = "0.6"))
	float WindupSquash = 0.3f;

	// How much taller (and thinner) the body is while it charges, as a fraction of its height.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Visual", meta = (ClampMin = "0.0", ClampMax = "0.6"))
	float LungeStretch = 0.25f;

	// Played where the boss stands at the start of every dash windup (each dash of a combo). Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio")
	TSoftObjectPtr<USoundBase> LungeWindupSound;

	// Played at the landing spot when it slams down. Empty for silence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio")
	TSoftObjectPtr<USoundBase> SlamSound;

	// Played while the giant boss falls; the fall lasts as long as this sound.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio")
	TSoftObjectPtr<USoundBase> SkyFallWhistleSound;

	// Played as it hits the ground and the picture comes back.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio")
	TSoftObjectPtr<USoundBase> SkyFallImpactSound;

	// Played where the boss stands as each dash launches.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Audio")
	TSoftObjectPtr<USoundBase> LungeSound;

	// Max health of this boss, applied at spawn to the MaxHealth stat. Change it on a Blueprint child (or use
	// the GrantMoney.BossHealth console command while testing).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss", meta = (ClampMin = "1.0"))
	float BossMaxHealth = 20000.0f;

	// Dev/test hook: bosses spawned from now on get this max health instead of the class default. 0 or less
	// turns it off. The GrantMoney.BossHealth console command sets it.
	static void SetDebugMaxHealthOverride(float MaxHealth);
	static float GetDebugMaxHealthOverride();

	const FBossLungeState& GetLungeState() const { return LungeState; }
	FBossLungeSettings GetLungeSettings() const;

	// Flat unit direction of the current or most recent lunge.
	const FVector& GetLungeDirection() const { return LungeDirection; }

	const FBruteLeapState& GetSlamState() const { return SlamState; }
	const FBossSplitState& GetSplitState() const { return SplitState; }

	// True from the slam's windup until the boss is whole again and has recovered. No lunges meanwhile.
	bool IsSlamming() const { return !SlamState.IsIdle() || SplitState.IsActive(); }

	// The landing circle of the slam in progress (null otherwise).
	AGroundTelegraphAttack* GetActiveTelegraph() const { return ActiveTelegraph.Get(); }

	// The pieces that are in the world now.
	TArray<ABossSlimeFragment*> GetFragments() const;

	// Where the current (or last) slam lands, on the ground. The pieces come back here.
	FVector GetRallyPoint() const;

	// Skips the rest of the slam cooldown, so it slams as soon as it stands on the ground, is between lunge
	// combos and has the target in range. For testing (GrantMoney.BossSlam).
	void ReadySlam();

	const FBossSkyFallState& GetSkyFallState() const { return SkyFallState; }

	// Where the giant boss comes down, on the ground. Set when the fall starts.
	const FVector& GetSkyLandingPoint() const { return SkyLandingPoint; }

	// Starts the sky fall as soon as the boss is in one piece, whatever its health. For testing
	// (GrantMoney.BossSkyFall).
	void RequestSkyFall() { bSkyFallRequested = true; }

	// Spawns an enemy of CopyClass standing on GroundPoint that looks like this one, resized by BodySize, with the same
	// target and this level's difficulty.
	ABossSlimeEnemy* SpawnCopy(TSubclassOf<ABossSlimeEnemy> CopyClass, const FVector& GroundPoint);

	// True from the sky fall's blackout on: only the swarm is left of the boss.
	bool IsSwarmPhase() const { return bSwarmPhase; }

	// The mini slimes and half bosses that are alive (the ones still raining included).
	TArray<ABossSlimeEnemy*> GetSwarm() const;

	// How many of the swarm's slices of the health bar are left, and how many there were at first.
	int32 GetSwarmSlicesLeft() const;
	int32 GetSwarmSlicesTotal() const { return SwarmSlicesTotal; }

	// On a summon: how many slices it is worth. 1, or 3 for a half boss made of three mini slimes.
	int32 SwarmSlices = 1;

	// Whether the swarm's limits allow another merge now, and the note that one happened. Asked on the swarm's boss.
	bool CanSwarmMerge() const;
	void NotifySwarmMerged();

	// The boss whose swarm this one belongs to, or null.
	ABossSlimeEnemy* GetSwarmOwner() const { return SwarmOwner.Get(); }

	// Slides to GroundPoint, shrinking away, then removes itself. No drops and no kill.
	void BeginMelt(const FVector& GroundPoint, float Seconds);
	bool IsMelting() const { return bMelting; }

	// Moves the slam and the split forward. Tick calls this before AdvanceLunge; tests can call it directly.
	void AdvanceSlam(float DeltaSeconds);

	// Moves the lunge state machine forward. Tick calls this (while alive and not emerging); tests can call it
	// directly after the boss has a target.
	void AdvanceLunge(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual FVector GetMoveDirection() const override;
	virtual float GetDesiredMoveSpeed() const override;
	virtual bool CanDealContactDamage() const override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool GetSquishOverride(float& OutSwing) const override;

	// No climbing during a windup, a dash or a slam: the dash stays on the ground (see CanClimbNow on AEnemyBase).
	virtual bool CanClimbNow() const override;

	// Not in the middle of an attack, a split or a merge.
	virtual bool CanSink() const override;

private:
	// Sinks when left too far behind, and comes up near the player once it is gone.
	void UpdateCatchUp(float DeltaTime);
	float CatchUpCheckRemaining = 0.0f;
	bool bCatchingUp = false;
	float NormalEmergenceSeconds = 0.0f;
	int32 CatchUps = 0;

	// The flat direction toward the target and how far a lunge along it may safely go (leading the target's
	// velocity if bLungeLeadsTarget is on). False if there is no target or no arena.
	bool PlanLunge(const FBossLungeSettings& Settings, FVector& OutDirection, float& OutSafeDistance);

	// Fixes the direction of a dash (when its windup starts), caps its length to the playable area, stops the
	// body and turns it toward the dash.
	void BeginDashWindup(const FVector& Direction, float SafeDistance, const FBossLungeSettings& Settings);

	void ApplyTelegraph(float WindupAlpha);

	// Makes the boss heavy for a dash (LungeGravityScale) and puts its normal gravity back afterwards.
	void SetLungeGravity(bool bHeavy);

	FBruteLeapSettings GetSlamSettings() const;
	void BeginSlamWindup(const FVector& LandingGroundPoint);
	void LandSlam();
	void BeginSplit();
	void AdvanceSplit(float DeltaSeconds);
	void Reform();
	void DestroyFragments();
	void CancelTelegraph();

	// A circle on the ground that goes off when the boss arrives. Kept in ActiveTelegraph.
	void SpawnTelegraph(const FVector& GroundPoint, float Radius, float FuseSeconds, float Damage, float ThrowSpeed, float ThrowUpSpeed, const TSoftObjectPtr<USoundBase>& ImpactSound);

	FBossSkyFallSettings GetSkyFallSettings() const;
	bool ShouldStartSkyFall() const;
	void BeginSkyFall();
	void BeginSkyPlunge();
	void SkyImpact();
	void AdvanceSkyFall(float DeltaSeconds);

	// Puts the light, the screen and everyone's immunity back, however the sky fall ends.
	void EndSkyFall();
	void SetSkyView(float ScreenDarkness, float LightScale, float LookUp);

	// The player takes no damage while they cannot see.
	void SetVictimShielded(bool bShielded);

	void CopyLookFrom(ABossSlimeEnemy& Source);

	// Busy with a move that is not walking or dashing.
	bool IsInSpecialMove() const { return IsSlamming() || SkyFallState.IsActive() || bSwarmPhase; }

	void BeginSwarm();
	void AdvanceSwarm(float DeltaSeconds);
	void SpawnMinis();
	void AdoptSummon(ABossSlimeEnemy* Summon);
	void MeltSwarm();
	void AdvanceMelt(float DeltaSeconds);
	void UpdateFormingGlow();

	// False for most of the dashes of a big swarm, so they are not all heard at once.
	bool AllowDashSound();

	// Summons come from all over the map, so when the straight way to the player leaves it they walk round.
	void UpdateDetour(float DeltaSeconds);

	// On the boss: its swarm, and game time since it began.
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<ABossSlimeEnemy>> Swarm;
	bool bSwarmPhase = false;
	float SwarmClock = 0.0f;
	int32 SwarmSlicesTotal = 0;
	float SwarmStartHealth = 0.0f;
	float NextMergeTime = 0.0f;
	float NextDashSoundTime = 0.0f;

	// On a summon.
	UPROPERTY(Transient)
	TWeakObjectPtr<ABossSlimeEnemy> SwarmOwner;
	bool bFormingGlow = false;
	bool bDetour = false;
	float DetourAge = 0.0f;
	FVector DetourPoint = FVector::ZeroVector;

	bool bMelting = false;
	float MeltElapsed = 0.0f;
	float MeltSeconds = 0.0f;
	FVector MeltStart = FVector::ZeroVector;
	FVector MeltEnd = FVector::ZeroVector;

	FBossSkyFallState SkyFallState;
	bool bSkyFallDone = false;
	bool bSkyFallRequested = false;
	bool bScreenDarkened = false;
	FVector SkyStart = FVector::ZeroVector;
	FQuat SkyUprightRotation = FQuat::Identity;
	FQuat SkyFaceDownRotation = FQuat::Identity;
	FVector SkyLandingPoint = FVector::ZeroVector;
	FVector ScaleBeforeSkyFall = FVector::OneVector;

	UPROPERTY(Transient)
	TWeakObjectPtr<ASkyLightingActor> SkyLighting;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> ShieldedVictim;

	FBruteLeapState SlamState;
	FBossSplitState SplitState;

	// Capsule-centre positions of the current (or last) slam's take-off and landing.
	FVector SlamStart = FVector::ZeroVector;
	FVector SlamEnd = FVector::ZeroVector;

	// The centre of the slam's circle, on the ground.
	FVector SlamLandingPoint = FVector::ZeroVector;

	UPROPERTY(Transient)
	TWeakObjectPtr<AGroundTelegraphAttack> ActiveTelegraph;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<ABossSlimeFragment>> Fragments;

	FBossLungeState LungeState;
	FVector LungeDirection = FVector::ForwardVector;

	// The movement component's gravity scale from before the current dash, while bLungeGravityApplied.
	float GravityScaleBeforeLunge = 1.0f;
	bool bLungeGravityApplied = false;

	// The arena the lunge stays inside, its override (SetArenaOverride) and the target's velocity
	// (GetTargetVelocity, which a test double overrides) all live on AEnemyBase since SCRUM-X3.

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
};
