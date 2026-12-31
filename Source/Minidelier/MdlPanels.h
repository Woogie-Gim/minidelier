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

/** 일시정지와 설정 */
class SMdlPause : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMdlPause) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, AMdlGameMode* InMode);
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
