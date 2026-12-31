#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MdlShowcase.generated.h"

class AMdlHouse;
class AMdlWorkbenchSet;
class UPointLightComponent;
struct FMdlDatabase;

/** 완성한 집을 모아 두는 진열장. 작업대에서 멀리 떨어진 곳에 만듦 */
UCLASS()
class AMdlShowcase : public AActor
{
	GENERATED_BODY()

public:
	AMdlShowcase();

	/** 앞의 Count채를 놓음. 마지막 집은 방금 완성한 것 */
	void Build(const FMdlDatabase& Database, int32 Count);
	/** 새 집의 불만 켜거나 엔딩처럼 모두 차례로 켬 */
	void StartLights(bool bAll);
	/** 보지 않을 때는 그리지 않음 */
	void SetShown(bool bShown);
	bool IsDone() const { return bStarted && Time > EndTime; }

	FVector GetViewFocus() const;
	float GetViewDistance() const { return 325.f; }

	/** 집 하나의 불이 켜질 때 */
	DECLARE_MULTICAST_DELEGATE_OneParam(FLightEvent, int32 /*House*/);
	FLightEvent OnLight;

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TArray<TObjectPtr<AMdlHouse>> Houses;
	UPROPERTY()
	TObjectPtr<AMdlWorkbenchSet> Room;
	/** 칸마다 하나씩 있는 작은 등 */
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lamps;
	TArray<float> StartTimes;
	TArray<double> Scales;
	int32 NextLight = 0;
	float Time = 0.f;
	float EndTime = 0.f;
	bool bStarted = false;
	bool bAllLights = false;
};
