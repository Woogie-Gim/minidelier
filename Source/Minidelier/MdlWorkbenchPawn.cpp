#include "MdlWorkbenchPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "MdlDrawerCabinet.h"
#include "MdlGameMode.h"
#include "MdlHouse.h"
#include "MdlPartPile.h"
#include "MdlSettings.h"
#include "MdlShowcase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

namespace
{
	constexpr float BenchPitch = -60.f;
	constexpr float TourPitch = -34.f;
	constexpr float TourSeconds = 7.f;
	constexpr float TourTurn = 14.f;
	constexpr float ShowcasePitch = -7.f;
	constexpr float HandFlightTime = 0.16f;
	constexpr float ViewerYaw = -22.f;
	constexpr float ViewerPitch = -26.f;
	/** 더 낮추면 작업대 끝의 어둠이 보임 */
	constexpr float ViewerLow = -22.f;
	constexpr float ViewerHigh = -80.f;
	constexpr float ViewerTurn = 9.f;
	constexpr float ViewerNear = 0.35f;
	constexpr float ViewerFar = 1.5f;

	/** 집 전체가 화면에 차는 거리 */
	double GetFitDistance(const AMdlHouse& House, float Pitch)
	{
		const double Down = FMath::DegreesToRadians(-Pitch);
		const double HalfTall = House.GetRadius() * FMath::Sin(Down) + House.GetHeight() * 0.5 * FMath::Cos(Down);
		const double HalfAngle = FMath::Tan(FMath::DegreesToRadians(FMdlViewRange::BaseFieldOfView * 0.5));
		return FMath::Max(HalfTall / (HalfAngle * 9.0 / 16.0), House.GetRadius() / HalfAngle) * 1.12;
	}

	FVector GetHouseMiddle(const AMdlHouse& House)
	{
		return House.GetActorLocation() + FVector(0.0, 0.0, House.GetHeight() * 0.42);
	}
	constexpr float MaxYaw = 45.f;
	constexpr float HoldHeight = 14.f;
	constexpr float HoldAbove = 3.f;
	constexpr float HoldClear = 4.f;

#if !UE_BUILD_SHIPPING
	FAutoConsoleCommandWithWorldAndArgs AutoPlayCommand(
		TEXT("Mdl.Auto"),
		TEXT("자동 진행. Mdl.Auto 0 으로 끔"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			if (AMdlWorkbenchPawn* Pawn = Controller ? Cast<AMdlWorkbenchPawn>(Controller->GetPawn()) : nullptr)
			{
				Pawn->SetAutoPlay(Args.IsEmpty() || Args[0] != TEXT("0"));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs HandCommand(
		TEXT("Mdl.Hand"),
		TEXT("한 번에 드는 개수 시험. Mdl.Hand 1, 3, 6"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AMdlGameMode* Mode = World ? World->GetAuthGameMode<AMdlGameMode>() : nullptr;
			const int32 Count = Args.IsEmpty() ? 0 : FCString::Atoi(*Args[0]);
			if (Mode && (Count == 1 || Count == 3 || Count == 6))
			{
				Mode->GetSession().SetHandCapacity(Count);
			}
		}));
#endif
}

AMdlWorkbenchPawn::AMdlWorkbenchPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(FMdlViewRange::BaseFieldOfView);
	Camera->bUsePawnControlRotation = false;

	// 노출 고정
	FPostProcessSettings& Post = Camera->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = 0.f;
	Post.bOverride_ColorSaturation = true;
}

void AMdlWorkbenchPawn::BeginPlay()
{
	Super::BeginPlay();
	GameMode = GetWorld()->GetAuthGameMode<AMdlGameMode>();
	if (GameMode && GameMode->IsReady())
	{
		DefaultFocus = FVector(GameMode->GetStage().ViewFocus, 0.0);
		ViewRange.Setup(GameMode->GetStage(), GameMode->GetHouse()->GetRadius());
		HoldPoint = FVector(GameMode->GetStage().PileCenter, HoldHeight);
		const double Saturation = GameMode->GetLook().Saturation;
		Camera->PostProcessSettings.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.0);
		// 이미 완성한 집을 불러왔으면 연출하지 않음
		bTourSeen = GameMode->IsFinished();
	}
	Focus = FocusTarget = DefaultFocus;
	Distance = DistanceTarget = ViewRange.FarDistance;
	SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		PlayerController->SetShowMouseCursor(true);
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerController->SetInputMode(Mode);
	}
	// 화면 비율에 따른 시야각은 UpdateFieldOfView에서만 정함
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
	UpdateCamera(0.f);
}

void AMdlWorkbenchPawn::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AMdlWorkbenchPawn::PressPrimary);
	Input->BindKey(EKeys::LeftMouseButton, IE_DoubleClick, this, &AMdlWorkbenchPawn::PressPrimary);
	Input->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AMdlWorkbenchPawn::ReleasePrimary);
	Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AMdlWorkbenchPawn::PressSecondary);
	Input->BindKey(EKeys::MiddleMouseButton, IE_Pressed, this, &AMdlWorkbenchPawn::PressRotate);
	Input->BindKey(EKeys::MiddleMouseButton, IE_Released, this, &AMdlWorkbenchPawn::ReleaseRotate);
	Input->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AMdlWorkbenchPawn::ZoomIn);
	Input->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AMdlWorkbenchPawn::ZoomOut);
	Input->BindKey(EKeys::Tab, IE_Pressed, this, &AMdlWorkbenchPawn::ToggleShop);
	Input->BindKey(EKeys::F, IE_Pressed, this, &AMdlWorkbenchPawn::FlipHeld);
	Input->BindKey(EKeys::H, IE_Pressed, this, &AMdlWorkbenchPawn::ToggleViewBare);
	Input->BindKey(EKeys::R, IE_Pressed, this, &AMdlWorkbenchPawn::ToggleViewTurning);
	Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AMdlWorkbenchPawn::ResetView);
	Input->BindKey(EKeys::Escape, IE_Pressed, this, &AMdlWorkbenchPawn::TogglePause).bExecuteWhenPaused = true;
#if WITH_EDITOR
	// 에디터에서는 Esc가 플레이를 끝냄
	Input->BindKey(EKeys::P, IE_Pressed, this, &AMdlWorkbenchPawn::TogglePause).bExecuteWhenPaused = true;
#endif
}

bool AMdlWorkbenchPawn::GetRay(const FVector2D& Screen, FVector& Origin, FVector& Dir) const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	return PlayerController && PlayerController->DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Origin, Dir);
}

bool AMdlWorkbenchPawn::GetCursorRay(FVector& Origin, FVector& Dir) const
{
	FVector2D Screen;
	return GetCursor(Screen) && GetRay(Screen, Origin, Dir);
}

bool AMdlWorkbenchPawn::GetCursor(FVector2D& Screen) const
{
#if !UE_BUILD_SHIPPING
	if (TestCursor.IsSet() && !bAutoPlay)
	{
		Screen = TestCursor.GetValue();
		return true;
	}
#endif
	if (bAutoPlay)
	{
		Screen = AutoCursor;
		return true;
	}
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	return PlayerController && PlayerController->GetMousePosition(Screen.X, Screen.Y);
}

