#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MdlBenchmark.h"
#include "MdlData.h"
#include "MdlPace.h"
#include "MdlSaveStore.h"
#include "MdlSortSession.h"
#include "MdlUpgrades.h"
#include "MdlGameMode.generated.h"

class AMdlDrawerCabinet;
class AMdlHouse;
class AMdlPartPile;
class AMdlShowcase;
class AMdlWorkbenchSet;
class UMdlMusic;
class UMdlGameInstance;
class UMdlSaveGame;
class UTexture2D;
class UStaticMeshComponent;
class USoundBase;

/** 게임 위에 덮이는 화면. 한 번에 하나만 */
enum class EMdlScreen : uint8
{
	None,
	/** 메인 화면. 스테이지를 만들지 않은 상태 */
	Title,
	Postcard,
	Gift,
	Shop,
	/** 진열장을 보는 중. 클릭하면 넘어감 */
	Showcase,
	/** 엔딩의 마지막 엽서 */
	Ending
};

/** 메인 화면이나 게임 위에 겹쳐 여는 메뉴. 열려 있으면 게임이 멈춤 */
enum class EMdlMenu : uint8
{
	None,
	Pause,
	SlotsNew,
	SlotsLoad,
	SlotsSave,
	Settings,
	Help,
	/** 감상할 집 고르기. 게임을 멈추지 않아 폭포가 계속 흐름 */
	Gallery,
	/** 집 하나를 돌려 보는 중 */
	Viewer
};

/** 되돌릴 수 없는 일을 하기 전에 묻는 창 */
struct FMdlAsk
{
	FText Text;
	FText Yes;
	TFunction<void()> OnYes;
};

/** 저장 칸 하나에 보여 줄 내용 */
struct FMdlSlotInfo
{
	EMdlSaveState State = EMdlSaveState::Empty;
	FName StageId;
	int32 StageNumber = 0;
	FText StageName;
	int32 Remaining = 0;
	int32 Total = 0;
	/** 완성한 집의 수 */
	int32 Houses = 0;
	float Seconds = 0.f;
	FDateTime SavedAt;

	bool CanLoad() const { return State == EMdlSaveState::Ok || State == EMdlSaveState::Recovered; }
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
	const FMdlSortSession& GetSession() const { return Session; }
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
	/** Esc. 맨 위에 열린 것부터 닫고, 열린 것이 없으면 일시정지 */
	void TogglePause();
	EMdlScreen GetScreen() const { return Screen; }

	/** 잠깐 띄우는 안내. 없거나 다른 화면이 덮으면 빈 글 */
	const FText& GetHint() const;
	void NotifyPicked(int32 Kind);
	void NotifyFlipped(int32 Kind);
	void NotifyWrong(int32 Kind, int32 Drawer);
	/** 분류 트레이에 올리거나 섞어 들 수 없는 부품 */
	void NotifyTrayRefused(int32 Kind);
	void NotifyTwin();
	/** 이 스테이지에서 받은 완성 보너스. 받기 전이면 0 */
	int32 GetPaidBonus() const { return bBonusPaid ? Database.GetClearBonus(StageIndex) : 0; }

	/** 감상. 메인 화면에서는 모든 저장 칸, 진열장에서는 지금 저장의 집 */
	const TArray<FMdlStageDef>& GetStages() const { return Database.Stages; }
	int32 GetNumHouses() const;
	void OpenViewer(int32 Index);
	bool IsViewing() const { return GetMenu() == EMdlMenu::Viewer; }
	const AMdlHouse* GetViewedHouse() const { return ViewedHouse; }
	FText GetViewedName() const;
	bool IsViewTurning() const { return bViewTurning; }
	void ToggleViewTurning()
	{
		bViewTurning = !bViewTurning;
		++MenuVersion;
	}
	/** 화면 글자를 숨겼는지 */
	bool IsViewBare() const { return bViewBare; }
	void SetViewBare(bool bBare);
	/** 메뉴를 포함해 무엇이든 게임을 덮고 있는지 */
	bool IsScreenOpen() const { return Screen != EMdlScreen::None || !Menus.IsEmpty(); }

