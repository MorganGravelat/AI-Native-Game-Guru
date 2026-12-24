#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AttackHitComponent.h"
#include "CombatDamageSubsystem.h"
#include "MagicOrbProjectile.h"
#include "Tests/AttackTestScene.h"

// The shared damage path (SCRUM-X4): the crit roll with a seeded stream, the damage formula, and
// DealDamage against real (frozen) enemies through the engine's damage path.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCombatDamageCritRollSeededTest,
	"GrantMoney.Combat.CombatDamage.CritRollSeeded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageCritRollSeededTest::RunTest(const FString& Parameters)
{
	// The same seed gives the same sequence of crits, so a test (or a replay) can rely on it.
	FRandomStream First(777);
	FRandomStream Second(777);
	int32 Crits = 0;
	for (int32 Index = 0; Index < 200; ++Index)
	{
		bool bFirstCrit = false;
		bool bSecondCrit = false;
		const float FirstDamage = FCombatDamageMath::Roll(10.0f, 0.3f, 2.0f, First, bFirstCrit);
		const float SecondDamage = FCombatDamageMath::Roll(10.0f, 0.3f, 2.0f, Second, bSecondCrit);
		if (bFirstCrit != bSecondCrit || FirstDamage != SecondDamage)
		{
			AddError(FString::Printf(TEXT("Roll %d differs between two streams with the same seed."), Index));
			return false;
		}

		TestEqual(TEXT("A roll is the base damage or the crit damage, nothing else"), FirstDamage, bFirstCrit ? 20.0f : 10.0f);
		Crits += bFirstCrit ? 1 : 0;
	}
	TestTrue(TEXT("At 30% some of 200 rolls crit and some do not"), Crits > 0 && Crits < 200);

	// Chance 0 never crits and chance 1 always does, and neither spends a random number.
	FRandomStream Untouched(5);
	FRandomStream Reference(5);
	bool bCritical = true;
	TestEqual(TEXT("No crit chance: base damage"), FCombatDamageMath::Roll(10.0f, 0.0f, 2.0f, Untouched, bCritical), 10.0f);
	TestFalse(TEXT("No crit chance: never critical"), bCritical);
	TestEqual(TEXT("Certain crit: multiplied damage"), FCombatDamageMath::Roll(10.0f, 1.0f, 3.0f, Untouched, bCritical), 30.0f);
	TestTrue(TEXT("Certain crit: always critical"), bCritical);
	TestEqual(TEXT("The stream was not used by either"), Untouched.FRand(), Reference.FRand());

	// Bad numbers are clamped, never trusted.
	FRandomStream Stream(1);
	TestEqual(TEXT("A chance above 1 is a certain crit"), FCombatDamageMath::Roll(10.0f, 5.0f, 2.0f, Stream, bCritical), 20.0f);
	TestEqual(TEXT("A negative chance never crits"), FCombatDamageMath::Roll(10.0f, -1.0f, 2.0f, Stream, bCritical), 10.0f);
	TestEqual(TEXT("A multiplier below 1 cannot make a crit weaker than a normal hit"), FCombatDamageMath::Roll(10.0f, 1.0f, 0.25f, Stream, bCritical), 10.0f);
	TestEqual(TEXT("Negative damage is no damage"), FCombatDamageMath::Roll(-10.0f, 1.0f, 2.0f, Stream, bCritical), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCombatDamageExpectedValueTest,
	"GrantMoney.Combat.CombatDamage.ExpectedValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageExpectedValueTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("No crit: the base damage"), FCombatDamageMath::GetExpectedDamage(10.0f, 0.0f, 2.0f), 10.0f);
	TestEqual(TEXT("25% chance of double: +25%"), FCombatDamageMath::GetExpectedDamage(10.0f, 0.25f, 2.0f), 12.5f);
	TestEqual(TEXT("50% chance of triple: double on average"), FCombatDamageMath::GetExpectedDamage(10.0f, 0.5f, 3.0f), 20.0f);
	TestEqual(TEXT("Certain crit: the crit damage"), FCombatDamageMath::GetExpectedDamage(10.0f, 1.0f, 2.0f), 20.0f);

	// Sanity: over many seeded rolls the average lands on the expected value. 20,000 rolls at 25% have a
	// standard error of about 0.03 on the mean, so a 0.25 window is far outside chance.
	FRandomStream Stream(20261218);
	double Total = 0.0;
	int32 Crits = 0;
	const int32 Rolls = 20000;
	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		bool bCritical = false;
		Total += FCombatDamageMath::Roll(10.0f, 0.25f, 2.0f, Stream, bCritical);
		Crits += bCritical ? 1 : 0;
	}

	TestEqual(TEXT("Average damage matches the expected value"), static_cast<float>(Total / Rolls), FCombatDamageMath::GetExpectedDamage(10.0f, 0.25f, 2.0f), 0.25f);
	TestEqual(TEXT("About a quarter of the rolls crit"), static_cast<float>(Crits) / Rolls, 0.25f, 0.02f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCombatDamageAttackDamageFormulaTest,
	"GrantMoney.Combat.CombatDamage.AttackDamageFormula",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageAttackDamageFormulaTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("No bonuses: the attack's own damage"), FCombatDamageMath::ComputeAttackDamage(6.0f, 0.0f, 1.0f, 0.0f), 6.0f);
	TestEqual(TEXT("Full share of a flat bonus"), FCombatDamageMath::ComputeAttackDamage(6.0f, 3.0f, 1.0f, 0.0f), 9.0f);
	TestEqual(TEXT("Half share of a flat bonus"), FCombatDamageMath::ComputeAttackDamage(6.0f, 3.0f, 0.5f, 0.0f), 7.5f);
	TestEqual(TEXT("No share: flat bonuses are ignored"), FCombatDamageMath::ComputeAttackDamage(6.0f, 3.0f, 0.0f, 0.0f), 6.0f);
	TestEqual(TEXT("A percent bonus always applies in full, share or not"), FCombatDamageMath::ComputeAttackDamage(6.0f, 3.0f, 0.0f, 0.5f), 9.0f);
	TestEqual(TEXT("Flat first, then percent: (6 + 3 x 0.5) x 1.2"), FCombatDamageMath::ComputeAttackDamage(6.0f, 3.0f, 0.5f, 0.2f), 9.0f);
	TestEqual(TEXT("A big debuff bottoms out at zero"), FCombatDamageMath::ComputeAttackDamage(6.0f, 0.0f, 1.0f, -2.0f), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCombatDamageDealDamageTest,
	"GrantMoney.Combat.CombatDamage.DealDamageRollsAppliesAndReports",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageDealDamageTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	struct FReport
	{
		int32 Count = 0;
		AActor* Attacker = nullptr;
		AActor* Target = nullptr;
		float Damage = 0.0f;
		bool bCritical = false;
		FVector Location = FVector::ZeroVector;
	} Report;

	Scene.DamageSubsystem()->OnDamageDealt.AddLambda([&Report](AActor* Attacker, AActor* Target, float Damage, bool bCritical, const FVector& Location)
	{
		++Report.Count;
		Report.Attacker = Attacker;
		Report.Target = Target;
		Report.Damage = Damage;
		Report.bCritical = bCritical;
		Report.Location = Location;
	});

	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(300.0, 0.0, 0.0));

	// No crit chance yet: exactly the base damage, through the engine damage path into the health component.
	TestEqual(TEXT("No stat: crit chance is 0"), UCombatDamageSubsystem::GetCritChance(Scene.Attacker), 0.0f);
	TestEqual(TEXT("No stat: crit multiplier is the default"), UCombatDamageSubsystem::GetCritMultiplier(Scene.Attacker), FCombatDamageMath::DefaultCritMultiplier);

	FCombatDamageResult Result = UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 7.0f);
	TestTrue(TEXT("The hit landed"), Result.bApplied);
	TestFalse(TEXT("Not critical"), Result.bCritical);
	TestEqual(TEXT("Base damage dealt"), Result.Damage, 7.0f);
	TestEqual(TEXT("The slime lost exactly that much"), AttackSceneTest::HealthOf(Slime), 23.0f);
	TestEqual(TEXT("One report"), Report.Count, 1);
	TestTrue(TEXT("The report names the attacker and the target"), Report.Attacker == Scene.Attacker && Report.Target == Slime);
	TestTrue(TEXT("The report's location is at the top of the target"), Report.Location.Z > Slime->GetActorLocation().Z && FMath::IsNearlyEqual(Report.Location.X, 300.0, 1.0));

	// A certain crit: the CritChance and CritMultiplier stats are read per hit.
	Scene.Stats->SetBaseStat(EGrantMoneyStat::CritChance, 1.0f);
	TestEqual(TEXT("Crit chance from the stat"), UCombatDamageSubsystem::GetCritChance(Scene.Attacker), 1.0f);

	Result = UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 4.0f);
	TestTrue(TEXT("Critical"), Result.bCritical);
	TestEqual(TEXT("Double damage"), Result.Damage, 8.0f);
	TestEqual(TEXT("The slime lost the doubled amount"), AttackSceneTest::HealthOf(Slime), 15.0f);
	TestTrue(TEXT("The report says critical"), Report.bCritical && Report.Count == 2);

	// A multiplier modifier with no base value builds on the default 2: +0.5 = x2.5.
	Scene.Stats->AddModifier(EGrantMoneyStat::CritMultiplier, EGrantMoneyStatModifierOp::Additive, 0.5f);
	TestEqual(TEXT("Modifiers build on the default multiplier"), UCombatDamageSubsystem::GetCritMultiplier(Scene.Attacker), 2.5f);
	Result = UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 2.0f);
	TestEqual(TEXT("x2.5"), Result.Damage, 5.0f);
	TestEqual(TEXT("Health follows"), AttackSceneTest::HealthOf(Slime), 10.0f);

	// A null attacker (an attack with no instigator) never crits and still applies.
	Result = UCombatDamageSubsystem::DealDamage(nullptr, Slime, 3.0f);
	TestTrue(TEXT("Applied without an attacker"), Result.bApplied && !Result.bCritical);
	TestEqual(TEXT("Plain damage"), AttackSceneTest::HealthOf(Slime), 7.0f);

	// The killing hit is applied and reported; anything after it is not.
	const int32 ReportsBeforeKill = Report.Count;
	Result = UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 100.0f);
	TestTrue(TEXT("The killing hit counts as applied"), Result.bApplied);
	TestEqual(TEXT("And is reported"), Report.Count, ReportsBeforeKill + 1);

	Result = UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 5.0f);
	TestFalse(TEXT("A dead (removed) target takes nothing"), Result.bApplied);
	TestEqual(TEXT("No report for it"), Report.Count, ReportsBeforeKill + 1);

	Result = UCombatDamageSubsystem::DealDamage(Scene.Attacker, nullptr, 5.0f);
	TestFalse(TEXT("No target: nothing happens"), Result.bApplied);

	// Something with no health at all is not "hit".
	AActor* Rock = Scene.World()->SpawnActor<AActor>();
	Result = UCombatDamageSubsystem::DealDamage(Scene.Attacker, Rock, 5.0f);
	TestFalse(TEXT("A target without health is not applied"), Result.bApplied);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCombatDamageBonusesTest,
	"GrantMoney.Combat.CombatDamage.DamageBonusesFromStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageBonusesTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	float Flat = -1.0f;
	float Percent = -1.0f;
	UCombatDamageSubsystem::GetDamageBonuses(Scene.Attacker, Flat, Percent);
	TestEqual(TEXT("No modifiers: no flat bonus"), Flat, 0.0f);
	TestEqual(TEXT("No modifiers: no percent bonus"), Percent, 0.0f);

	// Two Damage upgrades (+3 each), two Might totems (+10% each), and an unrelated modifier.
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Additive, 3.0f);
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Additive, 3.0f);
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Multiplicative, 0.1f);
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Multiplicative, 0.1f);
	Scene.Stats->AddModifier(EGrantMoneyStat::MoveSpeed, EGrantMoneyStatModifierOp::Additive, 50.0f);

	UCombatDamageSubsystem::GetDamageBonuses(Scene.Attacker, Flat, Percent);
	TestEqual(TEXT("Flat bonuses add up"), Flat, 6.0f);
	TestEqual(TEXT("Percent bonuses add up"), Percent, 0.2f, 0.0001f);

	UCombatDamageSubsystem::GetDamageBonuses(nullptr, Flat, Percent);
	TestTrue(TEXT("No attacker: no bonuses"), Flat == 0.0f && Percent == 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCombatDamageOrbCritTest,
	"GrantMoney.Combat.CombatDamage.OrbHitsUseTheSharedCritRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageOrbCritTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// Every hit crits for triple damage.
	Scene.Stats->SetBaseStat(EGrantMoneyStat::CritChance, 1.0f);
	Scene.Stats->SetBaseStat(EGrantMoneyStat::CritMultiplier, 3.0f);

	int32 CritReports = 0;
	Scene.DamageSubsystem()->OnDamageDealt.AddLambda([&CritReports](AActor*, AActor*, float, bool bCritical, const FVector&)
	{
		CritReports += bCritical ? 1 : 0;
	});

	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(300.0, 0.0, 0.0));

	// An orb fired by the attacker, as the starter weapon fires it: Owner and Instigator are the shooter.
	const FVector Direction(1.0, 0.0, 0.0);
	const FTransform SpawnTransform(Direction.Rotation(), FVector::ZeroVector);
	AMagicOrbProjectile* Orb = Scene.World()->SpawnActorDeferred<AMagicOrbProjectile>(
		AMagicOrbProjectile::StaticClass(), SpawnTransform, Scene.Attacker, Scene.Attacker, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!TestNotNull(TEXT("Orb spawned"), Orb))
	{
		return false;
	}
	Orb->Launch(Direction, 1000.0f, 5.0f, 2.0f);
	Orb->FinishSpawning(SpawnTransform);

	// The orb's own hit rules, with the shooter's crit stats rolled by the shared path.
	TestTrue(TEXT("The orb hits the slime"), Orb->GetAttackHit()->TryHit(Slime) == EGrantMoneyHitResult::Hit);
	TestEqual(TEXT("The slime took triple the orb's damage"), AttackSceneTest::HealthOf(Slime), 15.0f);
	TestEqual(TEXT("Reported as a critical hit"), CritReports, 1);
	return true;
}

#endif
