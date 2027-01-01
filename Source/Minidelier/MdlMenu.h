#pragma once

#include "CoreMinimal.h"
#include "MdlSettings.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SCompoundWidget.h"

class AMdlGameMode;

/** 메인 화면과 그 위에 겹치는 메뉴. 열린 메뉴가 바뀔 때마다 다시 만듦 */
class SMdlMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMdlMenu) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, AMdlGameMode* InMode);
	virtual void Tick(const FGeometry& Geometry, const double Now, const float DeltaSeconds) override;

private:
	void Rebuild();
	TSharedRef<SWidget> MakeTitle();
	TSharedRef<SWidget> MakePause();
	TSharedRef<SWidget> MakeSlots();
	TSharedRef<SWidget> MakeSlot(int32 Slot);
	TSharedRef<SWidget> MakeSettings();
	TSharedRef<SWidget> MakeHelp();
	TSharedRef<SWidget> MakeAsk();
	/** 감상할 집 고르기 */
	TSharedRef<SWidget> MakeGallery();
	TSharedRef<SWidget> MakeViewer();
	/** 누르면 Mode의 함수를 부르는 버튼 */
	TSharedRef<SWidget> MakeButton(FName Id, const FText& Text, TFunction<void(AMdlGameMode&)> OnClick, float Width = 380.f, TAttribute<bool> bEnabled = true) const;

	TWeakObjectPtr<AMdlGameMode> Mode;
	int32 ShownVersion = INDEX_NONE;
	FSlateBrush Pictures[3];
	/** 아직 적용하지 않은 화면 설정 */
	FMdlVideo Video;
	TArray<FIntPoint> Sizes;
};
