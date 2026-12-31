#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MdlData.h"
#include "MdlWorkbenchSet.generated.h"

class USkyLightComponent;
class USpotLightComponent;

/** 나무 작업대와 저녁 스탠드 조명. 진열장 앞에도 같은 것을 하나 더 둠 */
UCLASS()
class AMdlWorkbenchSet : public AActor
{
	GENERATED_BODY()

public:
	AMdlWorkbenchSet();

	/** 비추는 범위. bSky는 한 곳에서만 켬 */
	void Setup(double Radius, bool bSky, const FMdlLook& InLook);
	/** 작업대 윗면의 반폭 */
	FVector2D GetTableHalf() const;
	/** 스탠드를 옮겨 다른 곳을 비춤 */
	void AimStand(const FVector& From, const FVector& Target, float Lux);
	/** 0은 작업 중, 1은 집의 불을 켜는 저녁 */
	void SetEvening(float Amount);

private:
	UPROPERTY()
	TObjectPtr<class UStaticMeshComponent> Table;
	UPROPERTY()
	TObjectPtr<USpotLightComponent> Stand;
	UPROPERTY()
	TObjectPtr<USkyLightComponent> Sky;
	FMdlLook Look;
	float StandIntensity = 0.f;
};