	bool IsTitle() const { return Screen == EMdlScreen::Title; }
	EMdlMenu GetMenu() const { return Menus.IsEmpty() ? EMdlMenu::None : Menus.Last(); }
	void OpenMenu(EMdlMenu Menu);
	/** 한 단계 앞 메뉴로 */
	void BackMenu();
	const FMdlAsk* GetAsk() const { return Ask.IsSet() ? &Ask.GetValue() : nullptr; }
	void AnswerAsk(bool bYes);
	const FMdlSlotInfo& GetSlotInfo(int32 Slot) const { return SlotInfos[Slot]; }
	/** 저장한 그림이 없으면 nullptr */
	UTexture2D* GetSlotPicture(int32 Slot) const { return SlotPictures[Slot]; }
	int32 GetActiveSlot() const;
	bool CanContinue() const;
	void ClickSlot(int32 Slot);
	void ClickDeleteSlot(int32 Slot);
	/** 저장 결과처럼 메뉴에 잠깐 알릴 말 */
	const FText& GetNotice() const { return Notice; }
	/** 메뉴를 다시 그려야 할 때마다 커짐 */
	int32 GetMenuVersion() const { return MenuVersion; }
	/** 처음 새 게임을 시작할 때 저절로 뜬 게임 방법인지 */
	bool IsFirstHelp() const { return bFirstHelp; }
	/** 저장하고 메인 화면으로 */
	void GoToTitle();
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
	/** 점검 기록에 남길 지금 상태 */
	FString DescribeState() const;
	/** 메인 화면 배경을 찍는 중. 화면 글자를 숨김 */
	bool IsTitleShot() const { return bTitleShot; }
#endif

	void PlaySfx(FName Name, float Pitch = 1.f, float Volume = 1.f) const;

private:
	float GetToolValue(FName Id) const;
	void ShowHint(const FString& Key, float Seconds = 5.f);
	/** 완성했고 아직 받지 않았으면 보너스 지급 */
	bool PayClearBonus();
	void CloseViewer();
	void ApplyUpgrades();
	void BeginPlayStage();
	bool SaveProgress(int32 NextStage = INDEX_NONE);
	bool SaveTo(const FString& Name, int32 NextStage = INDEX_NONE);
	void Reload();
	void StartTitle();
	void LoadSound(const FString& Name);
	/** 저장을 읽음. 모르는 스테이지면 깨진 것으로 처리 */
	UMdlSaveGame* LoadSave(const FString& Name, EMdlSaveState& OutState) const;
	void RefreshSlots();
	void StartSlot(int32 Slot, bool bNew);
	void SaveToSlot(int32 Slot);
	void OpenAsk(const FText& Text, const FText& Yes, TFunction<void()> OnYes);
	/** 메뉴가 열려 있으면 월드를 멈춤 */
	void UpdatePaused();
	/** 저장 칸에 보여 줄 지금 화면을 작게 찍음 */
	void TakePicture();
	UMdlGameInstance* GetFlow() const;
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
	/** 감상하는 집과 그 방. 감상을 끝내면 지움 */
	UPROPERTY()
	TObjectPtr<AMdlHouse> ViewedHouse;
	UPROPERTY()
	TObjectPtr<AMdlWorkbenchSet> ViewedRoom;

	FMdlDatabase Database;
	FMdlSortSession Session;
	TArray<FMdlPartDef> Kinds;
	FMdlUpgrades Upgrades;
	int32 StageIndex = 0;
	/** 저장 파일 이름. 비어 있으면 저장하지 않음 */
	FString SaveSlot;
	TArray<EMdlMenu> Menus;
	TOptional<FMdlAsk> Ask;
	FText Notice;
	int32 MenuVersion = 0;
	bool bFirstHelp = false;
	FText Hint;
	float HintTime = 0.f;
	TArray<FName> SeenHints;
	bool bBonusPaid = false;
	int32 ViewedIndex = 0;
	bool bViewTurning = true;
	bool bViewBare = false;
	FMdlSlotInfo SlotInfos[FMdlSaveStore::NumSlots];
	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> SlotPictures;
	TArray<uint8> Picture;
	/** 이 저장의 전체 플레이 시간 */
	float TotalSeconds = 0.f;
	float AutosaveTime = 0.f;
	int32 SavedRemaining = 0;
	bool bTitleShot = false;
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