void AMdlWorkbenchPawn::PressPrimary()
{
	FVector Origin;
	FVector Dir;
	if (GameMode && GameMode->IsViewing())
	{
		bViewDragging = true;
		ViewDragged = 0.0;
		// 누르기 전의 움직임은 드래그로 세지 않음
		GetCursor(LastCursor);
		return;
	}
	if (!GameMode || !GameMode->IsReady())
	{
		return;
	}
	if (GameMode->GetScreen() == EMdlScreen::Showcase)
	{
		GameMode->LeaveShowcase();
		return;
	}
	if (GameMode->IsScreenOpen() || !GetCursorRay(Origin, Dir))
	{
		return;
	}
	if (TourTime >= 0.f)
	{
		EndTour();
		return;
	}
	if (GameMode->IsFinished())
	{
		GameMode->OpenShowcase();
		return;
	}

	if (IsDepositing())
	{
		// 넣기가 끝나면 이어서 집을 수 있게 누름만 기억
		bDragging = true;
		return;
	}

	const FMdlSortSession& Session = GameMode->GetSession();
	const AMdlPartPile* Pile = GameMode->GetPile();
	DragKind = INDEX_NONE;
	if (!Held.IsEmpty() && GameMode->TraceTray(Origin, Dir))
	{
		if (Session.CanUseTray())
		{
			BeginTray();
		}
		else
		{
			// 손으로 구별해야 하는 부품은 트레이가 받지 않음
			++AutoNudges;
			GameMode->NotifyTrayRefused(Session.GetHeldKind());
		}
		return;
	}

	const int32 Drawer = GameMode->GetCabinet()->Trace(Origin, Dir);
	const int32 Item = Pile->Trace(Origin, Dir, Session.GetHeldKind());
	switch (Session.GetClickAction(Drawer, Item != INDEX_NONE ? Pile->GetKind(Item) : INDEX_NONE))
	{
	case EMdlClickAction::Deposit:
		BeginDeposit(Drawer);
		break;
	case EMdlClickAction::Pick:
		bDragging = true;
		PickItem(Item);
		break;
	case EMdlClickAction::Cancel:
		// 누른 채 움직여도 바로 다시 집지 않게 드래그는 시작하지 않음
		CancelHeld();
		break;
	case EMdlClickAction::Lookalike:
		// 겉모습만 같은 부품. 뒤집어 보라는 뜻으로 알려 주기만 함
		++AutoNudges;
		GameMode->NotifyTwin();
		break;
	case EMdlClickAction::CannotMix:
		++AutoNudges;
		GameMode->NotifyTrayRefused(Pile->GetKind(Item));
		break;
	default:
		bDragging = true;
		break;
	}
}

void AMdlWorkbenchPawn::CancelHeld()
{
	bDragging = false;
	for (const FHeld& Part : Held)
	{
		GameMode->GetPile()->Restore(Part.Item, FTransform(Part.Rotation, Part.Location, Part.Scale));
		ReleaseMesh(Part.Component);
	}
	Held.Reset();
	GameMode->GetSession().DropAll();
	GameMode->PlaySfx(TEXT("drop"));
}

void AMdlWorkbenchPawn::ReleasePrimary()
{
	bDragging = false;
	if (bViewDragging)
	{
		bViewDragging = false;
		if (ViewDragged < 6.0 && GameMode->IsViewBare())
		{
			GameMode->SetViewBare(false);
		}
	}
}

void AMdlWorkbenchPawn::PressSecondary()
{
	if (!GameMode || !GameMode->IsReady() || GameMode->IsScreenOpen())
	{
		return;
	}

	DepositDrawer = INDEX_NONE;
	bRouting = false;
	bDragging = false;
	if (Held.IsEmpty())
	{
		return;
	}

	for (const FHeld& Part : Held)
	{
		// 겹쳐 떨어지지 않게 손 위치를 기준으로 벌림
		const FVector2D Center(HoldPoint);
		const FVector2D Landing = Center + (FVector2D(Part.Location) - Center) * 2.2;
		GameMode->GetPile()->Return(Part.Item, FTransform(Part.Rotation, Part.Location, Part.Scale), Landing);
		ReleaseMesh(Part.Component);
	}
	Held.Reset();
	GameMode->GetSession().DropAll();
	GameMode->PlaySfx(TEXT("drop"));
}

void AMdlWorkbenchPawn::PressRotate()
{
	bRotating = true;
}

void AMdlWorkbenchPawn::ReleaseRotate()
{
	bRotating = false;
}

void AMdlWorkbenchPawn::ZoomIn()
{
	Zoom(0.86f);
}

void AMdlWorkbenchPawn::ZoomOut()
{
	Zoom(1.f / 0.86f);
}

void AMdlWorkbenchPawn::ToggleShop()
{
	if (GameMode)
	{
		bDragging = false;
		bRotating = false;
		GameMode->SetShopOpen(!GameMode->IsShopOpen());
	}
}

void AMdlWorkbenchPawn::TogglePause()
{
	if (GameMode)
	{
		bDragging = false;
		bRotating = false;
		GameMode->TogglePause();
	}
}

void AMdlWorkbenchPawn::FlipHeld()
{
	if (GameMode && !GameMode->IsScreenOpen() && !Held.IsEmpty())
	{
		bFlipped = !bFlipped;
		GameMode->NotifyAction();
		GameMode->PlaySfx(TEXT("flip"));
		GameMode->NotifyFlipped(GameMode->GetSession().GetHeldKind());
	}
}

bool AMdlWorkbenchPawn::GetFlipSpot(FVector2D& OutScreen) const
{
	if (!GameMode || !GameMode->IsReady() || GameMode->IsScreenOpen() || Held.IsEmpty() || GameMode->GetKind(GameMode->GetPile()->GetKind(Held[0].Item)).BackMark.IsNone())
	{
		return false;
	}
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	return PlayerController && PlayerController->ProjectWorldLocationToScreen(Held[0].Location, OutScreen);
}

void AMdlWorkbenchPawn::ToggleViewBare()
{
	if (GameMode && GameMode->IsViewing())
	{
		GameMode->SetViewBare(!GameMode->IsViewBare());
	}
}

void AMdlWorkbenchPawn::ToggleViewTurning()
{
	if (GameMode && GameMode->IsViewing())
	{
		GameMode->ToggleViewTurning();
	}
}

void AMdlWorkbenchPawn::UpdateViewer(float DeltaSeconds, const FVector2D& Cursor)
{
	const bool bNow = GameMode && GameMode->IsViewing();
	if (bNow && !bViewing)
	{
		ViewerAngle = ViewerAngleTarget = FRotator(ViewerPitch, ViewerYaw, 0.f);
		ViewerZoom = ViewerZoomTarget = 1.f;
		bViewDragging = false;
	}
	bViewing = bNow;
	if (!bViewing)
	{
		return;
	}
	if (bViewDragging)
	{
		const FVector2D Moved = Cursor - LastCursor;
		ViewDragged += Moved.Size();
		ViewerAngleTarget.Yaw += Moved.X * 0.3;
		ViewerAngleTarget.Pitch = FMath::Clamp(ViewerAngleTarget.Pitch - Moved.Y * 0.2, static_cast<double>(ViewerHigh), static_cast<double>(ViewerLow));
	}
	else if (GameMode->IsViewTurning())
	{
		ViewerAngleTarget.Yaw += ViewerTurn * DeltaSeconds;
	}
	// 각도를 접지 않고 그대로 따라가야 여러 바퀴를 돌려도 거꾸로 돌지 않음
	const double Alpha = 1.0 - FMath::Exp(-10.0 * DeltaSeconds);
	ViewerAngle.Yaw = FMath::Lerp(ViewerAngle.Yaw, ViewerAngleTarget.Yaw, Alpha);
	ViewerAngle.Pitch = FMath::Lerp(ViewerAngle.Pitch, ViewerAngleTarget.Pitch, Alpha);
	ViewerZoom = FMath::Lerp(ViewerZoom, ViewerZoomTarget, static_cast<float>(Alpha));
}

