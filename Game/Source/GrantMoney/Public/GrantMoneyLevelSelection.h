#pragma once

#include "CoreMinimal.h"
#include "GrantMoneyLevelDefinition.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GrantMoneyLevelSelection.generated.h"

class UWorld;

/**
 * Which level the next map load builds (SCRUM-X2). Every level loads the same map file, so the choice
 * has to outlive the load: it lives on the game instance. The GameMode applies it to the level's
 * TileMapRenderer (and MapEnvironmentPopulator) before the map is built.
 *
 * With nothing selected, nothing is applied and the level plays exactly as it is set up in the Editor
 * (the flat level 1 map).
 */
UCLASS()
class GRANTMONEY_API UGrantMoneyLevelSelection : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// Ids of the built-in definitions.
	static const FName PlainsId;
	static const FName HighlandsId;
	static const FName DesertId;
	static const FName HellId;

	// The game instance's selection, or null (for example in a test world with no game instance).
	static UGrantMoneyLevelSelection* Get(const UObject* WorldContextObject);

	// The built-in levels: Plains (the flat level 1 map), Desert and Hell (the two generated campaign
	// levels, SCRUM-X5) and Highlands (the experimental generated island, outside the campaign).
	static TArray<FGrantMoneyLevelDefinition> MakeDefaultDefinitions();

	// Finds a level from what a player or developer would type: an Id ("Desert"), a display name
	// ("Grassy Plains") or a map number ("101"). Case does not matter. NAME_None if nothing matches.
	FName ResolveLevelName(const FString& Text) const;

	// Every known level. Starts as MakeDefaultDefinitions.
	const TArray<FGrantMoneyLevelDefinition>& GetDefinitions() const;

	// Adds a level, or replaces the one with the same Id.
	void RegisterDefinition(const FGrantMoneyLevelDefinition& Definition);

	const FGrantMoneyLevelDefinition* FindDefinition(FName Id) const;
	const FGrantMoneyLevelDefinition* FindDefinitionByMapLevel(int32 MapLevel) const;

	// Chooses the level the next map load builds. False (and no change) for an unknown Id.
	bool SelectLevel(FName Id);

	// Chooses by registered map number. A map with no definition gets a plain flat one, so any map in
	// MapArrays can be played. False for a number below 1.
	bool SelectMapLevel(int32 MapLevel);

	// Back to "nothing selected": the level plays as set up in the Editor.
	void ClearSelection();

	bool HasSelection() const { return bHasSelection; }
	FName GetSelectedLevelId() const { return bHasSelection ? Selected.Id : NAME_None; }
	int32 GetSelectedMapLevel() const { return bHasSelection ? Selected.MapLevel : 0; }

	// Replaces the selected level's terrain seed until cleared (a different set of hills, same level).
	void SetTerrainSeedOverride(int32 Seed);
	void ClearTerrainSeedOverride();
	bool HasTerrainSeedOverride() const { return bHasSeedOverride; }

	// Forces hills on or off for the selected level until cleared.
	void SetTerrainEnabledOverride(bool bEnabled);
	void ClearTerrainEnabledOverride();

	// The selected level with the overrides applied. False if nothing is selected.
	bool GetSelectedDefinition(FGrantMoneyLevelDefinition& OutDefinition) const;

	// Applies the selection to every TileMapRenderer and MapEnvironmentPopulator in the world. Must
	// run before they begin play (the GameMode calls it from InitGame). Returns how many actors were
	// changed; 0 with nothing selected.
	int32 ApplyToWorld(UWorld* World) const;

	// Loads the current map again, which builds the selected level.
	static void ReloadCurrentMap(const UObject* WorldContextObject);

private:
	void EnsureDefinitions() const;

	mutable TArray<FGrantMoneyLevelDefinition> Definitions;
	mutable bool bDefinitionsBuilt = false;

	FGrantMoneyLevelDefinition Selected;
	bool bHasSelection = false;

	int32 SeedOverride = 0;
	bool bHasSeedOverride = false;

	bool bTerrainEnabledOverride = false;
	bool bHasTerrainEnabledOverride = false;
};
