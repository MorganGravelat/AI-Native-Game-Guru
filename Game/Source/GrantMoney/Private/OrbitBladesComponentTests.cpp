#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSlimeEnemy.h"
#include "FlyerEnemy.h"
#include "OrbitBladesComponent.h"
#include "Tests/AttackTestScene.h"

// Orbiting blades against real (frozen) enemies. One blade and a slow, known turn speed keep the
// geometry easy to follow: the blade starts on +X and turns toward +Y.

namespace
{
	// One blade at radius 200 turning 90 degrees a second, cutting for 6, once per 0.5 s per enemy.
	void ConfigureSingleBlade(UOrbitBladesComponent& Blades)
	{
		Blades.BaseBladeCount = 1;
		Blades.BladesPerLevel = 0;
		Blades.OrbitRadius = 200.0f;
		Blades.RotationSpeed = 90.0f;
		Blades.RotationSpeedPerLevel = 0.0f;
		Blades.BladeDamage = 6.0f;
		Blades.DamagePerLevel = 0.0f;
		Blades.BladeHitRadius = 45.0f;
		Blades.HitCooldownSeconds = 0.5f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOrbitBladesDefaultsTest,
	"GrantMoney.Weapons.OrbitBlades.DefaultsAndLevelScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOrbitBladesDefaultsTest::RunTest(const FString& Parameters)
{
	const UOrbitBladesComponent* Defaults = GetDefault<UOrbitBladesComponent>();
	TestTrue(TEXT("Reads the Orbiting Blades level stat"), Defaults->LevelStat == EGrantMoneyStat::OrbitBladesLevel);
	TestEqual(TEXT("Locked by default"), Defaults->BaseLevel, 0);
	TestEqual(TEXT("Two blades at level 1"), Defaults->BaseBladeCount, 2);
	TestEqual(TEXT("Orbit radius"), Defaults->OrbitRadius, 160.0f);
	TestEqual(TEXT("Blade hit radius"), Defaults->BladeHitRadius, 60.0f);

	// The ring is tight enough that a slime pressed against the player is still inside the blades'
	// reach, so the blades guard the player at close range instead of circling outside the crowd.
	const ASlimeEnemy* SlimeDefaults = GetDefault<ASlimeEnemy>();
	const float InnerReach = Defaults->OrbitRadius - Defaults->BladeHitRadius - UAutoAttackComponent::GetTargetRadius(SlimeDefaults);
	TestTrue(TEXT("Blades reach a slime standing at its stop distance"), InnerReach < SlimeDefaults->StopDistance);
	TestEqual(TEXT("Damage per cut"), Defaults->BladeDamage, 6.0f);
	TestEqual(TEXT("Hit cooldown"), Defaults->HitCooldownSeconds, 0.5f);
	TestEqual(TEXT("Takes half of the flat Damage bonus"), Defaults->DamageBonusShare, 0.5f);
	TestNotNull(TEXT("Has a placeholder mesh"), Defaults->BladeMesh.Get());

	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UOrbitBladesComponent* Blades = Scene.AddAttack<UOrbitBladesComponent>(0);
	TestEqual(TEXT("Locked: no blades"), Blades->GetBladeCount(), 0);

	Blades->SetBaseLevel(1);
	TestEqual(TEXT("Level 1: two blades"), Blades->GetBladeCount(), 2);
	TestEqual(TEXT("Level 1 turn speed"), Blades->GetRotationSpeed(), 170.0f);
	TestEqual(TEXT("Level 1 damage"), Blades->GetBladeDamage(), 6.0f);

	Blades->SetBaseLevel(4);
	TestEqual(TEXT("Level 4: five blades"), Blades->GetBladeCount(), 5);
	TestEqual(TEXT("Level 4 turn speed"), Blades->GetRotationSpeed(), 230.0f);
	TestEqual(TEXT("Level 4 damage"), Blades->GetBladeDamage(), 10.5f);

	Blades->MaxBlades = 3;
	TestEqual(TEXT("Never more than MaxBlades"), Blades->GetBladeCount(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOrbitBladesCutsWithCooldownTest,
	"GrantMoney.Weapons.OrbitBlades.CutsEnemiesItTouchesOncePerCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOrbitBladesCutsWithCooldownTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// The blade starts at (200, 0). One slime sits right there; another is on the ring a quarter turn on
	// (0, 200), where the blade arrives after 1 s; a third is inside the ring and is never touched.
	ASlimeEnemy* AtStart = Scene.SpawnSlime(FVector(200.0, 0.0, 0.0));
	ASlimeEnemy* QuarterTurn = Scene.SpawnSlime(FVector(0.0, 200.0, 0.0));
	ASlimeEnemy* InsideRing = Scene.SpawnSlime(FVector(40.0, -40.0, 0.0));

	UOrbitBladesComponent* Blades = Scene.AddAttack<UOrbitBladesComponent>(1, &ConfigureSingleBlade);
	TestEqual(TEXT("One blade"), Blades->GetBladeCount(), 1);

	// First tick: the blade is on the first slime and cuts it once.
	Scene.Tick(0.02f);
	TestEqual(TEXT("The slime under the blade is cut"), AttackSceneTest::HealthOf(AtStart), 24.0f);
	TestEqual(TEXT("One placeholder blade is shown"), Blades->GetVisibleBladeCount(), 1);

	// The blade stays in reach of that slime for a good while (it moves about 3 cm a tick), but the
	// cooldown holds it to one cut per 0.5 s: after 0.4 s in total there is still only one cut.
	Scene.Tick(0.38f);
	TestEqual(TEXT("No second cut inside the cooldown"), AttackSceneTest::HealthOf(AtStart), 24.0f);
	TestEqual(TEXT("One enemy is cooling down"), Blades->GetCooldownCount(), 1);

	// At 0.5 s the blade has turned 45 degrees: 153 cm from the first slime, out of reach (75). The
	// cooldown ending does not conjure a hit out of nowhere.
	Scene.Tick(0.3f);
	TestEqual(TEXT("Out of reach now: no further cut"), AttackSceneTest::HealthOf(AtStart), 24.0f);
	TestEqual(TEXT("The second slime has not been reached yet"), AttackSceneTest::HealthOf(QuarterTurn), 30.0f);

	// By 1.1 s the blade has swept over the second slime.
	Scene.Tick(0.42f);
	TestEqual(TEXT("The slime a quarter turn on is cut as the blade arrives"), AttackSceneTest::HealthOf(QuarterTurn), 24.0f);
	TestEqual(TEXT("The slime inside the ring is never touched"), AttackSceneTest::HealthOf(InsideRing), 30.0f);

	// A full turn takes 4 s. After a little over one turn the first slime has been cut a second time, as
	// the blade came round again: it was in reach for well over 0.5 s on each pass.
	Scene.Tick(3.2f);
	TestTrue(TEXT("Cut again on the next pass"), AttackSceneTest::HealthOf(AtStart) < 24.0f);

	// A blade resting on an enemy cuts at exactly the cooldown rate. Stop the ring over a fresh slime:
	// 1 s is the first cut plus one every 0.5 s after it.
	Blades->RotationSpeed = 0.0f;
	ASlimeEnemy* Resting = Scene.SpawnSlime(Blades->GetBladeLocation(0));
	Scene.Tick(1.1f);
	TestEqual(TEXT("Three cuts in 1.1 s at a 0.5 s cooldown"), AttackSceneTest::HealthOf(Resting), 12.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOrbitBladesHitsFlyersTest,
	"GrantMoney.Weapons.OrbitBlades.CutsFlyersOverheadAndTheBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOrbitBladesHitsFlyersTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// A flyer hovering 170 cm above the blade's path, and the boss a half turn round the ring.
	AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(FVector(200.0, 0.0, 170.0));
	ABossSlimeEnemy* Boss = Scene.SpawnEnemy<ABossSlimeEnemy>(FVector(-200.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("Flyer spawned"), Flyer) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		return false;
	}

	const float FlyerHealth = AttackSceneTest::HealthOf(Flyer);
	const float BossHealth = AttackSceneTest::HealthOf(Boss);

	UOrbitBladesComponent* Blades = Scene.AddAttack<UOrbitBladesComponent>(1, &ConfigureSingleBlade);

	Scene.Tick(0.02f);
	TestEqual(TEXT("The flyer overhead is cut: height does not matter"), AttackSceneTest::HealthOf(Flyer), FlyerHealth - 6.0f);

	// Half a turn (2 s) later the blade reaches the boss.
	Scene.Tick(2.1f);
	TestTrue(TEXT("The boss takes blade damage like anything else"), AttackSceneTest::HealthOf(Boss) < BossHealth);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOrbitBladesLockedAndCleanupTest,
	"GrantMoney.Weapons.OrbitBlades.LockedDoesNothingAndDisablingHidesTheBlades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOrbitBladesLockedAndCleanupTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(200.0, 0.0, 0.0));
	UOrbitBladesComponent* Blades = Scene.AddAttack<UOrbitBladesComponent>(0, &ConfigureSingleBlade);

	// Locked: no blades, no damage.
	Scene.Tick(0.5f);
	TestEqual(TEXT("A locked attack shows nothing"), Blades->GetVisibleBladeCount(), 0);
	TestEqual(TEXT("...and cuts nothing"), AttackSceneTest::HealthOf(Slime), 30.0f);

	// The upgrade's stat modifier unlocks it; the level stat is all it listens to.
	Scene.Stats->AddModifier(EGrantMoneyStat::OrbitBladesLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	Blades->RotationSpeed = 0.0f;
	Scene.Tick(0.04f);
	TestEqual(TEXT("Unlocked: the blade appears"), Blades->GetVisibleBladeCount(), 1);
	TestEqual(TEXT("...and cuts"), AttackSceneTest::HealthOf(Slime), 24.0f);

	// More levels, more blades on screen.
	Blades->BladesPerLevel = 1;
	Scene.Stats->AddModifier(EGrantMoneyStat::OrbitBladesLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	Scene.Stats->AddModifier(EGrantMoneyStat::OrbitBladesLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	Scene.Tick(0.04f);
	TestEqual(TEXT("Level 3: three blades shown"), Blades->GetVisibleBladeCount(), 3);

	// The ring follows the owner.
	Scene.Attacker->SetActorLocation(FVector(1000.0, 0.0, 0.0));
	Scene.Tick(0.04f);
	TestEqual(TEXT("Blade 0 is OrbitRadius from the owner's new position"), FVector::Dist2D(Blades->GetBladeLocation(0), FVector(1000.0, 0.0, 0.0)), 200.0, 0.01);

	// Switched off (GrantMoney.PlayerWeapon 0, or the run ending): the blades disappear and stop cutting.
	Scene.Attacker->SetActorLocation(FVector::ZeroVector);
	const float HealthBefore = AttackSceneTest::HealthOf(Slime);
	Blades->bEnabled = false;
	Scene.Tick(1.0f);
	TestEqual(TEXT("Disabled: no blades shown"), Blades->GetVisibleBladeCount(), 0);
	TestEqual(TEXT("Disabled: no more cuts"), AttackSceneTest::HealthOf(Slime), HealthBefore);
	TestEqual(TEXT("Cooldowns are forgotten"), Blades->GetCooldownCount(), 0);

	// The owner's Damage bonuses reach the blades: half the flat bonus (+3 of +6), all of the percent (+10%).
	Blades->bEnabled = true;
	Blades->BladesPerLevel = 0;
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Additive, 6.0f);
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Multiplicative, 0.1f);
	ASlimeEnemy* Fresh = Scene.SpawnSlime(Blades->GetBladeLocation(0));
	Scene.Tick(0.06f);
	TestEqual(TEXT("(6 + 6 x 0.5) x 1.1 per cut"), AttackSceneTest::HealthOf(Fresh), 30.0f - 9.9f, 0.001f);
	return true;
}

#endif