void AMdlWorkbenchPawn::Zoom(float Factor)
{
	if (bViewing)
	{
		ViewerZoomTarget = FMath::Clamp(ViewerZoomTarget * Factor, ViewerNear, ViewerFar);
		return;
	}
	if (!CanMoveView())
	{
		return;
	}
	ViewSpeed = 12.f;
	const float Old = DistanceTarget;
	const float Far = ViewRange.FarDistance;
	DistanceTarget = FMath::Clamp(Old * Factor, FMdlViewRange::NearDistance, Far);
	if (DistanceTarget < Old)
	{
		// 커서가 가리키는 곳으로 다가감
		FVector Origin;
		FVector Dir;
		if (GetCursorRay(Origin, Dir) && Dir.Z < -0.05)
		{
			const FVector Ground = Origin - Dir * (Origin.Z / Dir.Z);
			FocusTarget = FMath::Lerp(Ground, FocusTarget, static_cast<double>(DistanceTarget / Old));
		}
	}
	else if (DistanceTarget > Old)
	{
		// 멀어지면 기본 위치로 복귀
		FocusTarget = FMath::Lerp(DefaultFocus, FocusTarget, static_cast<double>((Far - DistanceTarget) / (Far - Old)));
	}
	FocusTarget = FVector(ViewRange.Clamp(FVector2D(FocusTarget), DistanceTarget), 0.0);
}

bool AMdlWorkbenchPawn::CanMoveView() const
{
	return TourTime < 0.f && GameMode && GameMode->IsReady() && !GameMode->IsScreenOpen();
}

void AMdlWorkbenchPawn::UpdatePan(float DeltaSeconds)
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController || !CanMoveView())
	{
		return;
	}
	const auto IsDown = [PlayerController](const FKey& Key) { return PlayerController->IsInputKeyDown(Key) ? 1.0 : 0.0; };
	const FVector2D Input(IsDown(EKeys::W) - IsDown(EKeys::S), IsDown(EKeys::D) - IsDown(EKeys::A));
	if (Input.IsZero())
	{
		return;
	}
	ViewSpeed = 12.f;
	const FVector2D Step = FMdlViewRange::GetStep(Input, ViewYaw, DistanceTarget, FMath::Min(DeltaSeconds, 0.1f) * FMdlSettings::GetCameraSpeed());
	FocusTarget = FVector(ViewRange.Clamp(FVector2D(FocusTarget) + Step, DistanceTarget), 0.0);
	GameMode->NotifyAction();
}

void AMdlWorkbenchPawn::ResetView()
{
	if (CanMoveView())
	{
		ViewSpeed = 8.f;
		FocusTarget = DefaultFocus;
		DistanceTarget = ViewRange.FarDistance;
		ViewYawTarget = 0.f;
		GameMode->NotifyAction();
	}
}

void AMdlWorkbenchPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FVector2D Cursor = LastCursor;
	const bool bHasCursor = GetCursor(Cursor);
	if (bRotating && bHasCursor && CanMoveView())
	{
		ViewSpeed = 12.f;
		ViewYawTarget = FMath::Clamp(ViewYawTarget + static_cast<float>(Cursor.X - LastCursor.X) * 0.2f, -MaxYaw, MaxYaw);
	}
	UpdatePan(DeltaSeconds);
	UpdateTour(DeltaSeconds);
	UpdateViewer(DeltaSeconds, Cursor);
	UpdateCamera(DeltaSeconds);

	if (GameMode && GameMode->IsReady())
	{
		if (bHasCursor)
		{
			FVector Origin;
			FVector Dir;
			if (GetRay(Cursor, Origin, Dir) && Dir.Z < -0.05)
			{
				// 높은 더미에 묻히지 않게 커서 둘레의 부품보다 위에 둠
				const double Top = Held.IsEmpty() ? 0.0 : GameMode->GetPile()->GetTopAlong(Origin, Dir, HoldClear);
				const double Height = FMath::Max<double>(HoldHeight, Top + HoldAbove);
				HoldLevel = FMath::Lerp(HoldLevel, Height, 1.0 - FMath::Exp(-14.0 * DeltaSeconds));
				HoldPoint = Origin + Dir * ((HoldLevel - Origin.Z) / Dir.Z);
			}
			UpdateDragPick();
			UpdateHover();
		}
		// 넣는 중이나 누르고 있는 동안도 조작으로 봄
		if (bAutoPlay || bDragging || IsDepositing() || (bHasCursor && !Cursor.Equals(LastCursor, 0.5)))
		{
			GameMode->NotifyAction();
		}
		bFlipped = bFlipped && !Held.IsEmpty();
		UpdateAutoPlay(DeltaSeconds);
		UpdateDeposit(DeltaSeconds);
		UpdateHeld(FMath::Min(DeltaSeconds, 0.1f));
		UpdateBounces(DeltaSeconds);

		StreakTimer += DeltaSeconds;
		if (StreakTimer > GameMode->GetTuning().StreakHoldSeconds)
		{
			GameMode->GetSession().ResetStreak();
		}
	}
	LastCursor = Cursor;
}

void AMdlWorkbenchPawn::UpdateTour(float DeltaSeconds)
{
	if (!GameMode || !GameMode->IsReady())
	{
		return;
	}
	if (GameMode->IsFinished() && !bTourSeen)
	{
		bTourSeen = true;
		TourTime = 0.f;
		TourBackFocus = FocusTarget;
		TourBackDistance = DistanceTarget;
		TourBackYaw = ViewYawTarget;
		ViewSpeed = 2.2f;
	}
	if (TourTime < 0.f)
	{
		return;
	}

	TourTime += DeltaSeconds;
	if (TourTime >= TourSeconds)
	{
		EndTour();
		return;
	}
	const AMdlHouse& House = *GameMode->GetHouse();
	FocusTarget = GetHouseMiddle(House);
	DistanceTarget = static_cast<float>(GetFitDistance(House, TourPitch));
	ViewPitchTarget = TourPitch;
	ViewYawTarget = FMath::Lerp(-TourTurn, TourTurn, TourTime / TourSeconds);
}

void AMdlWorkbenchPawn::EndTour()
{
	TourTime = -1.f;
	FocusTarget = TourBackFocus;
	DistanceTarget = TourBackDistance;
	ViewYawTarget = TourBackYaw;
	ViewPitchTarget = BenchPitch;
	ViewSpeed = 4.f;
	GameMode->SetTourDone();
}

