#include "MdlHeightField.h"

void FMdlHeightField::Init(const FBox2D& InArea, double InCellSize)
{
	Area = InArea;
	CellSize = InCellSize;
	SizeX = FMath::CeilToInt32(Area.GetSize().X / CellSize);
	SizeY = FMath::CeilToInt32(Area.GetSize().Y / CellSize);
	Heights.Init(0.f, SizeX * SizeY);
}

void FMdlHeightField::Reset()
{
	FMemory::Memzero(Heights.GetData(), Heights.NumBytes());
}

template <typename FuncType>
void FMdlHeightField::ForEachCell(const FVector2D& Center, double Yaw, const FVector2D& Extent, FuncType&& Func) const
{
	const double C = FMath::Cos(Yaw);
	const double S = FMath::Sin(Yaw);
	const double BoundX = FMath::Abs(C) * Extent.X + FMath::Abs(S) * Extent.Y;
	const double BoundY = FMath::Abs(S) * Extent.X + FMath::Abs(C) * Extent.Y;
	const FVector2D Local = Center - Area.Min;
	const int32 MinX = FMath::Max(0, FMath::FloorToInt32((Local.X - BoundX) / CellSize));
	const int32 MaxX = FMath::Min(SizeX - 1, FMath::FloorToInt32((Local.X + BoundX) / CellSize));
	const int32 MinY = FMath::Max(0, FMath::FloorToInt32((Local.Y - BoundY) / CellSize));
	const int32 MaxY = FMath::Min(SizeY - 1, FMath::FloorToInt32((Local.Y + BoundY) / CellSize));

	// 얇은 부품도 칸을 놓치지 않게 여유를 둠
	const double LimitX = Extent.X + CellSize * 0.35;
	const double LimitY = Extent.Y + CellSize * 0.35;
	for (int32 Y = MinY; Y <= MaxY; ++Y)
	{
		for (int32 X = MinX; X <= MaxX; ++X)
		{
			const double DX = (X + 0.5) * CellSize - Local.X;
			const double DY = (Y + 0.5) * CellSize - Local.Y;
			if (FMath::Abs(C * DX + S * DY) <= LimitX && FMath::Abs(C * DY - S * DX) <= LimitY)
			{
				Func(Y * SizeX + X);
			}
		}
	}
}

float FMdlHeightField::GetSupport(const FVector2D& Center, double Yaw, const FVector2D& Extent) const
{
	float Result = 0.f;
	ForEachCell(Center, Yaw, Extent, [this, &Result](int32 Cell) { Result = FMath::Max(Result, Heights[Cell]); });
	return Result;
}

void FMdlHeightField::Stamp(const FVector2D& Center, double Yaw, const FVector2D& Extent, float Top)
{
	ForEachCell(Center, Yaw, Extent, [this, Top](int32 Cell) { Heights[Cell] = FMath::Max(Heights[Cell], Top); });
}
