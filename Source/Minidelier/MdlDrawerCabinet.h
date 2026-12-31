#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MdlData.h"
#include "MdlDrawerCabinet.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FMdlDrawerEvent, int32 /*Drawer*/);

/** 서랍장. 서랍 번호는 부품 종류 번호와 같고 종류가 많으면 계단처럼 여러 줄 */
UCLASS()
class AMdlDrawerCabinet : public AActor
{
	GENERATED_BODY()

public:
	AMdlDrawerCabinet();

	void Build(const TArray<FMdlPartDef>& InKinds, const TArray<int32>& InCounts, int32 InRows, double InPitch);

	/** 저장한 수량을 바로 채움 */
	void Fill(int32 Drawer, int32 Count, bool bClosed);

	/** 반직선에 맞은 열린 서랍 */
	int32 Trace(const FVector& Origin, const FVector& Dir) const;
	void SetHovered(int32 Drawer) { Hovered = Drawer; }

	/** 부품이 현재 자세에서 서랍 칸으로 날아 들어감 */
	void Receive(int32 Drawer, const FTransform& From, float FlightTime);
	/** 들어오던 부품이 모두 도착하면 닫음 */
	void Close(int32 Drawer) { Drawers[Drawer].bLast = true; }
	/** 틀렸을 때 서랍을 흔듦 */
	void Reject(int32 Drawer);
	/** 부품이 튕겨 나오는 위치 */
	FVector GetMouth(int32 Drawer) const;
	/** 완료 부품이 집으로 출발하는 위치 */
	FVector GetLaunchPoint(int32 Drawer) const;

	/** 개수 글자가 차지하는 자리. 시야 점검용 */
	int32 GetNumDrawers() const { return Drawers.Num(); }
	FBox GetLabelBox(int32 Drawer) const;

	FMdlDrawerEvent OnDrawerClosed;

	virtual void Tick(float DeltaSeconds) override;

private:
	struct FFlight
	{
		int32 Instance = 0;
		FTransform From;
		FTransform To;
		float Time = 0.f;
		float Duration = 0.f;
	};

	struct FDrawer
	{
		int32 Count = 0;
		int32 Total = 0;
		/** 앞면 바닥 가운데 */
		FVector Front = FVector::ZeroVector;
		TArray<FFlight> Flights;
		/** 손맛용 스프링 이동량 */
		float Offset = 0.f;
		float Velocity = 0.f;
		float Flash = 0.f;
		float CloseTime = -1.f;
		bool bLast = false;
		bool bClosed = false;
	};

	UStaticMeshComponent* AddMesh(USceneComponent* Parent, const TCHAR* Name, const FVector& Location, const FVector& Scale, bool bCollision = false);
	FTransform GetSlot(int32 Drawer, int32 Index) const;
	void UpdateLabel(int32 Drawer);

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Sliders;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Contents;
	UPROPERTY()
	TArray<TObjectPtr<UTextRenderComponent>> Labels;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Trays;

	TArray<FMdlPartDef> Kinds;
	TArray<FDrawer> Drawers;
	double Pitch = 15.0;
	double TrayLength = 21.0;
	double BodyDepth = 26.0;
	int32 Hovered = INDEX_NONE;
};
