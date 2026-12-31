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
class AMdlShowcase;
class AMdlWorkbenchSet;
class UMdlMusic;
class UStaticMeshComponent;
class USoundBase;

/** 게임 위에 덮이는 화면. 한 번에 하나만 */
enum class EMdlScreen : uint8
{
	None,
	Postcard,
	Gift,
	Shop,
	Pause,
	/** 진열장을 보는 중. 클릭하면 넘어감 */
	Showcase,
	/** 엔딩의 마지막 엽서 */
	Ending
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
	const FMdlLook& GetLook() const { return Database.Look; }
	float GetDepositInterval() const { return GetToolValue(TEXT("tweezers")) / Pace.GetBoost(); }
	/** 0이면 자석 없음 */
	float GetMagnetRadius() const { return GetToolValue(TEXT("magnet")); }
	/** 같은 종류가 빛나는 커서 주변 반경. 0이면 돋보기 없음 */
	float GetMagnifierRadius() const { return GetToolValue(TEXT("magnifier")); }
	/** 1분에 스스로 정리하는 수. 0이면 자동 분류기 없음 */
	float GetSorterRate() const { return GetToolValue(TEXT("autosorter")) * Pace.GetBoost(); }
	const FMdlStageDef& GetStage() const { return Database.Stages[StageIndex]; }
	bool HasNextStage() const { return Database.Stages.IsValidIndex(StageIndex + 1); }
	const FMdlPartDef& GetKind(int32 Kind) const { return Kinds[Kind]; }
	AMdlPartPile* GetPile() const { return Pile; }
	AMdlDrawerCabinet* GetCabinet() const { return Cabinet; }
	AMdlHouse* GetHouse() const { return House; }
	FVector2D GetTableHalf() const;
	AMdlShowcase* GetShowcase() const { return Showcase; }
	/** 반직선이 분류 트레이에 닿는지 */
	bool TraceTray(const FVector& Origin, const FVector& Dir) const;
	FVector GetTrayLocation() const;
	bool HasTray() const;
	void SetTrayHovered(bool bHovered);
	/** 서랍에 넣은 결과를 화면에 반영. 손과 기계가 함께 사용 */
	void StorePart(int32 Kind, const FTransform& From, EMdlDepositResult Result, float FlightTime);
	/** 완성한 뒤의 클릭. 진열장으로 */
	void OpenShowcase();
	/** 완성한 집을 가까이 보여 주는 연출이 끝남 */
	void SetTourDone() { bTourDone = true; }
	bool IsTourDone() const { return bTourDone; }
	/** 진열장에서의 클릭. 다음 주문 또는 엔딩 엽서로 */
	void LeaveShowcase();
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
	TArray<FMdlKindRule> MakeRules() const;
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
	void TickSorter(float DeltaSeconds);
	void TickHouseLight(float DeltaSeconds);
	UStaticMeshComponent* AddProp(const TCHAR* Name, const FVector& Location);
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
	TObjectPtr<AMdlShowcase> Showcase;
	UPROPERTY()
	TObjectPtr<AMdlWorkbenchSet> Bench;
	UPROPERTY()
	TObjectPtr<UMdlMusic> Music;
	/** 작업대 옆에 놓인 분류 트레이와 자동 분류기 */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TrayProp;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> SorterProp;
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY()
	TObjectPtr<class UAudioComponent> Waterfall;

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
	/** 모인 만큼 자동 분류기가 옮김 */
	float SorterCharge = 0.f;
	int32 SorterMoved = 0;
	float HouseLight = 0.f;
	bool bTourDone = false;
	bool bAutoRun = false;
	/** -MdlView. 부품을 옮기는 대신 시야 이동만 점검 */
	bool bAutoView = false;
	/** 자동 점검에서 강화 화면을 눌러 보는 순서 */
	int32 AutoShopStep = 0;
	int32 AutoShopHeld = 0;
	/** 엽서와 선물을 눌러 보는 순서 */
	int32 AutoIntroStep = 0;
	float AutoIntroTime = 0.f;
	int32 AutoTourShots = 0;
	bool bAutoFlipShot = false;
	float AutoFlipTime = 0.f;
	float AutoShopTime = 0.f;
	float AutoSpeed = 1.f;
	float NextShotTime = 1.f;
	float FinishTime = 0.f;
};
