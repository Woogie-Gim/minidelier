#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "MdlGameInstance.generated.h"

/** 레벨을 다시 시작해도 남는 값. 고른 저장 칸과 메뉴 점검 순서 */
UCLASS()
class UMdlGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	/** INDEX_NONE이면 메인 화면 */
	int32 ActiveSlot = INDEX_NONE;
	bool bNewGame = false;

private:
#if !UE_BUILD_SHIPPING
	/** -MdlScript=파일. 한 줄씩 실제 클릭과 키 입력을 보냄 */
	bool TickScript(float DeltaSeconds);

	TArray<FString> Script;
	int32 ScriptLine = 0;
	float ScriptWait = 3.f;
	/** mark로 기억한 상태. same, changed에서 비교 */
	FString ScriptMark;
	FTSTicker::FDelegateHandle ScriptTicker;
#endif
};
