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
	/** 이번 부품으로 서랍이 닫힘. 짝이 있으면 짝도 함께 */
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
	Cancel,
	/** 손에 든 것과 겉모습만 같음. 취소하지 않고 알려 주기만 함 */
	Lookalike,
	/** 섞어 드는 중이지만 손으로 구별해야 하는 부품. 취소하지 않고 이유를 알림 */
	CannotMix
};

/** 종류별로 다른 분류 규칙 */
struct FMdlKindRule
{
	/** 둘 다 차야 함께 닫히는 짝 */
	int32 Partner = INDEX_NONE;
	/** 같은 값끼리는 겉모습이 같음. 없으면 INDEX_NONE */
	int32 LookGroup = INDEX_NONE;
	/** 기계와 분류 트레이가 다루지 못함 */
	bool bManual = false;
};

struct FMdlPartDef;

namespace FMdlSortRules
{
	/** 부품 정의에서 짝과 뒷면 표식과 손으로만 넣는 부품을 읽음 */
	MINIDELIER_API TArray<FMdlKindRule> Make(const TArray<FMdlPartDef>& Kinds);
}

/** 정답 판정과 수량과 코인을 다루는 순수 로직 */
class MINIDELIER_API FMdlSortSession
{
public:
	void Init(const TArray<int32>& InKindCounts, int32 InHandCapacity, int32 InHouseSteps, const TArray<FMdlKindRule>& InRules = {});

	/** 저장한 수량과 코인으로 되돌림. Init 직후에만 사용 */
	void Restore(const TArray<int32>& InDeposited, int32 InCoins);

	/** 더미에서 1개 집기. 분류 트레이가 있으면 여러 종류를 섞어 듦 */
	bool TryPick(int32 Kind);
	bool CanPick(int32 Kind) const;

	/** 클릭한 서랍과 부품 종류로 할 일 결정. 없으면 INDEX_NONE */
	EMdlClickAction GetClickAction(int32 DrawerKind, int32 PartKind) const;

	/** 손에 든 것을 모두 더미로. 내려놓은 수 반환 */
	int32 DropAll();

	/** 이 서랍을 눌렀을 때 손에서 나갈 종류. 맞는 것이 먼저 */
	int32 ChooseDeposit(int32 DrawerKind) const;
	/** 손에 든 1개를 서랍에 넣기. 틀리면 더미로 복귀 */
	EMdlDepositResult TryDeposit(int32 DrawerKind);

	/** 기계가 더미에서 서랍으로 바로 옮김. 손과 연속 기록은 건드리지 않음 */
	bool CanAutoSort(int32 Kind) const;
	EMdlDepositResult AutoSort(int32 Kind);
	/** 분류 트레이에 올릴 수 있는 손인지 */
	bool CanUseTray() const;

	void SetHandCapacity(int32 InHandCapacity) { HandCapacity = FMath::Max(1, InHandCapacity); }
	/** 한 손에 섞어 들 수 있는 종류 수 */
	void SetMixLimit(int32 InMixLimit) { MixLimit = FMath::Max(1, InMixLimit); }
	void SetCoins(int32 InCoins) { Coins = FMath::Max(0, InCoins); }
	void ResetStreak() { Streak = 0; }

	int32 GetNumKinds() const { return Kinds.Num(); }
	int32 GetTotal() const { return Total; }
	int32 GetRemaining() const { return Total - Deposited; }
	int32 GetCoins() const { return Coins; }
	int32 GetStreak() const { return Streak; }
	/** 손에 든 종류. 비었거나 섞여 있으면 INDEX_NONE */
	int32 GetHeldKind() const;
	int32 GetHeldCount() const { return HeldCount; }
	int32 GetHeldKinds() const;
	int32 GetHandCapacity() const { return HandCapacity; }
	int32 GetInPile(int32 Kind) const;
	int32 GetDeposited(int32 Kind) const;
	int32 GetKindTotal(int32 Kind) const;
	int32 GetPartner(int32 Kind) const;
	bool IsLookalike(int32 A, int32 B) const;
	bool IsFull(int32 Kind) const;
	/** 서랍이 닫혔는지. 짝이 있으면 짝까지 차야 함 */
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
		int32 Held = 0;
		int32 Deposited = 0;
		FMdlKindRule Rule;
	};

	EMdlDepositResult Store(int32 Kind);

	TArray<FKind> Kinds;
	int32 Total = 0;
	int32 Deposited = 0;
	int32 Coins = 0;
	int32 Streak = 0;
	int32 HeldCount = 0;
	int32 HandCapacity = 1;
	int32 MixLimit = 1;
	int32 HouseSteps = 1;
};
