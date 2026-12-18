#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSlimeEnemy.h"
#include "ChainLightningComponent.h"
#include "FlyerEnemy.h"
#include "Tests/AttackTestScene.h"

// Chain lightning against real (frozen) enemies. The order of the chain is covered with made-up points
// in PlayerAttackMathTests; these check that the component strikes real enemies in that order, with the
// right damage, on its timer.

namespace
{
	void ConfigureBolt(UChainLightningComponent& Lightning)
	{
		Lightning.Damage = 10.0f;
		Lightning.DamagePerLevel = 0.0f;
		Lightning.DamageFalloffPerJump = 0.5f;
		Lightning.TargetRange = 700.0f;
		Lightning.JumpRange = 250.0f;
		Lightning.BaseJumps = 2;
		Lightning.JumpsPerLevel = 1;
		Lightning.IntervalSeconds = 2.0f;
		Lightning.IntervalPerLevel = 0.0f;
		Lightning.MinIntervalSeconds = 0.5f;
		Lightning.FirstStrikeDelaySeconds = 100.0f;   // tests fire bolts by hand unless they say otherwise
		Lightning.BeamSeconds = 0.2f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChainLightningDefaultsTest,
	"GrantMoney.Weapons.ChainLightning.DefaultsAndLevelScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FChainLightningDefaultsTest::RunTest(const FString& Parameters)
{
	const UChainLightningComponent* Defaults = GetDefault<UChainLightningComponent>();
	TestTrue(TEXT("Reads the Chain Lightning level stat"), Defaults->LevelStat == EGrantMoneyStat::ChainLightningLevel);
	TestEqual(TEXT("Locked by default"), Defaults->BaseLevel, 0);
	TestEqual(TEXT("Interval"), Defaults->IntervalSeconds, 2.5f);
	TestEqual(TEXT("Damage"), Defaults->Damage, 12.0f);
	TestEqual(TEXT("Target range"), Defaults->TargetRange, 700.0f);
	TestEqual(TEXT("Jump range"), Defaults->JumpRange, 380.0f);
	TestEqual(TEXT("Two jumps at level 1"), Defaults->BaseJumps, 2);
	TestNotNull(TEXT("Has a placeholder beam mesh"), Defaults->BeamMesh.Get());

	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UChainLightningComponent* Lightning = Scene.AddAttack<UChainLightningComponent>(1);
	TestEqual(TEXT("Level 1 jumps"), Lightning->GetJumpCount(), 2);
	TestEqual(TEXT("Level 1 damage"), Lightning->GetStrikeDamage(), 12.0f);
	TestEqual(TEXT("Level 1 interval"), Lightning->GetStrikeInterval(), 2.5f);

	Lightning->SetBaseLevel(5);
	TestEqual(TEXT("Level 5 jumps: one more per level"), Lightning->GetJumpCount(), 6);
	TestEqual(TEXT("Level 5 damage: four steps of 3"), Lightning->GetStrikeDamage(), 24.0f);
	TestEqual(TEXT("Level 5 interval: four steps of -0.2"), Lightning->GetStrikeInterval(), 1.7f, 0.0001f);

	Lightning->MaxJumps = 4;
	TestEqual(TEXT("Never more than MaxJumps"), Lightning->GetJumpCount(), 4);

	Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.95f);
	TestEqual(TEXT("Never below the minimum interval"), Lightning->GetStrikeInterval(), Lightning->MinIntervalSeconds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChainLightningStrikesAndJumpsTest,
	"GrantMoney.Weapons.ChainLightning.StrikesNearestThenJumpsWithoutRepeats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FChainLightningStrikesAndJumpsTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// A line of slimes 200 apart, spawned out of order, plus one far off that no jump can reach.
	ASlimeEnemy* Third = Scene.SpawnSlime(FVector(600.0, 0.0, 0.0));
	ASlimeEnemy* First = Scene.SpawnSlime(FVector(200.0, 0.0, 0.0));
	ASlimeEnemy* Second = Scene.SpawnSlime(FVector(400.0, 0.0, 0.0));
	ASlimeEnemy* Fourth = Scene.SpawnSlime(FVector(800.0, 0.0, 0.0));
	ASlimeEnemy* OutOfReach = Scene.SpawnSlime(FVector(1500.0, 0.0, 0.0));

	UChainLightningComponent* Lightning = Scene.AddAttack<UChainLightningComponent>(1, &ConfigureBolt);
	Scene.Tick(0.02f);

	// Level 1: two jumps, so three enemies: 10, then 5, then 2.5.
	TestEqual(TEXT("Three enemies struck"), Lightning->FireBolt(), 3);
	TestEqual(TEXT("The nearest takes full damage"), AttackSceneTest::HealthOf(First), 20.0f);
	TestEqual(TEXT("The first jump does half"), AttackSceneTest::HealthOf(Second), 25.0f);
	TestEqual(TEXT("The second jump does a quarter"), AttackSceneTest::HealthOf(Third), 27.5f);
	TestEqual(TEXT("Out of jumps: the fourth is not struck"), AttackSceneTest::HealthOf(Fourth), 30.0f);

	const TArray<TWeakObjectPtr<AActor>>& Chain = Lightning->GetLastChain();
	TestTrue(TEXT("Struck in order of the chain"), Chain.Num() == 3 && Chain[0] == First && Chain[1] == Second && Chain[2] == Third);

	// One beam per strike: owner to first, first to second, second to third.
	TestEqual(TEXT("Three beam segments shown"), Lightning->GetVisibleBeamCount(), 3);
	Scene.Tick(0.1f);
	TestEqual(TEXT("Beams are still fading at half their life"), Lightning->GetVisibleBeamCount(), 3);
	Scene.Tick(0.2f);
	TestEqual(TEXT("Beams are gone after BeamSeconds"), Lightning->GetVisibleBeamCount(), 0);

	// Level 3: four jumps. The whole line is struck once each; the bolt never doubles back to fill its
	// last jump, and never reaches the slime 700 cm past the end of the line.
	Lightning->SetBaseLevel(3);
	TestEqual(TEXT("Four jumps at level 3"), Lightning->GetJumpCount(), 4);
	TestEqual(TEXT("Only the four in reach are struck"), Lightning->FireBolt(), 4);
	TestEqual(TEXT("First: 20 - 10"), AttackSceneTest::HealthOf(First), 10.0f);
	TestEqual(TEXT("Second: 25 - 5"), AttackSceneTest::HealthOf(Second), 20.0f);
	TestEqual(TEXT("Third: 27.5 - 2.5"), AttackSceneTest::HealthOf(Third), 25.0f);
	TestEqual(TEXT("Fourth: 30 - 1.25"), AttackSceneTest::HealthOf(Fourth), 28.75f);
	TestEqual(TEXT("Nothing jumps 700 cm"), AttackSceneTest::HealthOf(OutOfReach), 30.0f);
	TestEqual(TEXT("Four beam segments"), Lightning->GetVisibleBeamCount(), 4);

	// A bolt that kills its first target still jumps on from where that enemy stood.
	First->GetHealth()->ApplyDamage(9.0f);
	TestEqual(TEXT("The first slime is on 1 health"), AttackSceneTest::HealthOf(First), 1.0f);
	const float SecondBefore = AttackSceneTest::HealthOf(Second);
	TestEqual(TEXT("The bolt still strikes four"), Lightning->FireBolt(), 4);
	TestEqual(TEXT("The jump after a kill still lands"), AttackSceneTest::HealthOf(Second), SecondBefore - 5.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChainLightningTimerTest,
	"GrantMoney.Weapons.ChainLightning.FiresOnItsTimerAndHoldsWithNothingInRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FChainLightningTimerTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UChainLightningComponent* Lightning = Scene.AddAttack<UChainLightningComponent>(1, [](UChainLightningComponent& L)
	{
		ConfigureBolt(L);
		L.FirstStrikeDelaySeconds = 0.3f;
	});

	// Ready after 0.3 s with nothing in range: the bolt is held.
	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(900.0, 0.0, 0.0));
	Scene.Tick(1.0f);
	TestEqual(TEXT("Nothing in range: nothing struck"), AttackSceneTest::HealthOf(Slime), 30.0f);
	TestEqual(TEXT("FireBolt strikes nothing"), Lightning->FireBolt(), 0);
	TestEqual(TEXT("The bolt is still ready"), Lightning->GetTimeUntilReady(), 0.0f);
	TestEqual(TEXT("No beams for a bolt that did not fire"), Lightning->GetVisibleBeamCount(), 0);

	// The slime walks into range: the held bolt fires on the next tick.
	Slime->SetActorLocation(FVector(500.0, 0.0, 0.0));
	Scene.Tick(0.02f);
	TestEqual(TEXT("Fires as soon as an enemy is in range"), AttackSceneTest::HealthOf(Slime), 20.0f);
	TestEqual(TEXT("The wait for the next bolt has started"), Lightning->GetTimeUntilReady(), 2.0f, 0.05f);

	// Then once per interval.
	Scene.Tick(1.8f);
	TestEqual(TEXT("Not again before the interval is up"), AttackSceneTest::HealthOf(Slime), 20.0f);
	Scene.Tick(0.26f);
	TestEqual(TEXT("The second bolt fires on the interval"), AttackSceneTest::HealthOf(Slime), 10.0f);

	// Disabled straight after that bolt: its beams are removed at once and a whole interval passes with
	// no third bolt.
	TestTrue(TEXT("The second bolt's beam is still showing"), Lightning->GetVisibleBeamCount() > 0);
	Lightning->bEnabled = false;
	Scene.Tick(0.02f);
	TestEqual(TEXT("No beams while disabled"), Lightning->GetVisibleBeamCount(), 0);
	Scene.Tick(2.5f);
	TestEqual(TEXT("No bolt while disabled"), AttackSceneTest::HealthOf(Slime), 10.0f);
	TestEqual(TEXT("FireBolt does nothing while disabled"), Lightning->FireBolt(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChainLightningTargetsTest,
	"GrantMoney.Weapons.ChainLightning.StrikesFlyersAndTheBossAndCanCrit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FChainLightningTargetsTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// A flyer hovering nearby, the boss within one jump of it, and a slime that is still emerging right
	// next to the player (untargetable, so it is skipped even though it is nearest).
	AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(FVector(300.0, 0.0, 170.0));
	ABossSlimeEnemy* Boss = Scene.SpawnEnemy<ABossSlimeEnemy>(FVector(500.0, 0.0, 0.0));
	ASlimeEnemy* Emerging = Scene.SpawnSlime(FVector(100.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("Flyer spawned"), Flyer) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		return false;
	}
	Emerging->BeginEmergence();
	Flyer->DeathCleanupDelay = 60.0f;

	const float BossHealth = AttackSceneTest::HealthOf(Boss);

	// Every hit crits, so the shared crit roll is visibly part of this attack's damage.
	Scene.Stats->SetBaseStat(EGrantMoneyStat::CritChance, 1.0f);

	int32 Crits = 0;
	Scene.DamageSubsystem()->OnDamageDealt.AddLambda([&Crits](AActor*, AActor*, float, bool bCritical, const FVector&)
	{
		Crits += bCritical ? 1 : 0;
	});

	UChainLightningComponent* Lightning = Scene.AddAttack<UChainLightningComponent>(1, &ConfigureBolt);
	Scene.Tick(0.02f);

	TestEqual(TEXT("The flyer and the boss are struck, the emerging slime is not"), Lightning->FireBolt(), 2);
	TestTrue(TEXT("The flyer was struck first (10 x 2 kills it)"), Flyer->GetHealth()->IsDead());
	TestEqual(TEXT("The boss took the jump's damage, doubled by the crit (5 x 2)"), AttackSceneTest::HealthOf(Boss), BossHealth - 10.0f);
	TestEqual(TEXT("The emerging slime is untouched"), AttackSceneTest::HealthOf(Emerging), 30.0f);
	TestEqual(TEXT("Both hits were critical"), Crits, 2);
	return true;
}

#endif
