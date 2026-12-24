#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BossSlimeFragment.h"
#include "BossSummons.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "EnemyEmergenceComponent.h"
#include "GroundTelegraphAttack.h"
#include "MapCameraPawn.h"
#include "SkyLightingActor.h"
#include "Tests/BossTestTypes.h"
#include "Tests/EnemyRosterTestScene.h"

// The boss's sky fall and what comes out of it, in a ticking test world with a floor: the whole move, every way it
// can be dodged or cut short, the mini slimes and the half boss three of them become.

namespace BossSkyTest
{
    constexpr float Frame = 0.02f;

    struct FSkyScene : RosterTest::FScene
    {
        ATestBossSlime* Boss = nullptr;
        AActor* Victim = nullptr;
        ASkyLightingActor* Sky = nullptr;

        // A boss that only does what the test asks of it, a victim 600 cm away, and the level's sky.
        bool Setup(FAutomationTestBase& Test)
        {
            if (!Create(Test))
            {
                return false;
            }

            Victim = AddVictim(FVector(1500.0, 1500.0, 88.0));
            Boss = SpawnEnemy<ATestBossSlime>(FVector(900.0, 1500.0, 90.0), Victim);

            // The game mode has already put the default sky in.
            const TArray<ASkyLightingActor*> Skies = ActorsOfClass<ASkyLightingActor>();
            Sky = Skies.IsEmpty() ? World()->SpawnActor<ASkyLightingActor>() : Skies[0];
            if (!Test.TestNotNull(TEXT("Boss spawned"), Boss) || !Test.TestNotNull(TEXT("Sky spawned"), Sky))
            {
                return false;
            }

            Boss->TestTarget = Victim;
            Boss->LungeTriggerRange = 0.0f;
            Boss->bCanSlam = false;
            Boss->MoveSpeed = 0.0f;
            return true;
        }

        bool TickUntil(TFunctionRef<bool()> Done, float Seconds)
        {
            for (float Elapsed = 0.0f; Elapsed < Seconds && !Done(); Elapsed += Frame)
            {
                WorldWrapper.TickTestWorld(Frame);
            }
            return Done();
        }

        bool TickToPhase(EBossSkyFallPhase Phase)
        {
            return TickUntil([this, Phase]() { return Boss->GetSkyFallState().Phase == Phase; }, 10.0f);
        }

