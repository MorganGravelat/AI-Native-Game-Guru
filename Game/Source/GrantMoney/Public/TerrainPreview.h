#pragma once

#include "CoreMinimal.h"

class FTerrainHeightField;

/**
 * A top-down picture of a level's terrain, for checking a seed's layout without playing it (SCRUM-X2).
 * Lighter green is higher ground, dark lines are cliffs, sand-coloured cells are slopes, the white dot is
 * the player start and black is outside the map. Pure: pixels come from the height field alone.
 */
class GRANTMONEY_API FTerrainPreview
{
public:
	// Colour of one cell. Cliff edges are drawn on the higher cell.
	static FColor GetCellColor(const FTerrainHeightField& Field, const FIntPoint& Cell, int32 MaxHeightSteps);

	// The whole map as pixels, PixelsPerCell square per cell, row 0 at the top (map Y = 0), X to the
	// right. OutWidth and OutHeight are in pixels.
	static void Render(const FTerrainHeightField& Field, int32 PixelsPerCell, TArray<FColor>& OutPixels, int32& OutWidth, int32& OutHeight);

	// The same pixels as the bytes of a 24-bit BMP file.
	static void EncodeBmp(const TArray<FColor>& Pixels, int32 Width, int32 Height, TArray<uint8>& OutBytes);

	// Renders and writes a BMP. False if the field is empty or the file could not be written.
	static bool SaveBmp(const FTerrainHeightField& Field, const FString& FilePath, int32 PixelsPerCell = 4);
};
