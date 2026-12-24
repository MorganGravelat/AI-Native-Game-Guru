#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GrantMoneyPlayerCharacter.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RewardTotem.h"
#include "RewardTotemSpawner.h"
#include "TemporaryEffect.h"
#include "TemporaryEffectComponent.h"
#include "Tests/TemporaryEffectTestScene.h"

// Reward totems (SCRUM-39): the bar fills only while the player stands in range, a full bar gives the
// player the totem's temporary effects, and the totem is then spent (or cools down, if reusable).

namespace TotemTest
{
    const FVector Near(100.0, 0.0, 100.0);
    const FVector Far(2000.0, 0.0, 100.0);

    // A totem at the origin that any ACharacter can charge in 1 s. Configure runs before BeginPlay.
    ARewardTotem* SpawnTotem(EffectTest::FScene& Scene, TFunctionRef<void(ARewardTotem&)> Configure = [](ARewardTotem&) {})
    {
        const FTransform Transform(FVector::ZeroVector);
        ARewardTotem* Totem = Scene.World()->SpawnActorDeferred<ARewardTotem>(ARewardTotem::StaticClass(), Transform, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (Totem)
        {
            Totem->ActivatorClass = ACharacter::StaticClass();
            Totem->ChargeSeconds = 1.0f;
            Configure(*Totem);
            Totem->FinishSpawning(Transform);
        }
        return Totem;
    }

    UStatModifierEffect* SpeedEffect(ARewardTotem& Totem)
    {
        return Totem.Effects.Num() > 0 ? Cast<UStatModifierEffect>(Totem.Effects[0]) : nullptr;
    }

    int32 ActiveEffects(const AActor* Actor)
    {
        const UTemporaryEffectComponent* Effects = Actor->FindComponentByClass<UTemporaryEffectComponent>();
        return Effects ? Effects->GetActiveEffectCount() : 0;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemDefaultsTest,
    "GrantMoney.Rewards.Totem.Defaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemDefaultsTest::RunTest(const FString& Parameters)
{
    const ARewardTotem* Totem = GetDefault<ARewardTotem>();
    TestTrue(TEXT("Only the player charges it"), Totem->ActivatorClass == AGrantMoneyPlayerCharacter::StaticClass());
    TestTrue(TEXT("Single use"), Totem->bSingleUse);
    TestTrue(TEXT("Takes a few seconds to charge"), Totem->ChargeSeconds > 1.0f);

    if (!TestEqual(TEXT("One reward by default"), Totem->Effects.Num(), 1))
    {
        return false;
    }

    const UStatModifierEffect* Speed = Cast<UStatModifierEffect>(Totem->Effects[0]);
    if (!TestNotNull(TEXT("The default reward is a stat modifier"), Speed))
    {
        return false;
    }
    TestTrue(TEXT("It boosts move speed"), Speed->Stat == EGrantMoneyStat::MoveSpeed);
    TestTrue(TEXT("By a percentage"), Speed->ModifierOp == EGrantMoneyStatModifierOp::Multiplicative);
    TestEqual(TEXT("+10%: small, since it is permanent"), Speed->Magnitude, 0.1f);
    TestTrue(TEXT("Permanent, not timed"), Speed->bPermanent);
    TestFalse(TEXT("With a stack key, so two totems refresh rather than stack"), Speed->StackKey.IsNone());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemChargeTest,
    "GrantMoney.Rewards.Totem.ChargesOnlyWhilePlayerIsNear",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemChargeTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene);
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(0.5f);
    TestEqual(TEXT("Far away: no charge"), Totem->GetChargeProgress(), 0.0f);
    TestFalse(TEXT("Empty bar is hidden"), Totem->IsBarVisible());

    Scene.Player->SetActorLocation(TotemTest::Near);
    Scene.Step(0.5f);
    TestTrue(TEXT("Near: half full after 0.5 s"), FMath::IsNearlyEqual(Totem->GetChargeProgress(), 0.5f, 0.05f));
    TestTrue(TEXT("Bar is shown while charging"), Totem->IsBarVisible());
    TestEqual(TEXT("Nothing given before the bar is full"), Scene.MoveSpeed(), EffectTest::BaseMoveSpeed);

    Scene.Player->SetActorLocation(TotemTest::Far);
    Scene.Step(0.25f);
    TestTrue(TEXT("Leaving drains the bar"), FMath::IsNearlyEqual(Totem->GetChargeProgress(), 0.25f, 0.05f));
    TestTrue(TEXT("Still usable"), Totem->GetState() == ERewardTotemState::Ready);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemActivateTest,
    "GrantMoney.Rewards.Totem.FullBarGivesTheBuffAndATimedOneExpires",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemActivateTest::RunTest(const FString& Parameters)
{
    // The totem's default reward is permanent now; this test overrides it back to a timed one to prove
    // the component's generic expiry path still works, since a totem (or a future pickup) can still
    // offer a genuinely temporary reward if it wants one.
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        UStatModifierEffect* Speed = TotemTest::SpeedEffect(Config);
        Speed->bPermanent = false;
        Speed->Duration = 2.0f;

        // A totem's rewards default to no glow; a timed reward can still opt in to one.
        Speed->bShowAura = true;
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(1.2f);
    TestTrue(TEXT("Activated and spent"), Totem->GetState() == ERewardTotemState::Spent);
    TestEqual(TEXT("Buff active: 600 x 1.1"), Scene.MoveSpeed(), 660.0f);
    TestEqual(TEXT("One effect on the player"), TotemTest::ActiveEffects(Scene.Player), 1);
    TestEqual(TEXT("Visible aura on the player"), Scene.AuraLightCount(), 1);
    TestFalse(TEXT("Bar hidden once spent"), Totem->IsBarVisible());
    TestFalse(TEXT("The totem's own template is untouched"), TotemTest::SpeedEffect(*Totem)->IsApplied());

    Scene.Step(1.0f);
    TestEqual(TEXT("Standing there does not give it again"), TotemTest::ActiveEffects(Scene.Player), 1);

    Scene.Step(1.2f);
    TestEqual(TEXT("Expired: back to 600"), Scene.MoveSpeed(), EffectTest::BaseMoveSpeed);
    TestEqual(TEXT("Base never changed"), Scene.Stats->GetBaseStat(EGrantMoneyStat::MoveSpeed), EffectTest::BaseMoveSpeed);
    TestEqual(TEXT("No modifiers left"), Scene.Stats->GetModifiers().Num(), 0);
    TestEqual(TEXT("Aura gone"), Scene.AuraLightCount(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemActivateDefaultIsPermanentTest,
    "GrantMoney.Rewards.Totem.FullBarGivesAPermanentBuffThatNeverExpires",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemActivateDefaultIsPermanentTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene);
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(1.2f);
    TestTrue(TEXT("Activated and spent"), Totem->GetState() == ERewardTotemState::Spent);
    TestEqual(TEXT("Buff active: 600 x 1.1"), Scene.MoveSpeed(), 660.0f);

    const UTemporaryEffectComponent* Effects = Scene.Player->FindComponentByClass<UTemporaryEffectComponent>();
    if (!TestNotNull(TEXT("Effect runner exists"), Effects) || !TestEqual(TEXT("One active effect"), Effects->GetActiveEffectCount(), 1))
    {
        return false;
    }
    TestEqual(TEXT("No countdown to report for a permanent effect"), Effects->GetRemainingSeconds(Effects->GetActiveEffects()[0].Effect), -1.0f);

    // Long past any plausible "temporary" duration: still applied, because it never had a timer.
    Scene.Step(30.0f);
    TestEqual(TEXT("Still buffed after a long time"), Scene.MoveSpeed(), 660.0f);
    TestEqual(TEXT("Still the one effect"), TotemTest::ActiveEffects(Scene.Player), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemCooldownTest,
    "GrantMoney.Rewards.Totem.ReusableTotemCoolsDown",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemCooldownTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        Config.bSingleUse = false;
        Config.CooldownSeconds = 1.0f;
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(1.1f);
    TestTrue(TEXT("Cooling down after use"), Totem->GetState() == ERewardTotemState::Cooldown);

    Scene.Step(0.5f);
    TestEqual(TEXT("No charge during cooldown"), Totem->GetChargeProgress(), 0.0f);

    Scene.Step(0.6f);
    TestTrue(TEXT("Ready again"), Totem->GetState() == ERewardTotemState::Ready);

    Scene.Step(1.1f);
    TestTrue(TEXT("Used a second time"), Totem->GetState() == ERewardTotemState::Cooldown);
    TestEqual(TEXT("Same stack key: the permanent buff is not applied twice"), TotemTest::ActiveEffects(Scene.Player), 1);
    TestEqual(TEXT("Still just +10%, not doubled"), Scene.MoveSpeed(), 660.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemActivatorClassTest,
    "GrantMoney.Rewards.Totem.OnlyActivatorClassCharges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemActivatorClassTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }

    // The stand-in is a plain ACharacter, so a totem left on the player class ignores it, like it ignores enemies.
    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        Config.ActivatorClass = AGrantMoneyPlayerCharacter::StaticClass();
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(1.5f);
    TestEqual(TEXT("Other pawns do not charge it"), Totem->GetChargeProgress(), 0.0f);
    TestEqual(TEXT("Nothing given"), Scene.MoveSpeed(), EffectTest::BaseMoveSpeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemPauseFreezesChargeTest,
    "GrantMoney.Rewards.Totem.PauseFreezesCharge",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemPauseFreezesChargeTest::RunTest(const FString& Parameters)
{
    // SCRUM-39: standing in a paused game (pause menu, level-up choice) must not charge the totem, the
    // same way it must not advance the survival clock or any other timer-driven system.
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        Config.ChargeSeconds = 2.0f;
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(1.0f);
    const float ChargeBeforePause = Totem->GetChargeProgress();
    TestTrue(TEXT("Charging but not yet full"), ChargeBeforePause > 0.0f && ChargeBeforePause < 1.0f);

    Scene.SetPaused(true);
    Scene.Step(5.0f);
    TestEqual(TEXT("A paused world does not advance the charge"), Totem->GetChargeProgress(), ChargeBeforePause);
    TestTrue(TEXT("Not activated while paused"), Totem->GetState() == ERewardTotemState::Ready);

    Scene.SetPaused(false);
    Scene.Step(1.5f);
    TestTrue(TEXT("Resumes charging and activates once unpaused"), Totem->GetState() == ERewardTotemState::Spent);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemTimedAttackSpeedCombinesWithPermanentUpgradeTest,
    "GrantMoney.Rewards.Totem.TimedAttackSpeedBuffCombinesWithPermanentUpgradeThenExpires",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemTimedAttackSpeedCombinesWithPermanentUpgradeTest::RunTest(const FString& Parameters)
{
    // Generic coverage: a genuinely timed AttackInterval modifier (as a totem, or any future temporary
    // reward, could still offer) is applied through the same UStatsComponent::AddModifier every permanent
    // UUpgradeComponent pick uses, so the two must combine by summing their fractions, not overriding
    // each other (UStatsComponent::GetStatFromBase), and the timed one must still expire on its own.
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }

    Scene.Stats->SetBaseStat(EGrantMoneyStat::AttackInterval, 1.0f);

    // Mirrors UUpgradeComponent's own "Attack Speed" upgrade (MakeAttackSpeedUpgrade): -8% per pick, permanent.
    Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.08f);
    TestEqual(TEXT("Permanent upgrade alone: 1.0 x 0.92"), Scene.Stats->GetStat(EGrantMoneyStat::AttackInterval), 0.92f);

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        Config.Effects.Reset();
        UStatModifierEffect* TimedFrenzy = NewObject<UStatModifierEffect>(&Config);
        TimedFrenzy->Stat = EGrantMoneyStat::AttackInterval;
        TimedFrenzy->ModifierOp = EGrantMoneyStatModifierOp::Multiplicative;
        TimedFrenzy->Magnitude = -0.3f;
        TimedFrenzy->Duration = 2.0f;
        TimedFrenzy->StackKey = TEXT("Totem.AttackSpeed");
        Config.Effects.Add(TimedFrenzy);
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(1.2f);
    TestTrue(TEXT("Activated"), Totem->GetState() == ERewardTotemState::Spent);
    TestEqual(TEXT("Fractions add before applying: 1.0 x (1 - 0.08 - 0.3)"), Scene.Stats->GetStat(EGrantMoneyStat::AttackInterval), 0.62f);

    Scene.Step(2.2f);
    TestEqual(TEXT("The timed buff expires; the permanent upgrade remains: 1.0 x 0.92"), Scene.Stats->GetStat(EGrantMoneyStat::AttackInterval), 0.92f);
    TestEqual(TEXT("Only the permanent modifier is left"), Scene.Stats->GetModifiers().Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemPermanentFrenzyCombinesWithPermanentUpgradeTest,
    "GrantMoney.Rewards.Totem.PermanentFrenzyRewardCombinesWithPermanentUpgradeAndNeverExpires",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemPermanentFrenzyCombinesWithPermanentUpgradeTest::RunTest(const FString& Parameters)
{
    // The real reward: ARewardTotemSpawner's "Frenzy" (-10% attack interval, permanent).
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }

    Scene.Stats->SetBaseStat(EGrantMoneyStat::AttackInterval, 1.0f);
    Scene.Stats->AddModifier(EGrantMoneyStat::AttackInterval, EGrantMoneyStatModifierOp::Multiplicative, -0.08f);

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        Config.Effects.Reset();
        UStatModifierEffect* Frenzy = NewObject<UStatModifierEffect>(&Config);
        Frenzy->Stat = EGrantMoneyStat::AttackInterval;
        Frenzy->ModifierOp = EGrantMoneyStatModifierOp::Multiplicative;
        Frenzy->Magnitude = -0.1f;
        Frenzy->bPermanent = true;
        Frenzy->StackKey = TEXT("Totem.Frenzy");
        Config.Effects.Add(Frenzy);
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    Scene.Step(1.2f);
    TestTrue(TEXT("Activated"), Totem->GetState() == ERewardTotemState::Spent);
    TestEqual(TEXT("Fractions add before applying: 1.0 x (1 - 0.08 - 0.1)"), Scene.Stats->GetStat(EGrantMoneyStat::AttackInterval), 0.82f);

    Scene.Step(30.0f);
    TestEqual(TEXT("Still combined after a long time: neither ever expires"), Scene.Stats->GetStat(EGrantMoneyStat::AttackInterval), 0.82f);
    TestEqual(TEXT("Both modifiers remain"), Scene.Stats->GetModifiers().Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemNotConsumedTest,
    "GrantMoney.Rewards.Totem.NotUsedUpWhenNothingApplies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemNotConsumedTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene);
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    AddExpectedMessage(TEXT("has no Stats component"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1, false);
    AddExpectedMessage(TEXT("was not used up"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1, false);
    AActor* Statless = Scene.World()->SpawnActor<AActor>();
    TestEqual(TEXT("Nothing applied"), Totem->Activate(Statless), 0);
    TestTrue(TEXT("Still ready"), Totem->GetState() == ERewardTotemState::Ready);

    TestEqual(TEXT("The player still gets it"), Totem->Activate(Scene.Player), 1);
    TestTrue(TEXT("Spent now"), Totem->GetState() == ERewardTotemState::Spent);
    TestEqual(TEXT("A spent totem gives nothing more"), Totem->Activate(Scene.Player), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemNewRewardTypeTest,
    "GrantMoney.Rewards.Totem.NewRewardTypesNeedNoChanges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemNewRewardTypeTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }

    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        UTestCountingEffect* Custom = NewObject<UTestCountingEffect>(&Config);
        Custom->Duration = 0.5f;
        Config.Effects.Add(Custom);
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    TestEqual(TEXT("Both rewards given"), Totem->Activate(Scene.Player), 2);
    TestEqual(TEXT("The new type applied once"), UTestCountingEffect::Applies, 1);
    TestEqual(TEXT("The permanent speed buff applied alongside it"), Scene.MoveSpeed(), 660.0f);

    Scene.Step(0.6f);
    TestEqual(TEXT("The new type ends on its own timer"), UTestCountingEffect::Removes, 1);
    TestEqual(TEXT("The permanent speed buff is unaffected by the other effect's timer"), Scene.MoveSpeed(), 660.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemCustomLookTest,
    "GrantMoney.Rewards.Totem.CustomMeshAndMaterial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemCustomLookTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }

    // Engine assets stand in for a designer's mesh and material.
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
    if (!TestNotNull(TEXT("Cube loaded"), Cube) || !TestNotNull(TEXT("Material loaded"), Material))
    {
        return false;
    }

    auto PillarOf = [](const ARewardTotem* Totem) -> UStaticMeshComponent*
    {
        TArray<UStaticMeshComponent*> Meshes;
        Totem->GetComponents(Meshes);
        UStaticMeshComponent* const* Found = Meshes.FindByPredicate([](const UStaticMeshComponent* Mesh) { return Mesh->GetFName() == TEXT("TotemMesh"); });
        return Found ? *Found : nullptr;
    };

    // No custom mesh: the old glowing pillar (the default is now the stone shrine).
    ARewardTotem* Default = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config) { Config.CustomMesh = nullptr; });
    ARewardTotem* MeshOnly = TotemTest::SpawnTotem(Scene, [Cube](ARewardTotem& Config)
    {
        Config.CustomMesh = Cube;
        Config.CustomMeshScale = FVector(2.0);
    });
    ARewardTotem* WithMaterial = TotemTest::SpawnTotem(Scene, [Cube, Material](ARewardTotem& Config)
    {
        Config.CustomMesh = Cube;
        Config.CustomMaterial = Material;
    });
    if (!TestNotNull(TEXT("Spawned"), Default) || !TestNotNull(TEXT("Spawned"), MeshOnly) || !TestNotNull(TEXT("Spawned"), WithMaterial))
    {
        return false;
    }

    TestTrue(TEXT("Default pillar glows"), Cast<UMaterialInstanceDynamic>(PillarOf(Default)->GetMaterial(0)) != nullptr);
    TestTrue(TEXT("The pillar is the engine cylinder"), PillarOf(Default)->GetStaticMesh() != nullptr && PillarOf(Default)->GetStaticMesh()->GetName() == TEXT("Cylinder"));
    TestFalse(TEXT("The pillar has no crystal"), Default->GetCrystal()->IsVisible());

    TestTrue(TEXT("Custom mesh used"), PillarOf(MeshOnly)->GetStaticMesh() == Cube);
    TestTrue(TEXT("Custom mesh keeps its own material (no glow)"), Cast<UMaterialInstanceDynamic>(PillarOf(MeshOnly)->GetMaterial(0)) == nullptr);
    TestTrue(TEXT("Scaled"), PillarOf(MeshOnly)->GetRelativeScale3D().Equals(FVector(2.0)));
    TestTrue(TEXT("Bottom on the ground: 100 cm cube at scale 2 is lifted 100 cm"),
        FMath::IsNearlyEqual(PillarOf(MeshOnly)->GetRelativeLocation().Z, 100.0, 0.5));

    TestTrue(TEXT("Custom material used"), PillarOf(WithMaterial)->GetMaterial(0) == Material);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTotemRewardsDoNotGlowTest,
    "GrantMoney.Rewards.Totem.PermanentRewardsDoNotGlowOnThePlayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTotemRewardsDoNotGlowTest::RunTest(const FString& Parameters)
{
    const ARewardTotem* Totem = GetDefault<ARewardTotem>();
    TestTrue(TEXT("The default totem has a reward"), Totem->Effects.Num() > 0);
    for (const UTemporaryEffect* Effect : Totem->Effects)
    {
        TestTrue(TEXT("The totem reward is permanent"), Effect && Effect->bPermanent);
        TestFalse(TEXT("A permanent totem reward does not leave a glow on the player"), Effect && Effect->bShowAura);
    }

    const ARewardTotemSpawner* Spawner = GetDefault<ARewardTotemSpawner>();
    TestTrue(TEXT("The spawner has a random reward pool"), Spawner->RandomEffectPool.Num() > 0);
    for (const UTemporaryEffect* Effect : Spawner->RandomEffectPool)
    {
        TestFalse(TEXT("A random pool reward does not leave a glow on the player"), Effect && Effect->bShowAura);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemCrystalTest,
    "GrantMoney.Rewards.Totem.ShrineCrystalBrightensAsItChargesAndStaysLit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemCrystalTest::RunTest(const FString& Parameters)
{
    // The rule on its own.
    TestEqual(TEXT("Empty bar: dark"), ARewardTotem::ComputeCrystalAlpha(ERewardTotemState::Ready, 0.0f), 0.0f);
    TestEqual(TEXT("Half a bar: half lit"), ARewardTotem::ComputeCrystalAlpha(ERewardTotemState::Ready, 0.5f), 0.5f);
    TestEqual(TEXT("Used: fully lit"), ARewardTotem::ComputeCrystalAlpha(ERewardTotemState::Spent, 0.0f), 1.0f);
    TestEqual(TEXT("Cooling down: fully lit"), ARewardTotem::ComputeCrystalAlpha(ERewardTotemState::Cooldown, 0.0f), 1.0f);

    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }

    // Steady, so the brightness can be checked exactly (the breathing has its own test).
    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config) { Config.CrystalPulseDepth = 0.0f; });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    TArray<UStaticMeshComponent*> Meshes;
    Totem->GetComponents(Meshes);
    UStaticMeshComponent* const* Stone = Meshes.FindByPredicate([](const UStaticMeshComponent* Mesh) { return Mesh->GetFName() == TEXT("TotemMesh"); });
    TestTrue(TEXT("It is the stone shrine"), Stone && (*Stone)->GetStaticMesh() && (*Stone)->GetStaticMesh()->GetName() == TEXT("SM_Shrine"));
    TestTrue(TEXT("Standing on the ground"), Stone && FMath::IsNearlyZero((*Stone)->GetStaticMesh()->GetBoundingBox().Min.Z + (*Stone)->GetRelativeLocation().Z, 0.5));

    UStaticMeshComponent* Crystal = Totem->GetCrystal();
    UPointLightComponent* Light = Totem->GetCrystalLight();
    if (!TestNotNull(TEXT("Has a crystal"), Crystal) || !TestNotNull(TEXT("And a light"), Light))
    {
        return false;
    }
    TestTrue(TEXT("The shrine crystal"), Crystal->GetStaticMesh() && Crystal->GetStaticMesh()->GetName() == TEXT("SM_ShrineCrystal"));
    TestTrue(TEXT("Shown"), Crystal->IsVisible());
    TestTrue(TEXT("Not in anyone's way"), Crystal->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TestTrue(TEXT("In the slot on the front, high up"), Crystal->GetRelativeLocation().Z > 120.0 && Crystal->GetRelativeLocation().Y > 10.0);

    UMaterialInstanceDynamic* Gem = Cast<UMaterialInstanceDynamic>(Crystal->GetMaterial(0));
    if (!TestNotNull(TEXT("The gem material can glow"), Gem))
    {
        return false;
    }
    TestTrue(TEXT("Made from the gemstone material"), Gem->GetMaterial() && Gem->GetMaterial()->GetName() == TEXT("M_Gemstone"));

    auto GlowOf = [Gem]() { float Value = -1.0f; Gem->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Glow")), Value); return Value; };

    Scene.Step(0.2f);
    TestEqual(TEXT("Nobody near: barely glowing"), GlowOf(), Totem->CrystalMinGlow, 0.01f);
    TestEqual(TEXT("By default an empty crystal is clear, with no glow"), GetDefault<ARewardTotem>()->CrystalMinGlow, 0.0f);
    TestFalse(TEXT("And no light"), Light->IsVisible());

    Scene.Player->SetActorLocation(TotemTest::Near);
    Scene.Step(0.5f);
    const float HalfGlow = GlowOf();
    TestTrue(FString::Printf(TEXT("Half charged: half way to full glow (%.2f)"), HalfGlow), FMath::IsNearlyEqual(HalfGlow, FMath::Lerp(Totem->CrystalMinGlow, Totem->CrystalMaxGlow, 0.5f), 0.3f));
    TestTrue(TEXT("Its light is on, part way"), Light->IsVisible() && Light->Intensity > 0.0f && Light->Intensity < Totem->CrystalLightIntensity);

    Scene.Player->SetActorLocation(TotemTest::Far);
    Scene.Step(0.25f);
    TestTrue(TEXT("Leaving dims it again"), GlowOf() < HalfGlow - 0.5f);

    Scene.Player->SetActorLocation(TotemTest::Near);
    Scene.Step(1.2f);
    TestTrue(TEXT("Used"), Totem->GetState() != ERewardTotemState::Ready);
    TestEqual(TEXT("Fully lit"), GlowOf(), Totem->CrystalMaxGlow, 0.01f);
    Scene.Player->SetActorLocation(TotemTest::Far);
    Scene.Step(1.0f);
    TestEqual(TEXT("And it stays lit"), GlowOf(), Totem->CrystalMaxGlow, 0.01f);
    TestEqual(TEXT("With its light at full"), Light->Intensity, Totem->CrystalLightIntensity, 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemSizeTest,
    "GrantMoney.Rewards.Totem.ShrineSizeScalesStoneCrystalAndBar",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemSizeTest::RunTest(const FString& Parameters)
{
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }

    ARewardTotem* Normal = TotemTest::SpawnTotem(Scene);
    ARewardTotem* Big = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config) { Config.ShrineSize = 2.0f; });
    if (!TestNotNull(TEXT("Spawned"), Normal) || !TestNotNull(TEXT("Spawned"), Big))
    {
        return false;
    }

    auto StoneOf = [](const ARewardTotem* Totem) -> UStaticMeshComponent*
    {
        TArray<UStaticMeshComponent*> Meshes;
        Totem->GetComponents(Meshes);
        UStaticMeshComponent* const* Found = Meshes.FindByPredicate([](const UStaticMeshComponent* Mesh) { return Mesh->GetFName() == TEXT("TotemMesh"); });
        return Found ? *Found : nullptr;
    };
    auto BarZ = [](const ARewardTotem* Totem)
    {
        TArray<USceneComponent*> Parts;
        Totem->GetComponents(Parts);
        USceneComponent* const* Found = Parts.FindByPredicate([](const USceneComponent* Part) { return Part->GetFName() == TEXT("BarPivot"); });
        return Found ? (*Found)->GetRelativeLocation().Z : -1.0;
    };

    TestTrue(TEXT("Twice the size"), StoneOf(Big)->GetRelativeScale3D().Equals(FVector(2.0)));
    TestTrue(TEXT("Still standing on the ground"), FMath::IsNearlyZero(StoneOf(Big)->GetStaticMesh()->GetBoundingBox().Min.Z * 2.0 + StoneOf(Big)->GetRelativeLocation().Z, 0.5));

    const FVector NormalCrystal = Normal->GetCrystal()->GetComponentLocation() - Normal->GetActorLocation();
    const FVector BigCrystal = Big->GetCrystal()->GetComponentLocation() - Big->GetActorLocation();
    TestTrue(FString::Printf(TEXT("The crystal stays in the slot, twice as high (%s vs %s)"), *BigCrystal.ToCompactString(), *NormalCrystal.ToCompactString()), BigCrystal.Equals(NormalCrystal * 2.0, 1.0));
    TestTrue(TEXT("And twice as big"), Big->GetCrystal()->GetComponentScale().Equals(FVector(2.0), 0.01));
    TestEqual(TEXT("The bar rises with it"), BarZ(Big), BarZ(Normal) * 2.0, 0.5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemCrystalBreathTest,
    "GrantMoney.Rewards.Totem.ShrineCrystalBreathesAndWarmsAsItCharges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemCrystalBreathTest::RunTest(const FString& Parameters)
{
    // The breath on its own: bright, dims by Depth half way through, bright again.
    TestEqual(TEXT("Starts bright"), ARewardTotem::ComputeCrystalPulse(0.0f, 2.0f, 0.4f), 1.0f, 0.001f);
    TestEqual(TEXT("Dimmest half way"), ARewardTotem::ComputeCrystalPulse(1.0f, 2.0f, 0.4f), 0.6f, 0.001f);
    TestEqual(TEXT("Bright again after one breath"), ARewardTotem::ComputeCrystalPulse(2.0f, 2.0f, 0.4f), 1.0f, 0.001f);
    TestEqual(TEXT("No depth: steady"), ARewardTotem::ComputeCrystalPulse(1.0f, 2.0f, 0.0f), 1.0f, 0.001f);
    for (float Time = 0.0f; Time < 4.0f; Time += 0.13f)
    {
        const float Pulse = ARewardTotem::ComputeCrystalPulse(Time, 2.5f, 0.35f);
        TestTrue(TEXT("Never brighter than full, never below the depth"), Pulse <= 1.0001f && Pulse >= 0.6499f);
    }

    // The colour: cool with an empty bar, the glow colour when full, a hue in between part way.
    const ARewardTotem* Defaults = GetDefault<ARewardTotem>();
    TestTrue(TEXT("Empty: the start colour"), Defaults->ComputeCrystalColor(0.0f).Equals(Defaults->CrystalStartColor, 0.01f));
    TestTrue(TEXT("Full: the glow colour"), Defaults->ComputeCrystalColor(1.0f).Equals(Defaults->CrystalGlowColor, 0.01f));
    TestTrue(TEXT("The empty colour is cool"), Defaults->CrystalStartColor.B > Defaults->CrystalStartColor.R);
    TestTrue(TEXT("The full colour is warm"), Defaults->CrystalGlowColor.R > Defaults->CrystalGlowColor.B);
    const FLinearColor Half = Defaults->ComputeCrystalColor(0.5f);
    TestFalse(TEXT("Half way is neither end"), Half.Equals(Defaults->CrystalStartColor, 0.05f) || Half.Equals(Defaults->CrystalGlowColor, 0.05f));
    TestTrue(TEXT("Through a colour, not grey"), Half.LinearRGBToHSV().G > 0.5f);

    // The light is soft and dim, not a bright spot.
    TestTrue(TEXT("Dim"), Defaults->CrystalLightIntensity <= 20.0f);
    TestTrue(TEXT("Wide"), Defaults->CrystalLightRadius >= 600.0f);
    TestTrue(TEXT("Soft"), Defaults->CrystalLightSoftness > 0.0f && Defaults->CrystalLightShine < 1.0f);

    // In the world: once used it keeps breathing, and its light takes the glow colour.
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Near))
    {
        return false;
    }
    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene);
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }
    UPointLightComponent* Light = Totem->GetCrystalLight();
    TestTrue(TEXT("The light is soft"), Light->SourceRadius > 0.0f && Light->SoftSourceRadius > 0.0f && Light->SpecularScale < 1.0f);

    Scene.Step(1.0f);
    Totem->Activate(Scene.Player);
    TestTrue(TEXT("Used"), Totem->GetState() != ERewardTotemState::Ready);
    TestTrue(TEXT("Still ticking, to breathe"), Totem->IsActorTickEnabled());

    float Lowest = TNumericLimits<float>::Max();
    float Highest = 0.0f;
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        Scene.Step(0.1f);
        Lowest = FMath::Min(Lowest, Light->Intensity);
        Highest = FMath::Max(Highest, Light->Intensity);
    }
    TestTrue(FString::Printf(TEXT("It breathes (%.2f to %.2f)"), Lowest, Highest), Highest - Lowest > Totem->CrystalLightIntensity * 0.15f);
    TestTrue(TEXT("Never past full"), Highest <= Totem->CrystalLightIntensity + 0.01f);
    TestTrue(TEXT("The light is the warm glow colour"), FLinearColor(Light->GetLightColor()).Equals(Totem->CrystalGlowColor, 0.05f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemBubbleTest,
    "GrantMoney.Rewards.Totem.SoftBubbleShowsTheRangeAndGlowsWithTheCrystal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemBubbleTest::RunTest(const FString& Parameters)
{
    // The colour on its own: the crystal's colour, dim when empty, brighter when charged, breathing.
    const ARewardTotem* Defaults = GetDefault<ARewardTotem>();
    const FLinearColor Empty = Defaults->ComputeBubbleColor(0.0f, 1.0f);
    const FLinearColor Full = Defaults->ComputeBubbleColor(1.0f, 1.0f);
    TestTrue(TEXT("Visible before charging"), Empty.GetMax() > 0.05f);
    TestTrue(TEXT("Cool when empty"), Empty.B > Empty.R);
    TestTrue(TEXT("Warm when full"), Full.R > Full.B);
    TestTrue(TEXT("Brighter when full"), Full.GetMax() > Empty.GetMax() * 1.5f);
    TestTrue(TEXT("Breathes"), Defaults->ComputeBubbleColor(1.0f, 0.7f).GetMax() < Full.GetMax());
    const FVector DefaultScale = Defaults->GetBubble()->GetRelativeScale3D();
    TestTrue(TEXT("A low dome"), DefaultScale.Z > 0.0 && DefaultScale.Z < DefaultScale.X);
    TestEqual(TEXT("250 cm across in radius by default"), Defaults->GetBubbleRadius(), 250.0f, 0.5f);

    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }
    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene);
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }

    UStaticMeshComponent* Bubble = Totem->GetBubble();
    UStaticMeshComponent* Ground = Totem->GetGroundGlow();
    if (!TestNotNull(TEXT("Has a bubble"), Bubble) || !TestNotNull(TEXT("And a ground light"), Ground))
    {
        return false;
    }

    // Sized to the range: basic shapes are 100 cm across.
    const double Diameter = 2.0 * Totem->GetBubbleRadius();
    TestEqual(TEXT("The bubble is as wide as the range"), Bubble->Bounds.BoxExtent.X * 2.0, Diameter, 2.0);
    TestTrue(TEXT("And lower than it is wide"), Bubble->Bounds.BoxExtent.Z < Bubble->Bounds.BoxExtent.X);
    TestEqual(TEXT("The ground light too"), Ground->Bounds.BoxExtent.X * 2.0, Diameter, 2.0);
    TestTrue(TEXT("Neither gets in the way"), Bubble->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Ground->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TestTrue(TEXT("Neither casts a shadow"), !Bubble->CastShadow && !Ground->CastShadow);

    // Scaled and moved like in the viewport: the bubble keeps it through a rebuild (the construction that runs
    // on every edit), and the ground light follows it, just above the ground.
    ARewardTotem* Wide = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        Config.GetBubble()->SetRelativeScale3D(FVector(7.5, 7.5, 3.0));
        Config.GetBubble()->SetRelativeLocation(FVector(40.0, 0.0, 0.0));
    });
    if (TestNotNull(TEXT("Wide spawned"), Wide))
    {
        Wide->RerunConstructionScripts();
        UStaticMeshComponent* WideBubble = Wide->GetBubble();
        UStaticMeshComponent* WideGround = Wide->GetGroundGlow();
        TestTrue(TEXT("The scale is kept"), WideBubble->GetRelativeScale3D().Equals(FVector(7.5, 7.5, 3.0)));
        TestTrue(TEXT("And the move"), WideBubble->GetRelativeLocation().Equals(FVector(40.0, 0.0, 0.0)));
        TestEqual(TEXT("A bigger bubble"), WideBubble->Bounds.BoxExtent.X * 2.0, 750.0, 3.0);
        TestEqual(TEXT("Its ground light as wide"), WideGround->Bounds.BoxExtent.X * 2.0, 750.0, 3.0);
        TestEqual(TEXT("Under it"), WideGround->GetComponentLocation().X - Wide->GetActorLocation().X, 40.0, 0.5);
        TestEqual(TEXT("Just above the ground"), WideGround->GetComponentLocation().Z - Wide->GetActorLocation().Z, 3.0, 0.1);
        TestEqual(TEXT("The bubble's radius"), Wide->GetBubbleRadius(), 375.0f, 0.5f);
        Wide->Destroy();
    }

    UMaterialInstanceDynamic* BubbleGlow = Cast<UMaterialInstanceDynamic>(Bubble->GetMaterial(0));
    UMaterialInstanceDynamic* GroundGlow = Cast<UMaterialInstanceDynamic>(Ground->GetMaterial(0));
    if (!TestNotNull(TEXT("The bubble can glow"), BubbleGlow) || !TestNotNull(TEXT("The ground light can glow"), GroundGlow))
    {
        return false;
    }
    TestTrue(TEXT("The bubble material"), BubbleGlow->GetMaterial() && BubbleGlow->GetMaterial()->GetName() == TEXT("M_ShrineBubble"));
    TestTrue(TEXT("The soft ground material"), GroundGlow->GetMaterial() && GroundGlow->GetMaterial()->GetName() == TEXT("M_ShrineGroundGlow"));

    auto ColorOf = [](UMaterialInstanceDynamic* Glow) { FLinearColor Value(-1, -1, -1); Glow->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Value); return Value; };

    Scene.Step(0.2f);
    const FLinearColor Idle = ColorOf(BubbleGlow);
    TestTrue(TEXT("Shown and softly glowing before charging"), Bubble->IsVisible() && Idle.GetMax() > 0.05f);
    TestTrue(TEXT("The ground is dimmer than the bubble"), ColorOf(GroundGlow).GetMax() < Idle.GetMax());

    Scene.Player->SetActorLocation(TotemTest::Near);
    Scene.Step(0.7f);
    TestTrue(TEXT("Brighter and warmer while charging"), ColorOf(BubbleGlow).GetMax() > Idle.GetMax() && ColorOf(BubbleGlow).R > Idle.R);

    Scene.Step(1.0f);
    TestTrue(TEXT("Used"), Totem->GetState() != ERewardTotemState::Ready);
    TestFalse(TEXT("Gone once used"), Bubble->IsVisible() || Ground->IsVisible());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRewardTotemBubbleChargeTest,
    "GrantMoney.Rewards.Totem.ChargesWhenThePlayerTouchesTheBubble",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardTotemBubbleChargeTest::RunTest(const FString& Parameters)
{
    // The rule on its own: a 500 cm bubble (radius 250) at the origin.
    const FTransform Round(FQuat::Identity, FVector::ZeroVector, FVector(5.0, 5.0, 2.75));
    float Depth = 0.0f;
    TestTrue(TEXT("The centre is inside"), ARewardTotem::IsTouchingBubble(Round, FVector::ZeroVector, 0.0f, Depth) && FMath::IsNearlyEqual(Depth, 1.0f));
    TestTrue(TEXT("Just inside the edge"), ARewardTotem::IsTouchingBubble(Round, FVector(245.0, 0.0, 0.0), 0.0f, Depth));
    TestFalse(TEXT("Just outside, with no width"), ARewardTotem::IsTouchingBubble(Round, FVector(260.0, 0.0, 0.0), 0.0f, Depth));
    TestTrue(TEXT("Just outside, but its 34 cm body touches the bubble"), ARewardTotem::IsTouchingBubble(Round, FVector(280.0, 0.0, 0.0), 34.0f, Depth));
    TestFalse(TEXT("Well outside"), ARewardTotem::IsTouchingBubble(Round, FVector(300.0, 0.0, 0.0), 34.0f, Depth));
    TestTrue(TEXT("Height does not matter (standing on the dome's ground)"), ARewardTotem::IsTouchingBubble(Round, FVector(200.0, 0.0, 400.0), 0.0f, Depth));

    // Stretched and moved: the bubble's own shape and place.
    const FTransform Long(FQuat::Identity, FVector(100.0, 0.0, 0.0), FVector(10.0, 4.0, 2.0));
    TestTrue(TEXT("Far along its long side"), ARewardTotem::IsTouchingBubble(Long, FVector(100.0 + 480.0, 0.0, 0.0), 0.0f, Depth));
    TestFalse(TEXT("Not as far across its short side"), ARewardTotem::IsTouchingBubble(Long, FVector(100.0, 480.0, 0.0), 0.0f, Depth));
    TestTrue(TEXT("Measured from where it was moved to"), ARewardTotem::IsTouchingBubble(Long, FVector(-350.0, 0.0, 0.0), 0.0f, Depth));

    // In the world: a bigger bubble charges from its edge, with no separate range.
    EffectTest::FScene Scene;
    if (!Scene.Create(*this, TotemTest::Far))
    {
        return false;
    }
    ARewardTotem* Totem = TotemTest::SpawnTotem(Scene, [](ARewardTotem& Config)
    {
        Config.GetBubble()->SetRelativeScale3D(FVector(8.0, 8.0, 3.0));
    });
    if (!TestNotNull(TEXT("Totem spawned"), Totem))
    {
        return false;
    }
    const float Radius = Totem->GetBubbleRadius();
    const float Body = Scene.Player->GetSimpleCollisionRadius();
    TestEqual(TEXT("A 400 cm bubble"), Radius, 400.0f, 0.5f);

    Scene.Player->SetActorLocation(FVector(Radius + Body + 30.0f, 0.0f, 100.0f));
    Scene.Step(0.3f);
    TestEqual(TEXT("Outside: no charge"), Totem->GetChargeProgress(), 0.0f);

    Scene.Player->SetActorLocation(FVector(Radius + Body * 0.5f, 0.0f, 100.0f));
    Scene.Step(0.3f);
    TestTrue(FString::Printf(TEXT("Its edge touching the bubble: charging (%.2f)"), Totem->GetChargeProgress()), Totem->GetChargeProgress() > 0.1f);
    return true;
}

#endif
