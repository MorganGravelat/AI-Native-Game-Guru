#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSkyFall.h"
#include "BossSlimeEnemy.h"
#include "Components/CapsuleComponent.h"
#include "Tests/BossTestTypes.h"

// The timing and the numbers of the boss's sky fall. No world.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSkyFallStateTest,
    "GrantMoney.Boss.SkyFall.PhasesRunInOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSkyFallStateTest::RunTest(const FString& Parameters)
{
    FBossSkyFallSettings Settings;
    Settings.RiseSeconds = 1.0f;
    Settings.FallSeconds = 2.0f;
    Settings.BlackoutSeconds = 0.5f;
    Settings.FadeInSeconds = 1.0f;

    FBossSkyFallState State;
    TestTrue(TEXT("Nothing until it begins"), State.Advance(Settings, 5.0f) == EBossSkyFallEvent::None && !State.IsActive());

    State.Begin();
    TestTrue(TEXT("Rising"), State.Advance(Settings, 0.5f) == EBossSkyFallEvent::None && State.IsAway());
    TestEqual(TEXT("Half way up"), State.GetAlpha(Settings), 0.5f, 0.001f);
    TestTrue(TEXT("Falls"), State.Advance(Settings, 0.5f) == EBossSkyFallEvent::FallStarted && State.IsAway());
    TestTrue(TEXT("Blots out the sun"), State.Advance(Settings, 2.0f) == EBossSkyFallEvent::BlackoutStarted && State.IsAway());
    TestTrue(TEXT("Hits"), State.Advance(Settings, 0.5f) == EBossSkyFallEvent::Impact);
    TestFalse(TEXT("Within reach again"), State.IsAway());
    TestTrue(TEXT("Over"), State.Advance(Settings, 1.0f) == EBossSkyFallEvent::Finished && !State.IsActive());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSkyFallDarknessTest,
    "GrantMoney.Boss.SkyFall.DarkensThenComesBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSkyFallDarknessTest::RunTest(const FString& Parameters)
{
    using EPhase = EBossSkyFallPhase;
    TestEqual(TEXT("Normal light while it rises"), FBossSkyFallMath::ComputeLightScale(EPhase::Rising, 1.0f), 1.0f);

    // Through the fall both only ever get darker, without a jump; through the fade they only get lighter.
    float Screen = 0.0f;
    float Light = 1.0f;
    for (int32 Step = 0; Step <= 100; ++Step)
    {
        const float Alpha = Step / 100.0f;
        const float NewScreen = FBossSkyFallMath::ComputeScreenDarkness(EPhase::Falling, Alpha);
        const float NewLight = FBossSkyFallMath::ComputeLightScale(EPhase::Falling, Alpha);
        TestTrue(TEXT("Darker, smoothly"), NewScreen >= Screen && NewScreen - Screen < 0.06f && NewLight <= Light);
        Screen = NewScreen;
        Light = NewLight;
    }
    TestEqual(TEXT("Black as the whistle ends"), Screen, 1.0f, 0.001f);
    TestEqual(TEXT("Stays black"), FBossSkyFallMath::ComputeScreenDarkness(EPhase::Blackout, 0.5f), 1.0f);
    TestEqual(TEXT("Black when it hits"), FBossSkyFallMath::ComputeScreenDarkness(EPhase::FadeIn, 0.0f), 1.0f);
    TestEqual(TEXT("Clear at the end"), FBossSkyFallMath::ComputeScreenDarkness(EPhase::FadeIn, 1.0f), 0.0f, 0.001f);
    TestEqual(TEXT("Full light at the end"), FBossSkyFallMath::ComputeLightScale(EPhase::FadeIn, 1.0f), 1.0f, 0.001f);

    TestEqual(TEXT("The camera is up when the fall begins"), FBossSkyFallMath::ComputeLookUp(EPhase::Falling, 0.0f), 1.0f);
    TestTrue(TEXT("Partly up when the picture comes back, for the rain"), FBossSkyFallMath::ComputeLookUp(EPhase::FadeIn, 0.2f) > 0.2f);
    TestEqual(TEXT("Back to normal at the end"), FBossSkyFallMath::ComputeLookUp(EPhase::FadeIn, 1.0f), 0.0f, 0.001f);
    TestEqual(TEXT("and down with time left to run"), FBossSkyFallMath::ComputeLookUp(EPhase::Falling, 0.6f), 0.0f, 0.001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSkyFallRiseAndRainTest,
    "GrantMoney.Boss.SkyFall.NeverSwellsIntoTheGroundAndRainsOnTheMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSkyFallRiseAndRainTest::RunTest(const FString& Parameters)
{
    const ABossSlimeEnemy* Boss = GetDefault<ABossSlimeEnemy>();
    const double Radius = Boss->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
    for (int32 Step = 0; Step <= 100; ++Step)
    {
        const float Alpha = Step / 100.0f;
        const double Lift = FBossSkyFallMath::ComputeRiseHeight(Alpha, Boss->SkyHeight);
        const double Growth = Radius * (FBossSkyFallMath::ComputeRiseScale(Alpha, Boss->GiantScale) - 1.0);
        TestTrue(TEXT("Its underside never drops below where it stood"), Lift - Growth >= -0.001);
    }
    TestEqual(TEXT("Giant at the top"), FBossSkyFallMath::ComputeRiseScale(1.0f, Boss->GiantScale), static_cast<double>(Boss->GiantScale));

    // In a corner of the map, with far more reach than there is map.
    BossTest::FTestArena Map;
    Map.Init(FIntPoint(0, 0), FIntPoint(19, 19));
    FRandomStream Random(7);
    const TArray<FVector> Points = FBossSkyFallMath::PickRainPoints(Map.Arena, FVector(200.0, 200.0, 0.0), 20, 3000.0f, 32.0f, 250.0f, 400.0f, Random);
    TestEqual(TEXT("All of them"), Points.Num(), 20);
    double Furthest = 0.0;
    for (const FVector& Point : Points)
    {
        TestTrue(TEXT("On the map"), Map.Arena.IsFootprintPlayable(Point, 32.0f));
        Furthest = FMath::Max(Furthest, FVector::Dist2D(Point, Points[0]));
        TestTrue(TEXT("Not on top of the player"), FVector::Dist2D(Point, FVector(200.0, 200.0, 0.0)) >= 399.0);
        for (const FVector& Other : Points)
        {
            TestTrue(TEXT("Spaced out"), &Other == &Point || FVector::Dist2D(Point, Other) >= 150.0);
        }
    }
    TestTrue(TEXT("Spread around"), Furthest > 800.0);
    TestEqual(TEXT("No map: still all of them"), FBossSkyFallMath::PickRainPoints(FSpawnArena(), FVector::ZeroVector, 5, 1000.0f, 32.0f, 100.0f, 0.0f, Random).Num(), 5);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
