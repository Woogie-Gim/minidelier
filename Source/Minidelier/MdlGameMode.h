#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MdlBenchmark.h"
#include "MdlData.h"
#include "MdlPace.h"
#include "MdlSortSession.h"
#include "MdlUpgrades.h"
#include "MdlGameMode.generated.h"

class AMdlDrawerCabinet;
class AMdlHouse;
class AMdlPartPile;
class USoundBase;

/** 게임 위에 덮이는 화면. 한 번에 하나만 */
enum class EMdlScreen : uint8
{
	None,
	Postcard,
	Gift,
	Shop,
	Pause
};

/** 스테이지를 만들고 규칙과 화면을 연결 */
UCLASS()
class AMdlGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMdlGameMode();

	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	bool IsReady() const { return bReady; }
	bool IsFinished() const { return bFinished; }
	FMdlSortSession& GetSession() { return Session; }
	const FMdlTuning& GetTuning() const { return Database.Tuning; }
	float GetDepositInterval() const { return GetToolValue(TEXT("tweezers")) / Pace.GetBoost(); }
	/** 0이면 자석 없음 */
	float GetMagnetRadius() const { return GetToolValue(TEXT("magnet")); }
	/** 같은 종류가 빛나는 커서 주변 반경. 0이면 돋보기 없음 */
	float GetMagnifierRadius() const { return GetToolValue(TEXT("magnifier")); }
	const FMdlStageDef& GetStage() const { return Database.Stages[StageIndex]; }
	bool HasNextStage() const { return Database.Stages.IsValidIndex(StageIndex + 1); }
	const FMdlPartDef& GetKind(int32 Kind) const { return Kinds[Kind]; }
	AMdlPartPile* GetPile() const { return Pile; }
	AMdlDrawerCabinet* GetCabinet() const { return Cabinet; }
	FText GetStageName() const;

	/** 강화 화면에 보여 줄 도구. 효과를 만든 것만 */
	TArray<const FMdlToolDef*> GetShopTools() const;
	FText GetToolName(FName Id) const;
	FMdlToolOffer GetOffer(const FMdlToolDef& Tool) const { return Upgrades.GetOffer(Tool, GetStage().Number, Session.GetCoins()); }
	bool CanBuyAny() const;
	bool BuyTool(FName Id);
	void SetShopOpen(bool bOpen);
	bool IsShopOpen() const { return Screen == EMdlScreen::Shop; }
	void TogglePause();
	EMdlScreen GetScreen() const { return Screen; }
	bool IsScreenOpen() const { return Screen != EMdlScreen::None; }
	/** 엽서 다음은 선물, 그다음은 부품 쏟기로 이어짐 */
	void CloseScreen();
	/** 이 스테이지에서 새로 열린 도구. 첫 스테이지는 없음 */
	TArray<const FMdlToolDef*> GetGiftTools() const;
	/** 조작이 있었음을 알림. 자리 비운 시간을 빼는 데 사용 */
	void NotifyAction() { bActed = true; }
	void QuitGame();

	/** 저장하고 해당 스테이지를 처음부터 시작 */
	void GoToStage(int32 Index);
	/** 저장을 지우고 첫 스테이지부터 */
	void ResetProgress();
#if !UE_BUILD_SHIPPING
	void SetToolLevel(FName Id, int32 Level);
#endif

	void PlaySfx(FName Name, float Pitch = 1.f, float Volume = 1.f) const;

private:
	float GetToolValue(FName Id) const;
	void ApplyUpgrades();
	void BeginPlayStage();
	void SaveProgress(int32 NextStage = INDEX_NONE);
	void Reload();
	void HandleDrawerClosed(int32 Kind);
	void HandlePartPlaced(int32 Order);
	void HandleStepFinished(int32 Step);
#if !UE_BUILD_SHIPPING
	/** -MdlAuto 실행. 자동 진행하며 화면을 저장하고 완성되면 종료 */
	void TickAutoRun();
#endif

	UPROPERTY()
	TObjectPtr<AMdlPartPile> Pile;
	UPROPERTY()
	TObjectPtr<AMdlDrawerCabinet> Cabinet;
	UPROPERTY()
	TObjectPtr<AMdlHouse> House;
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;

	FMdlDatabase Database;
	FMdlSortSession Session;
	TArray<FMdlPartDef> Kinds;
	FMdlUpgrades Upgrades;
	int32 StageIndex = 0;
	/** 비어 있으면 저장하지 않음 */
	FString SaveSlot = TEXT("Minidelier");
	EMdlScreen Screen = EMdlScreen::None;
	FMdlPace Pace;
	bool bIntroSeen = false;
	bool bActed = false;
	FMdlBenchmark Benchmark;
	bool bReady = false;
	bool bFinished = false;
	bool bAutoRun = false;
	/** 자동 점검에서 강화 화면을 눌러 보는 순서 */
	int32 AutoShopStep = 0;
	int32 AutoShopHeld = 0;
	/** 엽서와 선물을 눌러 보는 순서 */
	int32 AutoIntroStep = 0;
	float AutoIntroTime = 0.f;
	float AutoShopTime = 0.f;
	float AutoSpeed = 1.f;
	float NextShotTime = 1.f;
	float FinishTime = 0.f;
};
