#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MdlBenchmark.h"
#include "MdlData.h"
#include "MdlSortSession.h"
#include "MdlGameMode.generated.h"

class AMdlDrawerCabinet;
class AMdlHouse;
class AMdlPartPile;
class USoundBase;

/** 스테이지를 만들고 규칙과 화면을 연결 */
UCLASS()
class AMdlGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMdlGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	bool IsReady() const { return bReady; }
	bool IsFinished() const { return bFinished; }
	FMdlSortSession& GetSession() { return Session; }
	const FMdlTuning& GetTuning() const { return Database.Tuning; }
	float GetDepositInterval() const { return Database.GetBaseDepositInterval(); }
	const FMdlPartDef& GetKind(int32 Kind) const { return Kinds[Kind]; }
	AMdlPartPile* GetPile() const { return Pile; }
	AMdlDrawerCabinet* GetCabinet() const { return Cabinet; }
	FText GetStageName() const;

	void PlaySfx(FName Name, float Pitch = 1.f, float Volume = 1.f) const;

private:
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
	FString StageNameKey;
	FMdlBenchmark Benchmark;
	bool bReady = false;
	bool bFinished = false;
	bool bAutoRun = false;
	float NextShotTime = 1.f;
	float FinishTime = 0.f;
};
