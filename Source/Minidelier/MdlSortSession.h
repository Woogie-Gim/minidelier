#pragma once

#include "CoreMinimal.h"

/** 서랍에 넣은 결과 */
enum class EMdlDepositResult : uint8
{
	/** 손이 비었거나 없는 서랍 */
	Ignored,
	/** 다른 종류의 서랍 */
	Wrong,
	Correct,
	/** 이번 부품으로 한 종류 완료 */
	KindCompleted,
	/** 이번 부품으로 스테이지 완료 */
	StageCompleted
};

/** 왼쪽 클릭으로 할 일 */
enum class EMdlClickAction : uint8
{
	None,
	Pick,
	Deposit,
	/** 손에 든 것을 모두 원래 자리로 */
	Cancel
};

/** 정답 판정과 수량과 코인을 다루는 순수 로직 */
class MINIDELIER_API FMdlSortSession
{
public:
	void Init(const TArray<int32>& InKindCounts, int32 InHandCapacity, int32 InHouseSteps);

	/** 저장한 수량과 코인으로 되돌림. Init 직후에만 사용 */
	void Restore(const TArray<int32>& InDeposited, int32 InCoins);

	/** 더미에서 1개 집기. 손에는 한 종류만 */
	bool TryPick(int32 Kind);
	bool CanPick(int32 Kind) const;

	/** 클릭한 서랍과 부품 종류로 할 일 결정. 없으면 INDEX_NONE */
	EMdlClickAction GetClickAction(int32 DrawerKind, int32 PartKind) const;

	/** 손에 든 것을 모두 더미로. 내려놓은 수 반환 */
	int32 DropAll();

	/** 손에 든 1개를 서랍에 넣기. 틀리면 더미로 복귀 */
	EMdlDepositResult TryDeposit(int32 DrawerKind);

	void SetHandCapacity(int32 InHandCapacity) { HandCapacity = FMath::Max(1, InHandCapacity); }
	void SetCoins(int32 InCoins) { Coins = FMath::Max(0, InCoins); }
	void ResetStreak() { Streak = 0; }

	int32 GetNumKinds() const { return Kinds.Num(); }
	int32 GetTotal() const { return Total; }
	int32 GetRemaining() const { return Total - Deposited; }
	int32 GetCoins() const { return Coins; }
	int32 GetStreak() const { return Streak; }
	int32 GetHeldKind() const { return HeldKind; }
	int32 GetHeldCount() const { return HeldCount; }
	int32 GetHandCapacity() const { return HandCapacity; }
	int32 GetInPile(int32 Kind) const;
	int32 GetDeposited(int32 Kind) const;
	int32 GetKindTotal(int32 Kind) const;
	bool IsKindComplete(int32 Kind) const;
	bool IsStageComplete() const { return Total > 0 && Deposited == Total; }

	/** 집으로 간 부품 비율로 계산한 조립 단계 */
	int32 GetHouseStep() const;
	int32 GetHouseSteps() const { return HouseSteps; }

private:
	struct FKind
	{
		int32 Total = 0;
		int32 InPile = 0;
		int32 Deposited = 0;
	};

	TArray<FKind> Kinds;
	int32 Total = 0;
	int32 Deposited = 0;
	/** 완료된 종류의 부품 수 합 */
	int32 Assembled = 0;
	int32 Coins = 0;
	int32 Streak = 0;
	int32 HeldKind = INDEX_NONE;
	int32 HeldCount = 0;
	int32 HandCapacity = 1;
	int32 HouseSteps = 1;
};
