#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "MdlSaveGame.generated.h"

class FMdlSortSession;
class FMdlUpgrades;
struct FMdlDatabase;
struct FMdlStageDef;

/** 스테이지와 서랍별 수량과 코인과 강화 단계 저장 */
UCLASS()
class UMdlSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	void Write(const FMdlStageDef& Stage, const FMdlSortSession& Session, const FMdlUpgrades& Upgrades);
	/** 초기화된 Session에 수량과 코인을 되돌림. 데이터가 바뀌었으면 범위 안으로 맞춤 */
	void Read(const FMdlDatabase& Database, const FMdlStageDef& Stage, FMdlSortSession& Session, FMdlUpgrades& Upgrades) const;

	UPROPERTY()
	FName StageId;
	/** 부품 이름별로 넣은 수 */
	UPROPERTY()
	TMap<FName, int32> Deposited;
	UPROPERTY()
	int32 Coins = 0;
	UPROPERTY()
	TMap<FName, int32> ToolLevels;
	/** 이 스테이지의 엽서와 선물을 이미 봤는지 */
	UPROPERTY()
	bool bIntroSeen = false;
	/** 이 스테이지에서 조작한 시간(초) */
	UPROPERTY()
	float ActiveSeconds = 0.f;
};
