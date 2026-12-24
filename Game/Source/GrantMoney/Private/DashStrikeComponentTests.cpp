#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSlimeEnemy.h"
#include "DashComponent.h"
#include "DashStrikeComponent.h"
#include "FlyerEnemy.h"
#include "Tests/AttackTestScene.h"

// The dash strike against real (frozen) enemies. The stand-in player is moved by hand along +X, the way
// a dash would carry it, with BeginStrike / EndStrike called as UDashComponent's events would. The dash
// itself (distance, cooldown, walls) is covered in DashComponentTests.

namespace
{
	void ConfigureStrike(UDashStrikeComponent& Strike)
	{
		Strike.Damage = 18.0f;
		Strike.DamagePerLevel = 8.0f;
		Strike.StrikeHalfWidth = 110.0f;
		Strike.KnockSideSpeed = 500.0f;
		Strike.KnockUpSpeed = 220.0f;
		Strike.StreakFadeSeconds = 0.2f;
	}

	// Carries the attacker from its current spot to X = EndX in Steps equal moves, one world tick each.
	void DashAlongX(AttackSceneTest::FScene& Scene, double EndX, int32 Steps)
	{
		const FVector Start = Scene.Attacker->GetActorLocation();
		for (int32 Index = 1; Index <= Steps; ++Index)
		{
			const double Alpha = static_cast<double>(Index) / static_cast<double>(Steps);
			Scene.Attacker->SetActorLocation(FVector(FMath::Lerp(Start.X, EndX, Alpha), Start.Y, Start.Z));
			Scene.Tick(AttackSceneTest::Step);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDashStrikeDefaultsTest,
	"GrantMoney.Weapons.DashStrike.DefaultsAndLevelScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashStrikeDefaultsTest::RunTest(const FString& Parameters)
{
	const UDashStrikeComponent* Defaults = GetDefault<UDashStrikeComponent>();
	TestTrue(TEXT("Reads the Dash Strike level stat"), Defaults->LevelStat == EGrantMoneyStat::DashStrikeLevel);
	TestEqual(TEXT("Locked by default"), Defaults->BaseLevel, 0);
	TestEqual(TEXT("Three levels"), Defaults->MaxLevel, 3);
	TestEqual(TEXT("Damage"), Defaults->Damage, 18.0f);
	TestEqual(TEXT("Half width"), Defaults->StrikeHalfWidth, 110.0f);
	TestNotNull(TEXT("Has a placeholder streak mesh"), Defaults->StreakMesh.Get());

	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UDashStrikeComponent* Strike = Scene.AddAttack<UDashStrikeComponent>(1);
	TestEqual(TEXT("Level 1 damage"), Strike->GetStrikeDamage(), 18.0f);
	Strike->SetBaseLevel(3);
	TestEqual(TEXT("Level 3 damage: two steps of 8"), Strike->GetStrikeDamage(), 34.0f);
	Strike->SetBaseLevel(9);
	TestEqual(TEXT("Capped at level 3"), Strike->GetLevel(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDashStrikeHitsAlongThePathTest,
	"GrantMoney.Weapons.DashStrike.HitsEnemiesOnThePathOnceAndKnocksThemAside",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashStrikeHitsAlongThePathTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// The dash runs along +X from 0 to 450. Slime radius 30, strike half width 110: a slime's centre can
	// be up to 140 from the line.
	ASlimeEnemy* OnPath = Scene.SpawnSlime(FVector(200.0, 0.0, 0.0));
	ASlimeEnemy* RightSide = Scene.SpawnSlime(FVector(300.0, 120.0, 0.0));
	ASlimeEnemy* LeftSide = Scene.SpawnSlime(FVector(350.0, -100.0, 0.0));
	ASlimeEnemy* TooFarAside = Scene.SpawnSlime(FVector(300.0, -180.0, 0.0));
	ASlimeEnemy* Behind = Scene.SpawnSlime(FVector(-250.0, 0.0, 0.0));
	ASlimeEnemy* PastTheEnd = Scene.SpawnSlime(FVector(700.0, 0.0, 0.0));
	AFlyerEnemy* Flyer = Scene.SpawnEnemy<AFlyerEnemy>(FVector(150.0, 50.0, 170.0));
	ABossSlimeEnemy* Boss = Scene.SpawnEnemy<ABossSlimeEnemy>(FVector(100.0, -180.0, 0.0));
	if (!TestNotNull(TEXT("Flyer spawned"), Flyer) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		return false;
	}
	// The flyer and (on the second dash) the slime on the path die. Keeping the bodies in the level lets
	// the test read them afterwards.
	Flyer->DeathCleanupDelay = 60.0f;
	OnPath->DeathCleanupDelay = 60.0f;
	const float BossHealth = AttackSceneTest::HealthOf(Boss);

	UDashStrikeComponent* Strike = Scene.AddAttack<UDashStrikeComponent>(1, &ConfigureStrike);
	Scene.Tick(0.02f);

	Strike->BeginStrike(FVector(1.0, 0.0, 0.0));
	TestTrue(TEXT("Striking"), Strike->IsStriking());
	TestEqual(TEXT("Nothing is within reach of the starting spot"), Strike->GetHitCountThisDash(), 0);

	// Nine ticks of 50 cm: every enemy on the path is swept over for several ticks in a row.
	DashAlongX(Scene, 450.0, 9);
	TestTrue(TEXT("A streak is drawn along the path during the dash"), Strike->IsStreakVisible());
	Strike->EndStrike();
	TestFalse(TEXT("No longer striking"), Strike->IsStriking());

	// Hit exactly once each, however many ticks the dash spent beside them.
	TestEqual(TEXT("The slime on the path"), AttackSceneTest::HealthOf(OnPath), 12.0f);
	TestEqual(TEXT("The slime brushed on the right"), AttackSceneTest::HealthOf(RightSide), 12.0f);
	TestEqual(TEXT("The slime brushed on the left"), AttackSceneTest::HealthOf(LeftSide), 12.0f);
	TestTrue(TEXT("The flyer over the path"), Flyer->GetHealth()->IsDead());
	TestEqual(TEXT("The boss beside the path (its edge is 90 cm from the line)"), AttackSceneTest::HealthOf(Boss), BossHealth - 18.0f);

	TestEqual(TEXT("Too far to the side: untouched"), AttackSceneTest::HealthOf(TooFarAside), 30.0f);
	TestEqual(TEXT("Behind the start: untouched"), AttackSceneTest::HealthOf(Behind), 30.0f);
	TestEqual(TEXT("Beyond where the dash stopped: untouched"), AttackSceneTest::HealthOf(PastTheEnd), 30.0f);
	TestEqual(TEXT("Five enemies hit by this dash"), Strike->GetHitCountThisDash(), 5);

	// Knocked sideways, off the dash's line, each to its own side; dead centre goes right. Not the boss.
	TestTrue(TEXT("Right-hand slime pushed right"), AttackSceneTest::PendingLaunchOf(RightSide).Equals(FVector(0.0, 500.0, 220.0), 0.5));
	TestTrue(TEXT("Left-hand slime pushed left"), AttackSceneTest::PendingLaunchOf(LeftSide).Equals(FVector(0.0, -500.0, 220.0), 0.5));
	TestTrue(TEXT("The slime dead ahead is pushed aside, not along the dash"), AttackSceneTest::PendingLaunchOf(OnPath).Equals(FVector(0.0, 500.0, 220.0), 0.5));
	TestTrue(TEXT("The boss is hurt but not moved"), AttackSceneTest::PendingLaunchOf(Boss).IsNearlyZero());

	// The streak fades out after the dash.
	Scene.Tick(0.1f);
	TestTrue(TEXT("The streak is still fading"), Strike->IsStreakVisible());
	Scene.Tick(0.2f);
	TestFalse(TEXT("The streak is gone"), Strike->IsStreakVisible());

	// Walking (no dash) through the same enemies does nothing.
	DashAlongX(Scene, 0.0, 9);
	TestEqual(TEXT("Moving without a dash hurts nobody"), AttackSceneTest::HealthOf(OnPath), 12.0f);

	// The next dash hits them again: "once" is per dash.
	Strike->BeginStrike(FVector(1.0, 0.0, 0.0));
	DashAlongX(Scene, 450.0, 3);
	Strike->EndStrike();
	TestTrue(TEXT("A second dash kills the slime on the path (12 - 18)"), OnPath->GetHealth()->IsDead());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDashStrikeLockedTest,
	"GrantMoney.Weapons.DashStrike.DoesNothingUntilUnlockedAndListensToTheDash",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDashStrikeLockedTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	// A real dash component on the stand-in player, added first so the strike finds it in BeginPlay. It
	// is never asked to dash here; its events are fired by hand.
	UDashComponent* Dash = NewObject<UDashComponent>(Scene.Attacker);
	Dash->RegisterComponent();

	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(200.0, 0.0, 0.0));
	Slime->DeathCleanupDelay = 60.0f;
	UDashStrikeComponent* Strike = Scene.AddAttack<UDashStrikeComponent>(0, &ConfigureStrike);

	// Locked: a dash is just a dash.
	Dash->OnDashStarted.Broadcast(FVector(1.0, 0.0, 0.0));
	TestFalse(TEXT("Locked: the dash does not start a strike"), Strike->IsStriking());
	DashAlongX(Scene, 450.0, 5);
	Dash->OnDashEnded.Broadcast();
	TestEqual(TEXT("Locked: nobody is hurt"), AttackSceneTest::HealthOf(Slime), 30.0f);
	TestFalse(TEXT("Locked: no streak"), Strike->IsStreakVisible());

	// The Dash Strike upgrade's stat modifier unlocks it. Now the dash's own events drive the strike.
	Scene.Stats->AddModifier(EGrantMoneyStat::DashStrikeLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	Scene.Attacker->SetActorLocation(FVector::ZeroVector);
	Scene.Tick(0.02f);

	Dash->OnDashStarted.Broadcast(FVector(1.0, 0.0, 0.0));
	TestTrue(TEXT("Unlocked: the dash starts a strike"), Strike->IsStriking());

	// The dash ends before this component ticks again: the last stretch is still checked.
	Scene.Attacker->SetActorLocation(FVector(450.0, 0.0, 0.0));
	Dash->OnDashEnded.Broadcast();
	TestFalse(TEXT("The dash ending ends the strike"), Strike->IsStriking());
	TestEqual(TEXT("The slime on the path was hit, even with no tick in between"), AttackSceneTest::HealthOf(Slime), 12.0f);

	// Level 2 hits harder.
	Scene.Stats->AddModifier(EGrantMoneyStat::DashStrikeLevel, EGrantMoneyStatModifierOp::Additive, 1.0f);
	Scene.Attacker->SetActorLocation(FVector::ZeroVector);
	Dash->OnDashStarted.Broadcast(FVector(1.0, 0.0, 0.0));
	Scene.Attacker->SetActorLocation(FVector(450.0, 0.0, 0.0));
	Dash->OnDashEnded.Broadcast();
	TestTrue(TEXT("Level 2 does 26: enough to finish the slime"), Slime->GetHealth()->IsDead());

	// Switched off mid-dash: the strike stops.
	Scene.Attacker->SetActorLocation(FVector::ZeroVector);
	Dash->OnDashStarted.Broadcast(FVector(1.0, 0.0, 0.0));
	TestTrue(TEXT("Striking again"), Strike->IsStriking());
	Strike->bEnabled = false;
	Scene.Tick(0.04f);
	TestFalse(TEXT("Disabling the attack stops the strike"), Strike->IsStriking());
	TestFalse(TEXT("...and removes the streak"), Strike->IsStreakVisible());
	return true;
}

#endif
