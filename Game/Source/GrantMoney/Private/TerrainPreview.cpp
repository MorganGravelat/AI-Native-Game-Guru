#include "TerrainPreview.h"

#include "Misc/FileHelper.h"
#include "TerrainHeightField.h"

FColor FTerrainPreview::GetCellColor(const FTerrainHeightField& Field, const FIntPoint& Cell, int32 MaxHeightSteps)
{
	if (!Field.IsPlayable(Cell))
	{
		return FColor::Black;
	}

	if (Cell == Field.GetStartCell())
	{
		return FColor::White;
	}

	const float Top = FMath::Max(1, MaxHeightSteps);
	const float Alpha = FMath::Clamp((Field.GetLowSteps(Cell) + Field.GetHighSteps(Cell)) * 0.5f / Top, 0.0f, 1.0f);

	if (Field.IsRamp(Cell))
	{
		// Slopes: sand, lighter towards the top.
		const uint8 Shade = static_cast<uint8>(FMath::Lerp(150.0f, 235.0f, Alpha));
		return FColor(Shade, static_cast<uint8>(Shade * 0.85f), static_cast<uint8>(Shade * 0.45f));
	}

	// A cliff: this cell stands a step or more above a neighbour. Drawn dark, darker for a taller drop.
	float Drop = 0.0f;
	for (const ETerrainRamp Direction : { ETerrainRamp::PlusX, ETerrainRamp::MinusX, ETerrainRamp::PlusY, ETerrainRamp::MinusY })
	{
		const FIntPoint Next = Cell + FTerrainHeightField::RampOffset(Direction);
		if (Field.IsPlayable(Next) && !Field.IsRamp(Next))
		{
			Drop = FMath::Max(Drop, Field.GetLowSteps(Cell) - Field.GetHighSteps(Next));
		}
	}

	if (Drop >= 1.0f)
	{
		const uint8 Shade = static_cast<uint8>(FMath::Clamp(70.0f - Drop * 12.0f, 20.0f, 70.0f));
		return FColor(Shade, static_cast<uint8>(Shade * 0.8f), static_cast<uint8>(Shade * 0.6f));
	}

	// Flat ground: green, lighter when higher.
	return FColor(
		static_cast<uint8>(FMath::Lerp(25.0f, 190.0f, Alpha)),
		static_cast<uint8>(FMath::Lerp(95.0f, 240.0f, Alpha)),
		static_cast<uint8>(FMath::Lerp(35.0f, 150.0f, Alpha)));
}

void FTerrainPreview::Render(const FTerrainHeightField& Field, int32 PixelsPerCell, TArray<FColor>& OutPixels, int32& OutWidth, int32& OutHeight)
{
	OutPixels.Reset();
	OutWidth = 0;
	OutHeight = 0;
	if (!Field.IsValid())
	{
		return;
	}

	const int32 Scale = FMath::Clamp(PixelsPerCell, 1, 16);
	OutWidth = Field.GetWidth() * Scale;
	OutHeight = Field.GetHeight() * Scale;
	OutPixels.SetNumUninitialized(OutWidth * OutHeight);

	const int32 MaxHeightSteps = Field.GetMaxHeightSteps();
	for (int32 X = 0; X < Field.GetWidth(); ++X)
	{
		for (int32 Y = 0; Y < Field.GetHeight(); ++Y)
		{
			const FColor Color = GetCellColor(Field, FIntPoint(X, Y), MaxHeightSteps);
			for (int32 PixelY = Y * Scale; PixelY < (Y + 1) * Scale; ++PixelY)
			{
				for (int32 PixelX = X * Scale; PixelX < (X + 1) * Scale; ++PixelX)
				{
					OutPixels[PixelY * OutWidth + PixelX] = Color;
				}
			}
		}
	}
}

void FTerrainPreview::EncodeBmp(const TArray<FColor>& Pixels, int32 Width, int32 Height, TArray<uint8>& OutBytes)
{
	OutBytes.Reset();
	if (Width <= 0 || Height <= 0 || Pixels.Num() != Width * Height)
	{
		return;
	}

	// 24-bit rows are padded to a multiple of four bytes and stored bottom row first.
	const int32 RowBytes = (Width * 3 + 3) & ~3;
	const int32 DataBytes = RowBytes * Height;
	constexpr int32 HeaderBytes = 54;
	OutBytes.SetNumZeroed(HeaderBytes + DataBytes);

	auto Write32 = [&OutBytes](int32 Offset, int32 Value)
	{
		OutBytes[Offset] = static_cast<uint8>(Value & 0xFF);
		OutBytes[Offset + 1] = static_cast<uint8>((Value >> 8) & 0xFF);
		OutBytes[Offset + 2] = static_cast<uint8>((Value >> 16) & 0xFF);
		OutBytes[Offset + 3] = static_cast<uint8>((Value >> 24) & 0xFF);
	};

	OutBytes[0] = 'B';
	OutBytes[1] = 'M';
	Write32(2, HeaderBytes + DataBytes);
	Write32(10, HeaderBytes);
	Write32(14, 40);
	Write32(18, Width);
	Write32(22, Height);
	OutBytes[26] = 1;
	OutBytes[28] = 24;
	Write32(34, DataBytes);

	for (int32 Y = 0; Y < Height; ++Y)
	{
		uint8* Row = OutBytes.GetData() + HeaderBytes + (Height - 1 - Y) * RowBytes;
		for (int32 X = 0; X < Width; ++X)
		{
			const FColor& Color = Pixels[Y * Width + X];
			Row[X * 3] = Color.B;
			Row[X * 3 + 1] = Color.G;
			Row[X * 3 + 2] = Color.R;
		}
	}
}

bool FTerrainPreview::SaveBmp(const FTerrainHeightField& Field, const FString& FilePath, int32 PixelsPerCell)
{
	TArray<FColor> Pixels;
	int32 Width = 0;
	int32 Height = 0;
	Render(Field, PixelsPerCell, Pixels, Width, Height);

	TArray<uint8> Bytes;
	EncodeBmp(Pixels, Width, Height, Bytes);
	return Bytes.Num() > 0 && FFileHelper::SaveArrayToFile(Bytes, *FilePath);
}
