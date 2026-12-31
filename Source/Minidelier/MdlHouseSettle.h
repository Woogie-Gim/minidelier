#pragma once

#include "CoreMinimal.h"

struct FMdlHouseDef;

/**
 * 일부 종류만 놓였을 때 부품이 얼마나 내려앉는지 계산하는 순수 로직.
 * 같은 종류끼리 맞닿은 부품은 한 덩어리로 움직이고, 모두 놓이면 내려앉는 높이는 0
 */
class MINIDELIER_API FMdlHouseSettle
{
public:
	/** Slots는 종류별 자리. Sizes는 종류별 메시 크기 */
	void Build(const TArray<FVector>& Sizes, const TArray<TArray<FTransform>>& Slots, const FMdlHouseDef& House);
	void Update(const TSet<int32>& PlacedKinds);
	double GetDrop(int32 Kind, int32 Slot) const { return Groups[PartGroups[Kind][Slot]].Drop; }

private:
	struct FEdge
	{
		int32 Upper = 0;
		double Gap = 0.0;
	};

	struct FGroup
	{
		int32 Kind = 0;
		/** 바닥까지의 거리 */
		double Ground = UE_BIG_NUMBER;
		/** 이 덩어리 위에 있는 것들 */
		TArray<FEdge> Above;
		/** 모두 놓였을 때도 남는 틈. 원래 띄워 둔 장식 */
		double Rest = 0.0;
		double Drop = 0.0;
	};

	/** 놓인 덩어리마다 받침까지의 거리 */
	TArray<double> Solve(TFunctionRef<bool(int32)> IsPlaced) const;

	TArray<FGroup> Groups;
	TArray<TArray<int32>> PartGroups;
};
