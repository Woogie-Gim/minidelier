#include "MdlSortSession.h"

void FMdlSortSession::Init(const TArray<int32>& InKindCounts, int32 InHandCapacity, int32 InHouseSteps)
{
	*this = FMdlSortSession();
	HandCapacity = FMath::Max(1, InHandCapacity);
	HouseSteps = FMath::Max(1, InHouseSteps);

	for (const int32 Count : InKindCounts)
	{
		FKind& Kind = Kinds.AddDefaulted_GetRef();
		Kind.Total = FMath::Max(0, Count);
		Kind.InPile = Kind.Total;
		Total += Kind.Total;
	}
}

void FMdlSortSession::Restore(const TArray<int32>& InDeposited, int32 InCoins)
{
	Deposited = 0;
	Assembled = 0;
	SetCoins(InCoins);
	for (int32 Index = 0; Index < Kinds.Num(); ++Index)
	{
		FKind& Kind = Kinds[Index];
		Kind.Deposited = InDeposited.IsValidIndex(Index) ? FMath::Clamp(InDeposited[Index], 0, Kind.Total) : 0;
		Kind.InPile = Kind.Total - Kind.Deposited;
		Deposited += Kind.Deposited;
		Assembled += Kind.InPile == 0 ? Kind.Total : 0;
	}
}

bool FMdlSortSession::CanPick(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind)
		&& Kinds[Kind].InPile > 0
		&& HeldCount < HandCapacity
		&& (HeldCount == 0 || HeldKind == Kind);
}

bool FMdlSortSession::TryPick(int32 Kind)
{
	if (!CanPick(Kind))
	{
		return false;
	}

	--Kinds[Kind].InPile;
	HeldKind = Kind;
	++HeldCount;
	return true;
}

EMdlClickAction FMdlSortSession::GetClickAction(int32 DrawerKind, int32 PartKind) const
{
	if (HeldCount > 0 && Kinds.IsValidIndex(DrawerKind))
	{
		return EMdlClickAction::Deposit;
	}
	if (CanPick(PartKind))
	{
		return EMdlClickAction::Pick;
	}
	return HeldCount > 0 ? EMdlClickAction::Cancel : EMdlClickAction::None;
}

int32 FMdlSortSession::DropAll()
{
	const int32 Dropped = HeldCount;
	if (Dropped > 0)
	{
		Kinds[HeldKind].InPile += Dropped;
	}
	HeldKind = INDEX_NONE;
	HeldCount = 0;
	return Dropped;
}

EMdlDepositResult FMdlSortSession::TryDeposit(int32 DrawerKind)
{
	if (HeldCount == 0 || !Kinds.IsValidIndex(DrawerKind))
	{
		return EMdlDepositResult::Ignored;
	}

	const int32 PartKind = HeldKind;
	FKind& Kind = Kinds[PartKind];
	if (--HeldCount == 0)
	{
		HeldKind = INDEX_NONE;
	}

	if (PartKind != DrawerKind)
	{
		++Kind.InPile;
		Streak = 0;
		return EMdlDepositResult::Wrong;
	}

	++Kind.Deposited;
	++Deposited;
	++Coins;
	++Streak;

	if (Kind.Deposited < Kind.Total)
	{
		return EMdlDepositResult::Correct;
	}

	Assembled += Kind.Total;
	return IsStageComplete() ? EMdlDepositResult::StageCompleted : EMdlDepositResult::KindCompleted;
}

int32 FMdlSortSession::GetInPile(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind) ? Kinds[Kind].InPile : 0;
}

int32 FMdlSortSession::GetDeposited(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind) ? Kinds[Kind].Deposited : 0;
}

int32 FMdlSortSession::GetKindTotal(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind) ? Kinds[Kind].Total : 0;
}

bool FMdlSortSession::IsKindComplete(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind) && Kinds[Kind].Total > 0 && Kinds[Kind].Deposited == Kinds[Kind].Total;
}

int32 FMdlSortSession::GetHouseStep() const
{
	return Total > 0 ? static_cast<int32>(static_cast<int64>(Assembled) * HouseSteps / Total) : 0;
}
