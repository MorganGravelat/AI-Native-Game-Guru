#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ChainLightningComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DamageNumberComponent.h"
#include "DashStrikeComponent.h"
#include "Engine/StaticMesh.h"
#include "FlyerEnemy.h"
#include "GrantMoneyPlayerCharacter.h"
#include "OrbitBladesComponent.h"
#include "RunController.h"
#include "ShockwaveComponent.h"
#include "StarterWeaponComponent.h"
#include "Tests/AttackTestScene.h"
#include "Tests/AttackTestTypes.h"
#include "UpgradeComponent.h"

// The shared base of the SCRUM-X4 attacks: level from a stat, when an attack may run, the damage and
// interval formulas and target gathering. UTestAutoAttackComponent is a do-nothing attack that counts
// the calls the base makes.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAutoAttackLevelFromStatTest,
	"GrantMoney.Weapons.AutoAttack.LevelComesFromTheLevelStat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAutoAttackLevelFromStatTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UTestAutoAttackComponent* Attack = Scene.AddAttack<UTestAutoAttackComponent>(0, [](UTestAutoAttackComponent& A)
	{
		A.LevelStat = EGrantMoneyStat::ShockwaveLevel;
		A.MaxLevel = 3;
	});

	// Locked: level 0, not active, and it does not even tick.
	TestEqual(TEXT("Locked by default"), Attack->GetLevel(), 0);
	TestFalse(TEXT("Not unlocked"), Attack->IsUnlocked());
	TestFalse(TEXT("Not active"), Attack->IsAttackActive());
	Scene.Tick(0.1f);
	TestEqual(TEXT("A locked attack never runs"), Attack->TickAttackCount, 0);
	TestEqual(TEXT("...and was never activated"), Attack->ActivatedCount, 0);

	// A modifier on some other attack's level stat changes nothing.
	Scene.Stats->AddModifier(EGrantMoneyStat::OrbitBladesLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	TestEqual(TEXT("Another attack's level stat does not unlock this one"), Attack->GetLevel(), 0);

	// +1 on its own stat (what the upgrade does) unlocks it at once, with no other call.
	const FGrantMoneyStatModifierHandle First = Scene.Stats->AddModifier(EGrantMoneyStat::ShockwaveLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	TestEqual(TEXT("Unlocked at level 1"), Attack->GetLevel(), 1);
	TestTrue(TEXT("Active"), Attack->IsAttackActive());
	TestEqual(TEXT("The level change was reported"), Attack->LevelChangedCount, 1);
	TestTrue(TEXT("From 0 to 1"), Attack->LastOldLevel == 0 && Attack->LastNewLevel == 1);

	Scene.Tick(0.1f);
	TestEqual(TEXT("Activated once"), Attack->ActivatedCount, 1);
	TestTrue(TEXT("Now it runs every tick"), Attack->TickAttackCount >= 4);

	// More picks raise the level, up to MaxLevel and no further.
	for (int32 Pick = 0; Pick < 5; ++Pick)
	{
		Scene.Stats->AddModifier(EGrantMoneyStat::ShockwaveLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	}
	TestEqual(TEXT("Capped at MaxLevel"), Attack->GetLevel(), 3);

	// BaseLevel is where the level starts before any modifier.
	UTestAutoAttackComponent* Starter = Scene.AddAttack<UTestAutoAttackComponent>(2, [](UTestAutoAttackComponent& A)
	{
		A.LevelStat = EGrantMoneyStat::DashStrikeLevel;
	});
	TestEqual(TEXT("A base level makes the owner start with the attack"), Starter->GetLevel(), 2);
	Starter->SetBaseLevel(0);
	TestEqual(TEXT("SetBaseLevel applies straight away"), Starter->GetLevel(), 0);

	// Taking one modifier away lowers the raw level; five remain, so the attack is still at its cap.
	Scene.Stats->RemoveModifier(First);
	TestEqual(TEXT("One level gone: still capped by the five that remain"), Attack->GetLevel(), 3);

	// The unrelated attack: one modifier, removed again, and it is locked and told to stop.
	UTestAutoAttackComponent* Blades = Scene.AddAttack<UTestAutoAttackComponent>(0);
	TestEqual(TEXT("Its stat already has the +1 added earlier"), Blades->GetLevel(), 1);
	Scene.Tick(0.06f);
	TestEqual(TEXT("Activated"), Blades->ActivatedCount, 1);

	for (const FGrantMoneyStatModifier& Modifier : TArray<FGrantMoneyStatModifier>(Scene.Stats->GetModifiers()))
	{
		if (Modifier.Stat == EGrantMoneyStat::OrbitBladesLevel)
		{
			Scene.Stats->RemoveModifier(Modifier.Handle);
		}
	}
	TestEqual(TEXT("Locked again once its level modifier is gone"), Blades->GetLevel(), 0);
	Scene.Tick(0.06f);
	TestEqual(TEXT("Told to stop, so its visuals are hidden"), Blades->DeactivatedCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAutoAttackBlockedTest,
	"GrantMoney.Weapons.AutoAttack.StopsWhenPausedDisabledDeadOrRunOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAutoAttackBlockedTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UTestAutoAttackComponent* Attack = Scene.AddAttack<UTestAutoAttackComponent>(1);
	Scene.Tick(0.1f);
	TestTrue(TEXT("Running"), Attack->IsAttackActive() && Attack->TickAttackCount > 0);
	TestEqual(TEXT("Activated once"), Attack->ActivatedCount, 1);

	// Paused: nothing ticks, so nothing attacks.
	int32 Before = Attack->TickAttackCount;
	Scene.SetPaused(true);
	TestTrue(TEXT("Blocked while paused"), Attack->IsAttackBlocked());
	Scene.Tick(0.2f);
	TestEqual(TEXT("No attack ticks while paused"), Attack->TickAttackCount, Before);
	Scene.SetPaused(false);
	Scene.Tick(0.1f);
	TestTrue(TEXT("Carries on after the pause"), Attack->TickAttackCount > Before);

	// Disabled (GrantMoney.PlayerWeapon 0): it is told to stop, and stays stopped.
	Attack->bEnabled = false;
	Scene.Tick(0.06f);
	TestEqual(TEXT("Deactivated when disabled"), Attack->DeactivatedCount, 1);
	Before = Attack->TickAttackCount;
	Scene.Tick(0.2f);
	TestEqual(TEXT("No attack ticks while disabled"), Attack->TickAttackCount, Before);
	TestEqual(TEXT("The level is kept"), Attack->GetLevel(), 1);

	Attack->bEnabled = true;
	Scene.Tick(0.06f);
	TestEqual(TEXT("Activated again when re-enabled"), Attack->ActivatedCount, 2);

	// The run ends: every attack stops.
	ARunController* Run = Scene.World()->SpawnActor<ARunController>();
	Run->StartRun();
	Scene.Tick(1.1f);
	TestTrue(TEXT("Still active during the run"), Attack->IsAttackActive());
	TestTrue(TEXT("The run is lost"), Run->RequestLoss());
	TestTrue(TEXT("Blocked once the run is over"), Attack->IsAttackBlocked());
	Scene.Tick(0.06f);
	TestEqual(TEXT("Deactivated when the run ended"), Attack->DeactivatedCount, 2);
	Before = Attack->TickAttackCount;
	Scene.Tick(0.2f);
	TestEqual(TEXT("No attack ticks after the run"), Attack->TickAttackCount, Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAutoAttackOwnerDeadTest,
	"GrantMoney.Weapons.AutoAttack.StopsWhenTheOwnerDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAutoAttackOwnerDeadTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UTestAutoAttackComponent* Attack = Scene.AddAttack<UTestAutoAttackComponent>(1);
	Scene.Tick(0.1f);
	TestTrue(TEXT("Running"), Attack->IsAttackActive());

	Scene.AttackerHealth->ApplyDamage(100000.0f);
	TestTrue(TEXT("The owner is dead"), Scene.AttackerHealth->IsDead());
	TestTrue(TEXT("Blocked"), Attack->IsAttackBlocked());

	const int32 Before = Attack->TickAttackCount;
	Scene.Tick(0.2f);
	TestEqual(TEXT("A dead owner attacks nothing"), Attack->TickAttackCount, Before);
	TestEqual(TEXT("Deactivated, so visuals are hidden"), Attack->DeactivatedCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAutoAttackDamageAndIntervalTest,
	"GrantMoney.Weapons.AutoAttack.DamageAndIntervalUseTheOwnersStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAutoAttackDamageAndIntervalTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UTestAutoAttackComponent* Attack = Scene.AddAttack<UTestAutoAttackComponent>(1);
	TestEqual(TEXT("No bonuses: the attack's own damage"), Attack->ComputeDamage(10.0f), 10.0f);
	TestEqual(TEXT("No bonuses: the attack's own interval"), Attack->ComputeInterval(4.0f, 1.0f), 4.0f);

	// Two Damage upgrades (+3 each) and one Might (+10%).
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Additive, 3.0f);
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Additive, 3.0f);
	Scene.Stats->AddModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Multiplicative, 0.1f);

	Attack->DamageBonusShare = 1.0f;
	TestEqual(TEXT("Full share: (10 + 6) x 1.1"), Attack->ComputeDamage(10.0f), 17.6f, 0.001f);
	Attack->DamageBonusShare = 0.5f;
	TestEqual(TEXT("Half share: (10 + 3) x 1.1"), Attack->ComputeDamage(10.0f), 14.3f, 0.001f);
	Attack->DamageBonusShare = 0.0f;
	TestEqual(TEXT("No share: Might still applies, 10 x 1.1"), Attack->ComputeDamage(10.0f), 11.0f, 0.001f);

	// The owner's own Damage base value (if any) is not part of it: only modifiers are bonuses.
	Scene.Stats->SetBaseStat(EGrantMoneyStat::Damage, 50.0f);
	TestEqual(TEXT("A Damage base value on the owner does not leak into the attack"), Attack->ComputeDamage(10.0f), 11.0f, 0.001f);

	// Attack Speed (-8% interval per pick) and Frenzy shorten the interval, down to the minimum.
	Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.08f);
	Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.08f);
	TestEqual(TEXT("Two Attack Speed picks: 4 x 0.84"), Attack->ComputeInterval(4.0f, 1.0f), 3.36f, 0.001f);

	Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.9f);
	TestEqual(TEXT("Never below the minimum"), Attack->ComputeInterval(4.0f, 1.0f), 1.0f);

	// DealDamageTo is ComputeDamage plus the shared path.
	Attack->DamageBonusShare = 1.0f;
	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(200.0, 0.0, 0.0));
	const FCombatDamageResult Result = Attack->DealDamageTo(Slime, 4.0f);
	TestTrue(TEXT("Applied"), Result.bApplied);
	TestEqual(TEXT("(4 + 6) x 1.1 dealt"), Result.Damage, 11.0f, 0.001f);
	TestEqual(TEXT("The slime lost it"), AttackSceneTest::HealthOf(Slime), 19.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAutoAttackGatherTargetsTest,
	"GrantMoney.Weapons.AutoAttack.GathersOnlyEnemiesThatCanBeHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAutoAttackGatherTargetsTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UTestAutoAttackComponent* Attack = Scene.AddAttack<UTestAutoAttackComponent>(1);

	ASlimeEnemy* Living = Scene.SpawnSlime(FVector(200.0, 0.0, 0.0));
	AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(FVector(-200.0, 0.0, 170.0));
	ASlimeEnemy* OnACliff = Scene.SpawnSlime(FVector(0.0, 200.0, 600.0));
	ASlimeEnemy* Emerging = Scene.SpawnSlime(FVector(0.0, -200.0, 0.0));
	Emerging->BeginEmergence();
	ASlimeEnemy* Dying = Scene.SpawnSlime(FVector(300.0, 300.0, 0.0));
	Dying->DeathCleanupDelay = 5.0f;
	Dying->GetHealth()->ApplyDamage(1000.0f);

	TArray<AEnemyBase*> Targets;
	Attack->GatherTargets(Targets);
	TestTrue(TEXT("A living slime is a target"), Targets.Contains(Living));
	TestTrue(TEXT("A flyer overhead is a target"), Targets.Contains(Flyer));
	TestFalse(TEXT("A slime 6 m up a cliff is out of vertical reach"), Targets.Contains(OnACliff));
	TestFalse(TEXT("An emerging enemy cannot be targeted"), Targets.Contains(Emerging));
	TestFalse(TEXT("A dead enemy still in the level cannot be targeted"), Targets.Contains(Dying));
	TestEqual(TEXT("Exactly the two"), Targets.Num(), 2);

	Attack->VerticalReach = 0.0f;
	Attack->GatherTargets(Targets);
	TestTrue(TEXT("Vertical reach 0 means no height limit"), Targets.Contains(OnACliff));

	TestEqual(TEXT("A slime's radius is its capsule radius"), UAutoAttackComponent::GetTargetRadius(Living), 30.0f);
	TestEqual(TEXT("No target: radius 0"), UAutoAttackComponent::GetTargetRadius(nullptr), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAutoAttackVisualsTest,
	"GrantMoney.Weapons.AutoAttack.PlaceholderVisualsAreSafeAndCleanedUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAutoAttackVisualsTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UTestAutoAttackComponent* Attack = Scene.AddAttack<UTestAutoAttackComponent>(1);
	TestNull(TEXT("No mesh assigned: no visual, no crash"), Attack->MakeVisual(nullptr));

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("Engine cube loads"), Cube))
	{
		return false;
	}

	UStaticMeshComponent* Visual = Attack->MakeVisual(Cube);
	if (!TestNotNull(TEXT("A visual is made"), Visual))
	{
		return false;
	}

	TestTrue(TEXT("It belongs to the owner actor"), Visual->GetOwner() == Scene.Attacker);
	TestFalse(TEXT("Hidden until shown"), Visual->IsVisible());
	TestTrue(TEXT("No collision: it can never block or be hit"), Visual->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

	// World space: moving the owner does not drag it along.
	Visual->SetWorldLocation(FVector(500.0, 0.0, 0.0));
	Scene.Attacker->SetActorLocation(FVector(0.0, 900.0, 0.0));
	TestTrue(TEXT("Stays where it was put"), Visual->GetComponentLocation().Equals(FVector(500.0, 0.0, 0.0), 0.01));

	// Removing the attack removes what it made.
	Attack->DestroyComponent();
	TestFalse(TEXT("The visual is removed with the attack"), IsValid(Visual) && Visual->IsRegistered());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAutoAttackPlayerLoadoutTest,
	"GrantMoney.Weapons.AutoAttack.PlayerUnlocksAttacksThroughUpgrades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAutoAttackPlayerLoadoutTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGrantMoneyPlayerCharacter* Player = WorldWrapper.GetTestWorld()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(FVector::ZeroVector), Params);
	if (!TestNotNull(TEXT("Player spawned"), Player))
	{
		return false;
	}

	// The player carries every attack from the start, all locked, and has the crit stats.
	TArray<UAutoAttackComponent*> Attacks = { Player->GetOrbitBlades(), Player->GetShockwave(), Player->GetChainLightning(), Player->GetDashStrike() };
	for (const UAutoAttackComponent* Attack : Attacks)
	{
		if (!TestNotNull(TEXT("The player has the attack component"), Attack))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("%s starts locked"), *Attack->GetName()), Attack->GetLevel(), 0);
	}
	TestNotNull(TEXT("The player has damage numbers"), Player->GetDamageNumbers());
	TestTrue(TEXT("Each attack reads its own level stat"),
		Player->GetOrbitBlades()->LevelStat == EGrantMoneyStat::OrbitBladesLevel && Player->GetShockwave()->LevelStat == EGrantMoneyStat::ShockwaveLevel
		&& Player->GetChainLightning()->LevelStat == EGrantMoneyStat::ChainLightningLevel && Player->GetDashStrike()->LevelStat == EGrantMoneyStat::DashStrikeLevel);

	TestEqual(TEXT("No crit chance to begin with"), UCombatDamageSubsystem::GetCritChance(Player), 0.0f);
	TestEqual(TEXT("Crits double damage"), UCombatDamageSubsystem::GetCritMultiplier(Player), 2.0f);

	// Picking the upgrade is all it takes: no call on the attack component itself.
	UUpgradeComponent* Upgrades = Player->GetUpgradeComponent();
	TestEqual(TEXT("One pick applied"), Upgrades->GrantUpgrade(TEXT("OrbitBlades")), 1);
	TestEqual(TEXT("Orbiting Blades unlocked"), Player->GetOrbitBlades()->GetLevel(), 1);
	TestEqual(TEXT("Nothing else unlocked"), Player->GetShockwave()->GetLevel() + Player->GetChainLightning()->GetLevel() + Player->GetDashStrike()->GetLevel(), 0);

	TestEqual(TEXT("Two more picks"), Upgrades->GrantUpgrade(TEXT("OrbitBlades"), 2), 2);
	TestEqual(TEXT("Level 3"), Player->GetOrbitBlades()->GetLevel(), 3);
	TestEqual(TEXT("Four blades at level 3"), Player->GetOrbitBlades()->GetBladeCount(), 4);

	Upgrades->GrantUpgrade(TEXT("Shockwave"));
	Upgrades->GrantUpgrade(TEXT("ChainLightning"), 2);
	Upgrades->GrantUpgrade(TEXT("DashStrike"), 10);
	TestEqual(TEXT("Shockwave unlocked"), Player->GetShockwave()->GetLevel(), 1);
	TestEqual(TEXT("Chain Lightning at level 2"), Player->GetChainLightning()->GetLevel(), 2);
	TestEqual(TEXT("Dash Strike stops at its stack limit"), Player->GetDashStrike()->GetLevel(), 3);

	Upgrades->GrantUpgrade(TEXT("CritChance"), 2);
	TestEqual(TEXT("Keen Edge adds crit chance"), UCombatDamageSubsystem::GetCritChance(Player), 0.2f, 0.0001f);

	// GrantMoney.PlayerWeapon: everything off, levels kept, then everything back on.
	Player->SetAutoAttacksEnabled(false);
	for (const UAutoAttackComponent* Attack : Attacks)
	{
		TestFalse(FString::Printf(TEXT("%s is switched off"), *Attack->GetName()), Attack->bEnabled || Attack->IsAttackActive());
	}
	TestEqual(TEXT("The orb finds no targets"), Player->GetStarterWeapon()->TargetRange, 0.0f);
	TestEqual(TEXT("Levels are kept while off"), Player->GetOrbitBlades()->GetLevel(), 3);

	Player->SetAutoAttacksEnabled(true);
	TestTrue(TEXT("Back on"), Player->GetOrbitBlades()->IsAttackActive() && Player->GetShockwave()->IsAttackActive());
	TestEqual(TEXT("The orb's range is restored"), Player->GetStarterWeapon()->TargetRange, GetDefault<UStarterWeaponComponent>()->TargetRange);
	return true;
}

#endif