void AMdlWorkbenchPawn::UpdateFieldOfView()
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	int32 Wide = 0;
	int32 Tall = 0;
	if (PlayerController)
	{
		PlayerController->GetViewportSize(Wide, Tall);
	}
	if (Wide > 0 && Tall > 0)
	{
		Camera->SetFieldOfView(FMdlViewRange::GetFieldOfView(static_cast<double>(Wide) / Tall));
	}
}

void AMdlWorkbenchPawn::UpdateCamera(float DeltaSeconds)
{
	UpdateFieldOfView();
#if !UE_BUILD_SHIPPING
	// 메인 화면 배경을 찍을 자리. -MdlCam=x/y/z/위아래/좌우/시야각/초점 거리
	FString Spot;
	TArray<FString> Values;
	if (GameMode && GameMode->IsTitleShot() && FParse::Value(FCommandLine::Get(), TEXT("MdlCam="), Spot) && Spot.ParseIntoArray(Values, TEXT("/")) == 7)
	{
		const auto At = [&Values](int32 Index) { return FCString::Atof(*Values[Index]); };
		Camera->SetFieldOfView(At(5));
		FPostProcessSettings& Post = Camera->PostProcessSettings;
		Post.bOverride_DepthOfFieldFocalDistance = Post.bOverride_DepthOfFieldFstop = true;
		Post.DepthOfFieldFocalDistance = At(6);
		Post.DepthOfFieldFstop = 1.2f;
		Camera->SetWorldLocationAndRotation(FVector(At(0), At(1), At(2)), FRotator(At(3), At(4), 0.f));
		return;
	}
#endif
	if (bViewing)
	{
		const AMdlHouse& House = *GameMode->GetViewedHouse();
		Camera->SetWorldLocationAndRotation(GetHouseMiddle(House) - ViewerAngle.Vector() * GetFitDistance(House, ViewerPitch) * ViewerZoom, ViewerAngle);
		return;
	}
	if (GameMode && (GameMode->GetScreen() == EMdlScreen::Showcase || GameMode->GetScreen() == EMdlScreen::Ending))
	{
		// 진열장은 천천히 다가가며 봄
		ShowcaseTime += DeltaSeconds;
		const AMdlShowcase* Showcase = GameMode->GetShowcase();
		const float Near = FMath::InterpEaseOut(1.f, 0.f, FMath::Min(1.f, ShowcaseTime / 9.f), 2.f);
		const FRotator Rotation(ShowcasePitch, -6.f * Near, 0.f);
		Camera->SetWorldLocationAndRotation(Showcase->GetViewFocus() - Rotation.Vector() * Showcase->GetViewDistance() * (1.f + 0.12f * Near), Rotation);
		return;
	}
	const float Alpha = DeltaSeconds > 0.f ? 1.f - FMath::Exp(-ViewSpeed * DeltaSeconds) : 1.f;
	Focus = FMath::Lerp(Focus, FocusTarget, static_cast<double>(Alpha));
	Distance = FMath::Lerp(Distance, DistanceTarget, Alpha);
	ViewYaw = FMath::Lerp(ViewYaw, ViewYawTarget, Alpha);
	ViewPitch = FMath::Lerp(ViewPitch, ViewPitchTarget, Alpha);
	const FRotator Rotation(ViewPitch, ViewYaw, 0.f);
	Camera->SetWorldLocationAndRotation(Focus - Rotation.Vector() * Distance, Rotation);
}

void AMdlWorkbenchPawn::UpdateHover()
{
	int32 Item = INDEX_NONE;
	int32 Drawer = INDEX_NONE;
	bool bTray = false;
	const FMdlSortSession& Session = GameMode->GetSession();
	FVector Origin;
	FVector Dir;
	if (GetCursorRay(Origin, Dir))
	{
		bTray = Session.CanUseTray() && GameMode->TraceTray(Origin, Dir);
		Drawer = Held.IsEmpty() ? INDEX_NONE : GameMode->GetCabinet()->Trace(Origin, Dir);
		if (Drawer == INDEX_NONE)
		{
			Item = GameMode->GetPile()->Trace(Origin, Dir, Session.GetHeldKind());
			// 겉모습이 같은 부품은 함께 빛나야 답이 드러나지 않음
			const int32 Kind = Item != INDEX_NONE ? GameMode->GetPile()->GetKind(Item) : INDEX_NONE;
			const bool bRoom = Session.GetHeldCount() < Session.GetHandCapacity();
			if (Item != INDEX_NONE && !Session.CanPick(Kind) && !(bRoom && Session.IsLookalike(Session.GetHeldKind(), Kind)))
			{
				Item = INDEX_NONE;
			}
		}
	}
	GameMode->GetPile()->SetHovered(Item);
	// 뒷면을 봐야 아는 부품은 돋보기가 답을 알려 주지 않음
	const int32 HeldKind = Session.GetHeldKind();
	const bool bBackOnly = HeldKind != INDEX_NONE && !GameMode->GetKind(HeldKind).BackMark.IsNone();
	GameMode->GetPile()->SetMagnifier(bBackOnly ? INDEX_NONE : HeldKind, FVector2D(HoldPoint), GameMode->GetMagnifierRadius());
	GameMode->SetTrayHovered(bTray);
	GameMode->GetCabinet()->SetHovered(Drawer);
}

void AMdlWorkbenchPawn::UpdateDragPick()
{
	FVector2D Cursor;
	if (!bDragging || IsDepositing() || !GetCursor(Cursor))
	{
		return;
	}

	// 빠르게 움직여도 지나친 부품을 놓치지 않게 경로를 나눠 검사
	const int32 Samples = FMath::Clamp(FMath::CeilToInt32(FVector2D::Distance(LastCursor, Cursor) / 14.0), 1, 12);
	for (int32 Index = 1; Index <= Samples; ++Index)
	{
		const FMdlSortSession& Session = GameMode->GetSession();
		if (Session.GetHeldCount() >= Session.GetHandCapacity())
		{
			return;
		}
		FVector Origin;
		FVector Dir;
		if (GetRay(FMath::Lerp(LastCursor, Cursor, static_cast<double>(Index) / Samples), Origin, Dir))
		{
			// 섞어 들 수 있어도 끌 때는 같은 종류만
			const int32 Item = GameMode->GetPile()->Trace(Origin, Dir, DragKind);
			if (Item != INDEX_NONE && (DragKind == INDEX_NONE || GameMode->GetPile()->GetKind(Item) == DragKind))
			{
				PickItem(Item);
			}
		}
	}
}

bool AMdlWorkbenchPawn::PickItem(int32 Item)
{
	AMdlPartPile* Pile = GameMode->GetPile();
	const int32 Kind = Pile->GetKind(Item);
	if (!GameMode->GetSession().TryPick(Kind))
	{
		return false;
	}

	DragKind = Kind;
	const FVector Center = HoldItem(Item);
	// 뒷면을 봐야 아는 부품은 자석도 구별하지 못함
	const float Radius = GameMode->GetKind(Kind).BackMark.IsNone() ? GameMode->GetMagnetRadius() : 0.f;
	if (Radius > 0.f)
	{
		for (const int32 Near : Pile->FindNear(Kind, FVector2D(Center), Radius))
		{
			if (!GameMode->GetSession().TryPick(Kind))
			{
				break;
			}
			HoldItem(Near);
			++AutoPulled;
		}
	}
	GameMode->NotifyPicked(Kind);
	// 많이 들어도 소리가 지나치게 높아지지 않게 제한
	GameMode->PlaySfx(TEXT("pick"), 0.94f + 0.06f * FMath::Min(Held.Num(), 8));
	return true;
}

