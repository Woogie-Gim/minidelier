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
	/** 완성한 집의 수. 앞 스테이지는 모두 완성한 것 */
	int32 CountHouses(const FMdlDatabase& Database) const;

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
	/** 이 스테이지의 완성 보너스를 받았는지. 코인과 함께 저장해 두 번 받지 않음 */
	UPROPERTY()
	bool bBonusPaid = false;
	/** 이미 이해한 안내. 문구의 키 */
	UPROPERTY()
	TArray<FName> SeenHints;
	/** 이 스테이지에서 조작한 시간(초) */
	UPROPERTY()
	float ActiveSeconds = 0.f;
	/** 메뉴를 연 시간을 뺀 전체 플레이 시간(초) */
	UPROPERTY()
	float TotalSeconds = 0.f;
	UPROPERTY()
	FDateTime SavedAt;
	/** 저장 칸에 보여 줄 작은 그림(JPG). 없으면 엽서 그림을 사용 */
	UPROPERTY()
	TArray<uint8> Picture;
};
