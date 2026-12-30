#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MdlData.h"
#include "MdlHouse.generated.h"

class UInstancedStaticMeshComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FMdlHouseEvent, int32 /*Value*/);

/** 집 조립. 완료된 부품이 마당에 모였다가 단계가 차면 제자리로 들어가 집이 됨 */
UCLASS()
class AMdlHouse : public AActor
{
	GENERATED_BODY()

public:
	AMdlHouse();

	void Build(const TArray<FMdlPartDef>& InKinds, const FMdlHouseDef& InHouse);

	/** 부품 묶음을 날려 보내고 도착하면 InTargetStep까지 조립 */
	void Deliver(int32 Kind, int32 Count, const FVector& From, int32 InTargetStep);

	/** 저장한 진행을 연출 없이 되돌림. 첫 단계 전이면 마당에 둠 */
	void Restore(const TArray<int32>& DoneKinds, int32 Step);

	/** 부품 1개가 제자리에 놓일 때. 값은 이번 조립 안의 순서 */
	FMdlHouseEvent OnPartPlaced;
	/** 단계 조립이 끝났을 때. 값은 단계 번호 */
	FMdlHouseEvent OnStepFinished;

	virtual void Tick(float DeltaSeconds) override;

	/** 집의 제자리에 놓인 부품 수. 화면에 그려지는 위치로 셈 */
	int32 CountInPlace() const;

private:
	enum class EPhase : uint8 { Flying, Waiting, Assembling, Placed };

	struct FPart
	{
		int32 Kind = 0;
		int32 Instance = 0;
		int32 Slot = 0;
		EPhase Phase = EPhase::Flying;
		FTransform From;
		FTransform To;
		/** 받침이 바뀌면 옮겨 갈 높이 */
		double TargetZ = 0.0;
		float Time = 0.f;
	};

	/** 지금 놓인 받침 기준으로 내려앉은 자리 */
	FTransform GetSlot(int32 Kind, int32 Slot) const;
	double GetDrop(FName PartId) const;
	void WritePart(const FPart& Part, const FTransform& Transform);
	void StartAssembly();
	void Move(FPart& Part, float Step);

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;

	TArray<FMdlPartDef> Kinds;
	TArray<FVector> Scales;
	FMdlHouseDef House;
	TArray<FPart> Parts;
	/** 집에 놓인 종류 */
	TSet<FName> PlacedKinds;
	int32 PlacedInStep = 0;
	int32 ShownStep = 0;
	int32 TargetStep = 0;
	bool bAssembling = false;
};
