#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AMdlGameMode;
class STextBlock;

namespace MdlUi
{
	TSharedRef<STextBlock> MakeText(int32 Size, TAttribute<FText> Text, TAttribute<FSlateColor> Color = FSlateColor(FLinearColor::White));
	/** 포커스를 가져가지 않고 누르는 순간 반응하는 버튼 */
	TSharedRef<SWidget> MakeButton(TAttribute<FText> Text, TFunction<void()> OnClick);
	/** 화면 전체를 덮어 뒤쪽 클릭을 막고 가운데에 종이 한 장을 놓음 */
	TSharedRef<SWidget> MakeSheet(const FLinearColor& Color, float Width, TSharedRef<SWidget> Content);
	/** 실제 마우스와 같은 길로 누름. 자동 점검용 */
	void SendClick(const FVector2D& At);
	/** 점검에서 이름으로 누를 수 있게 표시 */
	TSharedRef<SWidget> Tag(FName Name, TSharedRef<SWidget> Widget);
#if !UE_BUILD_SHIPPING
	/** Side는 0이 왼쪽 끝, 1이 오른쪽 끝 */
	bool ClickTagged(FName Name, float Side = 0.5f);
	/** 마우스를 옮기고 누르거나 떼거나 휠을 돌림 */
	void SendMouse(const FVector2D& At, bool bDown, bool bUp, float Wheel);
#endif
	FVector2D GetCenter(const SWidget& Widget);
	/** 그림이 없으면 빈 칸 */
	TSharedRef<SWidget> MakeImage(const FString& Name, const FVector2D& Size);
}

/** 스테이지를 시작할 때 읽는 주문 엽서 */
class SMdlPostcard : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMdlPostcard) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, AMdlGameMode* InMode);
	FVector2D GetButtonCenter() const { return MdlUi::GetCenter(*Button); }

private:
	TSharedPtr<SWidget> Button;
};

/** 새로 열린 도구를 알려 주는 선물 상자 */
class SMdlGift : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMdlGift) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, AMdlGameMode* InMode);
	FVector2D GetButtonCenter() const { return MdlUi::GetCenter(*Button); }

private:
	TSharedPtr<SWidget> Button;
};

/** 엔딩의 마지막 엽서 */
class SMdlEnding : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMdlEnding) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, AMdlGameMode* InMode);

private:
	/** 처음부터 시작하기를 한 번 눌렀는지. 두 번 눌러야 지움 */
	bool bAskedReset = false;
};