FVector AMdlWorkbenchPawn::HoldItem(int32 Item)
{
	AMdlPartPile* Pile = GameMode->GetPile();
	const FTransform From = Pile->Take(Item);
	FHeld& Part = Held.AddDefaulted_GetRef();
	Part.Component = AcquireMesh(Pile->GetKind(Item), false);
	Part.Item = Item;
	Part.Location = From.GetLocation();
	Part.Rotation = From.GetRotation();
	Part.Scale = From.GetScale3D();
	Part.Velocity = FVector(0.0, 0.0, 120.0);
	Meshes[Part.Component]->SetWorldTransform(From);
	return From.GetLocation();
}

void AMdlWorkbenchPawn::BeginDeposit(int32 Drawer)
{
	DepositDrawer = Drawer;
	DepositHits = 0;
	UpdateDeposit(0.f);
}

void AMdlWorkbenchPawn::BeginTray()
{
	++AutoTrays;
	bRouting = true;
	GameMode->PlaySfx(TEXT("tray"));
	BeginDeposit(GameMode->GetPile()->GetKind(Held.Last().Item));
}

void AMdlWorkbenchPawn::DepositOne()
{
	FMdlSortSession& Session = GameMode->GetSession();
	const AMdlPartPile* Pile = GameMode->GetPile();
	const auto Stop = [this]()
	{
		DepositDrawer = INDEX_NONE;
		bRouting = false;
	};
	if (bRouting && !Held.IsEmpty())
	{
		DepositDrawer = Pile->GetKind(Held.Last().Item);
	}
	const int32 Kind = Session.ChooseDeposit(DepositDrawer);
	const int32 HeldIndex = Held.FindLastByPredicate([Pile, Kind](const FHeld& Part) { return Pile->GetKind(Part.Item) == Kind; });
	// 섞어 든 손에서 맞는 것만 다 넣었으면 나머지는 손에 남김
	if (HeldIndex == INDEX_NONE || (Kind != DepositDrawer && DepositHits > 0))
	{
		Stop();
		return;
	}

	const EMdlDepositResult Result = Session.TryDeposit(DepositDrawer);
	const FHeld Part = Held[HeldIndex];
	Held.RemoveAt(HeldIndex);
	if (Result == EMdlDepositResult::Wrong)
	{
		GameMode->GetCabinet()->Reject(DepositDrawer);
		GameMode->PlaySfx(TEXT("wrong"), FMath::FRandRange(0.95f, 1.05f));
		GameMode->NotifyWrong(Kind, DepositDrawer);
		Bounce(Part, DepositDrawer);
	}
	else
	{
		++DepositHits;
		const FMdlTuning& Tuning = GameMode->GetTuning();
		const int32 Steps = FMath::Clamp(Session.GetStreak() - 1, 0, Tuning.PitchMaxSteps);
		GameMode->PlaySfx(FName(TEXT("place_") + GameMode->GetKind(Kind).Sound.ToString()), FMath::Pow(2.f, Steps * Tuning.PitchStepSemitones / 12.f));
		GameMode->StorePart(Kind, FTransform(Part.Rotation, Part.Location, Part.Scale), Result, HandFlightTime);
		StreakTimer = 0.f;
	}
	ReleaseMesh(Part.Component);

	if (Held.IsEmpty())
	{
		Stop();
	}
}

void AMdlWorkbenchPawn::UpdateDeposit(float DeltaSeconds)
{
	DepositCooldown = FMath::Max(0.f, DepositCooldown - DeltaSeconds);
	if (IsDepositing() && DepositCooldown <= 0.f)
	{
		DepositOne();
		DepositCooldown = GameMode->GetDepositInterval();
	}
}

void AMdlWorkbenchPawn::UpdateHeld(float DeltaSeconds)
{
	const FMdlTuning& Tuning = GameMode->GetTuning();
	const int32 Substeps = FMath::Max(1, FMath::CeilToInt32(DeltaSeconds * 120.f));
	const double Step = DeltaSeconds / Substeps;
	const FQuat Flip = bFlipped ? FQuat(FVector::ForwardVector, UE_DOUBLE_PI) : FQuat::Identity;
	for (int32 Index = 0; Index < Held.Num(); ++Index)
	{
		FHeld& Part = Held[Index];
		const FMdlPartDef& Kind = GameMode->GetKind(GameMode->GetPile()->GetKind(Part.Item));
		const double Angle = Index * 2.399963;
		const double Radius = 1.7 * FMath::Sqrt(static_cast<double>(Index));
		const FVector Target = HoldPoint + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Index * 0.7);
		for (int32 Substep = 0; Substep < Substeps; ++Substep)
		{
			Part.Velocity += ((Target - Part.Location) * Tuning.HoldStiffness - Part.Velocity * Tuning.HoldDamping) * Step;
			Part.Location += Part.Velocity * Step;
		}

		// 움직이는 반대쪽으로 기울어짐
		const FVector Flat(Part.Velocity.X, Part.Velocity.Y, 0.0);
		const double Lean = FMath::Min(Flat.Size() * 0.0022, 0.55);
		const FQuat Sway(FVector::CrossProduct(FVector::UpVector, Flat.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector)), Lean);
		const FQuat TargetRotation = Sway * FQuat(FVector::UpVector, 0.35 + Index * 0.25) * Flip * Kind.Rest;
		Part.Rotation = FQuat::Slerp(Part.Rotation, TargetRotation, 1.0 - FMath::Exp(-16.0 * DeltaSeconds)).GetNormalized();
		Meshes[Part.Component]->SetWorldLocationAndRotation(Part.Location, Part.Rotation);
	}
}

void AMdlWorkbenchPawn::Bounce(const FHeld& Part, int32 Drawer)
{
	const FMdlTuning& Tuning = GameMode->GetTuning();
	const FVector Start = GameMode->GetCabinet()->GetMouth(Drawer) + FVector(FMath::FRandRange(-2.f, 2.f), FMath::FRandRange(-3.f, 3.f), FMath::FRandRange(0.f, 3.f));

	const FVector2D PileCenter = GameMode->GetPile()->GetCenter();
	FBounce& Item = Bounces.AddDefaulted_GetRef();
	Item.Item = Part.Item;
	Item.Component = AcquireMesh(GameMode->GetPile()->GetKind(Part.Item), true);
	UStaticMeshComponent* Mesh = Meshes[Item.Component];
	Mesh->SetWorldTransform(FTransform(Part.Rotation, Start, Part.Scale), false, nullptr, ETeleportType::TeleportPhysics);
	Mesh->SetSimulatePhysics(true);
	Mesh->SetPhysicsLinearVelocity(FVector(
		-FMath::Max<double>(Tuning.BounceSpeedBack, (Start.X - PileCenter.X) * 1.9) * FMath::FRandRange(0.8f, 1.2f),
		(PileCenter.Y - Start.Y) * 0.9 + FMath::FRandRange(-20.f, 20.f),
		Tuning.BounceSpeedUp * FMath::FRandRange(0.9f, 1.1f)));
	Mesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 500.0);
}

