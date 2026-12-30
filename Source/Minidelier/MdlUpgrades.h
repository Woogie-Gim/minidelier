#pragma once

#include "CoreMinimal.h"

struct FMdlToolDef;

/** 도구를 지금 살 수 있는지와 못 사는 이유 */
struct FMdlToolOffer
{
	int32 Level = 0;
	int32 MaxLevel = 0;
	int32 Cost = 0;
	/** 모자란 코인 */
	int32 Short = 0;
	bool bNeedsStage = false;
	bool bNeedsTool = false;

	bool IsMaxed() const { return Level >= MaxLevel; }
	bool IsLocked() const { return bNeedsStage || bNeedsTool; }
	bool CanBuy() const { return !IsMaxed() && !IsLocked() && Short == 0; }
};

/** 도구 강화 단계를 다루는 순수 로직 */
class MINIDELIER_API FMdlUpgrades
{
public:
	int32 GetLevel(FName Tool) const { return Levels.FindRef(Tool); }
	void SetLevel(const FMdlToolDef& Tool, int32 Level);
	const TMap<FName, int32>& GetLevels() const { return Levels; }

	FMdlToolOffer GetOffer(const FMdlToolDef& Tool, int32 StageNumber, int32 Coins) const;
	/** 살 수 있으면 단계를 올리고 InOutCoins에서 비용을 뺌 */
	bool TryBuy(const FMdlToolDef& Tool, int32 StageNumber, int32& InOutCoins);

private:
	TMap<FName, int32> Levels;
};
