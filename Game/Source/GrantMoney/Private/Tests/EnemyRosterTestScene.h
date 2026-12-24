// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnemyBase.h"
#include "EnemySpawnPlacement.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HealthComponent.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

/**
 * Test helper only (SCRUM-X3). A game world with play started, a synthetic flat map (playable cells
 * MinCell..MaxCell, cell (X, Y) centred on (X * 100, Y * 100), ground at Z = 0) and a solid floor under it.
 * Victims are plain actors with a pawn-type capsule and a UHealthComponent: characters refuse engine
 * damage in a world without a Game Mode (see EnemyBaseTests), and plain actors do not.
 */
namespace RosterTest
{
	constexpr int32 N = FGrantMoneyMapData::MapSize;
	constexpr float Step = 0.02f;

	struct FScene
	{
		FTestWorldWrapper WorldWrapper;
		uint16 Ground[N][FGrantMoneyMapData::MaxMapSize];
		uint8 Valid[N][FGrantMoneyMapData::MaxMapSize];
		FSpawnArena Arena;

		bool Create(FAutomationTestBase& Test, const FIntPoint& MinCell = FIntPoint(0, 0), const FIntPoint& MaxCell = FIntPoint(29, 29))
		{
			if (!WorldWrapper.CreateTestWorld(EWorldType::Game) || !WorldWrapper.BeginPlayInTestWorld())
			{
				WorldWrapper.ForwardErrorMessages(&Test);
				return false;
			}

			FMemory::Memzero(Ground, sizeof(Ground));
			FMemory::Memzero(Valid, sizeof(Valid));
			for (int32 X = MinCell.X; X <= MaxCell.X; ++X)
			{
				for (int32 Y = MinCell.Y; Y <= MaxCell.Y; ++Y)
				{
					Valid[X][Y] = 1;
					Ground[X][Y] = 1;
				}
			}

			Arena.Map.Ground = Ground;
			Arena.Map.Valid = Valid;
			Arena.Map.Width = N;
			Arena.Map.Height = N;

			// The floor is wider than the map, so only the map data keeps things on it.
			AddBox(FVector((MinCell.X - 10) * 100.0, (MinCell.Y - 10) * 100.0, -40.0), FVector((MaxCell.X + 10) * 100.0, (MaxCell.Y + 10) * 100.0, 0.0));
			return true;
		}

		UWorld* World() const { return WorldWrapper.GetTestWorld(); }

		// A solid static box (walls, floors) from corner Low to corner High.
		AActor* AddBox(const FVector& Low, const FVector& High)
		{
			AActor* Actor = World()->SpawnActor<AActor>();
			UBoxComponent* Box = NewObject<UBoxComponent>(Actor, TEXT("Box"));
			Box->SetBoxExtent((High - Low) * 0.5);
			Actor->SetRootComponent(Box);
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->RegisterComponent();
			Box->SetWorldLocation((Low + High) * 0.5);
			return Actor;
		}

		// Something an enemy attack can hurt: 100 health, a pawn-type capsule that nothing collides with.
		// Location is its centre.
		AActor* AddVictim(const FVector& Location, float Radius = 34.0f, float HalfHeight = 88.0f)
		{
			AActor* Actor = World()->SpawnActor<AActor>();
			UCapsuleComponent* Capsule = NewObject<UCapsuleComponent>(Actor, TEXT("Capsule"));
			Capsule->InitCapsuleSize(Radius, HalfHeight);
			Actor->SetRootComponent(Capsule);
			Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Capsule->SetCollisionObjectType(ECC_Pawn);
			Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
			Capsule->RegisterComponent();
			Capsule->SetWorldLocation(Location);

			UHealthComponent* Health = NewObject<UHealthComponent>(Actor, TEXT("Health"));
			Health->RegisterComponent();
			return Actor;
		}

		static UHealthComponent* HealthOf(const AActor* Actor)
		{
			return Actor ? Actor->FindComponentByClass<UHealthComponent>() : nullptr;
		}

		// The victim's velocity as enemies see it (they read the target actor's GetVelocity).
		static void SetVictimVelocity(AActor* Victim, const FVector& Velocity)
		{
			Victim->GetRootComponent()->ComponentVelocity = Velocity;
		}

		// An enemy at Location (capsule centre) that uses this scene's map and chases Target.
		template <typename T>
		T* SpawnEnemy(const FVector& Location, AActor* Target = nullptr)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			T* Enemy = World()->template SpawnActor<T>(T::StaticClass(), FTransform(Location), Params);
			if (Enemy)
			{
				Enemy->SetArenaOverride(Arena);
				Enemy->SetTargetOverride(Target);
			}
			return Enemy;
		}

		// Advances the whole world in small steps.
		void Tick(float Seconds)
		{
			for (float Elapsed = 0.0f; Elapsed < Seconds - UE_KINDA_SMALL_NUMBER; Elapsed += Step)
			{
				WorldWrapper.TickTestWorld(Step);
			}
		}

		template <typename T>
		TArray<T*> ActorsOfClass() const
		{
			TArray<T*> Result;
			for (TActorIterator<T> It(World()); It; ++It)
			{
				if (!It->IsActorBeingDestroyed())
				{
					Result.Add(*It);
				}
			}
			return Result;
		}
	};
}