void AMdlWorkbenchPawn::UpdateBounces(float DeltaSeconds)
{
	AMdlPartPile* Pile = GameMode->GetPile();
	for (int32 Index = Bounces.Num() - 1; Index >= 0; --Index)
	{
		FBounce& Item = Bounces[Index];
		Item.Time += DeltaSeconds;
		const UStaticMeshComponent* Mesh = Meshes[Item.Component];
		const FVector Location = Mesh->GetComponentLocation();
		const double VelocityZ = Mesh->GetPhysicsLinearVelocity().Z;
		const bool bFalling = Item.Time > 0.15f && VelocityZ <= 0.0;
		const bool bTouching = Location.X < 21.0 && Pile->IsAboutToLand(Item.Item, Location);
		if ((bFalling && bTouching) || Item.Time > 1.5f)
		{
			Pile->Return(Item.Item, Mesh->GetComponentTransform(), FVector2D(Location), FMath::Min(0.f, static_cast<float>(VelocityZ)));
			GameMode->PlaySfx(TEXT("drop"), FMath::FRandRange(1.1f, 1.3f), 0.6f);
			ReleaseMesh(Item.Component);
			Bounces.RemoveAtSwap(Index);
		}
	}
}

void AMdlWorkbenchPawn::UpdateAutoPlay(float DeltaSeconds)
{
	const FMdlSortSession& Session = GameMode->GetSession();
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!bAutoPlay || !PlayerController)
	{
		return;
	}

	// 시험 전용. -MdlSway를 붙이면 화면을 돌리며 회전한 상태의 판정도 확인
	AutoTime += DeltaSeconds;
	static const bool bSway = FParse::Param(FCommandLine::Get(), TEXT("MdlSway"));
	if (bSway && TourTime < 0.f)
	{
		ViewYawTarget = Session.IsStageComplete() ? 0.f : 35.f * FMath::Sin(AutoTime * 0.35f);
	}

	// 연속 집기 중에 손에서 빠지면 취소로 잘못 처리된 것
	if (bDragging)
	{
		AutoDragLosses += Held.Num() < AutoDragHeld;
		AutoDragHeld = Held.Num();
	}

	AutoTimer += DeltaSeconds;
	if (IsDepositing() || AutoTimer < 0.1f || Session.IsStageComplete())
	{
		return;
	}
	AutoTimer = 0.f;

	const auto Click = [this, PlayerController](const FVector& Target)
	{
		if (PlayerController->ProjectWorldLocationToScreen(Target, AutoCursor))
		{
			PressPrimary();
			ReleasePrimary();
		}
	};

	const auto GetTopmost = [this, &Session](int32 Kind)
	{
		return GameMode->GetPile()->FindTopmost(Kind != INDEX_NONE ? Kind : FMath::RandHelper(Session.GetNumKinds()));
	};

	// 손이 찬 뒤에도 몇 번 더 다른 부품 위로 지나감
	if (bDragging)
	{
		if (++AutoDragSteps > Session.GetHandCapacity() + 2)
		{
			AutoDragMax = FMath::Max(AutoDragMax, Held.Num());
			ReleasePrimary();
			return;
		}
		const int32 Next = GetTopmost(Session.CanPick(Session.GetHeldKind()) ? Session.GetHeldKind() : INDEX_NONE);
		if (Next != INDEX_NONE)
		{
			PlayerController->ProjectWorldLocationToScreen(GameMode->GetPile()->GetItemLocation(Next), AutoCursor);
		}
		return;
	}
	if (Held.IsEmpty() && Session.GetHandCapacity() > 1)
	{
		const int32 First = GetTopmost(INDEX_NONE);
		if (First != INDEX_NONE && PlayerController->ProjectWorldLocationToScreen(GameMode->GetPile()->GetItemLocation(First), AutoCursor))
		{
			AutoDragSteps = 0;
			PressPrimary();
			AutoDragHeld = Held.Num();
		}
		return;
	}

	// 뒷면 표식이 있으면 가끔 뒤집어 보고 겉모습이 같은 것도 눌러 봄
	if (Session.GetHeldKind() != INDEX_NONE && !GameMode->GetKind(Session.GetHeldKind()).BackMark.IsNone())
	{
		const int32 Mine = Session.GetHeldKind();
		if (!bFlipped && FMath::FRand() < 0.5f)
		{
			++AutoFlips;
			FlipHeld();
			AutoTimer = -1.5f;
			return;
		}
		const bool bTryTwin = FMath::FRand() < 0.4f;
		for (int32 Other = 0; Other < Session.GetNumKinds() && bTryTwin; ++Other)
		{
			const int32 Twin = Session.IsLookalike(Mine, Other) ? GameMode->GetPile()->FindTopmost(Other) : INDEX_NONE;
			if (Twin != INDEX_NONE)
			{
				Click(GameMode->GetPile()->GetItemLocation(Twin));
				return;
			}
		}
	}

	// 섞어 들었으면 트레이로 보냄
	if (Session.GetHeldKinds() > 1 || (Session.CanUseTray() && FMath::FRand() < 0.2f))
	{
		Click(GameMode->GetTrayLocation() + FVector(0.0, 0.0, 1.5));
		return;
	}

	// 빈 곳이나 부품을 클릭해 취소
	const FVector EmptySpot(GameMode->GetPile()->GetCenter() - FVector2D(GameMode->GetPile()->GetHalf().X + 10.0, 0.0), 0.0);
	if (!Held.IsEmpty() && FMath::FRand() < 0.1f)
	{
		const int32 Full = Session.GetHeldCount() >= Session.GetHandCapacity() ? GetTopmost(INDEX_NONE) : INDEX_NONE;
		const int32 HeldBefore = Held.Num();
		FVector Spot = Full != INDEX_NONE && FMath::RandBool() ? GameMode->GetPile()->GetItemLocation(Full) : EmptySpot;
		// 떨어지는 중인 부품이 화면에서 서랍과 겹치면 넣기가 되므로 빈 곳을 누름
		const FVector Eye = Camera->GetComponentLocation();
		if (GameMode->GetCabinet()->Trace(Eye, (Spot - Eye).GetSafeNormal()) != INDEX_NONE)
		{
			Spot = EmptySpot;
		}
		Click(Spot);
		++(Held.IsEmpty() ? AutoCancels : AutoCancelFails);
		if (!Held.IsEmpty())
		{
			UE_LOG(LogTemp, Display, TEXT("LogMdl 취소 실패: 위치 %s, 손 %d -> %d개, 넣는 서랍 %d"), *Spot.ToCompactString(), HeldBefore, Held.Num(), DepositDrawer);
		}
		return;
	}

	// 화면에 보이는 부품을 실제 클릭과 같은 경로로 집음
	const int32 Before = Session.GetHeldCount();
	const bool bMix = Before > 0 && FMath::FRand() < 0.5f && Session.CanUseTray();
	const int32 Kind = Before > 0 && !bMix ? Session.GetHeldKind() : FMath::RandHelper(Session.GetNumKinds());
	const int32 Item = Session.CanPick(Kind) ? GameMode->GetPile()->FindTopmost(Kind) : INDEX_NONE;
	if (Item != INDEX_NONE)
	{
		Click(GameMode->GetPile()->GetItemLocation(Item));
		if (Session.GetHeldCount() > Before)
		{
			return;
		}
	}
	if (Held.IsEmpty())
	{
		return;
	}
	if (FMath::FRand() < 0.05f)
	{
		PressSecondary();
		return;
	}

	// 열 번에 한 번은 일부러 틀림
	int32 Drawer = Session.GetHeldKind();
	const int32 Other = FMath::RandHelper(Session.GetNumKinds());
	if (FMath::FRand() < 0.1f && !Session.IsKindComplete(Other))
	{
		Drawer = Other;
	}
	Click(GameMode->GetCabinet()->GetMouth(Drawer) - FVector(0.0, 0.0, 6.0));
}

