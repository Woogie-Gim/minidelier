#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MdlHud.generated.h"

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

private:
	TSharedPtr<SWidget> Root;
	int32 LastCoins = 0;
	/** 코인이 늘 때 글자가 커졌다 돌아오는 정도 */
	float CoinPulse = 0.f;
};
