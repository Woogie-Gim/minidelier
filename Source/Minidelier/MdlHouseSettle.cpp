#include "MdlHouseSettle.h"

#include "Algo/Sort.h"
#include "MdlData.h"

namespace
{
	constexpr double SettleCell = 0.7;
	/** 가는 막대도 격자에 걸리게 넓히는 폭 */
	constexpr double SettleGrow = 0.2;
	/** 같은 종류를 한 덩어리로 보는 틈 */
	constexpr double TouchGap = 0.4;

	/** 격자 한 칸에서 부품이 차지한 높이 */
	struct FSpan
	{
		int32 Part = 0;
		double Low = 0.0;
		double High = 0.0;
	};

	/** 세로선과 기울어진 상자가 만나는 높이 */
	bool GetSpan(const FTransform& Slot, const FVector& Half, const FVector2D& At, double& Low, double& High)
	{
		const FVector O = Slot.GetRotation().UnrotateVector(FVector(At, 0.0) - Slot.GetLocation());
		const FVector D = Slot.GetRotation().UnrotateVector(FVector::UpVector);
		Low = -UE_BIG_NUMBER;
		High = UE_BIG_NUMBER;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			// 넓힌 만큼 두께가 늘지 않게 세로에 가까운 축은 그대로 둠
			const double Extent = Half[Axis] + SettleGrow * (1.0 - FMath::Abs(D[Axis]));
			if (FMath::Abs(D[Axis]) < 1e-6)
			{
				if (FMath::Abs(O[Axis]) > Extent)
				{
					return false;
				}
				continue;
			}
			const double A = (-Extent - O[Axis]) / D[Axis];
			const double B = (Extent - O[Axis]) / D[Axis];
			Low = FMath::Max(Low, FMath::Min(A, B));
			High = FMath::Min(High, FMath::Max(A, B));
		}
		return Low < High;
	}

	int32 FindRoot(TArray<int32>& Parents, int32 Index)
	{
		while (Parents[Index] != Index)
		{
			Parents[Index] = Parents[Parents[Index]];
			Index = Parents[Index];
		}
		return Index;
	}
}