FString AMdlWorkbenchPawn::GetAutoReport() const
{
	return FString::Printf(TEXT("취소 %d회, 취소 실패 %d회, 연속 집기 최대 %d개, 연속 집기 중 취소 %d회, 자석으로 끌어온 부품 %d개, 트레이 %d회, 알림 %d회, 뒤집기 %d회"), AutoCancels, AutoCancelFails, AutoDragMax, AutoDragLosses, AutoPulled, AutoTrays, AutoNudges, AutoFlips);
}

int32 AMdlWorkbenchPawn::AcquireMesh(int32 Kind, bool bPhysics)
{
	const FMdlPartDef& Part = GameMode->GetKind(Kind);
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(Part.LoadMesh());
	Mesh->SetCollisionProfileName(bPhysics ? TEXT("PhysicsActor") : TEXT("NoCollision"));
	Mesh->SetUseCCD(bPhysics);
	Mesh->RegisterComponent();
	MdlVisual::SetupMaterial(*Mesh);

	const int32 Free = Meshes.IndexOfByKey(nullptr);
	if (Free != INDEX_NONE)
	{
		Meshes[Free] = Mesh;
		return Free;
	}
	return Meshes.Add(Mesh);
}

void AMdlWorkbenchPawn::ReleaseMesh(int32 Index)
{
	Meshes[Index]->DestroyComponent();
	Meshes[Index] = nullptr;
}

#if !UE_BUILD_SHIPPING
FString AMdlWorkbenchPawn::DescribeView() const
{
	// 손에 든 첫 부품의 가운데와 네 모서리가 더미에 가리지 않는지
	bool bSeen = !Held.IsEmpty() && GameMode && GameMode->IsReady();
	if (bSeen)
	{
		const FVector Eye = Camera->GetComponentLocation();
		const FVector Half = GameMode->GetKind(GameMode->GetPile()->GetKind(Held[0].Item)).Size * 0.5;
		for (int32 Corner = 0; Corner < 5; ++Corner)
		{
			const FVector Local = Corner == 4 ? FVector::ZeroVector : FVector(Corner & 1 ? Half.X : -Half.X, Corner & 2 ? Half.Y : -Half.Y, 0.0);
			const FVector Spot = Held[0].Location + Held[0].Rotation.RotateVector(Local);
			const FVector Dir = (Spot - Eye).GetSafeNormal();
			const int32 Front = GameMode->GetPile()->Trace(Eye, Dir);
			bSeen &= Front == INDEX_NONE || FVector::DotProduct(GameMode->GetPile()->GetItemLocation(Front) - Eye, Dir) > FVector::Dist(Eye, Spot);
		}
	}
	return FString::Printf(TEXT(" seen=%d yaw=%.1f pitch=%.1f zoom=%.2f"), bSeen, ViewerAngle.Yaw, ViewerAngle.Pitch, ViewerZoom);
}

bool AMdlWorkbenchPawn::FindTestSpot(const FString& What, FName Id, FVector2D& OutScreen) const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController || !GameMode || !GameMode->IsReady())
	{
		return false;
	}
	const AMdlPartPile* Pile = GameMode->GetPile();
	const AMdlDrawerCabinet* Cabinet = GameMode->GetCabinet();
	const FVector Eye = Camera->GetComponentLocation();
	const auto GetDir = [&Eye](const FVector& Spot) { return (Spot - Eye).GetSafeNormal(); };
	if (What == TEXT("tray"))
	{
		return PlayerController->ProjectWorldLocationToScreen(GameMode->GetTrayLocation() + FVector(0.0, 0.0, 1.5), OutScreen);
	}
	if (What == TEXT("empty"))
	{
		return PlayerController->ProjectWorldLocationToScreen(FVector(Pile->GetCenter() - FVector2D(Pile->GetHalf().X + 10.0, 0.0), 0.0), OutScreen);
	}
	const int32 Kind = GameMode->GetStage().PartIds.Find(Id);
	if (Kind == INDEX_NONE)
	{
		return false;
	}
	if (What == TEXT("drawer"))
	{
		const FVector Spot = Cabinet->GetMouth(Kind) - FVector(0.0, 0.0, 6.0);
		return Cabinet->Trace(Eye, GetDir(Spot)) == Kind && PlayerController->ProjectWorldLocationToScreen(Spot, OutScreen);
	}
	// 다른 부품이나 서랍에 가리지 않은 것을 고름
	const int32 HeldKind = GameMode->GetSession().GetHeldKind();
	for (const int32 Item : Pile->FindNear(Kind, Pile->GetCenter(), 1000.0))
	{
		for (int32 Corner = 0; Corner < 9; ++Corner)
		{
			const FVector Spot = Pile->GetItemLocation(Item) + FVector((Corner / 3 + 1) % 3 - 1, (Corner % 3 + 1) % 3 - 1, 0.0) * 1.2;
			if (!PlayerController->ProjectWorldLocationToScreen(Spot, OutScreen))
			{
				continue;
			}
			// 커서는 정수 좌표라 가장자리에서는 옆 부품이 눌릴 수 있음
			OutScreen = FVector2D(FMath::FloorToDouble(OutScreen.X), FMath::FloorToDouble(OutScreen.Y));
			FVector Origin;
			FVector Dir;
			if (GetRay(OutScreen, Origin, Dir) && Pile->Trace(Origin, Dir, HeldKind) == Item && Cabinet->Trace(Origin, Dir) == INDEX_NONE)
			{
				return true;
			}
		}
	}
	return false;
}

int32 AMdlWorkbenchPawn::CountHiddenLabels(bool bSides) const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	int32 Wide = 0;
	int32 Tall = 0;
	PlayerController->GetViewportSize(Wide, Tall);
	const double Scale = Tall / 1080.0;
	// 남은 부품 글자와 코인, 강화 버튼이 차지하는 자리
	const FBox2D Texts[] = {
		FBox2D(FVector2D::ZeroVector, FVector2D(360.0, 82.0) * Scale),
		FBox2D(FVector2D(Wide - 220.0 * Scale, 0.0), FVector2D(Wide, 146.0 * Scale)),
	};
	const AMdlDrawerCabinet& Cabinet = *GameMode->GetCabinet();
	int32 Hidden = 0;
	for (int32 Index = 0; Index < Cabinet.GetNumDrawers(); ++Index)
	{
		const FBox Box = Cabinet.GetLabelBox(Index);
		FBox2D Area(ForceInit);
		bool bShown = true;
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			FVector2D Point;
			bShown &= PlayerController->ProjectWorldLocationToScreen(FVector(Corner % 2 ? Box.Max.X : Box.Min.X, Corner / 2 ? Box.Max.Y : Box.Min.Y, Box.Max.Z), Point);
			Area += Point;
		}
		bShown &= Area.Min.Y >= 0.0 && (!bSides || (Area.Min.X >= 0.0 && Area.Max.X <= Wide && Area.Max.Y <= Tall && !Texts[0].Intersect(Area) && !Texts[1].Intersect(Area)));
		if (bShown && bSides)
		{
			// 더미에 가린 것. 글자 양 끝과 가운데를 봄
			const FVector Eye = Camera->GetComponentLocation();
			for (const double Side : { Box.Min.Y, Box.GetCenter().Y, Box.Max.Y })
			{
				const FVector Spot(Box.GetCenter().X, Side, Box.Max.Z);
				bShown &= GameMode->GetPile()->Trace(Eye, (Spot - Eye).GetSafeNormal()) == INDEX_NONE;
			}
		}
		Hidden += !bShown;
	}
	return Hidden;
}

