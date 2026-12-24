#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CombatEventsSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ContactDamageComponent.h"
#include "EnemyBase.h"
#include "EnemyEmergenceComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HealthComponent.h"
#include "SlimeEnemy.h"
#include "StatsComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/CombatTestListener.h"
#include "Tests/EmergenceTestTypes.h"

// Characters refuse engine damage (UGameplayStatics::ApplyDamage) in a world without a Game Mode
// (APawn::ShouldTakeDamage), and the test world has none. These tests therefore damage the enemy's
// health component directly; the engine path is covered by HealthComponent.EngineDamage and by the
// GrantMoney.DamageEnemies console command in PIE.

namespace EnemyTest
{
    // An empty game world with play started, one AEnemyBase (BeginPlay runs on spawn) and a listener
    // bound to UCombatEventsSubsystem::OnEnemyKilled. Destroyed when this goes out of scope.
    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        AEnemyBase* Enemy = nullptr;
        UCombatTestListener* Listener = nullptr;

        bool Create(FAutomationTestBase& Test)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            UWorld* World = WorldWrapper.GetTestWorld();
            Enemy = World->SpawnActor<AEnemyBase>();
            if (!Test.TestNotNull(TEXT("Enemy spawned"), Enemy) || !Test.TestNotNull(TEXT("Enemy has health"), Enemy->GetHealth()))
            {
                return false;
            }

            UCombatEventsSubsystem* CombatEvents = World->GetSubsystem<UCombatEventsSubsystem>();
            if (!Test.TestNotNull(TEXT("Combat events subsystem exists"), CombatEvents))
            {
                return false;
            }

