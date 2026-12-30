#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AMdlGameMode;
struct FMdlToolDef;

/** 도구 강화 화면. 바깥을 클릭하면 닫힘 */
class SMdlShop : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMdlShop) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, AMdlGameMode* InMode);

	/** 버튼 가운데의 화면 위치. 자동 점검용 */
	FVector2D GetButtonCenter(int32 Index) const;

private:
	TSharedRef<SWidget> MakeCard(const FMdlToolDef& Tool);

	TWeakObjectPtr<AMdlGameMode> Mode;
	TArray<TSharedPtr<SWidget>> Buttons;
};