bool AMdlWorkbenchPawn::TickViewTest()
{
	enum class ECheck { Move, Stay, Home };
	struct FStep
	{
		const TCHAR* Name;
		int32 Notches;
		FKey Key;
		float Seconds;
		ECheck Check;
		/** 1은 강화 화면, 2는 일시정지를 열고 확인 */
		int32 Screen = 0;
		float Yaw = 0.f;
	};
	static const FStep Steps[] = {
		{ TEXT("far_W"), 0, EKeys::W, 1.f, ECheck::Move }, { TEXT("far_A"), 0, EKeys::A, 1.f, ECheck::Move },
		{ TEXT("far_S"), 0, EKeys::S, 1.f, ECheck::Move }, { TEXT("far_D"), 0, EKeys::D, 1.f, ECheck::Move },
		{ TEXT("far_space"), 0, EKeys::SpaceBar, 1.2f, ECheck::Home },
		{ TEXT("near_W"), 20, EKeys::W, 2.6f, ECheck::Move }, { TEXT("near_A"), 0, EKeys::A, 4.f, ECheck::Move },
		{ TEXT("near_S"), 0, EKeys::S, 4.f, ECheck::Move }, { TEXT("near_D"), 0, EKeys::D, 5.f, ECheck::Move },
		{ TEXT("near_shop"), 0, EKeys::A, 1.f, ECheck::Stay, 1 }, { TEXT("near_pause"), 0, EKeys::A, 1.f, ECheck::Stay, 2 },
		{ TEXT("shop_space"), 0, EKeys::SpaceBar, 1.f, ECheck::Stay, 1 },
		{ TEXT("near_space"), 0, EKeys::SpaceBar, 1.2f, ECheck::Home },
		{ TEXT("turn_W"), 20, EKeys::W, 3.f, ECheck::Move, 0, 45.f }, { TEXT("turn_D"), 0, EKeys::D, 5.f, ECheck::Move, 0, 45.f },
		{ TEXT("turn_space"), 0, EKeys::SpaceBar, 1.2f, ECheck::Home },
	};
	if (ViewTestStep >= UE_ARRAY_COUNT(Steps))
	{
		return true;
	}
	const FStep& Step = Steps[ViewTestStep];
	const auto Send = [](const FKey& Key, bool bDown)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		bDown ? FSlateApplication::Get().ProcessKeyDownEvent(Event) : FSlateApplication::Get().ProcessKeyUpEvent(Event);
	};
	const double Now = FPlatformTime::Seconds();
	if (ViewTestTime == 0.0)
	{
		for (int32 Notch = 0; Notch < Step.Notches; ++Notch)
		{
			ZoomIn();
		}
		if (Step.Yaw != 0.f)
		{
			ViewYawTarget = Step.Yaw;
		}
		if (Step.Notches > 0)
		{
			// 커서 자리와 상관없이 같은 곳에서 시작
			FocusTarget = FVector(ViewRange.Clamp(FVector2D(DefaultFocus), DistanceTarget), 0.0);
		}
		// 앞 단계의 움직임이 멎은 상태에서 시작
		UpdateCamera(0.f);
		Step.Screen == 1 ? ToggleShop() : Step.Screen == 2 ? TogglePause() : void();
		ViewTestStart = Camera->GetComponentLocation();
		ViewTestTime = Now;
		Send(Step.Key, true);
		return false;
	}
	if (Now < ViewTestTime + Step.Seconds)
	{
		return false;
	}
	Send(Step.Key, false);

	// 화면 네 귀퉁이가 작업대 위에 있는지
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	int32 Wide = 0;
	int32 Tall = 0;
	PlayerController->GetViewportSize(Wide, Tall);
	const FVector2D TableHalf = GameMode->GetTableHalf();
	double Room = UE_BIG_NUMBER;
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		FVector Origin;
		FVector Dir;
		if (GetRay(FVector2D(Corner % 2 * Wide, Corner / 2 * Tall), Origin, Dir) && Dir.Z < 0.0)
		{
			const FVector Ground = Origin - Dir * (Origin.Z / Dir.Z);
			Room = FMath::Min3(Room, TableHalf.X - FMath::Abs(Ground.X), TableHalf.Y - FMath::Abs(Ground.Y));
		}
		else
		{
			Room = -1.0;
		}
	}
	const double Moved = FVector::Distance(ViewTestStart, Camera->GetComponentLocation());
	const bool bHome = Focus.Equals(DefaultFocus, 0.5) && FMath::Abs(Distance - ViewRange.FarDistance) < 1.f && FMath::Abs(ViewYaw) < 0.5f;
	const bool bInside = ViewRange.Work.ExpandBy(1.0).IsInside(FVector2D(Focus));
	// 기본 시점에서는 모두, 확대해 위로 올린 화면에서는 위아래로 잘리지 않는지
	const bool bUp = Step.Key == EKeys::W && Step.Yaw == 0.f;
	const int32 Hidden = Step.Check == ECheck::Home || bUp ? CountHiddenLabels(Step.Check == ECheck::Home) : 0;
	const bool bPass = Hidden == 0 && Room > 0.0 && bInside && (Step.Check == ECheck::Move ? Moved > 5.0 : Step.Check == ECheck::Stay ? Moved < 0.01 : bHome);
	ViewTestFails += !bPass;
	UE_LOG(LogTemp, Display, TEXT("LogMdl 시야 %s: %s, 이동 %.1fcm, 초점 (%.0f, %.0f), 거리 %.0f, 작업대 끝까지 %.0fcm, 가린 글자 %d"), Step.Name, bPass ? TEXT("통과") : TEXT("실패"), Moved, Focus.X, Focus.Y, Distance, Room, Hidden);
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("AutoRun") / FString::Printf(TEXT("view_s%d_%s.png"), GameMode->GetStage().Number, Step.Name), true, false);
	Step.Screen == 1 ? ToggleShop() : Step.Screen == 2 ? TogglePause() : void();
	ViewTestTime = 0.0;
	if (++ViewTestStep == UE_ARRAY_COUNT(Steps))
	{
		UE_LOG(LogTemp, Display, TEXT("LogMdl 시야 점검 끝: %d스테이지, 실패 %d건"), GameMode->GetStage().Number, ViewTestFails);
	}
	return false;
}
#endif