            Listener = NewObject<UCombatTestListener>();
            CombatEvents->OnEnemyKilled.AddDynamic(Listener, &UCombatTestListener::OnEnemyKilled);
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseCombatDefaultsTest,
    "GrantMoney.Combat.EnemyBase.CombatDefaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseCombatDefaultsTest::RunTest(const FString& Parameters)
{
    EnemyTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    const UStatsComponent* Stats = Scene.Enemy->GetStats();
    TestEqual(TEXT("MaxHealth stat"), Stats->GetStat(EGrantMoneyStat::MaxHealth), 30.0f);
    TestEqual(TEXT("ContactDamage stat"), Stats->GetStat(EGrantMoneyStat::ContactDamage), 10.0f);
    TestEqual(TEXT("AttackInterval stat"), Stats->GetStat(EGrantMoneyStat::AttackInterval), 1.0f);
    TestEqual(TEXT("Health reads max health from the stat"), Scene.Enemy->GetHealth()->GetMaxHealth(), 30.0f);
    TestEqual(TEXT("Starts at full health"), Scene.Enemy->GetHealth()->GetHealth(), 30.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseDeathTest,
    "GrantMoney.Combat.EnemyBase.Death",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseDeathTest::RunTest(const FString& Parameters)
{
    EnemyTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AEnemyBase* Enemy = Scene.Enemy;
    AActor* Killer = Scene.WorldWrapper.GetTestWorld()->SpawnActor<AActor>();

    Enemy->GetHealth()->ApplyDamage(10.0f, Killer);
    TestEqual(TEXT("Non-lethal damage reports no kill"), Scene.Listener->EnemyKilledCount, 0);
    TestFalse(TEXT("Still alive and in the world"), Enemy->IsActorBeingDestroyed());

    Enemy->GetHealth()->ApplyDamage(100.0f, Killer);
    TestEqual(TEXT("Lethal damage reports one kill"), Scene.Listener->EnemyKilledCount, 1);
    // Get(true): the enemy is destroyed right after the event, which a plain Get() treats as null.
    TestTrue(TEXT("The kill reports this enemy"), Scene.Listener->LastKilledEnemy.Get(true) == Enemy);
    TestTrue(TEXT("The kill is reported before the enemy is destroyed"), Scene.Listener->bKilledEnemyWasAliveWhenReported);
    TestTrue(TEXT("The kill reports the damage causer"), Scene.Listener->LastKiller.Get() == Killer);
    TestTrue(TEXT("With no cleanup delay the enemy is destroyed straight away"), Enemy->IsActorBeingDestroyed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseDelayedCleanupTest,
    "GrantMoney.Combat.EnemyBase.DelayedCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseDelayedCleanupTest::RunTest(const FString& Parameters)
{
    EnemyTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AEnemyBase* Enemy = Scene.Enemy;
    Enemy->DeathCleanupDelay = 2.0f;

    Enemy->GetHealth()->ApplyDamage(1000.0f);
    TestEqual(TEXT("Kill reported"), Scene.Listener->EnemyKilledCount, 1);
    TestFalse(TEXT("Not destroyed yet"), Enemy->IsActorBeingDestroyed());
    TestTrue(TEXT("Destruction is scheduled"), Enemy->GetLifeSpan() > 0.0f);
    TestFalse(TEXT("Stopped ticking (no chasing or contact hits)"), Enemy->IsActorTickEnabled());
    TestFalse(TEXT("Collision is off"), Enemy->GetActorEnableCollision());
    TestTrue(TEXT("Movement is off"), Enemy->GetCharacterMovement()->MovementMode == MOVE_None);

    Enemy->GetHealth()->ApplyDamage(10.0f);
    TestEqual(TEXT("Damage to a dead enemy reports no second kill"), Scene.Listener->EnemyKilledCount, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseDeathTransformTest,
    "GrantMoney.Combat.EnemyBase.DeathTransform",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseDeathTransformTest::RunTest(const FString& Parameters)
{
    EnemyTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AEnemyBase* Enemy = Scene.Enemy;
    TestTrue(TEXT("Identity before death"), Enemy->GetDeathTransform().Equals(FTransform::Identity));

    // Move it first, so the recorded spot is where it died and not where it spawned.
    const FTransform DeathSpot(FRotator(0.0, 45.0, 0.0), FVector(300.0, -200.0, 50.0));
    Enemy->SetActorTransform(DeathSpot);

    Enemy->GetHealth()->ApplyDamage(1000.0f);
    TestEqual(TEXT("Kill reported"), Scene.Listener->EnemyKilledCount, 1);
    TestTrue(TEXT("The enemy was destroyed"), Enemy->IsActorBeingDestroyed());
    TestTrue(TEXT("Readable inside the kill event, before the enemy is removed"), Scene.Listener->LastKilledDeathTransform.Equals(DeathSpot, 0.01f));
    TestTrue(TEXT("Still the death spot after removal"), Enemy->GetDeathTransform().Equals(DeathSpot, 0.01f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseEmergenceGatesBehaviourTest,
    "GrantMoney.Combat.EnemyBase.EmergenceGatesPursuitAndDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseEmergenceGatesBehaviourTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AChaseTestEnemy* Chaser = World->SpawnActor<AChaseTestEnemy>(AChaseTestEnemy::StaticClass(), FTransform(FVector(0.0, 0.0, 50.0)), Params);

    // A plain actor with health: pawns refuse engine damage in a world without a Game Mode (see the note at the top).
    AActor* Victim = World->SpawnActor<AActor>();
    USceneComponent* VictimRoot = NewObject<USceneComponent>(Victim, TEXT("Root"));
    Victim->SetRootComponent(VictimRoot);
    VictimRoot->RegisterComponent();
    VictimRoot->SetWorldLocation(FVector(500.0, 0.0, 50.0));
    UHealthComponent* VictimHealth = NewObject<UHealthComponent>(Victim, TEXT("Health"));
    VictimHealth->RegisterComponent();

    if (!TestNotNull(TEXT("Chaser spawned"), Chaser))
    {
        return false;
    }
    Chaser->ChaseTarget = Victim;

    // An enemy nobody told to emerge behaves as it always did.
    TestFalse(TEXT("Not emerging by default"), Chaser->IsEmerging());
    TestTrue(TEXT("Targetable by default"), Chaser->CanBeTargeted());
    Chaser->Tick(0.1f);
    TestFalse(TEXT("An ordinary enemy walks toward its target"), Chaser->GetPendingMovementInputVector().IsNearlyZero());
    Chaser->ConsumeMovementInputVector();

    // Emerging: no pursuit, no damage.
    Chaser->GetEmergence()->Duration = 1.0f;
    Chaser->BeginEmergence();
    TestTrue(TEXT("Emerging after BeginEmergence"), Chaser->IsEmerging());
    TestFalse(TEXT("Not targetable while emerging"), Chaser->CanBeTargeted());
    Chaser->Tick(0.1f);
    TestTrue(TEXT("No walking while emerging"), Chaser->GetPendingMovementInputVector().IsNearlyZero());

    // Put the victim within reach: still no damage while emerging.
    VictimRoot->SetWorldLocation(FVector(60.0, 0.0, 50.0));
    TestTrue(TEXT("The victim is within reach"), Chaser->GetContactDamage()->IsInReach(Victim));
    Chaser->Tick(0.1f);
    TestEqual(TEXT("No contact damage while emerging"), VictimHealth->GetHealth(), VictimHealth->GetMaxHealth());

    // Finished: both switch on.
    Chaser->GetEmergence()->AdvanceEmergence(1.5f);
    TestFalse(TEXT("No longer emerging"), Chaser->IsEmerging());
    TestTrue(TEXT("Targetable again"), Chaser->CanBeTargeted());
    VictimRoot->SetWorldLocation(FVector(500.0, 0.0, 50.0));
    Chaser->Tick(0.1f);
    TestFalse(TEXT("Walks toward the target after emerging"), Chaser->GetPendingMovementInputVector().IsNearlyZero());
    VictimRoot->SetWorldLocation(FVector(60.0, 0.0, 50.0));
    Chaser->Tick(0.1f);
    TestTrue(TEXT("Contact damage works after emerging"), VictimHealth->GetHealth() < VictimHealth->GetMaxHealth());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseDeathDuringEmergenceTest,
    "GrantMoney.Combat.EnemyBase.DeathDuringEmergence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseDeathDuringEmergenceTest::RunTest(const FString& Parameters)
{
    EnemyTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AEnemyBase* Enemy = Scene.Enemy;
    Enemy->DeathCleanupDelay = 2.0f;
    Enemy->BeginEmergence();
    TestFalse(TEXT("A base enemy has no visual, so emergence ends at once"), Enemy->IsEmerging());

    // Slimes have a visual, so they stay emerging until it is done.
    ASlimeEnemy* Slime = Scene.WorldWrapper.GetTestWorld()->SpawnActor<ASlimeEnemy>();
    if (!TestNotNull(TEXT("Slime spawned"), Slime))
    {
        return false;
    }

    Slime->DeathCleanupDelay = 2.0f;
    Slime->BeginEmergence();
    TestTrue(TEXT("Slime is emerging"), Slime->IsEmerging());
    UStaticMeshComponent* Mesh = Slime->FindComponentByClass<UStaticMeshComponent>();
    TestTrue(TEXT("Visual is flat"), Mesh && Mesh->GetRelativeScale3D().Z < 0.1);

    Slime->GetHealth()->ApplyDamage(1000.0f);
    TestFalse(TEXT("A dead slime is no longer emerging"), Slime->IsEmerging());
    TestFalse(TEXT("A dead slime cannot be targeted"), Slime->CanBeTargeted());
    TestTrue(TEXT("The corpse is back at its normal shape"), Mesh && Mesh->GetRelativeScale3D().Equals(FVector(0.6), 0.001));
    TestEqual(TEXT("Kill reported once"), Scene.Listener->EnemyKilledCount, 1);

    // Emerging a dead enemy does nothing.
    Slime->BeginEmergence();
    TestFalse(TEXT("A dead enemy cannot start emerging"), Slime->IsEmerging());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseTraversalLimitsTest,
    "GrantMoney.Combat.EnemyBase.TraversalLimitsApplyToMovement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseTraversalLimitsTest::RunTest(const FString& Parameters)
{
    // SCRUM-29: MaxStepHeight/MaxWalkableFloorAngle must reach the real movement component (not just sit
    // unused on the enemy), and climbing onto another character's capsule must be turned back on, since
    // ACharacter's own constructor turns it off by default.
    FTestWorldWrapper WorldWrapper;
    if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
    {
        WorldWrapper.ForwardErrorMessages(this);
        return false;
    }

    UWorld* World = WorldWrapper.GetTestWorld();
    AChaseTestEnemy* Chaser = World->SpawnActor<AChaseTestEnemy>();
    if (!TestNotNull(TEXT("Chaser spawned"), Chaser))
    {
        return false;
    }

    TestTrue(TEXT("Another enemy's capsule can be stepped up onto (the engine default is No)"),
        Chaser->GetCapsuleComponent()->CanCharacterStepUpOn == ECB_Yes);

    // Non-default values, so this cannot pass by coincidentally matching the engine's own defaults.
    Chaser->MaxStepHeight = 123.0f;
    Chaser->MaxWalkableFloorAngle = 61.0f;

    AActor* Target = World->SpawnActor<AActor>();
    USceneComponent* TargetRoot = NewObject<USceneComponent>(Target, TEXT("Root"));
    Target->SetRootComponent(TargetRoot);
    TargetRoot->RegisterComponent();
    TargetRoot->SetWorldLocation(FVector(500.0, 0.0, 0.0));
    Chaser->ChaseTarget = Target;

    Chaser->Tick(0.1f);

    const UCharacterMovementComponent* Movement = Chaser->GetCharacterMovement();
    TestEqual(TEXT("MaxStepHeight reaches the movement component"), Movement->MaxStepHeight, 123.0f);
    TestEqual(TEXT("MaxWalkableFloorAngle reaches the movement component"), Movement->GetWalkableFloorAngle(), 61.0f, 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseClimbableSurfaceTest,
    "GrantMoney.Combat.EnemyBase.ClimbableSurfaceRule",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseClimbableSurfaceTest::RunTest(const FString& Parameters)
{
    // SCRUM-29 (Megabonk-style): only a surface that is too steep to walk on and faces the movement roughly
    // head-on is climbed. Moving along +X, with the enemies' 58 degree walkable limit.
    const FVector Forward(1.0, 0.0, 0.0);
    const float WalkableZ = FMath::Cos(FMath::DegreesToRadians(58.0f));
    auto Normal = [](double X, double Y, double Z) { return FVector(X, Y, Z).GetSafeNormal(); };

    TestTrue(TEXT("A vertical wall straight ahead is climbed"), AEnemyBase::IsClimbableSurface(Normal(-1, 0, 0), Forward, WalkableZ));
    TestTrue(TEXT("A slope too steep to walk (70 deg) is climbed"), AEnemyBase::IsClimbableSurface(Normal(-0.94, 0, 0.34), Forward, WalkableZ));
    TestFalse(TEXT("A walkable slope (30 deg) is walked, not climbed"), AEnemyBase::IsClimbableSurface(Normal(-0.5, 0, 0.866), Forward, WalkableZ));
    TestFalse(TEXT("Flat ground is not climbed"), AEnemyBase::IsClimbableSurface(Normal(0, 0, 1), Forward, WalkableZ));
    TestTrue(TEXT("A wall at 45 deg to the movement is climbed"), AEnemyBase::IsClimbableSurface(Normal(-1, -1, 0), Forward, WalkableZ));
    TestFalse(TEXT("A wall the enemy only grazes (70 deg off) is slid past"), AEnemyBase::IsClimbableSurface(Normal(-0.34, -0.94, 0), Forward, WalkableZ));
    TestFalse(TEXT("A wall running alongside is slid past"), AEnemyBase::IsClimbableSurface(Normal(0, -1, 0), Forward, WalkableZ));
    TestFalse(TEXT("A surface facing away is not climbed"), AEnemyBase::IsClimbableSurface(Normal(1, 0, 0), Forward, WalkableZ));
    TestFalse(TEXT("An overhang is not climbed"), AEnemyBase::IsClimbableSurface(Normal(-1, 0, -1), Forward, WalkableZ));
    TestFalse(TEXT("Standing still climbs nothing"), AEnemyBase::IsClimbableSurface(Normal(-1, 0, 0), FVector::ZeroVector, WalkableZ));
    return true;
}

namespace EnemyClimbTest
{
    constexpr double WallNearX = 150.0;
    constexpr double WallFarX = 190.0;
    constexpr double WallHeight = 200.0; // far above any step height: only climbing gets over it

    AActor* AddBlockingBox(UWorld* World, const FVector& Center, const FVector& Extent)
    {
        AActor* Actor = World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor, TEXT("Box"));
        Box->SetBoxExtent(Extent);
        Actor->SetRootComponent(Box);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Box->SetWorldLocation(Center);
        return Actor;
    }

    // Flat ground at Z = 0, a 200 cm wall across the +X path from X 150 to 190, a chaser on the ground at
    // the origin and its target on the ground well past the wall.
    struct FScene
    {
        FTestWorldWrapper WorldWrapper;
        AChaseTestEnemy* Chaser = nullptr;
        AActor* Wall = nullptr;

        bool Create(FAutomationTestBase& Test)
        {
            if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
            {
                WorldWrapper.ForwardErrorMessages(&Test);
                return false;
            }

            UWorld* World = WorldWrapper.GetTestWorld();
            AddBlockingBox(World, FVector(0.0, 0.0, -10.0), FVector(3000.0, 3000.0, 10.0));
            Wall = AddBlockingBox(World, FVector((WallNearX + WallFarX) * 0.5, 0.0, WallHeight * 0.5),
                FVector((WallFarX - WallNearX) * 0.5, 1000.0, WallHeight * 0.5));

            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Chaser = World->SpawnActor<AChaseTestEnemy>(AChaseTestEnemy::StaticClass(), FTransform(FVector(0.0, 0.0, 100.0)), Params);
            if (!Test.TestNotNull(TEXT("Chaser spawned"), Chaser))
            {
                return false;
            }

            AActor* Target = World->SpawnActor<AActor>();
            USceneComponent* TargetRoot = NewObject<USceneComponent>(Target, TEXT("Root"));
            Target->SetRootComponent(TargetRoot);
            TargetRoot->RegisterComponent();
            TargetRoot->SetWorldLocation(FVector(800.0, 0.0, 100.0));
            Chaser->ChaseTarget = Target;
            return true;
        }

        double Bottom() const
        {
            return Chaser->GetActorLocation().Z - Chaser->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseClimbsWallTest,
    "GrantMoney.Combat.EnemyBase.ClimbsWallAtSteadySpeed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseClimbsWallTest::RunTest(const FString& Parameters)
{
    // SCRUM-29 (Megabonk-style): a wall far taller than any step is not walked around or stepped over in
    // one go. The enemy slides up its face at a steady ClimbSpeed, then carries on over the top to the target.
    EnemyClimbTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AChaseTestEnemy* Chaser = Scene.Chaser;
    const float ClimbSpeed = Chaser->ClimbSpeed;
    if (!TestTrue(TEXT("Climbing is on by default"), ClimbSpeed > 0.0f))
    {
        return false;
    }

    constexpr float Step = 1.0f / 60.0f;
    constexpr float RateWindow = 1.0f;
    bool bClimbed = false;
    float ClimbStartTime = -1.0f;
    double ClimbStartBottom = 0.0;
    double ClimbStartX = 0.0;
    double BottomAfterWindow = -1.0;
    double HighestBottom = Scene.Bottom();

    for (float Time = 0.0f; Time < 8.0f; Time += Step)
    {
        Scene.WorldWrapper.TickTestWorld(Step);
        HighestBottom = FMath::Max(HighestBottom, Scene.Bottom());

        if (Chaser->IsClimbing() && !bClimbed)
        {
            bClimbed = true;
            ClimbStartTime = Time;
            ClimbStartBottom = Scene.Bottom();
            ClimbStartX = Chaser->GetActorLocation().X;
        }

        if (bClimbed && BottomAfterWindow < 0.0 && Time >= ClimbStartTime + RateWindow)
        {
            BottomAfterWindow = Scene.Bottom();
            TestTrue(TEXT("Still climbing a second in (the wall is taller than one second of climbing)"), Chaser->IsClimbing());
        }
    }

    if (!TestTrue(TEXT("The enemy started climbing at the wall"), bClimbed))
    {
        return false;
    }

    // Climbing starts from the ground, with the capsule's front within the probe distance of the face.
    const double FrontAtClimbStart = ClimbStartX + Chaser->GetCapsuleComponent()->GetScaledCapsuleRadius();
    TestTrue(TEXT("It started climbing at the wall's face, not before reaching it"),
        FrontAtClimbStart > EnemyClimbTest::WallNearX - 15.0 && FrontAtClimbStart <= EnemyClimbTest::WallNearX + 1.0);
    TestTrue(TEXT("It started climbing from the ground"), ClimbStartBottom < 20.0);
    TestEqual(TEXT("Climb rate over one second is ClimbSpeed"), static_cast<float>(BottomAfterWindow - ClimbStartBottom), ClimbSpeed * RateWindow, ClimbSpeed * 0.2f);
    TestTrue(TEXT("It got its feet above the top of the wall"), HighestBottom >= EnemyClimbTest::WallHeight - 5.0);
    TestTrue(TEXT("It ended past the wall, toward the target"), Chaser->GetActorLocation().X > EnemyClimbTest::WallFarX);
    TestFalse(TEXT("It is no longer climbing"), Chaser->IsClimbing());
    TestTrue(TEXT("Gravity is back on once over"), Chaser->GetCharacterMovement()->MovementMode != MOVE_Flying);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseNoClimbTagTest,
    "GrantMoney.Combat.EnemyBase.NoClimbTagIsNeverClimbed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseNoClimbTagTest::RunTest(const FString& Parameters)
{
    // SCRUM-29: anything tagged NoClimbTag (the map boundary wall carries it on its component) is never
    // climbed, whether the tag is on the actor or on the component that was hit.
    for (const bool bTagComponent : { false, true })
    {
        EnemyClimbTest::FScene Scene;
        if (!Scene.Create(*this))
        {
            return false;
        }

        if (bTagComponent)
        {
            Scene.Wall->GetRootComponent()->ComponentTags.Add(AEnemyBase::NoClimbTag);
        }
        else
        {
            Scene.Wall->Tags.Add(AEnemyBase::NoClimbTag);
        }

        const TCHAR* Where = bTagComponent ? TEXT("component tag") : TEXT("actor tag");
        bool bEverClimbed = false;
        double HighestBottom = Scene.Bottom();
        constexpr float Step = 1.0f / 60.0f;
        for (float Time = 0.0f; Time < 3.0f; Time += Step)
        {
            Scene.WorldWrapper.TickTestWorld(Step);
            bEverClimbed |= Scene.Chaser->IsClimbing();
            HighestBottom = FMath::Max(HighestBottom, Scene.Bottom());
        }

        TestFalse(FString::Printf(TEXT("Never climbs (%s)"), Where), bEverClimbed);
        TestTrue(FString::Printf(TEXT("Stays on the ground (%s)"), Where), HighestBottom < 20.0);
        TestTrue(FString::Printf(TEXT("Stays on the near side (%s)"), Where), Scene.Chaser->GetActorLocation().X < EnemyClimbTest::WallNearX);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FEnemyBaseDifficultyScalingTest,
    "GrantMoney.Combat.EnemyBase.DifficultyScalingMultipliesHealthAndDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnemyBaseDifficultyScalingTest::RunTest(const FString& Parameters)
{
    EnemyTest::FScene Scene;
    if (!Scene.Create(*this))
    {
        return false;
    }

    AEnemyBase* Enemy = Scene.Enemy;
    const float BaseHealth = Enemy->GetHealth()->GetMaxHealth();
    const float BaseDamage = Enemy->GetStats()->GetStat(EGrantMoneyStat::ContactDamage);
    TestFalse(TEXT("No scaling until asked"), Enemy->HasDifficultyScaling());
    TestEqual(TEXT("Attacks are at their own damage by default"), Enemy->GetAttackDamageScale(), 1.0f);

    // Hurt it first: scaling a fresh spawn must still leave it at full health.
    Enemy->GetHealth()->ApplyDamage(5.0f);

    // Hell's numbers.
    Enemy->ApplyDifficultyScaling(2.4f, 1.7f);
    TestTrue(TEXT("Scaled"), Enemy->HasDifficultyScaling());
    TestEqual(TEXT("Max health is multiplied"), Enemy->GetHealth()->GetMaxHealth(), BaseHealth * 2.4f, 0.01f);
    TestEqual(TEXT("and it starts at the new full health"), Enemy->GetHealth()->GetHealth(), BaseHealth * 2.4f, 0.01f);
    TestEqual(TEXT("Touch damage is multiplied"), Enemy->GetStats()->GetStat(EGrantMoneyStat::ContactDamage), BaseDamage * 1.7f, 0.01f);
    TestEqual(TEXT("Attacks with their own damage number get the same factor"), Enemy->GetAttackDamageScale(), 1.7f);
    TestEqual(TEXT("The base stats are untouched: these are modifiers"), Enemy->GetStats()->GetBaseStat(EGrantMoneyStat::MaxHealth), BaseHealth);

    // Only the first call counts, so nothing can scale an enemy twice.
    Enemy->ApplyDifficultyScaling(10.0f, 10.0f);
    TestEqual(TEXT("A second call does not multiply health again"), Enemy->GetHealth()->GetMaxHealth(), BaseHealth * 2.4f, 0.01f);
    TestEqual(TEXT("nor damage"), Enemy->GetAttackDamageScale(), 1.7f);

    // A multiplier of 1 changes nothing (Grassy Plains).
    AEnemyBase* Plain = Scene.WorldWrapper.GetTestWorld()->SpawnActor<AEnemyBase>();
    Plain->ApplyDifficultyScaling(1.0f, 1.0f);
    TestEqual(TEXT("x1 health is the same health"), Plain->GetHealth()->GetMaxHealth(), BaseHealth);
    TestEqual(TEXT("x1 damage is the same damage"), Plain->GetStats()->GetStat(EGrantMoneyStat::ContactDamage), BaseDamage);
    TestEqual(TEXT("and adds no modifiers"), Plain->GetStats()->GetModifiers().Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
