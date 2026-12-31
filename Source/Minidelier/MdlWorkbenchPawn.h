#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MdlWorkbenchPawn.generated.h"

class AMdlGameMode;
class UCameraComponent;
class UStaticMeshComponent;

/** 고정 카메라와 마우스 조작. 손에 든 부품과 튕긴 부품을 움직임 */
UCLASS()
class AMdlWorkbenchPawn : public APawn
{
	GENERATED_BODY()

public:
	AMdlWorkbenchPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

	/** 성능 측정과 동작 확인용 자동 진행 */
	void SetAutoPlay(bool bEnable) { bAutoPlay = bEnable; }
	FString GetAutoReport() const;

private:
	struct FHeld
	{
		int32 Component = 0;
		int32 Item = 0;
		FVector Location;
		FVector Velocity = FVector::ZeroVector;
		FQuat Rotation;
		FVector Scale;
	};

	struct FBounce
	{
		int32 Component = 0;
		int32 Item = 0;
		float Time = 0.f;
	};

	void PressPrimary();
	void ReleasePrimary();
	void PressSecondary();
	void PressRotate();
	void ReleaseRotate();
	void ZoomIn();
	void ZoomOut();
	void ToggleShop();
	void ResetGame();
	void TogglePause();
	void FlipHeld();

	void Zoom(float Factor);
	/** 마우스 위치. 자동 진행 중에는 가상 커서 */
	bool GetCursor(FVector2D& Screen) const;
	bool GetCursorRay(FVector& Origin, FVector& Dir) const;
	bool GetRay(const FVector2D& Screen, FVector& Origin, FVector& Dir) const;
	void UpdateCamera(float DeltaSeconds);
	void UpdateHover();
	void UpdateDragPick();
	void UpdateDeposit(float DeltaSeconds);
	void UpdateHeld(float DeltaSeconds);
	void UpdateBounces(float DeltaSeconds);
	void UpdateAutoPlay(float DeltaSeconds);

	/** 집고 자석 범위 안의 같은 종류도 끌어옴 */
	bool PickItem(int32 Item);
	/** 더미에서 손으로 옮김 */
	FVector HoldItem(int32 Item);
	/** 손에 든 것을 모두 집기 전 자리로 */
	void CancelHeld();
	void BeginDeposit(int32 Drawer);
	void DepositOne();
	void Bounce(const FHeld& Part, int32 Drawer);

	int32 AcquireMesh(int32 Kind, bool bPhysics);
	void ReleaseMesh(int32 Index);

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;
	/** 손과 튕김에 쓰는 메시. 빈 칸은 재사용 */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
	UPROPERTY()
	TObjectPtr<AMdlGameMode> GameMode;

	TArray<FHeld> Held;
	TArray<FBounce> Bounces;
	FVector HoldPoint = FVector(-12.0, 12.0, 14.0);

	int32 DepositDrawer = INDEX_NONE;
	/** 다음 부품을 넣을 수 있을 때까지 남은 시간 */
	float DepositCooldown = 0.f;
	float StreakTimer = 0.f;
	bool bDragging = false;
	bool bRotating = false;
	/** 손에 든 부품의 뒷면을 보는 중 */
	bool bFlipped = false;
	FVector2D LastCursor = FVector2D::ZeroVector;

	/** 스테이지마다 다른 기본 시점 */
	FVector DefaultFocus = FVector::ZeroVector;
	float FarDistance = 305.f;
	FVector Focus;
	FVector FocusTarget;
	float Distance = 0.f;
	float DistanceTarget = 0.f;
	float ViewYaw = 0.f;
	float ViewYawTarget = 0.f;

	bool bAutoPlay = false;
	float AutoTimer = 0.f;
	float AutoTime = 0.f;
	FVector2D AutoCursor = FVector2D::ZeroVector;
	int32 AutoDragSteps = 0;
	int32 AutoPulled = 0;
	int32 AutoDragHeld = 0;
	int32 AutoDragMax = 0;
	int32 AutoDragLosses = 0;
	int32 AutoCancels = 0;
	int32 AutoCancelFails = 0;
};
