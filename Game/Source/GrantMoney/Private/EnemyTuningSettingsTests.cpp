#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArcherEnemy.h"
#include "BruteEnemy.h"
#include "EnemyTuningSettings.h"
#include "FlyerEnemy.h"
#include "SlimeEnemy.h"
#include "SpitterEnemy.h"

// Project Settings > Game > Enemy Tuning: which Blueprint spawns for each C++ enemy, so it can be tweaked.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyTuningResolveTest,
    "GrantMoney.Enemies.EnemyTuningSettings.SpawnsTheBlueprintSetForEachEnemy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyTuningResolveTest::RunTest(const FString& Parameters)
{
    // The project's own settings: each enemy has its Blueprint, a child of that enemy.
    const TPair<UClass*, const TCHAR*> Enemies[] = {
        { ABruteEnemy::StaticClass(), TEXT("Brute") }, { AFlyerEnemy::StaticClass(), TEXT("Flyer") },
        { ASpitterEnemy::StaticClass(), TEXT("Mole") }, { AArcherEnemy::StaticClass(), TEXT("Wizard") } };
    for (const TPair<UClass*, const TCHAR*>& Enemy : Enemies)
    {
        const UClass* Spawned = UEnemyTuningSettings::Resolve(Enemy.Key).Get();
        TestTrue(FString::Printf(TEXT("%s spawns its Blueprint (%s)"), Enemy.Value, *GetNameSafe(Spawned)), Spawned && Spawned != Enemy.Key && Spawned->IsChildOf(Enemy.Key));
        TestTrue(FString::Printf(TEXT("%s's Blueprint is left as it is"), Enemy.Value), UEnemyTuningSettings::Resolve(const_cast<UClass*>(Spawned)).Get() == Spawned);
    }

    TestTrue(TEXT("Slimes are not swapped (BP_EnemySpawner sets them)"), UEnemyTuningSettings::Resolve(ASlimeEnemy::StaticClass()).Get() == ASlimeEnemy::StaticClass());
    TestTrue(TEXT("Nothing stays nothing"), UEnemyTuningSettings::Resolve(nullptr).Get() == nullptr);

    // Emptied, or set to the wrong kind of enemy: the C++ enemy spawns.
    UEnemyTuningSettings* Settings = NewObject<UEnemyTuningSettings>();
    Settings->BruteClass.Reset();
    Settings->SpitterClass = TSoftClassPtr<ASpitterEnemy>(FSoftObjectPath(AFlyerEnemy::StaticClass()));
    TestTrue(TEXT("Empty: the C++ Brute"), Settings->ResolveWith(ABruteEnemy::StaticClass()).Get() == ABruteEnemy::StaticClass());
    TestTrue(TEXT("Not a Mole: the C++ Mole"), Settings->ResolveWith(ASpitterEnemy::StaticClass()).Get() == ASpitterEnemy::StaticClass());
    return true;
}

#endif
