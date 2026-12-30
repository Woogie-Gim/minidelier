#include "MdlUpgrades.h"

#include "MdlData.h"

void FMdlUpgrades::SetLevel(const FMdlToolDef& Tool, int32 Level)
{
	Levels.Add(Tool.Id, FMath::Clamp(Level, 0, Tool.Costs.Num()));
}

FMdlToolOffer FMdlUpgrades::GetOffer(const FMdlToolDef& Tool, int32 StageNumber, int32 Coins) const
{
	FMdlToolOffer Offer;
	Offer.Level = GetLevel(Tool.Id);
	Offer.MaxLevel = Tool.Costs.Num();
	Offer.bNeedsStage = StageNumber < Tool.UnlockStage;
	Offer.bNeedsTool = !Tool.RequiredTool.IsNone() && GetLevel(Tool.RequiredTool) < Tool.RequiredLevel;
	if (!Offer.IsMaxed())
	{
		Offer.Cost = Tool.Costs[Offer.Level];
		Offer.Short = FMath::Max(0, Offer.Cost - Coins);
	}
	return Offer;
}

bool FMdlUpgrades::TryBuy(const FMdlToolDef& Tool, int32 StageNumber, int32& InOutCoins)
{
	const FMdlToolOffer Offer = GetOffer(Tool, StageNumber, InOutCoins);
	if (!Offer.CanBuy())
	{
		return false;
	}
	InOutCoins -= Offer.Cost;
	SetLevel(Tool, Offer.Level + 1);
	return true;
}
