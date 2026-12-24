#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DashComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GrantMoneyPlayerCharacter.h"
#include "HealthComponent.h"
#include "LevelComponent.h"
#include "PlayerRunSnapshot.h"
#include "StarterWeaponComponent.h"
#include "StatsComponent.h"
#include "TemporaryEffect.h"
#include "TemporaryEffectComponent.h"
#include "Tests/AutomationCommon.h"
#include "TotemOfferComponent.h"
#include "UpgradeComponent.h"

// Carrying the player from one level to the next (SCRUM-X5): everything they earned is copied off the
// old player and put on a brand new one, with nothing lost and nothing applied twice.

namespace SnapshotTest
{
    // A game world with play started. Players are real player characters (frozen, weapon disarmed),
    // so every real component takes part: stats, health, level, upgrades, effects and the dash.
    struct FScene
    {
        FTestWorldWrapper WorldWrapper;

        bool Create(FAutomationTestBase& Test)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }
            return true;
        }

        UWorld* World() const { return WorldWrapper.GetTestWorld(); }

        AGrantMoneyPlayerCharacter* SpawnPlayer(const FVector& Location)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AGrantMoneyPlayerCharacter* Player = World()->SpawnActor<AGrantMoneyPlayerCharacter>(AGrantMoneyPlayerCharacter::StaticClass(), FTransform(Location), Params);
            if (Player)
            {
                Player->GetCharacterMovement()->DisableMovement();
                Player->GetStarterWeapon()->TargetRange = 0.0f;
            }
            return Player;
        }
    };

    // A permanent +10% move speed, like a Swiftness totem's reward.
    UStatModifierEffect* MakeTotemBuff(bool bPermanent, EGrantMoneyStat Stat, float Magnitude, const FName StackKey)
    {
        UStatModifierEffect* Effect = NewObject<UStatModifierEffect>();
        Effect->Stat = Stat;
        Effect->ModifierOp = EGrantMoneyStatModifierOp::Multiplicative;
        Effect->Magnitude = Magnitude;
        Effect->bPermanent = bPermanent;
        Effect->Duration = 30.0f;
        Effect->bShowAura = false;
        Effect->StackKey = StackKey;
        Effect->DisplayName = FText::FromName(StackKey);
        return Effect;
    }

    int32 StacksOf(const UUpgradeComponent* Upgrades, const FName Id)
    {
        return Upgrades->GetStackCount(Id);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerRunSnapshotRoundTripTest,
    "GrantMoney.Campaign.PlayerSnapshot.EverythingEarnedArrivesOnTheNextLevelOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerRunSnapshotRoundTripTest::RunTest(const FString& Parameters)
{
    SnapshotTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AGrantMoneyPlayerCharacter* Old = Scene.SpawnPlayer(FVector(0.0, 0.0, 200.0));
    AGrantMoneyPlayerCharacter* Fresh = Scene.SpawnPlayer(FVector(2000.0, 0.0, 200.0));
    if (!TestNotNull(TEXT("The old player"), Old) || !TestNotNull(TEXT("The new player"), Fresh))
    {
        return false;
    }

    UStatsComponent* OldStats = Old->GetStats();
    UUpgradeComponent* OldUpgrades = Old->GetUpgradeComponent();

    // What a fresh player has, to compare against later.
    const float FreshDamage = Fresh->GetStats()->GetStat(EGrantMoneyStat::Damage);
    const float FreshMaxHealth = Fresh->GetHealth()->GetMaxHealth();
    const float FreshMoveSpeed = Fresh->GetStats()->GetStat(EGrantMoneyStat::MoveSpeed);

    // --- A run's worth of progress on the old player. ---

    // Upgrades, including an attack unlocked and levelled.
    TestEqual(TEXT("Damage picked three times"), OldUpgrades->GrantUpgrade(TEXT("Damage"), 3), 3);
    TestEqual(TEXT("Move Speed picked once"), OldUpgrades->GrantUpgrade(TEXT("MoveSpeed"), 1), 1);
    TestEqual(TEXT("Orbiting Blades unlocked and levelled"), OldUpgrades->GrantUpgrade(TEXT("OrbitBlades"), 2), 2);

    // XP: 27 with the default thresholds (10, 15, 20...) is level 3 with 2 XP into it. The two choices
    // that brings are still waiting to be answered when the level is left.
    OldStats->SetBaseStat(EGrantMoneyStat::Experience, 27.0f);
    TestEqual(TEXT("The old player is level 3"), Old->GetLevelComponent()->GetLevel(), 3);
    TestEqual(TEXT("with 2 XP into it"), Old->GetLevelComponent()->GetXpIntoLevel(), 2.0f);
    TestEqual(TEXT("Two upgrade choices are waiting"), OldUpgrades->GetPendingChoiceCount(), 2);

    // Permanent stat boosts from pickups.
    OldStats->AddPermanentModifier(EGrantMoneyStat::MaxHealth, EGrantMoneyStatModifierOp::Additive, 20.0f);
    OldStats->AddPermanentModifier(EGrantMoneyStat::Damage, EGrantMoneyStatModifierOp::Additive, 2.0f);

    // A permanent totem buff, and a timed one that must not come along.
    UTemporaryEffectComponent* OldEffects = UTemporaryEffectComponent::FindOrAdd(Old);
    TestNotNull(TEXT("Permanent buff applied"), OldEffects->ApplyEffect(SnapshotTest::MakeTotemBuff(true, EGrantMoneyStat::MoveSpeed, 0.1f, TEXT("Totem.MoveSpeed"))));
    TestNotNull(TEXT("Timed buff applied"), OldEffects->ApplyEffect(SnapshotTest::MakeTotemBuff(false, EGrantMoneyStat::AttackInterval, -0.3f, TEXT("Timed.Frenzy"))));

    Old->GetTotemOffers()->SetRefreshesUsed(2);

    // Hurt to half health.
    Old->GetHealth()->ApplyDamage(Old->GetHealth()->GetHealth() - Old->GetHealth()->GetMaxHealth() * 0.5f);
    TestEqual(TEXT("The old player is at half health"), Old->GetHealth()->GetHealthFraction(), 0.5f, 0.001f);

    const float OldDamage = OldStats->GetStat(EGrantMoneyStat::Damage);
    const float OldMaxHealth = Old->GetHealth()->GetMaxHealth();
    const float OldMoveSpeed = OldStats->GetStat(EGrantMoneyStat::MoveSpeed);
    const float OldBladesLevel = OldStats->GetStat(EGrantMoneyStat::OrbitBladesLevel);
    TestTrue(TEXT("The old player really is stronger than a fresh one"), OldDamage > FreshDamage && OldMaxHealth > FreshMaxHealth && OldMoveSpeed > FreshMoveSpeed);

    // --- Capture. ---
    FPlayerRunSnapshot Snapshot;
    TestTrue(TEXT("Captured"), FPlayerRunSnapshotter::Capture(Old, GetTransientPackage(), Snapshot));
    TestTrue(TEXT("The snapshot is valid"), Snapshot.bValid);
    TestEqual(TEXT("Level saved"), Snapshot.Level, 3);
    TestEqual(TEXT("XP into the level saved"), Snapshot.XpIntoLevel, 2.0f);
    TestEqual(TEXT("XP total saved"), Snapshot.Experience, 27.0f);
    TestEqual(TEXT("Three different upgrades saved"), Snapshot.Upgrades.Num(), 3);
    TestEqual(TEXT("Two stat boosts saved"), Snapshot.StatBoosts.Num(), 2);
    TestEqual(TEXT("Only the permanent buff saved"), Snapshot.PermanentEffects.Num(), 1);
    TestEqual(TEXT("Half health saved"), Snapshot.HealthFraction, 0.5f, 0.001f);
    TestEqual(TEXT("The waiting choices saved"), Snapshot.PendingUpgradeChoices, 2);
    if (Snapshot.PermanentEffects.Num() == 1)
    {
        TestFalse(TEXT("The saved buff is a copy that is not applied to anything"), Snapshot.PermanentEffects[0]->IsApplied());
        TestTrue(TEXT("and is not the old player's own object"), Snapshot.PermanentEffects[0] != OldEffects->GetActiveEffects()[0].Effect);
    }

    // --- Apply to the fresh player, with a quarter heal on arrival. ---
    TestTrue(TEXT("Applied"), FPlayerRunSnapshotter::Apply(Snapshot, Fresh, 0.25f));

    TestEqual(TEXT("Used totem refreshes stay used"), Fresh->GetTotemOffers()->GetRefreshesUsed(), 2);

    // Level and XP, without a level-up being announced for levels already earned...
    TestEqual(TEXT("Level carried"), Fresh->GetLevelComponent()->GetLevel(), 3);
    TestEqual(TEXT("XP into the level carried"), Fresh->GetLevelComponent()->GetXpIntoLevel(), 2.0f);
    TestEqual(TEXT("XP total carried"), Fresh->GetExperience(), 27.0f);

    // ...so the only choices waiting are the two the player had not answered yet.
    TestEqual(TEXT("Exactly the unanswered choices are offered again"), Fresh->GetUpgradeComponent()->GetPendingChoiceCount(), 2);

    // Upgrades: the same picks, the same stacks.
    const UUpgradeComponent* NewUpgrades = Fresh->GetUpgradeComponent();
    TestEqual(TEXT("Damage stacks"), SnapshotTest::StacksOf(NewUpgrades, TEXT("Damage")), 3);
    TestEqual(TEXT("Move Speed stacks"), SnapshotTest::StacksOf(NewUpgrades, TEXT("MoveSpeed")), 1);
    TestEqual(TEXT("Orbiting Blades level"), SnapshotTest::StacksOf(NewUpgrades, TEXT("OrbitBlades")), 2);
    TestEqual(TEXT("Nothing else was picked"), NewUpgrades->GetPickedUpgrades().Num(), 3);

    // Stats: exactly the old player's values. Anything applied twice would overshoot here.
    const UStatsComponent* NewStats = Fresh->GetStats();
    TestEqual(TEXT("Damage is the same, not doubled"), NewStats->GetStat(EGrantMoneyStat::Damage), OldDamage, 0.001f);
    TestEqual(TEXT("Max health is the same"), Fresh->GetHealth()->GetMaxHealth(), OldMaxHealth, 0.001f);
    TestEqual(TEXT("Move speed is the same: the upgrade and the permanent buff, once each"), NewStats->GetStat(EGrantMoneyStat::MoveSpeed), OldMoveSpeed, 0.001f);
    TestEqual(TEXT("The attack is unlocked at the same level"), NewStats->GetStat(EGrantMoneyStat::OrbitBladesLevel), OldBladesLevel);
    TestEqual(TEXT("The movement component follows the carried speed"), Fresh->GetCharacterMovement()->MaxWalkSpeed, OldMoveSpeed, 0.01f);

    // The timed buff stayed behind.
    TestEqual(TEXT("The timed buff did not come along"), NewStats->GetStat(EGrantMoneyStat::AttackInterval), Fresh->GetStats()->GetBaseStat(EGrantMoneyStat::AttackInterval), 0.001f);
    const UTemporaryEffectComponent* NewEffects = Fresh->FindComponentByClass<UTemporaryEffectComponent>();
    if (TestNotNull(TEXT("The new player has an effect runner"), NewEffects))
    {
        TestEqual(TEXT("One effect: the permanent one"), NewEffects->GetActiveEffectCount(), 1);
        TestTrue(TEXT("It is permanent"), NewEffects->GetActiveEffects()[0].Effect->bPermanent);
    }

    // Stat boosts are permanent on the new player too, so they carry to the level after this one.
    TestEqual(TEXT("Stat boosts are recorded as permanent again"), NewStats->GetPermanentModifiers().Num(), 2);

    // Health: what they left with, plus the arrival heal.
    TestEqual(TEXT("Half health plus a quarter"), Fresh->GetHealth()->GetHealthFraction(), 0.75f, 0.001f);
    TestFalse(TEXT("Arriving does not kill"), Fresh->GetHealth()->IsDead());

    // The dash is ready.
    TestEqual(TEXT("The dash starts with every charge"), Fresh->GetDash()->GetCharges(), Fresh->GetDash()->GetMaxCharges());
    TestEqual(TEXT("and no cooldown running"), Fresh->GetDash()->GetCooldownRemaining(), 0.0f);

    // A second level: capturing the new player gives the same snapshot again (nothing grew on the way).
    FPlayerRunSnapshot Second;
    FPlayerRunSnapshotter::Capture(Fresh, GetTransientPackage(), Second);
    TestEqual(TEXT("Same level"), Second.Level, Snapshot.Level);
    TestEqual(TEXT("Same upgrades"), Second.Upgrades.Num(), Snapshot.Upgrades.Num());
    TestEqual(TEXT("Same stat boosts"), Second.StatBoosts.Num(), Snapshot.StatBoosts.Num());
    TestEqual(TEXT("Same permanent buffs"), Second.PermanentEffects.Num(), Snapshot.PermanentEffects.Num());
    TestEqual(TEXT("Same waiting choices"), Second.PendingUpgradeChoices, Snapshot.PendingUpgradeChoices);

    // The old player was only read.
    TestEqual(TEXT("The old player keeps its damage"), OldStats->GetStat(EGrantMoneyStat::Damage), OldDamage);
    TestEqual(TEXT("and both of its effects"), OldEffects->GetActiveEffectCount(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FPlayerRunSnapshotEdgeCasesTest,
    "GrantMoney.Campaign.PlayerSnapshot.EmptyAndPartialCases",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlayerRunSnapshotEdgeCasesTest::RunTest(const FString& Parameters)
{
    // The arrival heal: added to what the player left with, never past full, never negative.
    TestEqual(TEXT("Half plus a quarter"), FPlayerRunSnapshotter::ComputeArrivalHealthFraction(0.5f, 0.25f), 0.75f);
    TestEqual(TEXT("Capped at full"), FPlayerRunSnapshotter::ComputeArrivalHealthFraction(0.9f, 0.25f), 1.0f);
    TestEqual(TEXT("No heal keeps the health"), FPlayerRunSnapshotter::ComputeArrivalHealthFraction(0.3f, 0.0f), 0.3f);
    TestEqual(TEXT("A negative heal is no heal"), FPlayerRunSnapshotter::ComputeArrivalHealthFraction(0.3f, -1.0f), 0.3f);
    TestEqual(TEXT("A bad saved value is clamped"), FPlayerRunSnapshotter::ComputeArrivalHealthFraction(7.0f, 0.0f), 1.0f);

    SnapshotTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    // Nothing to capture from.
    FPlayerRunSnapshot Snapshot;
    Snapshot.Level = 9;
    TestFalse(TEXT("No player, no snapshot"), FPlayerRunSnapshotter::Capture(nullptr, GetTransientPackage(), Snapshot));
    TestFalse(TEXT("and it is left invalid"), Snapshot.bValid);
    TestEqual(TEXT("and reset"), Snapshot.Level, 1);

    // An invalid snapshot changes nothing.
    AGrantMoneyPlayerCharacter* Player = Scene.SpawnPlayer(FVector(0.0, 0.0, 200.0));
    if (!TestNotNull(TEXT("Player"), Player))
    {
        return false;
    }
    Player->GetHealth()->ApplyDamage(10.0f);
    const float HealthBefore = Player->GetHealth()->GetHealth();
    TestFalse(TEXT("An invalid snapshot is refused"), FPlayerRunSnapshotter::Apply(Snapshot, Player, 0.25f));
    TestEqual(TEXT("and heals nothing"), Player->GetHealth()->GetHealth(), HealthBefore);
    TestEqual(TEXT("and levels nothing"), Player->GetLevelComponent()->GetLevel(), 1);

    Snapshot.bValid = true;
    TestFalse(TEXT("No player to put it on"), FPlayerRunSnapshotter::Apply(Snapshot, nullptr, 0.25f));

    // A brand new player captured and applied to another gives another brand new player.
    AGrantMoneyPlayerCharacter* Other = Scene.SpawnPlayer(FVector(1500.0, 0.0, 200.0));
    FPlayerRunSnapshot Empty;
    TestTrue(TEXT("A fresh player can be captured"), FPlayerRunSnapshotter::Capture(Other, GetTransientPackage(), Empty));
    TestEqual(TEXT("Level 1"), Empty.Level, 1);
    TestEqual(TEXT("No upgrades"), Empty.Upgrades.Num(), 0);
    TestEqual(TEXT("No boosts"), Empty.StatBoosts.Num(), 0);
    TestEqual(TEXT("No buffs"), Empty.PermanentEffects.Num(), 0);
    TestEqual(TEXT("Full health"), Empty.HealthFraction, 1.0f);

    // An actor with no components at all is still safe on both ends.
    AActor* Bare = Scene.World()->SpawnActor<AActor>();
    FPlayerRunSnapshot FromBare;
    TestTrue(TEXT("A bare actor captures as defaults"), FPlayerRunSnapshotter::Capture(Bare, GetTransientPackage(), FromBare));
    TestTrue(TEXT("and anything can be applied to it without crashing"), FPlayerRunSnapshotter::Apply(Empty, Bare, 0.25f));

    Empty.Reset();
    TestFalse(TEXT("Reset makes a snapshot invalid again"), Empty.bValid);
    return true;
}

#endif
