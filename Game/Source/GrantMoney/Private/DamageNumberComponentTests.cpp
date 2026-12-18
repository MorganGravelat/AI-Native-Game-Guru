#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/TextRenderComponent.h"
#include "DamageNumberComponent.h"
#include "Tests/AttackTestScene.h"

// Floating damage numbers: the pure text / motion rules, then the component against the shared damage
// path. What the numbers look like on screen is checked in the Editor.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDamageNumberMathTest,
	"GrantMoney.Combat.DamageNumbers.TextAndMotionRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDamageNumberMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Whole damage"), FDamageNumberMath::FormatDamage(12.0f, false), FString(TEXT("12")));
	TestEqual(TEXT("Rounded to the nearest whole number"), FDamageNumberMath::FormatDamage(9.9f, false), FString(TEXT("10")));
	TestEqual(TEXT("A crit is marked"), FDamageNumberMath::FormatDamage(24.0f, true), FString(TEXT("24!")));
	TestEqual(TEXT("A small hit never reads 0"), FDamageNumberMath::FormatDamage(0.2f, false), FString(TEXT("1")));
	TestEqual(TEXT("No damage reads 0"), FDamageNumberMath::FormatDamage(0.0f, false), FString(TEXT("0")));

	// Floats up, fast at first, and stops at the rise distance.
	TestEqual(TEXT("Starts where it was put"), FDamageNumberMath::GetRiseAt(0.0f, 80.0f), 0.0f);
	TestEqual(TEXT("Ends RiseDistance up"), FDamageNumberMath::GetRiseAt(1.0f, 80.0f), 80.0f);
	TestTrue(TEXT("More than half way up at half time (ease out)"), FDamageNumberMath::GetRiseAt(0.5f, 80.0f) > 40.0f);
	TestEqual(TEXT("Never past the end"), FDamageNumberMath::GetRiseAt(3.0f, 80.0f), 80.0f);

	float Previous = -1.0f;
	for (float Alpha = 0.0f; Alpha <= 1.0f; Alpha += 0.05f)
	{
		const float Rise = FDamageNumberMath::GetRiseAt(Alpha, 80.0f);
		TestTrue(TEXT("Only ever rises"), Rise >= Previous);
		Previous = Rise;
	}

	// Pops in oversized, settles to full size, shrinks away at the end.
	TestTrue(TEXT("Oversized as it appears"), FDamageNumberMath::GetScaleAt(0.0f) > 1.0f);
	TestEqual(TEXT("Full size in the middle of its life"), FDamageNumberMath::GetScaleAt(0.4f), 1.0f);
	TestTrue(TEXT("Smaller at the end"), FDamageNumberMath::GetScaleAt(1.0f) < 1.0f && FDamageNumberMath::GetScaleAt(1.0f) > 0.0f);

	// Faces the camera: its readable (+X) side points back along the view direction.
	const FRotator Camera(-55.0, 30.0, 0.0);
	const FVector TextForward = FDamageNumberMath::GetFacingRotation(Camera).Vector();
	TestTrue(TEXT("Text faces back at the camera"), TextForward.Equals(-Camera.Vector(), 0.001));
	TestEqual(TEXT("Never rolled"), FDamageNumberMath::GetFacingRotation(Camera).Roll, 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDamageNumberComponentShowsHitsTest,
	"GrantMoney.Combat.DamageNumbers.ShowsTheOwnersHitsAndMarksCrits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDamageNumberComponentShowsHitsTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UDamageNumberComponent* Numbers = NewObject<UDamageNumberComponent>(Scene.Attacker);
	Numbers->HorizontalJitter = 0.0f;
	Numbers->LifetimeSeconds = 0.6f;
	Numbers->RiseDistance = 90.0f;
	Numbers->RegisterComponent();

	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(300.0, 0.0, 0.0));
	TestEqual(TEXT("Nothing showing yet"), Numbers->GetActiveNumberCount(), 0);

	// The owner's hit, through the shared damage path, pops a number above the slime.
	UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 7.0f);
	TestEqual(TEXT("One number for the owner's hit"), Numbers->GetActiveNumberCount(), 1);

	ADamageNumber* Normal = nullptr;
	for (TActorIterator<ADamageNumber> It(Scene.World()); It; ++It)
	{
		Normal = *It;
	}
	if (!TestNotNull(TEXT("The number exists in the world"), Normal))
	{
		return false;
	}

	TestEqual(TEXT("It reads the damage dealt"), Normal->GetTextComponent()->Text.ToString(), FString(TEXT("7")));
	TestTrue(TEXT("Normal hits use the normal colour"), Normal->GetTextComponent()->TextRenderColor == Numbers->NormalColor);
	TestEqual(TEXT("...and the normal size"), Normal->GetBaseWorldSize(), Numbers->NormalSize);
	TestTrue(TEXT("It starts above the slime"), Normal->GetActorLocation().Z > Slime->GetActorLocation().Z + 30.0 && FMath::IsNearlyEqual(Normal->GetActorLocation().X, 300.0, 1.0));
	TestTrue(TEXT("It is visible"), Normal->GetTextComponent()->IsVisible());

	// It floats up...
	const double StartZ = Normal->GetActorLocation().Z;
	Scene.Tick(0.3f);
	TestTrue(TEXT("It floats upward"), Normal->GetActorLocation().Z > StartZ + 40.0);
	TestTrue(TEXT("Still showing at half its life"), Normal->IsPlaying());

	// ...and is gone after its lifetime, hidden and waiting to be reused rather than destroyed.
	Scene.Tick(0.4f);
	TestFalse(TEXT("Finished after its lifetime"), Normal->IsPlaying());
	TestFalse(TEXT("Hidden"), Normal->GetTextComponent()->IsVisible());
	TestEqual(TEXT("Nothing showing"), Numbers->GetActiveNumberCount(), 0);
	TestEqual(TEXT("Kept in the pool"), Numbers->GetPooledNumberCount(), 1);

	// A critical hit: bigger, yellow, marked, and it reuses the pooled number.
	Scene.Stats->SetBaseStat(EGrantMoneyStat::CritChance, 1.0f);
	UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 4.0f);
	TestEqual(TEXT("The pooled number was reused"), Numbers->GetPooledNumberCount(), 1);
	TestEqual(TEXT("A crit reads its doubled damage with a mark"), Normal->GetTextComponent()->Text.ToString(), FString(TEXT("8!")));
	TestTrue(TEXT("A crit uses the crit colour"), Normal->GetTextComponent()->TextRenderColor == Numbers->CriticalColor);
	TestEqual(TEXT("...and the crit size"), Normal->GetBaseWorldSize(), Numbers->CriticalSize);
	TestTrue(TEXT("The crit number is the bigger one"), Numbers->CriticalSize > Numbers->NormalSize);

	// Somebody else's hit shows nothing here.
	AActor* Stranger = Scene.World()->SpawnActor<AActor>();
	const int32 Before = Numbers->GetActiveNumberCount();
	UCombatDamageSubsystem::DealDamage(Stranger, Slime, 3.0f);
	UCombatDamageSubsystem::DealDamage(nullptr, Slime, 3.0f);
	TestEqual(TEXT("Hits by anyone else are ignored"), Numbers->GetActiveNumberCount(), Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDamageNumberComponentToggleAndPoolTest,
	"GrantMoney.Combat.DamageNumbers.ToggleAndPoolLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDamageNumberComponentToggleAndPoolTest::RunTest(const FString& Parameters)
{
	AttackSceneTest::FScene Scene;
	if (!Scene.Create(*this))
	{
		return false;
	}

	UDamageNumberComponent* Numbers = NewObject<UDamageNumberComponent>(Scene.Attacker);
	Numbers->MaxActiveNumbers = 3;
	Numbers->LifetimeSeconds = 5.0f;
	Numbers->RegisterComponent();

	// Five hits with room for three numbers: three actors, the oldest reused for the extra two.
	for (int32 Index = 0; Index < 5; ++Index)
	{
		TestNotNull(TEXT("A number is shown"), Numbers->ShowNumber(FVector(100.0 * Index, 0.0, 100.0), 10.0f + Index, false));
		Scene.Tick(0.1f);
	}
	TestEqual(TEXT("Never more actors than the limit"), Numbers->GetPooledNumberCount(), 3);
	TestEqual(TEXT("All three are showing"), Numbers->GetActiveNumberCount(), 3);

	int32 InWorld = 0;
	bool bLatestShown = false;
	for (TActorIterator<ADamageNumber> It(Scene.World()); It; ++It)
	{
		++InWorld;
		bLatestShown |= It->GetTextComponent()->Text.ToString() == TEXT("14");
	}
	TestEqual(TEXT("Three number actors in the world"), InWorld, 3);
	TestTrue(TEXT("The newest hit is on screen"), bLatestShown);

	// Too weak to bother with.
	TestNull(TEXT("A hit below the minimum shows nothing"), Numbers->ShowNumber(FVector::ZeroVector, 0.1f, false));

	// Switched off (GrantMoney.DamageNumbers 0): the ones on screen vanish and no new ones appear.
	Numbers->SetShowDamageNumbers(false);
	TestEqual(TEXT("Switching off clears the screen"), Numbers->GetActiveNumberCount(), 0);
	TestNull(TEXT("Nothing is shown while off"), Numbers->ShowNumber(FVector::ZeroVector, 50.0f, true));

	ASlimeEnemy* Slime = Scene.SpawnSlime(FVector(300.0, 0.0, 0.0));
	UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 5.0f);
	TestEqual(TEXT("The damage still lands"), AttackSceneTest::HealthOf(Slime), 25.0f);
	TestEqual(TEXT("...with no number"), Numbers->GetActiveNumberCount(), 0);

	Numbers->SetShowDamageNumbers(true);
	UCombatDamageSubsystem::DealDamage(Scene.Attacker, Slime, 5.0f);
	TestEqual(TEXT("Back on: numbers again"), Numbers->GetActiveNumberCount(), 1);

	// Removing the component removes its numbers from the world.
	Numbers->DestroyComponent();
	int32 Remaining = 0;
	for (TActorIterator<ADamageNumber> It(Scene.World()); It; ++It)
	{
		Remaining += It->IsActorBeingDestroyed() ? 0 : 1;
	}
	TestEqual(TEXT("No number actors are left behind"), Remaining, 0);
	return true;
}

#endif