void FMdlHouseSettle::Build(const TArray<FVector>& Sizes, const TArray<TArray<FTransform>>& Slots, const FMdlHouseDef& House)
{
	Groups.Reset();
	PartGroups.Reset();

	TArray<int32> PartKinds;
	TMap<FIntPoint, TArray<FSpan>> Cells;
	for (int32 Kind = 0; Kind < Slots.Num(); ++Kind)
	{
		const FVector Half = Sizes[Kind] * 0.5;
		for (const FTransform& Slot : Slots[Kind])
		{
			const int32 Part = PartKinds.Add(Kind);
			const FBox Box = FBox(-Half, Half).TransformBy(FTransform(Slot.GetRotation(), Slot.GetLocation())).ExpandBy(SettleGrow);
			for (int32 X = FMath::FloorToInt32(Box.Min.X / SettleCell); X <= FMath::FloorToInt32(Box.Max.X / SettleCell); ++X)
			{
				for (int32 Y = FMath::FloorToInt32(Box.Min.Y / SettleCell); Y <= FMath::FloorToInt32(Box.Max.Y / SettleCell); ++Y)
				{
					FSpan Span;
					Span.Part = Part;
					if (GetSpan(Slot, Half, FVector2D((X + 0.5) * SettleCell, (Y + 0.5) * SettleCell), Span.Low, Span.High))
					{
						Cells.FindOrAdd(FIntPoint(X, Y)).Add(Span);
					}
				}
			}
		}
	}

	// 같은 종류끼리 맞닿으면 한 덩어리
	TArray<int32> Parents;
	for (int32 Part = 0; Part < PartKinds.Num(); ++Part)
	{
		Parents.Add(Part);
	}
	const FIntPoint Sides[] = { FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(0, 1) };
	for (const TPair<FIntPoint, TArray<FSpan>>& Cell : Cells)
	{
		for (const FIntPoint& Side : Sides)
		{
			const TArray<FSpan>* Others = Cells.Find(Cell.Key + Side);
			for (const FSpan& A : Cell.Value)
			{
				for (int32 Index = 0; Others && Index < Others->Num(); ++Index)
				{
					const FSpan& B = (*Others)[Index];
					if (A.Part != B.Part && PartKinds[A.Part] == PartKinds[B.Part] && A.Low < B.High + TouchGap && B.Low < A.High + TouchGap)
					{
						Parents[FindRoot(Parents, A.Part)] = FindRoot(Parents, B.Part);
					}
				}
			}
		}
	}

	TArray<int32> GroupOf;
	GroupOf.Init(INDEX_NONE, PartKinds.Num());
	int32 Next = 0;
	for (int32 Kind = 0; Kind < Slots.Num(); ++Kind)
	{
		TArray<int32>& Row = PartGroups.AddDefaulted_GetRef();
		for (int32 Slot = 0; Slot < Slots[Kind].Num(); ++Slot, ++Next)
		{
			const int32 Root = FindRoot(Parents, Next);
			if (GroupOf[Root] == INDEX_NONE)
			{
				GroupOf[Root] = Groups.AddDefaulted();
				Groups.Last().Kind = Kind;
			}
			GroupOf[Next] = GroupOf[Root];
			Row.Add(GroupOf[Root]);
		}
	}

	// 칸마다 위아래로 놓인 덩어리 사이의 가장 좁은 틈
	TMap<FIntPoint, double> Gaps;
	for (TPair<FIntPoint, TArray<FSpan>>& Cell : Cells)
	{
		const double Ground = House.GetGround(FVector2D((Cell.Key.X + 0.5) * SettleCell, (Cell.Key.Y + 0.5) * SettleCell));
		for (const FSpan& Upper : Cell.Value)
		{
			FGroup& Group = Groups[GroupOf[Upper.Part]];
			// 절벽 옆면에 붙은 부품은 위의 땅이 아니라 아래로 봄
			if (Upper.High > Ground)
			{
				Group.Ground = FMath::Min(Group.Ground, FMath::Max(0.0, Upper.Low - Ground));
			}
			else
			{
				Group.Ground = FMath::Min(Group.Ground, FMath::Max(0.0, Upper.Low - FMdlHouseDef::BaseTop));
			}
			for (const FSpan& Lower : Cell.Value)
			{
				const int32 LowerGroup = GroupOf[Lower.Part];
				if (LowerGroup != GroupOf[Upper.Part] && Upper.Low >= (Lower.Low + Lower.High) * 0.5 - 0.3 && Upper.High > Lower.High)
				{
					double& Gap = Gaps.FindOrAdd(FIntPoint(LowerGroup, GroupOf[Upper.Part]), UE_BIG_NUMBER);
					Gap = FMath::Min(Gap, FMath::Max(0.0, Upper.Low - Lower.High));
				}
			}
		}
	}
	for (const TPair<FIntPoint, double>& Gap : Gaps)
	{
		Groups[Gap.Key.X].Above.Add({ Gap.Key.Y, Gap.Value });
	}

	const TArray<double> Rest = Solve([](int32) { return true; });
	for (int32 Index = 0; Index < Groups.Num(); ++Index)
	{
		Groups[Index].Rest = Rest[Index];
	}
}

TArray<double> FMdlHouseSettle::Solve(TFunctionRef<bool(int32)> IsPlaced) const
{
	// 바닥에서 시작하는 최단 거리
	TArray<double> Drops;
	Drops.Init(UE_BIG_NUMBER, Groups.Num());
	TArray<TPair<double, int32>> Open;
	const auto IsNearer = [](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; };
	for (int32 Index = 0; Index < Groups.Num(); ++Index)
	{
		if (IsPlaced(Groups[Index].Kind))
		{
			Drops[Index] = Groups[Index].Ground;
			Open.HeapPush({ Drops[Index], Index }, IsNearer);
		}
	}
	while (!Open.IsEmpty())
	{
		TPair<double, int32> Top;
		Open.HeapPop(Top, IsNearer);
		if (Top.Key > Drops[Top.Value])
		{
			continue;
		}
		for (const FEdge& Edge : Groups[Top.Value].Above)
		{
			const double Drop = Top.Key + Edge.Gap;
			if (IsPlaced(Groups[Edge.Upper].Kind) && Drop < Drops[Edge.Upper])
			{
				Drops[Edge.Upper] = Drop;
				Open.HeapPush({ Drop, Edge.Upper }, IsNearer);
			}
		}
	}
	return Drops;
}

void FMdlHouseSettle::Update(const TSet<int32>& PlacedKinds)
{
	const TArray<double> Drops = Solve([&PlacedKinds](int32 Kind) { return PlacedKinds.Contains(Kind); });
	for (int32 Index = 0; Index < Groups.Num(); ++Index)
	{
		Groups[Index].Drop = PlacedKinds.Contains(Groups[Index].Kind) ? FMath::Max(0.0, Drops[Index] - Groups[Index].Rest) : 0.0;
	}
}
