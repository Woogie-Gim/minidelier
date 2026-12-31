#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MdlHud.generated.h"

class SMdlGift;
class SMdlPostcard;
class SMdlShop;
class SWidget;

/** 남은 부품과 코인 표시 */
UCLASS()
class AMdlHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** 마우스로 누른 것과 같은 입력을 보냄. 자동 점검용 */
	void ClickOpenButton() const;
	void ClickShopButton(int32 Index) const;
	/** 열려 있는 엽서나 선물의 버튼 */
	void ClickContinue() const;

private:
	TSharedPtr<SWidget> Root;
	TSharedPtr<SMdlShop> Shop;
	TSharedPtr<SMdlPostcard> Postcard;
	TSharedPtr<SMdlGift> Gift;
	/** 강화 화면을 여는 버튼 */
	TSharedPtr<SWidget> OpenButton;
	int32 LastCoins = 0;
	/** 코인이 늘 때 글자가 커졌다 돌아오는 정도 */
	float CoinPulse = 0.f;
};
