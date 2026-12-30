#pragma once

#include "CoreMinimal.h"

/** 물리 없이 부품을 쌓기 위한 높이 격자 */
class MINIDELIER_API FMdlHeightField
{
public:
	void Init(const FBox2D& InArea, double InCellSize);
	void Reset();

	/** 바닥면이 닿는 칸 중 가장 높은 값 */
	float GetSupport(const FVector2D& Center, double Yaw, const FVector2D& Extent) const;
	/** 바닥면이 닿는 칸을 윗면 높이로 채움 */
	void Stamp(const FVector2D& Center, double Yaw, const FVector2D& Extent, float Top);

private:
	template <typename FuncType>
	void ForEachCell(const FVector2D& Center, double Yaw, const FVector2D& Extent, FuncType&& Func) const;

	FBox2D Area = FBox2D(ForceInit);
	double CellSize = 1.0;
	int32 SizeX = 0;
	int32 SizeY = 0;
	TArray<float> Heights;
};
