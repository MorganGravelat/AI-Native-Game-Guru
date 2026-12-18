#pragma once

#include "CoreMinimal.h"
#include "TerrainTypes.h"
#include "GrantMoneyLevelDefinition.generated.h"

/**
 * What gets built when a level starts (SCRUM-X2): which registered map, whether it has hills, how they
 * are generated and what colour they are. Every level loads the same map file; the definition chosen
 * in UGrantMoneyLevelSelection decides what the TileMapRenderer builds in it.
 */
USTRUCT(BlueprintType)
struct GRANTMONEY_API FGrantMoneyLevelDefinition
{
	GENERATED_BODY()

	// Stable name used to select the level in code and from the console.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FName Id;

	// Name shown to the player.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FText DisplayName;

	// The registered map (see MapArrays.cpp) this level is played on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level", meta = (ClampMin = "1"))
	int32 MapLevel = 1;

	// Off = the flat map exactly as in Module 3.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	bool bGenerateTerrain = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level", meta = (EditCondition = "bGenerateTerrain"))
	FTerrainSettings Terrain;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FTerrainTheme Theme;
};
