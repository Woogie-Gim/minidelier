#include "MdlSortSession.h"

#include "MdlData.h"

TArray<FMdlKindRule> FMdlSortRules::Make(const TArray<FMdlPartDef>& Kinds)
{
	TArray<FMdlKindRule> Rules;
	for (const FMdlPartDef& Kind : Kinds)
	{
		FMdlKindRule& Rule = Rules.AddDefaulted_GetRef();
		Rule.Partner = Kind.Pair.IsNone() ? INDEX_NONE : Kinds.IndexOfByPredicate([&Kind](const FMdlPartDef& Other) { return Other.Id == Kind.Pair; });
		Rule.LookGroup = Kind.BackMark.IsNone() ? INDEX_NONE : 0;
		Rule.bManual = Kind.bManual;
	}
	return Rules;
}

void FMdlSortSession::Init(const TArray<int32>& InKindCounts, int32 InHandCapacity, int32 InHouseSteps, const TArray<FMdlKindRule>& InRules)
{
	*this = FMdlSortSession();
	HandCapacity = FMath::Max(1, InHandCapacity);
	HouseSteps = FMath::Max(1, InHouseSteps);

	for (int32 Index = 0; Index < InKindCounts.Num(); ++Index)
	{
		FKind& Kind = Kinds.AddDefaulted_GetRef();
		Kind.Total = FMath::Max(0, InKindCounts[Index]);
		Kind.InPile = Kind.Total;
		Kind.Rule = InRules.IsValidIndex(Index) ? InRules[Index] : FMdlKindRule();
		Total += Kind.Total;
	}
}

void FMdlSortSession::Restore(const TArray<int32>& InDeposited, int32 InCoins)
{
	Deposited = 0;
	SetCoins(InCoins);
	for (int32 Index = 0; Index < Kinds.Num(); ++Index)
	{
		FKind& Kind = Kinds[Index];
		Kind.Deposited = InDeposited.IsValidIndex(Index) ? FMath::Clamp(InDeposited[Index], 0, Kind.Total) : 0;
		Kind.InPile = Kind.Total - Kind.Deposited;
		Deposited += Kind.Deposited;
	}
}

int32 FMdlSortSession::GetHeldKinds() const
{
	int32 Count = 0;
	for (const FKind& Kind : Kinds)
	{
		Count += Kind.Held > 0;
	}
	return Count;
}

int32 FMdlSortSession::GetHeldKind() const
{
	const int32 Found = HeldCount > 0 ? Kinds.IndexOfByPredicate([](const FKind& Kind) { return Kind.Held > 0; }) : INDEX_NONE;
	return Found != INDEX_NONE && Kinds[Found].Held == HeldCount ? Found : INDEX_NONE;
}

bool FMdlSortSession::CanUseTray() const
{
	return HeldCount > 0 && MixLimit > 1 && !Kinds.ContainsByPredicate([](const FKind& Kind) { return Kind.Held > 0 && Kind.Rule.bManual; });
}

bool FMdlSortSession::CanPick(int32 Kind) const
{
	if (!Kinds.IsValidIndex(Kind) || Kinds[Kind].InPile <= 0 || HeldCount >= HandCapacity)
	{
		return false;
	}
	// 손으로 구별해야 하는 부품은 섞어 들지 못함
	return HeldCount == 0 || Kinds[Kind].Held > 0 || (GetHeldKinds() < MixLimit && !Kinds[Kind].Rule.bManual && CanUseTray());
}

bool FMdlSortSession::TryPick(int32 Kind)
{
	if (!CanPick(Kind))
	{
		return false;
	}

	--Kinds[Kind].InPile;
	++Kinds[Kind].Held;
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
	if (HeldCount > 0 && IsLookalike(GetHeldKind(), PartKind))
	{
		return EMdlClickAction::Lookalike;
	}
	if (CanUseTray() && HeldCount < HandCapacity && Kinds.IsValidIndex(PartKind) && Kinds[PartKind].Rule.bManual)
	{
		return EMdlClickAction::CannotMix;
	}
	return HeldCount > 0 ? EMdlClickAction::Cancel : EMdlClickAction::None;
}

int32 FMdlSortSession::DropAll()
{
	const int32 Dropped = HeldCount;
	for (FKind& Kind : Kinds)
	{
		Kind.InPile += Kind.Held;
		Kind.Held = 0;
	}
	HeldCount = 0;
	return Dropped;
}

int32 FMdlSortSession::ChooseDeposit(int32 DrawerKind) const
{
	if (HeldCount == 0 || !Kinds.IsValidIndex(DrawerKind))
	{
		return INDEX_NONE;
	}
	return Kinds[DrawerKind].Held > 0 ? DrawerKind : Kinds.IndexOfByPredicate([](const FKind& Kind) { return Kind.Held > 0; });
}

EMdlDepositResult FMdlSortSession::TryDeposit(int32 DrawerKind)
{
	const int32 PartKind = ChooseDeposit(DrawerKind);
	if (PartKind == INDEX_NONE)
	{
		return EMdlDepositResult::Ignored;
	}

	--Kinds[PartKind].Held;
	--HeldCount;
	if (PartKind != DrawerKind)
	{
		++Kinds[PartKind].InPile;
		Streak = 0;
		return EMdlDepositResult::Wrong;
	}
	++Streak;
	return Store(PartKind);
}

EMdlDepositResult FMdlSortSession::Store(int32 Kind)
{
	++Kinds[Kind].Deposited;
	++Deposited;
	++Coins;
	if (!IsKindComplete(Kind))
	{
		return EMdlDepositResult::Correct;
	}
	return IsStageComplete() ? EMdlDepositResult::StageCompleted : EMdlDepositResult::KindCompleted;
}

bool FMdlSortSession::CanAutoSort(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind) && Kinds[Kind].InPile > 0 && !Kinds[Kind].Rule.bManual;
}

EMdlDepositResult FMdlSortSession::AutoSort(int32 Kind)
{
	if (!CanAutoSort(Kind))
	{
		return EMdlDepositResult::Ignored;
	}
	--Kinds[Kind].InPile;
	return Store(Kind);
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

int32 FMdlSortSession::GetPartner(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind) && Kinds.IsValidIndex(Kinds[Kind].Rule.Partner) ? Kinds[Kind].Rule.Partner : INDEX_NONE;
}

bool FMdlSortSession::IsLookalike(int32 A, int32 B) const
{
	return A != B && Kinds.IsValidIndex(A) && Kinds.IsValidIndex(B)
		&& Kinds[A].Rule.LookGroup != INDEX_NONE && Kinds[A].Rule.LookGroup == Kinds[B].Rule.LookGroup;
}

bool FMdlSortSession::IsFull(int32 Kind) const
{
	return Kinds.IsValidIndex(Kind) && Kinds[Kind].Total > 0 && Kinds[Kind].Deposited == Kinds[Kind].Total;
}

bool FMdlSortSession::IsKindComplete(int32 Kind) const
{
	const int32 Partner = GetPartner(Kind);
	return IsFull(Kind) && (Partner == INDEX_NONE || IsFull(Partner));
}

int32 FMdlSortSession::GetHouseStep() const
{
	int64 Assembled = 0;
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		Assembled += IsKindComplete(Kind) ? Kinds[Kind].Total : 0;
	}
	return Total > 0 ? static_cast<int32>(Assembled * HouseSteps / Total) : 0;
}
