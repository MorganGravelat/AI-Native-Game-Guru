// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Test helper only (SCRUM-X4). Included by the automatic attack tests.

#include "CoreMinimal.h"
#include "AutoAttackComponent.h"
#include "CombatDamageSubsystem.h"
#include "EnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "HealthComponent.h"
#include "Misc/AutomationTest.h"
#include "SlimeEnemy.h"
#include "StatsComponent.h"
#include "Tests/AutomationCommon.h"

namespace AttackSceneTest
{
	constexpr float Step = 0.02f;

	// An empty game world with play started and an attacker at the origin: a plain character standing in
	// for the player, with a UStatsComponent (so upgrades and buffs can be applied) and a UHealthComponent.
	// Enemies are real enemy classes, frozen: no movement and no tick, so they stay exactly where a test
	// puts them and never fight back. Their movement component keeps its mode but is not ticked: a
	// knockback is then accepted (a character with movement disabled refuses to be launched) and stays
	// readable as the pending launch, because nothing ever acts on it. The crit rolls are seeded, so every
	// run rolls the same.
	struct FScene
	{
		FTestWorldWrapper WorldWrapper;
		ACharacter* Attacker = nullptr;
		UStatsComponent* Stats = nullptr;
		UHealthComponent* AttackerHealth = nullptr;

		bool Create(FAutomationTestBase& Test, int32 CritSeed = 4242)
		{
			if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
			{
				WorldWrapper.ForwardErrorMessages(&Test);
				return false;
			}

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Attacker = World()->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(FVector::ZeroVector), Params);
			if (!Test.TestNotNull(TEXT("Attacker spawned"), Attacker))
			{
				return false;
			}
			Attacker->GetCharacterMovement()->DisableMovement();

			// Stats and health first, so an attack added afterwards finds them in its BeginPlay.
			Stats = NewObject<UStatsComponent>(Attacker);
			Stats->RegisterComponent();
			AttackerHealth = NewObject<UHealthComponent>(Attacker);
			AttackerHealth->RegisterComponent();

			UCombatDamageSubsystem* Damage = DamageSubsystem();
			if (!Test.TestNotNull(TEXT("Combat damage subsystem exists"), Damage))
			{
				return false;
			}
			Damage->SetRandomSeed(CritSeed);
			return true;
		}

		UWorld* World() const { return WorldWrapper.GetTestWorld(); }

		UCombatDamageSubsystem* DamageSubsystem() const { return World()->GetSubsystem<UCombatDamageSubsystem>(); }

		// Adds an attack component to the attacker. Configure runs before it is registered (and so before
		// its BeginPlay); StartLevel 0 leaves it locked.
		template <typename T>
		T* AddAttack(int32 StartLevel = 1, TFunctionRef<void(T&)> Configure = [](T&) {})
		{
			T* Attack = NewObject<T>(Attacker);
			Attack->BaseLevel = StartLevel;
			Configure(*Attack);
			Attack->RegisterComponent();
			return Attack;
		}

		// A frozen enemy whose capsule centre is at Location.
		template <typename T>
		T* SpawnEnemy(const FVector& Location)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			T* Enemy = World()->template SpawnActor<T>(T::StaticClass(), FTransform(Location), Params);
			if (Enemy)
			{
				Enemy->GetCharacterMovement()->SetComponentTickEnabled(false);
				Enemy->SetActorTickEnabled(false);
			}
			return Enemy;
		}

		ASlimeEnemy* SpawnSlime(const FVector& Location) { return SpawnEnemy<ASlimeEnemy>(Location); }

		// Advances the world in small steps.
		void Tick(float Seconds, float StepSeconds = Step)
		{
			for (float Elapsed = 0.0f; Elapsed < Seconds - UE_KINDA_SMALL_NUMBER; Elapsed += StepSeconds)
			{
				WorldWrapper.TickTestWorld(StepSeconds);
			}
		}

		void SetPaused(bool bPaused) const
		{
			World()->GetWorldSettings()->SetPauserPlayerState(bPaused ? World()->SpawnActor<APlayerState>() : nullptr);
		}
	};

	inline float HealthOf(const AEnemyBase* Enemy)
	{
		return Enemy->GetHealth()->GetHealth();
	}

	// The launch an enemy has been given and not yet acted on. Frozen enemies never act on it, so it
	// stays readable for the rest of the test. Zero if the enemy was never knocked back.
	inline FVector PendingLaunchOf(const AEnemyBase* Enemy)
	{
		return Enemy->GetCharacterMovement()->PendingLaunchVelocity;
	}
}
