#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSlimeEnemy.h"
#include "FlyerEnemy.h"
#include "RunController.h"
#include "ShockwaveComponent.h"
#include "Tests/AttackTestScene.h"

// The shockwave against real (frozen) enemies: a ring of radius 400 that takes 0.4 s to expand, so its
// edge moves 20 cm per 0.02 s tick and every arrival time below can be worked out by hand.

namespace
{
	void ConfigureRing(UShockwaveComponent& Shockwave)
	{
		Shockwave.MaxRadius = 400.0f;
		Shockwave.RadiusPerLevel = 0.0f;
		Shockwave.ExpandSeconds = 0.4f;
		Shockwave.Damage = 14.0f;
		Shockwave.DamagePerLevel = 0.0f;
		Shockwave.IntervalSeconds = 2.0f;
		Shockwave.IntervalPerLevel = 0.0f;
		Shockwave.MinIntervalSeconds = 0.5f;
		Shockwave.FirstPulseDelaySeconds = 100.0f;   // tests start shockwaves by hand unless they say otherwise
		Shockwave.KnockbackSpeed = 600.0f;
		Shockwave.KnockbackUpSpeed = 200.0f;
		Shockwave.bWaitForTarget = false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShockwaveDefaultsTest,
	"GrantMoney.Weapons.Shockwave.DefaultsAndLevelScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShockwaveDefaultsTest::RunTest(const FString& Parameters)
{
	const UShockwaveComponent* Defaults = GetDefault<UShockwaveComponent>();
	TestTrue(TEXT("Reads the Shockwave level stat"), Defaults->LevelStat == EGrantMoneyStat::ShockwaveLevel);
	TestEqual(TEXT("Locked by default"), Defaults->BaseLevel, 0);
	TestEqual(TEXT("Interval"), Defaults->IntervalSeconds, 4.0f);
	TestEqual(TEXT("Radius"), Defaults->MaxRadius, 420.0f);
	TestEqual(TEXT("Damage"), Defaults->Damage, 14.0f);
	TestTrue(TEXT("Waits for a target by default"), Defaults->bWaitForTarget);
	TestNotNull(TEXT("Has a placeholder ring mesh"), Defaults->RingMesh.Get());

	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UShockwaveComponent* Shockwave = Scene.AddAttack<UShockwaveComponent>(1);
	TestEqual(TEXT("Level 1 radius"), Shockwave->GetPulseRadius(), 420.0f);
	TestEqual(TEXT("Level 1 damage"), Shockwave->GetPulseDamage(), 14.0f);
	TestEqual(TEXT("Level 1 interval"), Shockwave->GetPulseInterval(), 4.0f);

	Shockwave->SetBaseLevel(3);
	TestEqual(TEXT("Level 3 radius: two steps of 50"), Shockwave->GetPulseRadius(), 520.0f);
	TestEqual(TEXT("Level 3 damage: two steps of 5"), Shockwave->GetPulseDamage(), 24.0f);
	TestEqual(TEXT("Level 3 interval: two steps of -0.4"), Shockwave->GetPulseInterval(), 3.2f, 0.0001f);

	// The Attack Speed upgrade and Frenzy shorten the wait, like they do for the orb.
	Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.25f);
	TestEqual(TEXT("25% attack speed: 3.2 x 0.75"), Shockwave->GetPulseInterval(), 2.4f, 0.0001f);

	Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.7f);
	TestEqual(TEXT("Never below the minimum interval"), Shockwave->GetPulseInterval(), Shockwave->MinIntervalSeconds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShockwaveHitsAsRingArrivesTest,
	"GrantMoney.Weapons.Shockwave.HitsEachEnemyOnceAsTheRingArrives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShockwaveHitsAsRingArrivesTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// Slime radius is 30, so the ring reaches a slime when its radius is (distance - 30).
	ASlimeEnemy* Near = Scene.SpawnSlime(FVector(130.0, 0.0, 0.0));      // reached at radius 100: 0.10 s
	ASlimeEnemy* Far = Scene.SpawnSlime(FVector(0.0, -350.0, 0.0));     // reached at radius 320: 0.32 s
	ASlimeEnemy* Beyond = Scene.SpawnSlime(FVector(-500.0, 0.0, 0.0));  // edge at 470: never
	AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(FVector(0.0, 228.0, 170.0));  // radius 28: reached at 200: 0.20 s
	const float FlyerHealth = AttackSceneTest::HealthOf(Flyer);

	// One shockwave kills a flyer. Keeping the body in the level lets the test read its health afterwards.
	Flyer->DeathCleanupDelay = 60.0f;

	UShockwaveComponent* Shockwave = Scene.AddAttack<UShockwaveComponent>(1, &ConfigureRing);
	Scene.Tick(0.02f);

	TestTrue(TEXT("A shockwave starts"), Shockwave->TriggerPulse());
	TestTrue(TEXT("It is expanding"), Shockwave->IsPulsing());
	TestFalse(TEXT("A second one cannot start while the first expands"), Shockwave->TriggerPulse());
	TestEqual(TEXT("Nothing is hit at radius 0"), AttackSceneTest::HealthOf(Near), 30.0f);

	// 0.06 s: radius 60. Nobody reached.
	Scene.Tick(0.06f);
	TestEqual(TEXT("Radius grows with time"), Shockwave->GetCurrentRadius(), 60.0f, 1.0f);
	TestEqual(TEXT("The placeholder ring is showing, every segment of it"), Shockwave->GetVisibleRingSegmentCount(), Shockwave->RingSegments);
	TestEqual(TEXT("The near slime is not reached yet"), AttackSceneTest::HealthOf(Near), 30.0f);

	// 0.14 s: radius 140. The near slime has been hit; the rest are still ahead of the ring.
	Scene.Tick(0.08f);
	TestEqual(TEXT("The near slime is hit as the ring arrives"), AttackSceneTest::HealthOf(Near), 16.0f);
	TestEqual(TEXT("The flyer is still ahead of the ring"), AttackSceneTest::HealthOf(Flyer), FlyerHealth);
	TestEqual(TEXT("The far slime is still ahead of the ring"), AttackSceneTest::HealthOf(Far), 30.0f);

	// 0.26 s: radius 260. The flyer overhead has been hit (height does not matter), the far slime not yet.
	Scene.Tick(0.12f);
	TestTrue(TEXT("The flyer overhead is hit"), AttackSceneTest::HealthOf(Flyer) < FlyerHealth);
	TestEqual(TEXT("The far slime is still ahead of the ring"), AttackSceneTest::HealthOf(Far), 30.0f);

	// Past 0.4 s: the ring is done. The far slime was hit, the one beyond the radius never was, and
	// nobody was hit twice although the ring passed over them for many ticks.
	Scene.Tick(0.2f);
	TestFalse(TEXT("The shockwave has finished"), Shockwave->IsPulsing());
	TestEqual(TEXT("The far slime was hit"), AttackSceneTest::HealthOf(Far), 16.0f);
	TestEqual(TEXT("The near slime was hit exactly once"), AttackSceneTest::HealthOf(Near), 16.0f);
	TestEqual(TEXT("A slime beyond the radius is untouched"), AttackSceneTest::HealthOf(Beyond), 30.0f);
	TestEqual(TEXT("One shockwave so far"), Shockwave->GetPulseCount(), 1);
	TestEqual(TEXT("No radius once it is over"), Shockwave->GetCurrentRadius(), 0.0f);
	TestEqual(TEXT("The ring is hidden once it is over"), Shockwave->GetVisibleRingSegmentCount(), 0);

	// The next shockwave hits them again: "once" is per shockwave.
	TestTrue(TEXT("A new shockwave can start"), Shockwave->TriggerPulse());
	Scene.Tick(0.5f);
	TestEqual(TEXT("The near slime is hit again by the next shockwave"), AttackSceneTest::HealthOf(Near), 2.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShockwaveKnockbackTest,
	"GrantMoney.Weapons.Shockwave.KnocksEnemiesAwayButNotTheBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShockwaveKnockbackTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(0.0, 150.0, 0.0));
	ASlimeEnemy* HalfResist = Scene.SpawnSlime(FVector(-150.0, 0.0, 0.0));
	HalfResist->KnockbackScale = 0.5f;
	ABossSlimeEnemy* Boss = Scene.SpawnEnemy<ABossSlimeEnemy>(FVector(250.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("Boss spawned"), Boss))
	{
		return false;
	}
	const float BossHealth = AttackSceneTest::HealthOf(Boss);
	TestEqual(TEXT("The boss cannot be shoved"), Boss->KnockbackScale, 0.0f);

	UShockwaveComponent* Shockwave = Scene.AddAttack<UShockwaveComponent>(1, &ConfigureRing);
	Scene.Tick(0.02f);
	Shockwave->TriggerPulse();
	Scene.Tick(0.5f);

	// Thrown straight away from the centre, at the shockwave's speed, with the upward hop.
	TestTrue(TEXT("The slime is thrown directly away from the player"), AttackSceneTest::PendingLaunchOf(Slime).Equals(FVector(0.0, 600.0, 200.0), 0.5));
	TestTrue(TEXT("An enemy with half knockback gets half the launch"), AttackSceneTest::PendingLaunchOf(HalfResist).Equals(FVector(-300.0, 0.0, 100.0), 0.5));

	// The boss is hurt like anything else but does not move.
	TestEqual(TEXT("The boss takes the damage"), AttackSceneTest::HealthOf(Boss), BossHealth - 14.0f);
	TestTrue(TEXT("The boss is not knocked back"), AttackSceneTest::PendingLaunchOf(Boss).IsNearlyZero());

	// AEnemyBase::ApplyKnockback itself: refused for the dead and for a zero launch.
	TestFalse(TEXT("A zero launch is refused"), Slime->ApplyKnockback(FVector::ZeroVector));
	TestFalse(TEXT("The boss refuses any launch"), Boss->ApplyKnockback(FVector(1000.0, 0.0, 0.0)));
	Slime->DeathCleanupDelay = 5.0f;
	Slime->GetHealth()->ApplyDamage(1000.0f);
	TestFalse(TEXT("A dead enemy is not thrown"), Slime->ApplyKnockback(FVector(1000.0, 0.0, 0.0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShockwaveTimerTest,
	"GrantMoney.Weapons.Shockwave.FiresOnItsTimerAndWaitsForATarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShockwaveTimerTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UShockwaveComponent* Shockwave = Scene.AddAttack<UShockwaveComponent>(1, [](UShockwaveComponent& S)
	{
		ConfigureRing(S);
		S.FirstPulseDelaySeconds = 0.3f;
		S.bWaitForTarget = true;
	});

	// Ready after 0.3 s, but nothing is in reach: it holds instead of wasting the shockwave.
	Scene.Tick(1.0f);
	TestEqual(TEXT("No shockwave on an empty field"), Shockwave->GetPulseCount(), 0);
	TestEqual(TEXT("It is ready and waiting"), Shockwave->GetTimeUntilReady(), 0.0f);

	// An enemy out of reach does not set it off either.
	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(900.0, 0.0, 0.0));
	Scene.Tick(0.2f);
	TestEqual(TEXT("An enemy out of reach does not trigger it"), Shockwave->GetPulseCount(), 0);

	// It comes into reach: the held shockwave goes off at once.
	Slime->SetActorLocation(FVector(300.0, 0.0, 0.0));
	Scene.Tick(0.04f);
	TestEqual(TEXT("Fires as soon as an enemy is in reach"), Shockwave->GetPulseCount(), 1);
	TestEqual(TEXT("The wait for the next one has started"), Shockwave->GetTimeUntilReady(), 2.0f, 0.05f);

	// Then every 2 s, start to start, for as long as the enemy stays.
	Scene.Tick(0.6f);
	TestEqual(TEXT("The slime was hit by the first"), AttackSceneTest::HealthOf(Slime), 16.0f);
	Scene.Tick(1.0f);
	TestEqual(TEXT("Not again before the interval is up"), Shockwave->GetPulseCount(), 1);
	Scene.Tick(0.5f);
	TestEqual(TEXT("The second shockwave fires on the interval"), Shockwave->GetPulseCount(), 2);

	// With bWaitForTarget off it fires on the timer whether or not anything is there.
	Slime->SetActorLocation(FVector(5000.0, 0.0, 0.0));
	Shockwave->bWaitForTarget = false;
	Scene.Tick(2.1f);
	TestEqual(TEXT("Fires on an empty field when told not to wait"), Shockwave->GetPulseCount(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShockwaveStopsTest,
	"GrantMoney.Weapons.Shockwave.StopsWhenTheRunEndsOrThePlayerDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShockwaveStopsTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	ARunController* Run = Scene.World()->SpawnActor<ARunController>();
	Run->StartRun();

	ASlimeEnemy* Near = Scene.SpawnSlime(FVector(130.0, 0.0, 0.0));
	ASlimeEnemy* Far = Scene.SpawnSlime(FVector(350.0, 0.0, 0.0));

	UShockwaveComponent* Shockwave = Scene.AddAttack<UShockwaveComponent>(1, &ConfigureRing);
	Scene.Tick(1.1f);

	// The run is lost while the ring is half way out: the near slime was hit, the far one never is.
	TestTrue(TEXT("A shockwave starts"), Shockwave->TriggerPulse());
	Scene.Tick(0.16f);
	TestEqual(TEXT("The near slime was hit before the run ended"), AttackSceneTest::HealthOf(Near), 16.0f);

	TestTrue(TEXT("The run is lost"), Run->RequestLoss());
	Scene.Tick(0.6f);
	TestFalse(TEXT("The shockwave was cut short"), Shockwave->IsPulsing());
	TestEqual(TEXT("The far slime was never reached"), AttackSceneTest::HealthOf(Far), 30.0f);
	TestFalse(TEXT("No new shockwave can start after the run"), Shockwave->TriggerPulse());

	// The same for a dead owner, and for a paused game.
	AttackSceneTest::FScene Second;
	if (!Second.Create(*this))
	{
		return false;
	}

	ASlimeEnemy* Slime = Second.SpawnSlime(FVector(130.0, 0.0, 0.0));
	UShockwaveComponent* Other = Second.AddAttack<UShockwaveComponent>(1, &ConfigureRing);
	Second.Tick(0.04f);

	Second.SetPaused(true);
	TestFalse(TEXT("No shockwave while paused"), Other->TriggerPulse());
	Second.SetPaused(false);

	Second.AttackerHealth->ApplyDamage(100000.0f);
	TestFalse(TEXT("No shockwave from a dead player"), Other->TriggerPulse());
	Second.Tick(0.5f);
	TestEqual(TEXT("The slime is untouched"), AttackSceneTest::HealthOf(Slime), 30.0f);
	return true;
}

#endif
