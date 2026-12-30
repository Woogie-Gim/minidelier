#include "MdlSaveGame.h"

#include "MdlData.h"
#include "MdlSortSession.h"
#include "MdlUpgrades.h"

void UMdlSaveGame::Write(const FMdlStageDef& Stage, const FMdlSortSession& Session, const FMdlUpgrades& Upgrades)
{
	StageId = Stage.Id;
	Coins = Session.GetCoins();
	ToolLevels = Upgrades.GetLevels();
	Deposited.Reset();
	for (int32 Kind = 0; Kind < Stage.PartIds.Num(); ++Kind)
	{
		Deposited.Add(Stage.PartIds[Kind], Session.GetDeposited(Kind));
	}
}

void UMdlSaveGame::Read(const FMdlDatabase& Database, const FMdlStageDef& Stage, FMdlSortSession& Session, FMdlUpgrades& Upgrades) const
{
	TArray<int32> Counts;
	for (const FName PartId : Stage.PartIds)
	{
		// 다른 스테이지로 넘어온 저장이면 빈 서랍에서 시작
		Counts.Add(Stage.Id == StageId ? Deposited.FindRef(PartId) : 0);
	}
	Session.Restore(Counts, Coins);
	for (const FMdlToolDef& Tool : Database.Tools)
	{
		Upgrades.SetLevel(Tool, ToolLevels.FindRef(Tool.Id));
	}
}
