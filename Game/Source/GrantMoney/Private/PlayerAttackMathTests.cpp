#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "PlayerAttackMath.h"

// Pure rule tests for the SCRUM-X4 attacks: made-up positions, no world. The components that use these
// rules are tested against real enemies in their own files.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathLevelScalingTest,
	"GrantMoney.Combat.PlayerAttackMath.LevelScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathLevelScalingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Level 1 is the base value"), FAttackLevelMath::Scale(10.0f, 3.0f, 1), 10.0f);
	TestEqual(TEXT("Level 3 adds two steps"), FAttackLevelMath::Scale(10.0f, 3.0f, 3), 16.0f);
	TestEqual(TEXT("A negative step shortens (intervals)"), FAttackLevelMath::Scale(4.0f, -0.5f, 4), 2.5f);
	TestEqual(TEXT("Level 0 (locked) reads as the base value, not below it"), FAttackLevelMath::Scale(10.0f, 3.0f, 0), 10.0f);

	TestEqual(TEXT("Counts grow the same way"), FAttackLevelMath::ScaleCount(2, 1, 4), 5);
	TestEqual(TEXT("A cap holds"), FAttackLevelMath::ScaleCount(2, 1, 10, 8), 8);
	TestEqual(TEXT("0 means no cap"), FAttackLevelMath::ScaleCount(2, 1, 10, 0), 11);
	TestEqual(TEXT("Never negative"), FAttackLevelMath::ScaleCount(1, -2, 5), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathIntervalTimerTest,
	"GrantMoney.Combat.PlayerAttackMath.IntervalTimer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathIntervalTimerTest::RunTest(const FString& Parameters)
{
	FAttackIntervalTimer Timer;
	TestTrue(TEXT("A fresh timer is ready"), Timer.IsReady());

	Timer.Restart(1.0f);
	TestFalse(TEXT("Not ready right after a restart"), Timer.IsReady());
	TestFalse(TEXT("Not ready part way"), Timer.Advance(0.6f));
	TestEqual(TEXT("Time left"), Timer.Remaining, 0.4f, 0.0001f);
	TestTrue(TEXT("Ready once the interval has passed"), Timer.Advance(0.5f));
	TestEqual(TEXT("Never below zero"), Timer.Remaining, 0.0f);

	// A ready timer stays ready however long nothing fires: the attack is held, not lost.
	TestTrue(TEXT("Still ready later"), Timer.Advance(5.0f));

	Timer.Restart(-3.0f);
	TestTrue(TEXT("A negative interval counts as zero"), Timer.IsReady());

	Timer.Restart(1.0f);
	TestFalse(TEXT("A negative step does not run time backwards"), Timer.Advance(-10.0f));
	TestEqual(TEXT("...or forwards"), Timer.Remaining, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathHitCooldownsTest,
	"GrantMoney.Combat.PlayerAttackMath.HitCooldowns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathHitCooldownsTest::RunTest(const FString& Parameters)
{
	TAttackHitCooldowns<int32> Cooldowns;
	TestTrue(TEXT("A target never hit can be hit"), Cooldowns.CanHit(7, 0.0));

	Cooldowns.RecordHit(7, 10.0, 0.5);
	TestFalse(TEXT("Not again straight away"), Cooldowns.CanHit(7, 10.0));
	TestFalse(TEXT("Not again part way through the cooldown"), Cooldowns.CanHit(7, 10.4));
	TestTrue(TEXT("Again once the cooldown is over"), Cooldowns.CanHit(7, 10.5));
	TestTrue(TEXT("Another target is not affected"), Cooldowns.CanHit(8, 10.0));

	Cooldowns.RecordHit(8, 10.2, 0.5);
	TestEqual(TEXT("Two targets tracked"), Cooldowns.Num(), 2);

	Cooldowns.Prune(10.55);
	TestEqual(TEXT("Pruning forgets only the one whose cooldown is over"), Cooldowns.Num(), 1);
	TestFalse(TEXT("The other is still cooling down"), Cooldowns.CanHit(8, 10.55));

	Cooldowns.Prune(11.0);
	TestEqual(TEXT("Nothing left to track"), Cooldowns.Num(), 0);

	Cooldowns.RecordHit(9, 1.0, 5.0);
	Cooldowns.Reset();
	TestTrue(TEXT("Reset forgets everything"), Cooldowns.CanHit(9, 1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathGeometryTest,
	"GrantMoney.Combat.PlayerAttackMath.Geometry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathGeometryTest::RunTest(const FString& Parameters)
{
	const FVector A(0.0, 0.0, 0.0);
	const FVector B(400.0, 0.0, 0.0);

	TestEqual(TEXT("Beside the middle of the segment"), FAttackGeometry::DistanceToSegment2D(FVector(200.0, 70.0, 0.0), A, B), 70.0, 0.001);
	TestEqual(TEXT("Beyond the far end: distance to that end"), FAttackGeometry::DistanceToSegment2D(FVector(430.0, 40.0, 0.0), A, B), 50.0, 0.001);
	TestEqual(TEXT("Behind the start: distance to the start"), FAttackGeometry::DistanceToSegment2D(FVector(-30.0, 40.0, 0.0), A, B), 50.0, 0.001);
	TestEqual(TEXT("Height is ignored"), FAttackGeometry::DistanceToSegment2D(FVector(200.0, 70.0, 900.0), A, B), 70.0, 0.001);
	TestEqual(TEXT("A zero-length segment is a point"), FAttackGeometry::DistanceToSegment2D(FVector(30.0, 40.0, 0.0), A, A), 50.0, 0.001);

	// A beam from (0,0,50) to (0,300,50): centred, pointing along +Y, 300 long.
	const FTransform Beam = FAttackGeometry::MakeBeamTransform(FVector(0.0, 0.0, 50.0), FVector(0.0, 300.0, 50.0), 12.0f, 6.0f);
	TestTrue(TEXT("Centred between the ends"), Beam.GetLocation().Equals(FVector(0.0, 150.0, 50.0), 0.001));
	TestTrue(TEXT("Its X axis runs along the line"), Beam.GetRotation().GetAxisX().Equals(FVector(0.0, 1.0, 0.0), 0.001));
	TestTrue(TEXT("Scaled to length, width and height (cube = 100 cm)"), Beam.GetScale3D().Equals(FVector(3.0, 0.12, 0.06), 0.0001));

	// From and To the same: still a valid transform, never a zero scale.
	const FTransform Dot = FAttackGeometry::MakeBeamTransform(A, A, 12.0f, 6.0f);
	TestTrue(TEXT("A zero-length beam still has a positive scale"), Dot.GetScale3D().X > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathOrbitPositionsTest,
	"GrantMoney.Combat.PlayerAttackMath.OrbitPositions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathOrbitPositionsTest::RunTest(const FString& Parameters)
{
	// Three blades, no rotation yet: 0, 120 and 240 degrees.
	TestEqual(TEXT("Blade 0"), FOrbitBladeMath::GetBladeAngle(0, 3, 0.0f), 0.0f, 0.001f);
	TestEqual(TEXT("Blade 1"), FOrbitBladeMath::GetBladeAngle(1, 3, 0.0f), 120.0f, 0.001f);
	TestEqual(TEXT("Blade 2"), FOrbitBladeMath::GetBladeAngle(2, 3, 0.0f), 240.0f, 0.001f);
	TestEqual(TEXT("The phase turns every blade, wrapped into 0..360"), FOrbitBladeMath::GetBladeAngle(2, 3, 200.0f), 80.0f, 0.001f);

	// Four blades at radius 200: every one is 200 from the centre and they are evenly spaced.
	FVector Sum = FVector::ZeroVector;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector Offset = FOrbitBladeMath::GetBladeOffset(Index, 4, 33.0f, 200.0f);
		TestEqual(FString::Printf(TEXT("Blade %d is on the ring"), Index), Offset.Size2D(), 200.0, 0.001);
		TestEqual(FString::Printf(TEXT("Blade %d is flat"), Index), Offset.Z, 0.0);
		Sum += Offset;
	}
	TestTrue(TEXT("Evenly spaced blades balance out around the centre"), Sum.IsNearlyZero(0.001));

	TestTrue(TEXT("Blade 0 at phase 90 is on +Y"), FOrbitBladeMath::GetBladeOffset(0, 1, 90.0f, 100.0f).Equals(FVector(0.0, 100.0, 0.0), 0.001));

	// The ring turns at the given speed and wraps.
	TestEqual(TEXT("Half a second at 180 deg/s is a quarter turn"), FOrbitBladeMath::AdvancePhase(0.0f, 180.0f, 0.5f), 90.0f, 0.001f);
	TestEqual(TEXT("Wraps past 360"), FOrbitBladeMath::AdvancePhase(350.0f, 180.0f, 0.5f), 80.0f, 0.001f);
	TestEqual(TEXT("A negative step does not turn it"), FOrbitBladeMath::AdvancePhase(45.0f, 180.0f, -1.0f), 45.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathOrbitSweepTest,
	"GrantMoney.Combat.PlayerAttackMath.OrbitSweepTouches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathOrbitSweepTest::RunTest(const FString& Parameters)
{
	const FVector Target(200.0, 0.0, 0.0);

	// Blade radius 45 + target radius 30 = touching within 75.
	TestTrue(TEXT("A still blade 70 away touches"), FOrbitBladeMath::SweepTouches(FVector(200.0, 70.0, 0.0), FVector(200.0, 70.0, 0.0), 45.0f, Target, 30.0f));
	TestFalse(TEXT("A still blade 80 away does not"), FOrbitBladeMath::SweepTouches(FVector(200.0, 80.0, 0.0), FVector(200.0, 80.0, 0.0), 45.0f, Target, 30.0f));

	// A long frame: the blade jumps from one side of the enemy to the other. Neither end is touching,
	// the move in between is.
	const FVector Before(200.0, -150.0, 0.0);
	const FVector After(200.0, 150.0, 0.0);
	TestFalse(TEXT("Start of the move is out of reach"), FOrbitBladeMath::SweepTouches(Before, Before, 45.0f, Target, 30.0f));
	TestFalse(TEXT("End of the move is out of reach"), FOrbitBladeMath::SweepTouches(After, After, 45.0f, Target, 30.0f));
	TestTrue(TEXT("The move itself passes through the enemy"), FOrbitBladeMath::SweepTouches(Before, After, 45.0f, Target, 30.0f));

	// Height does not matter: a flyer overhead is cut the same.
	TestTrue(TEXT("A target 170 cm up is still touched"), FOrbitBladeMath::SweepTouches(Before, After, 45.0f, Target + FVector(0.0, 0.0, 170.0), 30.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathShockwaveTest,
	"GrantMoney.Combat.PlayerAttackMath.ShockwaveRadiusOverTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathShockwaveTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Starts at nothing"), FShockwaveMath::GetRadiusAt(0.0f, 0.4f, 400.0f), 0.0f);
	TestEqual(TEXT("Half way out at half time"), FShockwaveMath::GetRadiusAt(0.2f, 0.4f, 400.0f), 200.0f, 0.001f);
	TestEqual(TEXT("Full radius at the end"), FShockwaveMath::GetRadiusAt(0.4f, 0.4f, 400.0f), 400.0f);
	TestEqual(TEXT("Never past the full radius"), FShockwaveMath::GetRadiusAt(2.0f, 0.4f, 400.0f), 400.0f);
	TestEqual(TEXT("Nothing before it starts"), FShockwaveMath::GetRadiusAt(-0.1f, 0.4f, 400.0f), 0.0f);
	TestEqual(TEXT("No expand time: full radius at once"), FShockwaveMath::GetRadiusAt(0.0f, 0.0f, 400.0f), 400.0f);

	// It only ever grows.
	float Previous = 0.0f;
	for (float Time = 0.0f; Time <= 0.5f; Time += 0.02f)
	{
		const float Radius = FShockwaveMath::GetRadiusAt(Time, 0.4f, 400.0f);
		TestTrue(TEXT("The ring never shrinks"), Radius >= Previous);
		Previous = Radius;
	}

	const FVector Origin(100.0, 100.0, 0.0);
	const FVector Target(400.0, 100.0, 250.0);

	// The target's near edge is 300 - 30 = 270 from the centre.
	TestFalse(TEXT("Not reached while the ring is short of its edge"), FShockwaveMath::HasReached(Origin, 260.0f, Target, 30.0f));
	TestTrue(TEXT("Reached when the ring gets to its edge"), FShockwaveMath::HasReached(Origin, 270.0f, Target, 30.0f));
	TestTrue(TEXT("A target standing on the centre is reached at radius 0"), FShockwaveMath::HasReached(Origin, 0.0f, Origin, 30.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathRingSegmentsTest,
	"GrantMoney.Combat.PlayerAttackMath.ShockwaveRingSegments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathRingSegmentsTest::RunTest(const FString& Parameters)
{
	const int32 Count = 12;
	const float Radius = 300.0f;

	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FTransform Segment = FShockwaveMath::GetRingSegmentTransform(Index, Count, Radius, 20.0f, 10.0f);
		const FVector Location = Segment.GetLocation();
		TestEqual(FString::Printf(TEXT("Segment %d sits on the circle"), Index), Location.Size2D(), 300.0, 0.001);

		// Its long axis lies along the circle: at right angles to the line out from the centre.
		const double Along = FVector::DotProduct(Segment.GetRotation().GetAxisX(), Location.GetSafeNormal());
		TestEqual(FString::Printf(TEXT("Segment %d lies along the circle"), Index), Along, 0.0, 0.001);
	}

	// Long enough to meet its neighbours (one side of a 12-sided shape of radius 300 is about 155 cm).
	const FVector Scale = FShockwaveMath::GetRingSegmentTransform(0, Count, Radius, 20.0f, 10.0f).GetScale3D();
	TestTrue(TEXT("Each box spans at least one side of the polygon"), Scale.X * 100.0 >= 2.0 * 300.0 * FMath::Sin(UE_DOUBLE_PI / 12.0));
	TestEqual(TEXT("Band width"), Scale.Y, 0.2, 0.0001);
	TestEqual(TEXT("Band height"), Scale.Z, 0.1, 0.0001);

	// A ring of radius 0 (the first frame) is still a valid transform.
	TestTrue(TEXT("Radius 0 keeps a positive scale"), FShockwaveMath::GetRingSegmentTransform(0, Count, 0.0f, 20.0f, 10.0f).GetScale3D().X > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathChainSelectionTest,
	"GrantMoney.Combat.PlayerAttackMath.ChainSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathChainSelectionTest::RunTest(const FString& Parameters)
{
	const FVector Origin = FVector::ZeroVector;

	// A line of enemies 200 apart, listed out of order so the answer is not "the order given".
	//   index:      0      1      2      3      4
	//   x:        600    200    400    800   2000
	const TArray<FVector> Line = { FVector(600.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0), FVector(400.0, 0.0, 0.0), FVector(800.0, 0.0, 0.0), FVector(2000.0, 0.0, 0.0) };

	const TArray<int32> Chain = FChainLightningMath::SelectChain(Origin, Line, 700.0f, 250.0f, 10);
	TestTrue(TEXT("Nearest first, then each nearest unstruck neighbour"), Chain == TArray<int32>({ 1, 2, 0, 3 }));

	// The enemy at 2000 is 1200 from the last one struck: out of jump range, so the chain stops.
	TestFalse(TEXT("An enemy beyond jump range is never reached"), Chain.Contains(4));

	// The jump limit: 2 jumps = at most 3 enemies.
	TestTrue(TEXT("MaxJumps limits the chain"), FChainLightningMath::SelectChain(Origin, Line, 700.0f, 250.0f, 2) == TArray<int32>({ 1, 2, 0 }));
	TestTrue(TEXT("No jumps: only the first strike"), FChainLightningMath::SelectChain(Origin, Line, 700.0f, 250.0f, 0) == TArray<int32>({ 1 }));

	// Nothing inside the first range: no bolt at all, even though enemies exist.
	TestTrue(TEXT("Nothing in range of the owner: empty"), FChainLightningMath::SelectChain(Origin, Line, 150.0f, 250.0f, 10).IsEmpty());
	TestTrue(TEXT("No candidates: empty"), FChainLightningMath::SelectChain(Origin, TArray<FVector>(), 700.0f, 250.0f, 10).IsEmpty());

	// The first strike uses the first range, the jumps use the jump range: a big first range with a
	// tiny jump range strikes exactly one enemy.
	TestTrue(TEXT("Jump range too short to reach a neighbour"), FChainLightningMath::SelectChain(Origin, Line, 700.0f, 150.0f, 10) == TArray<int32>({ 1 }));

	// No repeats, ever: two enemies close together do not ping the bolt back and forth.
	const TArray<FVector> Pair = { FVector(100.0, 0.0, 0.0), FVector(150.0, 0.0, 0.0) };
	const TArray<int32> PairChain = FChainLightningMath::SelectChain(Origin, Pair, 700.0f, 500.0f, 10);
	TestTrue(TEXT("Two enemies are struck once each, however many jumps are left"), PairChain == TArray<int32>({ 0, 1 }));

	// A jump goes to the enemy nearest the one just struck, not the one nearest the owner.
	//   0 is nearest the owner. From 0, enemy 2 (80 away) is nearer than enemy 1 (150 away),
	//   although 1 is nearer the owner than 2.
	const TArray<FVector> Fork = { FVector(300.0, 0.0, 0.0), FVector(300.0, -150.0, 0.0), FVector(380.0, 0.0, 0.0) };
	TestTrue(TEXT("Jumps measure from the last enemy struck"), FChainLightningMath::SelectChain(Origin, Fork, 700.0f, 400.0f, 1) == TArray<int32>({ 0, 2 }));

	// Distances are on the ground plane: a flyer overhead counts as near.
	const TArray<FVector> Heights = { FVector(300.0, 0.0, 0.0), FVector(100.0, 0.0, 170.0) };
	TestTrue(TEXT("Height does not count toward distance"), FChainLightningMath::SelectChain(Origin, Heights, 700.0f, 400.0f, 0) == TArray<int32>({ 1 }));

	// A tie goes to the earlier candidate, so the result does not depend on chance.
	const TArray<FVector> Tie = { FVector(0.0, 200.0, 0.0), FVector(200.0, 0.0, 0.0) };
	TestTrue(TEXT("Ties keep the earlier candidate"), FChainLightningMath::SelectChain(Origin, Tie, 700.0f, 400.0f, 0) == TArray<int32>({ 0 }));

	TestEqual(TEXT("First target full damage"), FChainLightningMath::GetJumpDamage(20.0f, 0, 0.5f), 20.0f);
	TestEqual(TEXT("Second target one falloff"), FChainLightningMath::GetJumpDamage(20.0f, 1, 0.5f), 10.0f);
	TestEqual(TEXT("Third target two falloffs"), FChainLightningMath::GetJumpDamage(20.0f, 2, 0.5f), 5.0f);
	TestEqual(TEXT("Falloff 1 = no falloff"), FChainLightningMath::GetJumpDamage(20.0f, 4, 1.0f), 20.0f);
	TestEqual(TEXT("A falloff above 1 cannot make jumps stronger"), FChainLightningMath::GetJumpDamage(20.0f, 3, 1.5f), 20.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathDashSweepTest,
	"GrantMoney.Combat.PlayerAttackMath.DashSweepSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathDashSweepTest::RunTest(const FString& Parameters)
{
	// A dash along +X from 0 to 450, striking 100 cm to either side.
	const FVector Start(0.0, 0.0, 0.0);
	const FVector End(450.0, 0.0, 0.0);

	const TArray<FVector> Positions = {
		FVector(200.0, 0.0, 0.0),      // 0: dead on the path
		FVector(300.0, 120.0, 0.0),    // 1: 120 to the side, radius 30: its edge is 90 away, inside 100
		FVector(300.0, -140.0, 0.0),   // 2: 140 to the side, radius 30: edge 110 away, outside
		FVector(520.0, 0.0, 0.0),      // 3: 70 past the end, radius 30: edge 40 from the end, inside
		FVector(-200.0, 0.0, 0.0),     // 4: well behind the start
		FVector(225.0, 60.0, 170.0),   // 5: a flyer over the path
	};
	const TArray<float> Radii = { 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 28.0f };

	TestTrue(TEXT("Everything on or beside the path, nothing else"),
		FDashStrikeMath::SelectSweepTargets(Start, End, 100.0f, Positions, Radii) == TArray<int32>({ 0, 1, 3, 5 }));

	TestTrue(TEXT("No width and no radius: only what is exactly on the line"),
		FDashStrikeMath::SelectSweepTargets(Start, End, 0.0f, Positions, TArray<float>()) == TArray<int32>({ 0 }));

	// A dash that did not move (blocked at once) still hits what the player is standing in.
	TestTrue(TEXT("A zero-length dash hits what is within reach of the spot"), FDashStrikeMath::IsInSweep(Start, Start, 100.0f, FVector(90.0, 0.0, 0.0), 30.0f));
	TestFalse(TEXT("...and nothing further off"), FDashStrikeMath::IsInSweep(Start, Start, 100.0f, FVector(200.0, 0.0, 0.0), 30.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerAttackMathDashKnockTest,
	"GrantMoney.Combat.PlayerAttackMath.DashSideKnock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerAttackMathDashKnockTest::RunTest(const FString& Parameters)
{
	const FVector Forward(1.0, 0.0, 0.0);
	const FVector Player(100.0, 0.0, 0.0);

	// Dashing along +X: +Y is the right-hand side.
	const FVector Right = FDashStrikeMath::ComputeSideKnock(Forward, Player, FVector(150.0, 40.0, 0.0), 500.0f, 200.0f);
	TestTrue(TEXT("An enemy on the right is pushed further right, and up"), Right.Equals(FVector(0.0, 500.0, 200.0), 0.001));

	const FVector Left = FDashStrikeMath::ComputeSideKnock(Forward, Player, FVector(150.0, -40.0, 0.0), 500.0f, 200.0f);
	TestTrue(TEXT("An enemy on the left is pushed further left"), Left.Equals(FVector(0.0, -500.0, 200.0), 0.001));

	const FVector Centre = FDashStrikeMath::ComputeSideKnock(Forward, Player, FVector(300.0, 0.0, 0.0), 500.0f, 200.0f);
	TestTrue(TEXT("Dead centre goes to the right, never straight ahead into the dash"), Centre.Equals(FVector(0.0, 500.0, 200.0), 0.001));

	// The push is always square to the dash, whatever the dash's direction or the vector's length.
	const FVector Diagonal = FDashStrikeMath::ComputeSideKnock(FVector(3.0, 3.0, 9.0), FVector::ZeroVector, FVector(0.0, 100.0, 0.0), 500.0f, 0.0f);
	TestEqual(TEXT("Square to a diagonal dash"), FVector::DotProduct(Diagonal, FVector(1.0, 1.0, 0.0)), 0.0, 0.001);
	TestEqual(TEXT("At the asked speed"), Diagonal.Size(), 500.0, 0.001);
	TestTrue(TEXT("Toward the enemy's side"), Diagonal.Y > 0.0);

	// No direction at all: straight away from the player.
	const FVector Away = FDashStrikeMath::ComputeSideKnock(FVector::ZeroVector, Player, FVector(100.0, -50.0, 0.0), 500.0f, 0.0f);
	TestTrue(TEXT("Without a dash direction the push is straight away"), Away.Equals(FVector(0.0, -500.0, 0.0), 0.001));
	return true;
}

#endif