        // A mini slime made the way the boss makes them, standing at a spot, that never merges by itself.
        ABossMiniSlime* AddMini(const FVector& GroundPoint)
        {
            ABossMiniSlime* Mini = Cast<ABossMiniSlime>(Boss->SpawnCopy(ABossMiniSlime::StaticClass(), GroundPoint));
            if (Mini)
            {
                Mini->MergeChance = 0.0f;
                Mini->LungeTriggerRange = 0.0f;
                Mini->MoveSpeed = 0.0f;
                Mini->SetTargetOverride(Victim);
            }
            return Mini;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSkyFallWholeMoveTest,
    "GrantMoney.Boss.SkyFall.AtHalfHealthItFallsFromTheSkyOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSkyFallWholeMoveTest::RunTest(const FString& Parameters)
{
    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }
    ATestBossSlime* Boss = Scene.Boss;
    UHealthComponent* Health = Boss->GetHealth();
    const float FullSun = Scene.Sky->GetSun()->Intensity;
    const float FullSkyLight = Scene.Sky->GetSkyLight()->Intensity;

    Scene.Tick(0.2f);
    Health->ApplyDamage(Health->GetMaxHealth() * 0.45f);
    Scene.Tick(0.2f);
    TestFalse(TEXT("Not yet at 55%"), Boss->GetSkyFallState().IsActive());

    Health->ApplyDamage(Health->GetMaxHealth() * 0.06f);
    TestTrue(TEXT("Below half it takes off"), Scene.TickToPhase(EBossSkyFallPhase::Rising));
    const float HealthAtStart = Health->GetHealth();
    TestFalse(TEXT("Out of reach"), Boss->CanBeTargeted() || Boss->GetActorEnableCollision());
    TestEqual(TEXT("and cannot be hurt"), Health->ApplyDamage(500.0f), 0.0f);

    TestTrue(TEXT("Falls"), Scene.TickToPhase(EBossSkyFallPhase::Falling));
    Scene.Tick(0.1f);
    TestTrue(TEXT("Giant"), Boss->GetActorScale3D().X > 20.0);
    TestTrue(TEXT("High up"), Boss->GetActorLocation().Z > 10000.0);
    TestTrue(TEXT("Still nearly upright: it does not snap"), Boss->GetActorForwardVector().Z > -0.3);

    // It tilts over a little at a time, and drifts over the player without a jump.
    double LastZ = Boss->GetActorForwardVector().Z;
    FVector LastPlace = Boss->GetActorLocation();
    double BiggestTurn = 0.0;
    double BiggestJump = 0.0;
    for (float Elapsed = 0.0f; Elapsed < Boss->SkyTiltSeconds; Elapsed += BossSkyTest::Frame)
    {
        Scene.WorldWrapper.TickTestWorld(BossSkyTest::Frame);
        BiggestTurn = FMath::Max(BiggestTurn, FMath::Abs(Boss->GetActorForwardVector().Z - LastZ));
        BiggestJump = FMath::Max(BiggestJump, FVector::Dist2D(Boss->GetActorLocation(), LastPlace));
        LastZ = Boss->GetActorForwardVector().Z;
        LastPlace = Boss->GetActorLocation();
    }
    TestTrue(FString::Printf(TEXT("Smoothly (largest step %.3f, %.0f cm)"), BiggestTurn, BiggestJump), BiggestTurn < 0.06 && BiggestJump < 40.0);
    TestTrue(TEXT("Face down in the end"), Boss->GetActorForwardVector().Z < -0.99);
    TestTrue(TEXT("Right above the player"), FVector::Dist2D(Boss->GetActorLocation(), Boss->GetSkyLandingPoint()) < 1.0);
    TestTrue(TEXT("On the player"), FVector::Dist2D(Boss->GetSkyLandingPoint(), Scene.Victim->GetActorLocation()) < 1.0);
    TestNotNull(TEXT("The spot is marked"), Boss->GetActiveTelegraph());

    TestTrue(TEXT("Blackout"), Scene.TickToPhase(EBossSkyFallPhase::Blackout));
    Scene.Tick(0.04f);
    TestEqual(TEXT("One sky in the level"), Scene.ActorsOfClass<ASkyLightingActor>().Num(), 1);
    TestTrue(FString::Printf(TEXT("The sun is dark (%.3f of %.3f)"), Scene.Sky->GetSun()->Intensity, FullSun), Scene.Sky->GetSun()->Intensity < FullSun * 0.2f);
    TestTrue(FString::Printf(TEXT("The ambient light is dark (%.3f of %.3f)"), Scene.Sky->GetSkyLight()->Intensity, FullSkyLight), Scene.Sky->GetSkyLight()->Intensity < FullSkyLight * 0.2f);
    TestEqual(TEXT("Nothing hurts a player who cannot see"), RosterTest::FScene::HealthOf(Scene.Victim)->ApplyDamage(10.0f), 0.0f);

    TestTrue(TEXT("Impact"), Scene.TickToPhase(EBossSkyFallPhase::FadeIn));
    TestEqual(TEXT("It hurts a player still standing there, once"), RosterTest::FScene::HealthOf(Scene.Victim)->GetHealth(), 100.0f - Boss->SkyImpactDamage);
    TestTrue(TEXT("The big boss is gone"), Boss->IsSwarmPhase() && Boss->IsHidden() && !Boss->GetActorEnableCollision());
    TestEqual(TEXT("The first wave is on its way"), Boss->GetSwarm().Num(), Boss->MiniCount);
    int32 InTheAir = 0;
    for (const ABossMiniSlime* Mini : Scene.ActorsOfClass<ABossMiniSlime>())
    {
        InTheAir += !Mini->IsHidden() && Mini->GetActorLocation().Z > 1000.0 ? 1 : 0;
    }
    TestTrue(FString::Printf(TEXT("Some can be seen coming down already (%d)"), InTheAir), InTheAir >= 5);

    TestTrue(TEXT("Over"), Scene.TickToPhase(EBossSkyFallPhase::None));
    TestEqual(TEXT("Sun back exactly"), Scene.Sky->GetSun()->Intensity, FullSun);
    TestEqual(TEXT("Ambient light back exactly"), Scene.Sky->GetSkyLight()->Intensity, FullSkyLight);
    TestTrue(TEXT("The big boss does not come back"), Boss->IsHidden() && !Boss->CanBeTargeted());
    TestEqual(TEXT("Its health bar is where it was"), Health->GetHealth(), HealthAtStart);
    TestFalse(TEXT("The player can be hurt again"), RosterTest::FScene::HealthOf(Scene.Victim)->IsInvulnerable());
    bool bStillRaining = false;
    for (const ABossMiniSlime* Mini : Scene.ActorsOfClass<ABossMiniSlime>())
    {
        bStillRaining |= Mini->IsRaining() && !Mini->IsHidden();
    }
    TestTrue(TEXT("Still raining when the picture is fully back"), bStillRaining);

    Boss->RequestSkyFall();
    Health->ApplyDamage(Health->GetMaxHealth() * 0.1f);
    Scene.Tick(0.3f);
    TestFalse(TEXT("Only once per boss"), Boss->GetSkyFallState().IsActive());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSkyFallCutShortTest,
    "GrantMoney.Boss.SkyFall.CanBeDodgedAndAlwaysGivesTheLightBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSkyFallCutShortTest::RunTest(const FString& Parameters)
{
    {
        // Out of the circle during the fall, with the chase switched off.
        BossSkyTest::FSkyScene Scene;
        if (!Scene.Setup(*this))
        {
            return false;
        }
        Scene.Boss->SkyChaseSpeed = 0.0f;
        Scene.Boss->RequestSkyFall();
        TestTrue(TEXT("Falls"), Scene.TickToPhase(EBossSkyFallPhase::Falling));
        Scene.Tick(0.1f);
        Scene.Victim->SetActorLocation(FVector(300.0, 300.0, 88.0));
        TestTrue(TEXT("Impact"), Scene.TickToPhase(EBossSkyFallPhase::FadeIn));
        TestTrue(TEXT("Switched off, it does not follow"), FVector::Dist2D(Scene.Boss->GetSkyLandingPoint(), FVector(1500.0, 1500.0, 0.0)) < 1.0);
        TestEqual(TEXT("Dodged"), RosterTest::FScene::HealthOf(Scene.Victim)->GetHealth(), 100.0f);
    }
    {
        // Removed in the dark (a forced portal does this).
        BossSkyTest::FSkyScene Scene;
        if (!Scene.Setup(*this))
        {
            return false;
        }
        const float FullSun = Scene.Sky->GetSun()->Intensity;
        Scene.Boss->RequestSkyFall();
        TestTrue(TEXT("Blackout"), Scene.TickToPhase(EBossSkyFallPhase::Blackout));
        Scene.Tick(0.04f);
        Scene.Boss->Destroy();
        TestEqual(TEXT("The sun comes back"), Scene.Sky->GetSun()->Intensity, FullSun);
        TestFalse(TEXT("The player is not left immune"), RosterTest::FScene::HealthOf(Scene.Victim)->IsInvulnerable());
        TestEqual(TEXT("No circle left"), Scene.ActorsOfClass<AGroundTelegraphAttack>().Num(), 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossMiniSlimeTest,
    "GrantMoney.Boss.Summons.MiniSlimeDashesOnceAndNeverSlams",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossMiniSlimeTest::RunTest(const FString& Parameters)
{
    const ABossMiniSlime* Defaults = GetDefault<ABossMiniSlime>();
    TestTrue(TEXT("A little faster than a slime"), Defaults->MoveSpeed > GetDefault<ASlimeEnemy>()->MoveSpeed && Defaults->MoveSpeed < GetDefault<ASlimeEnemy>()->MoveSpeed * 1.5f);
    TestEqual(TEXT("One dash at a time"), Defaults->LungeComboCount, 1);

    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }
    Scene.Boss->SetActorTickEnabled(false);
    ABossMiniSlime* Mini = Scene.AddMini(FVector(1200.0, 1800.0, 0.0));
    if (!TestNotNull(TEXT("Mini spawned"), Mini))
    {
        return false;
    }
    TestEqual(TEXT("A third of the boss's size"), Mini->GetCapsuleComponent()->GetScaledCapsuleRadius(), Scene.Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() * Mini->BodySize, 0.1f);
    TestTrue(TEXT("The same colour"), Mini->BodyColor.Equals(Scene.Boss->BodyColor));

    Mini->LungeTriggerRange = Defaults->LungeTriggerRange;
    Mini->GetHealth()->ApplyDamage(Mini->GetHealth()->GetMaxHealth() * 0.7f);
    bool bDashed = false;
    bool bMore = false;
    for (float Elapsed = 0.0f; Elapsed < 8.0f; Elapsed += BossSkyTest::Frame)
    {
        Scene.WorldWrapper.TickTestWorld(BossSkyTest::Frame);
        bDashed |= Mini->GetLungeState().IsLunging();
        bMore |= Mini->GetLungeState().ComboIndex > 0 || Mini->IsSlamming() || Mini->GetSkyFallState().IsActive();
    }
    TestTrue(TEXT("It dashes"), bDashed);
    TestFalse(TEXT("Never a combo, a slam or a sky fall of its own"), bMore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossMergeTest,
    "GrantMoney.Boss.Summons.ThreeTogetherBecomeAHalfBoss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossMergeTest::RunTest(const FString& Parameters)
{
    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }
    Scene.Boss->SetActorTickEnabled(false);

    ABossMiniSlime* First = Scene.AddMini(FVector(600.0, 2300.0, 0.0));
    Scene.AddMini(FVector(700.0, 2300.0, 0.0));
    ABossMiniSlime* Far = Scene.AddMini(FVector(2400.0, 2300.0, 0.0));
    Scene.Tick(0.5f);
    TestNull(TEXT("Two are not enough"), First->TryMerge());

    Scene.AddMini(FVector(650.0, 2400.0, 0.0));
    Scene.Tick(0.5f);
    ABossSlimeEnemy* Half = First->TryMerge();
    if (!TestNotNull(TEXT("Three merge"), Half))
    {
        return false;
    }
    TestTrue(TEXT("It grows out of them"), Half->IsEmerging() && First->IsMelting());
    Scene.Tick(1.2f);
    TestTrue(TEXT("Slowly enough to notice"), Half->IsEmerging() && First->IsMelting());
    TestNull(TEXT("A merging slime cannot merge twice"), First->TryMerge());
    Scene.Tick(1.6f);
    TestEqual(TEXT("The three are gone, the far one is not"), Scene.ActorsOfClass<ABossMiniSlime>().Num(), 1);
    TestFalse(TEXT("The far one took no part"), Far->IsActorBeingDestroyed());
    TestEqual(TEXT("Half the boss's size"), Half->GetCapsuleComponent()->GetScaledCapsuleRadius(), Scene.Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.5f, 0.1f);
    TestEqual(TEXT("A three-part dash"), Half->LungeComboCount, 3);

    // Its slam hurts and lands, and leaves it in one piece.
    Half->LungeTriggerRange = 0.0f;
    Half->MoveSpeed = 0.0f;
    Half->SetTargetOverride(Scene.Victim);
    Half->SetActorLocation(FVector(800.0, 1500.0, 46.0));
    Scene.Tick(0.2f);
    const float Before = RosterTest::FScene::HealthOf(Scene.Victim)->GetHealth();
    Half->ReadySlam();
    TestTrue(TEXT("Slams"), Scene.TickUntil([Half]() { return Half->GetSlamState().Phase == EBruteLeapPhase::Recover; }, 5.0f));
    TestEqual(TEXT("The slam hurts the player"), RosterTest::FScene::HealthOf(Scene.Victim)->GetHealth(), Before - Half->SlamDamage);
    TestTrue(TEXT("No split"), !Half->GetSplitState().IsActive() && Scene.ActorsOfClass<ABossSlimeFragment>().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossMergeByChanceTest,
    "GrantMoney.Boss.Summons.MergingIsUpToChance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossMergeByChanceTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Possible but not certain"), GetDefault<ABossMiniSlime>()->MergeChance > 0.0f && GetDefault<ABossMiniSlime>()->MergeChance < 1.0f);

    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }
    Scene.Boss->SetActorTickEnabled(false);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        Scene.AddMini(FVector(600.0 + 100.0 * Index, 2300.0, 0.0));
    }

    Scene.Tick(3.0f);
    TestEqual(TEXT("No luck, no merge"), Scene.ActorsOfClass<ABossHalfSlime>().Num(), 0);
    for (ABossMiniSlime* Mini : Scene.ActorsOfClass<ABossMiniSlime>())
    {
        Mini->MergeChance = 1.0f;
    }
    TestTrue(TEXT("With luck they do it by themselves"), Scene.TickUntil([&Scene]() { return Scene.ActorsOfClass<ABossHalfSlime>().Num() == 1; }, 3.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSwarmTest,
    "GrantMoney.Boss.Swarm.EachSlimeIsASliceOfTheHealthBar",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSwarmTest::RunTest(const FString& Parameters)
{
    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }
    ATestBossSlime* Boss = Scene.Boss;
    UHealthComponent* Bar = Boss->GetHealth();
    Boss->MiniCount = 10;
    Boss->MiniRainFallSeconds = 1.0f;
    Boss->MiniRainSpreadSeconds = 0.5f;
    Boss->MaxHalfBosses = 0;
    Bar->ApplyDamage(Bar->GetMaxHealth() * 0.6f);
    const float StartHealth = Bar->GetHealth();
    TestTrue(TEXT("The swarm phase begins"), Scene.TickUntil([Boss]() { return Boss->IsSwarmPhase() && !Boss->GetSkyFallState().IsActive(); }, 12.0f));

    Scene.Tick(3.0f);
    TArray<ABossMiniSlime*> Minis = Scene.ActorsOfClass<ABossMiniSlime>();
    if (!TestEqual(TEXT("One group, no reinforcements"), Minis.Num(), 10))
    {
        return false;
    }
    TestEqual(TEXT("The bar is untouched while all are alive"), Bar->GetHealth(), StartHealth);

    // Hurting one changes nothing; killing it takes a tenth.
    for (ABossMiniSlime* Mini : Minis)
    {
        Mini->SetActorTickEnabled(false);
    }
    Minis[0]->GetHealth()->ApplyDamage(1.0f);
    Scene.Tick(0.1f);
    TestEqual(TEXT("Hurt is not dead"), Bar->GetHealth(), StartHealth);
    Minis[0]->GetHealth()->ApplyDamage(100000.0f);
    Scene.Tick(0.1f);
    TestEqual(TEXT("A kill is one slice"), Bar->GetHealth(), StartHealth * 0.9f, 0.1f);

    // One removed some other way counts as well, so the fight can always end.
    Minis[1]->Destroy();
    Scene.Tick(0.1f);
    TestEqual(TEXT("One that is simply gone counts too"), Bar->GetHealth(), StartHealth * 0.8f, 0.1f);

    // Three merge: the bar does not move, and the half boss is worth three slices.
    // They were stopped wherever they were, perhaps in the middle of a dash: let that finish before lining them up.
    for (int32 Index = 2; Index < 5; ++Index)
    {
        Minis[Index]->SetActorTickEnabled(true);
        Minis[Index]->MergeChance = 0.0f;
        Minis[Index]->MoveSpeed = 0.0f;
        Minis[Index]->ClimbSpeed = 0.0f;
        Minis[Index]->LungeTriggerRange = 0.0f;
    }
    // The others landed at random: well out of the way, so that these three are the nearest to each other.
    for (int32 Index = 5; Index < 10; ++Index)
    {
        Minis[Index]->SetActorLocation(FVector(2600.0, 300.0 * (Index - 4), 35.0));
    }
    Scene.Tick(2.0f);
    // One standing on another would be carried along when that one is moved.
    for (int32 Index = 2; Index < 5; ++Index)
    {
        Minis[Index]->SetBase(static_cast<UPrimitiveComponent*>(nullptr));
    }
    for (int32 Index = 2; Index < 5; ++Index)
    {
        Minis[Index]->SetActorLocation(FVector(500.0 + 80.0 * Index, 2500.0, 35.0));
    }
    Scene.Tick(0.2f);
    FString Where;
    for (int32 Index = 2; Index < 5; ++Index)
    {
        const ABossMiniSlime* Mini = Minis[Index];
        Where += FString::Printf(TEXT(" [%s, movement mode %d, lunge phase %d, targetable %d, climbing %d]"), *Mini->GetActorLocation().ToCompactString(),
            static_cast<int32>(Mini->GetCharacterMovement()->MovementMode.GetValue()), static_cast<int32>(Mini->GetLungeState().Phase), Mini->CanBeTargeted() ? 1 : 0, Mini->IsClimbing() ? 1 : 0);
    }
    ABossSlimeEnemy* Half = Minis[3]->TryMerge();
    if (!TestNotNull(*(TEXT("Three merge") + Where), Half))
    {
        return false;
    }
    Scene.Tick(3.0f);
    TestEqual(TEXT("Merging leaves the bar alone"), Bar->GetHealth(), StartHealth * 0.8f, 0.1f);
    Half->GetHealth()->ApplyDamage(100000.0f);
    Scene.Tick(0.1f);
    TestEqual(TEXT("A half boss is three slices"), Bar->GetHealth(), StartHealth * 0.5f, 0.1f);

    // The limits on merging.
    TestFalse(TEXT("No merging at the limit of half bosses"), Boss->CanSwarmMerge());
    Boss->MaxHalfBosses = 2;
    TestTrue(TEXT("Allowed below it"), Boss->CanSwarmMerge());
    Boss->NotifySwarmMerged();
    TestFalse(TEXT("but not twice in a row"), Boss->CanSwarmMerge());

    // Down to the last one, and then the boss.
    // Whoever is left: a merge takes the two nearest, which need not be the ones lined up for it.
    const TArray<ABossSlimeEnemy*> Survivors = Boss->GetSwarm();
    if (!TestEqual(TEXT("Five are left"), Survivors.Num(), 5))
    {
        return false;
    }
    for (int32 Index = 1; Index < Survivors.Num(); ++Index)
    {
        Survivors[Index]->GetHealth()->ApplyDamage(100000.0f);
    }
    Scene.Tick(0.1f);
    TestFalse(TEXT("One left: the boss lives"), Bar->IsDead());
    TestEqual(TEXT("on the last slice"), Bar->GetHealth(), StartHealth * 0.1f, 0.1f);
    Survivors[0]->GetHealth()->ApplyDamage(100000.0f);
    Scene.Tick(0.1f);
    TestTrue(TEXT("The last one takes the boss with it"), Bar->IsDead());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSwarmFindsTheWayTest,
    "GrantMoney.Boss.Swarm.WalksRoundAGapInTheMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSwarmFindsTheWayTest::RunTest(const FString& Parameters)
{
    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }
    Scene.Boss->SetActorTickEnabled(false);

    // A gap across the map at X = 10, open only at Y = 25 and up, between the mini slime and the player.
    for (int32 Y = 0; Y < 25; ++Y)
    {
        Scene.Valid[10][Y] = 0;
        Scene.Ground[10][Y] = 0;
    }
    ABossMiniSlime* Mini = Scene.AddMini(FVector(500.0, 1500.0, 0.0));
    Mini->MoveSpeed = 600.0f;

    bool bCrossedTheGap = false;
    const bool bArrived = Scene.TickUntil([&Scene, Mini, &bCrossedTheGap]()
    {
        bCrossedTheGap |= !Scene.Arena.IsLocationPlayable(Mini->GetActorLocation());
        return FVector::Dist2D(Mini->GetActorLocation(), Scene.Victim->GetActorLocation()) < 200.0;
    }, 12.0f);
    TestTrue(TEXT("It reaches the player"), bArrived);
    TestFalse(TEXT("by the way round"), bCrossedTheGap);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSkyLookTest,
    "GrantMoney.Boss.SkyFall.CameraCanLookUpAndComesBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSkyLookTest::RunTest(const FString& Parameters)
{
    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }

    AMapCameraPawn* CameraPawn = Scene.World()->SpawnActor<AMapCameraPawn>();
    if (!TestNotNull(TEXT("Camera"), CameraPawn))
    {
        return false;
    }
    const double Normal = CameraPawn->GetCamera()->GetComponentRotation().Pitch;
    TestTrue(TEXT("Normally looks down"), Normal < 0.0);
    CameraPawn->SetSkyLook(1.0f);
    TestTrue(TEXT("Looks well above the horizon"), CameraPawn->GetCamera()->GetComponentRotation().Pitch > 45.0);
    CameraPawn->SetSkyLook(0.0f);
    TestEqual(TEXT("And back"), CameraPawn->GetCamera()->GetComponentRotation().Pitch, Normal, 0.01);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBossSkyFallChaseTest,
    "GrantMoney.Boss.SkyFall.TheCircleFollowsUntilTheScreenGoesBlack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSkyFallChaseTest::RunTest(const FString& Parameters)
{
    BossSkyTest::FSkyScene Scene;
    if (!Scene.Setup(*this))
    {
        return false;
    }

    ATestBossSlime* Boss = Scene.Boss;
    Boss->RequestSkyFall();
    TestTrue(TEXT("Falls"), Scene.TickToPhase(EBossSkyFallPhase::Falling));
    Scene.Tick(0.1f);
    const FVector Before = Boss->GetSkyLandingPoint();
    Scene.Victim->SetActorLocation(FVector(300.0, 1500.0, 88.0));
    Scene.Tick(1.0f);
    const FVector After = Boss->GetSkyLandingPoint();
    TestEqual(TEXT("It follows at 60% of running speed"), FVector::Dist2D(Before, After), 360.0, 15.0);
    const AGroundTelegraphAttack* Circle = Boss->GetActiveTelegraph();
    TestTrue(TEXT("The circle on the ground is there too"), Circle && Circle->GetGroundPoint().Equals(After, 1.0));

    TestTrue(TEXT("Blackout"), Scene.TickToPhase(EBossSkyFallPhase::Blackout));
    const FVector InTheDark = Boss->GetSkyLandingPoint();
    Scene.Victim->SetActorLocation(FVector(2600.0, 1500.0, 88.0));
    Scene.Tick(0.2f);
    TestTrue(TEXT("It stands still once the player cannot see it"), Boss->GetSkyLandingPoint().Equals(InTheDark, 0.1));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
