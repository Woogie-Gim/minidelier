#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MdlData.h"
#include "MdlHeightField.h"
#include "MdlPartPile.generated.h"

class UInstancedStaticMeshComponent;

/** 부품 더미. 물리 없이 높이 격자로 쌓고 인스턴스로 그림 */
UCLASS()
class AMdlPartPile : public AActor
{
	GENERATED_BODY()

public:
	AMdlPartPile();

	void Build(const TArray<FMdlPartDef>& InKinds, const TArray<int32>& Counts, int32 Seed, const FVector2D& InCenter, const FVector2D& InHalf);

	/** 반직선에 처음 맞는 부품. PreferKind를 주면 그 종류를 조금 너그럽게 판정 */
	int32 Trace(const FVector& Origin, const FVector& Dir, int32 PreferKind = INDEX_NONE) const;
	/** 시선 둘레에서 가장 높은 부품의 윗면. 없으면 0 */
	double GetTopAlong(const FVector& Origin, const FVector& Dir, double Width) const;
	int32 GetKind(int32 Item) const { return Items[Item].Kind; }
	FVector GetItemLocation(int32 Item) const { return Items[Item].Location; }
	/** 가장 위에 놓인 해당 종류 부품 */
	int32 FindTopmost(int32 Kind) const;

	/** Center에서 수평 거리 Radius 안의 같은 종류. 가까운 순 */
	TArray<int32> FindNear(int32 Kind, const FVector2D& Center, double Radius) const;

	/** 더미에서 꺼내고 현재 자세 반환 */
	FTransform Take(int32 Item);
	/** 현재 자세에서 Landing 위치의 더미로 되돌림 */
	void Return(int32 Item, const FTransform& From, const FVector2D& Landing, float VelocityZ = 0.f);

	/** 현재 자세에서 꺼내기 전 자리와 쌓인 순서로 되돌림 */
	void Restore(int32 Item, const FTransform& From);

	/** 돌고 있어도 바닥에 닿기 직전인지 */
	bool IsAboutToLand(int32 Item, const FVector& Location) const;
	/** 해당 부품이 이 위치에 놓일 때의 중심 높이 */
	float GetRestHeight(int32 Item, const FVector2D& Location) const;
	void SetHovered(int32 Item);
	/** 돋보기. Kind가 INDEX_NONE이면 끔 */
	void SetMagnifier(int32 Kind, const FVector2D& Center, double Radius);
	/** 남은 부품 전체를 은은하게 빛냄 */
	void SetLastGlow(bool bEnable) { bLastGlow = bEnable; }
	FVector2D GetCenter() const { return PileCenter; }
	FVector2D GetHalf() const { return PileHalf; }
	bool IsSettling() const { return bDirty || !Moving.IsEmpty(); }

	virtual void Tick(float DeltaSeconds) override;

private:
	struct FItem
	{
		int32 Kind = 0;
		int32 Instance = 0;
		/** 쌓인 순서 번호. 클수록 위 */
		int32 Rank = 0;
		FVector Location = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity;
		FVector2D Home = FVector2D::ZeroVector;
		double Yaw = 0.0;
		/** 더미가 흐트러져 보이게 하는 기울기 */
		FQuat Tilt = FQuat::Identity;
		float TargetZ = 0.f;
		float VelocityZ = 0.f;
		float Delay = 0.f;
		float Glow = 0.f;
		bool bInPile = false;
		bool bMoving = false;
	};

	FVector2D ClampHome(const FVector2D& Location) const;
	FQuat GetTargetRotation(const FItem& Item) const;
	/** 현재 자세에서 제자리로 움직이기 시작 */
	void Release(int32 Item, const FTransform& From, float VelocityZ);
	void Settle();
	void UpdateGlow();
	void WriteInstance(const FItem& Item);
	void RandomizePose(FItem& Item);

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;

	FVector2D PileCenter = FVector2D::ZeroVector;
	FVector2D PileHalf = FVector2D::ZeroVector;
	TArray<FMdlPartDef> Kinds;
	TArray<FVector> RestExtents;
	TArray<FVector> Scales;
	TArray<FItem> Items;
	/** 아래에서 위로 쌓인 순서 */
	TArray<int32> Order;
	int32 NextRank = 0;
	/** 쌓인 높이를 다시 계산해야 함. 여러 개를 함께 옮겨도 한 번만 계산 */
	bool bDirty = false;
	TArray<int32> Moving;
	FMdlHeightField Field;
	FRandomStream Random;
	int32 Hovered = INDEX_NONE;
	int32 MagnifierKind = INDEX_NONE;
	FVector2D MagnifierCenter = FVector2D::ZeroVector;
	double MagnifierRadius = 0.0;
	bool bLastGlow = false;
};
