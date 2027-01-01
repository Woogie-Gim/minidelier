#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MdlViewRange.h"
#include "MdlWorkbenchPawn.generated.h"

class AMdlGameMode;
class UCameraComponent;
class UStaticMeshComponent;

/** 내려다보는 카메라와 마우스, 키보드 조작. 손에 든 부품과 튕긴 부품을 움직임 */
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
	bool IsFlipped() const { return bFlipped; }
	/** 뒷면을 봐야 하는 부품을 들었으면 F 표시를 둘 화면 위치 */
	bool GetFlipSpot(FVector2D& OutScreen) const;
#if !UE_BUILD_SHIPPING
	/** 실제 키 입력으로 시야 이동을 점검. 끝나면 true */
	bool TickViewTest();
	/** 점검에서 누를 화면 위치. What은 part, drawer, tray, empty */
	bool FindTestSpot(const FString& What, FName Id, FVector2D& OutScreen) const;
	/** 실제 마우스가 끼어들지 않게 점검이 정한 자리를 씀 */
	void SetTestCursor(const FVector2D& Screen) { TestCursor = Screen; }
	FString DescribeView() const;
#endif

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
	void TogglePause();
	void FlipHeld();
	/** Space. 기본 시점으로 */
	void ResetView();

	void Zoom(float Factor);
	/** 화면이 열려 있거나 완성 연출 중이면 시야를 움직이지 않음 */
	bool CanMoveView() const;
	void UpdatePan(float DeltaSeconds);
	/** 마우스 위치. 자동 진행 중에는 가상 커서 */
	bool GetCursor(FVector2D& Screen) const;
	bool GetCursorRay(FVector& Origin, FVector& Dir) const;
	bool GetRay(const FVector2D& Screen, FVector& Origin, FVector& Dir) const;
	void UpdateCamera(float DeltaSeconds);
	/** 화면 비율에 맞는 시야각 */
	void UpdateFieldOfView();
	/** 집이 완성되면 가까이 보여 주고 원래 시점으로 돌아옴 */
	void UpdateTour(float DeltaSeconds);
	/** 감상 중의 회전과 확대 */
	void UpdateViewer(float DeltaSeconds, const FVector2D& Cursor);
	void ToggleViewBare();
	void ToggleViewTurning();
	void EndTour();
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
	/** 손에 든 것을 종류마다 알맞은 서랍으로 */
	void BeginTray();
	bool IsDepositing() const { return DepositDrawer != INDEX_NONE; }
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
	/** 분류 트레이에서 나눠 넣는 중 */
	bool bRouting = false;
	/** 이번에 맞는 서랍에 넣은 수 */
	int32 DepositHits = 0;
	/** 끌어서 집을 종류. 정해지기 전이면 INDEX_NONE */
	int32 DragKind = INDEX_NONE;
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
	FMdlViewRange ViewRange;
	FVector Focus;
	FVector FocusTarget;
	float Distance = 0.f;
	float DistanceTarget = 0.f;
	float ViewYaw = 0.f;
	float ViewYawTarget = 0.f;
	float ViewPitch = -60.f;
	float ViewPitchTarget = -60.f;
	/** 화면이 따라가는 빠르기 */
	float ViewSpeed = 12.f;
	/** 음수면 완성 연출 중이 아님 */
	float TourTime = -1.f;
	bool bTourSeen = false;
	/** 연출이 끝나고 돌아갈 시점 */
	FVector TourBackFocus = FVector::ZeroVector;
	float TourBackDistance = 0.f;
	float TourBackYaw = 0.f;
	float ShowcaseTime = 0.f;

	bool bViewing = false;
	bool bViewDragging = false;
	/** 누른 채 움직인 거리. 짧으면 클릭으로 봄 */
	double ViewDragged = 0.0;
	FRotator ViewerAngle = FRotator::ZeroRotator;
	FRotator ViewerAngleTarget = FRotator::ZeroRotator;
	/** 집이 화면에 차는 거리에 곱함 */
	float ViewerZoom = 1.f;
	float ViewerZoomTarget = 1.f;
	/** 손에 든 부품의 높이 */
	double HoldLevel = 14.0;
#if !UE_BUILD_SHIPPING
	TOptional<FVector2D> TestCursor;
#endif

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
	int32 AutoTrays = 0;
	int32 AutoNudges = 0;
	int32 AutoFlips = 0;
	int32 ViewTestStep = 0;
	double ViewTestTime = 0.0;
	FVector ViewTestStart = FVector::ZeroVector;
	int32 ViewTestFails = 0;
	/** 화면 밖이거나 화면 글자에 가린 개수 글자 수. 옆으로 벗어난 것은 확대했을 때 빼고 셈 */
	int32 CountHiddenLabels(bool bSides) const;
};
