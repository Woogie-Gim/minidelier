#include "MdlWorkbenchPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MdlDrawerCabinet.h"
#include "MdlGameMode.h"
#include "MdlPartPile.h"

namespace
{
	constexpr float ViewPitch = -60.f;
	constexpr float NearDistance = 130.f;
	constexpr float MaxYaw = 45.f;
	constexpr float HoldHeight = 14.f;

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
	Camera->SetFieldOfView(35.f);
	Camera->bUsePawnControlRotation = false;

	// 노출 고정
	FPostProcessSettings& Post = Camera->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = 0.f;

}

void AMdlWorkbenchPawn::BeginPlay()
{
	Super::BeginPlay();
	GameMode = GetWorld()->GetAuthGameMode<AMdlGameMode>();
	if (GameMode && GameMode->IsReady())
	{
		DefaultFocus = FVector(GameMode->GetStage().ViewFocus, 0.0);
		FarDistance = GameMode->GetStage().ViewDistance;
	}
	Focus = FocusTarget = DefaultFocus;
	Distance = DistanceTarget = FarDistance;
	SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		PlayerController->SetShowMouseCursor(true);
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerController->SetInputMode(Mode);
	}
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
	Input->BindKey(EKeys::Escape, IE_Pressed, this, &AMdlWorkbenchPawn::TogglePause);
#if WITH_EDITOR
	// 에디터에서는 Esc가 플레이를 끝냄
	Input->BindKey(EKeys::P, IE_Pressed, this, &AMdlWorkbenchPawn::TogglePause);
#endif
	Input->BindKey(EKeys::R, IE_Pressed, this, &AMdlWorkbenchPawn::ResetGame);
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
	if (!GameMode || !GameMode->IsReady() || GameMode->IsScreenOpen() || !GetCursorRay(Origin, Dir))
	{
		return;
	}
	if (GameMode->IsFinished())
	{
		GameMode->GoToStage(GameMode->GetStage().Number);
		return;
	}

	if (DepositDrawer != INDEX_NONE)
	{
		// 넣기가 끝나면 이어서 집을 수 있게 누름만 기억
		bDragging = true;
		return;
	}

	const FMdlSortSession& Session = GameMode->GetSession();
	const AMdlPartPile* Pile = GameMode->GetPile();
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
}

void AMdlWorkbenchPawn::PressSecondary()
{
	if (!GameMode || !GameMode->IsReady() || GameMode->IsScreenOpen())
	{
		return;
	}

	DepositDrawer = INDEX_NONE;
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
		GameMode->PlaySfx(TEXT("pick"), 0.8f, 0.6f);
	}
}

void AMdlWorkbenchPawn::ResetGame()
{
	// 진행 중에 잘못 눌러 저장이 지워지지 않게 마지막 완성 화면에서만
	if (GameMode && GameMode->IsFinished() && !GameMode->HasNextStage())
	{
		GameMode->ResetProgress();
	}
}

void AMdlWorkbenchPawn::Zoom(float Factor)
{
	const float Old = DistanceTarget;
	DistanceTarget = FMath::Clamp(Old * Factor, NearDistance, FarDistance);
	if (DistanceTarget < Old)
	{
		// 커서가 가리키는 곳으로 다가감
		FVector Origin;
		FVector Dir;
		if (GetCursorRay(Origin, Dir) && Dir.Z < -0.05)
		{
			FVector Ground = Origin - Dir * (Origin.Z / Dir.Z);
			Ground.X = FMath::Clamp(Ground.X, -45.0, 60.0);
			Ground.Y = FMath::Clamp(Ground.Y, DefaultFocus.Y - 75.0 * FarDistance / 305.0, DefaultFocus.Y + 75.0 * FarDistance / 305.0);
			FocusTarget = FMath::Lerp(Ground, FocusTarget, static_cast<double>(DistanceTarget / Old));
		}
	}
	else if (DistanceTarget > Old)
	{
		// 멀어지면 기본 위치로 복귀
		FocusTarget = FMath::Lerp(DefaultFocus, FocusTarget, static_cast<double>((FarDistance - DistanceTarget) / (FarDistance - Old)));
	}
}

void AMdlWorkbenchPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FVector2D Cursor = LastCursor;
	const bool bHasCursor = GetCursor(Cursor);
	if (bRotating && bHasCursor)
	{
		ViewYawTarget = FMath::Clamp(ViewYawTarget + static_cast<float>(Cursor.X - LastCursor.X) * 0.2f, -MaxYaw, MaxYaw);
	}
	UpdateCamera(DeltaSeconds);

	if (GameMode && GameMode->IsReady())
	{
		if (bHasCursor)
		{
			FVector Origin;
			FVector Dir;
			if (GetRay(Cursor, Origin, Dir) && Dir.Z < -0.05)
			{
				HoldPoint = Origin + Dir * ((HoldHeight - Origin.Z) / Dir.Z);
			}
			UpdateDragPick();
			UpdateHover();
		}
		// 넣는 중이나 누르고 있는 동안도 조작으로 봄
		if (bAutoPlay || bDragging || DepositDrawer != INDEX_NONE || (bHasCursor && !Cursor.Equals(LastCursor, 0.5)))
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

void AMdlWorkbenchPawn::UpdateCamera(float DeltaSeconds)
{
	const float Alpha = DeltaSeconds > 0.f ? 1.f - FMath::Exp(-12.f * DeltaSeconds) : 1.f;
	Focus = FMath::Lerp(Focus, FocusTarget, static_cast<double>(Alpha));
	Distance = FMath::Lerp(Distance, DistanceTarget, Alpha);
	ViewYaw = FMath::Lerp(ViewYaw, ViewYawTarget, Alpha);
	const FRotator Rotation(ViewPitch, ViewYaw, 0.f);
	Camera->SetWorldLocationAndRotation(Focus - Rotation.Vector() * Distance, Rotation);
}

void AMdlWorkbenchPawn::UpdateHover()
{
	int32 Item = INDEX_NONE;
	int32 Drawer = INDEX_NONE;
	FVector Origin;
	FVector Dir;
	if (GetCursorRay(Origin, Dir))
	{
		const FMdlSortSession& Session = GameMode->GetSession();
		Drawer = Held.IsEmpty() ? INDEX_NONE : GameMode->GetCabinet()->Trace(Origin, Dir);
		if (Drawer == INDEX_NONE)
		{
			Item = GameMode->GetPile()->Trace(Origin, Dir, Session.GetHeldKind());
			if (Item != INDEX_NONE && !Session.CanPick(GameMode->GetPile()->GetKind(Item)))
			{
				Item = INDEX_NONE;
			}
		}
	}
	GameMode->GetPile()->SetHovered(Item);
	GameMode->GetPile()->SetMagnifier(GameMode->GetSession().GetHeldKind(), FVector2D(HoldPoint), GameMode->GetMagnifierRadius());
	GameMode->GetCabinet()->SetHovered(Drawer);
}

void AMdlWorkbenchPawn::UpdateDragPick()
{
	FVector2D Cursor;
	if (!bDragging || DepositDrawer != INDEX_NONE || !GetCursor(Cursor))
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
			const int32 Item = GameMode->GetPile()->Trace(Origin, Dir, Session.GetHeldKind());
			if (Item != INDEX_NONE)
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

	const FVector Center = HoldItem(Item);
	const float Radius = GameMode->GetMagnetRadius();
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
	UpdateDeposit(0.f);
}

void AMdlWorkbenchPawn::DepositOne()
{
	FMdlSortSession& Session = GameMode->GetSession();
	const EMdlDepositResult Result = Held.IsEmpty() ? EMdlDepositResult::Ignored : Session.TryDeposit(DepositDrawer);
	if (Result == EMdlDepositResult::Ignored)
	{
		DepositDrawer = INDEX_NONE;
		return;
	}

	const FHeld Part = Held.Pop();
	if (Result == EMdlDepositResult::Wrong)
	{
		GameMode->GetCabinet()->Reject(DepositDrawer);
		GameMode->PlaySfx(TEXT("wrong"), FMath::FRandRange(0.95f, 1.05f));
		Bounce(Part, DepositDrawer);
	}
	else
	{
		const FMdlTuning& Tuning = GameMode->GetTuning();
		const int32 Steps = FMath::Clamp(Session.GetStreak() - 1, 0, Tuning.PitchMaxSteps);
		GameMode->PlaySfx(TEXT("place"), FMath::Pow(2.f, Steps * Tuning.PitchStepSemitones / 12.f));
		GameMode->GetCabinet()->Receive(DepositDrawer, FTransform(Part.Rotation, Part.Location, Part.Scale), Result != EMdlDepositResult::Correct);
		StreakTimer = 0.f;
	}
	ReleaseMesh(Part.Component);

	if (Held.IsEmpty())
	{
		DepositDrawer = INDEX_NONE;
	}
}

void AMdlWorkbenchPawn::UpdateDeposit(float DeltaSeconds)
{
	DepositCooldown = FMath::Max(0.f, DepositCooldown - DeltaSeconds);
	if (DepositDrawer != INDEX_NONE && DepositCooldown <= 0.f)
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

	FBounce& Item = Bounces.AddDefaulted_GetRef();
	Item.Item = Part.Item;
	Item.Component = AcquireMesh(GameMode->GetPile()->GetKind(Part.Item), true);
	UStaticMeshComponent* Mesh = Meshes[Item.Component];
	Mesh->SetWorldTransform(FTransform(Part.Rotation, Start, Part.Scale), false, nullptr, ETeleportType::TeleportPhysics);
	Mesh->SetSimulatePhysics(true);
	Mesh->SetPhysicsLinearVelocity(FVector(
		-Tuning.BounceSpeedBack * FMath::FRandRange(0.8f, 1.2f),
		(12.0 - Start.Y) * 0.9 + FMath::FRandRange(-20.f, 20.f),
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

	// 회전한 화면에서도 판정되는지 함께 확인
	AutoTime += DeltaSeconds;
	ViewYawTarget = Session.IsStageComplete() ? 0.f : 35.f * FMath::Sin(AutoTime * 0.35f);

	// 연속 집기 중에 손에서 빠지면 취소로 잘못 처리된 것
	if (bDragging)
	{
		AutoDragLosses += Held.Num() < AutoDragHeld;
		AutoDragHeld = Held.Num();
	}

	AutoTimer += DeltaSeconds;
	if (DepositDrawer != INDEX_NONE || AutoTimer < 0.1f || Session.IsStageComplete())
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

	// 빈 곳이나 부품을 클릭해 취소
	if (!Held.IsEmpty() && FMath::FRand() < 0.1f)
	{
		const int32 Full = Session.GetHeldCount() >= Session.GetHandCapacity() ? GetTopmost(INDEX_NONE) : INDEX_NONE;
		Click(Full != INDEX_NONE && FMath::RandBool() ? GameMode->GetPile()->GetItemLocation(Full) : FVector(-55.0, -30.0, 0.0));
		++(Held.IsEmpty() ? AutoCancels : AutoCancelFails);
		return;
	}

	// 화면에 보이는 부품을 실제 클릭과 같은 경로로 집음
	const int32 Before = Session.GetHeldCount();
	const int32 Kind = Before > 0 ? Session.GetHeldKind() : FMath::RandHelper(Session.GetNumKinds());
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
	return FString::Printf(TEXT("취소 %d회, 취소 실패 %d회, 연속 집기 최대 %d개, 연속 집기 중 취소 %d회, 자석으로 끌어온 부품 %d개"), AutoCancels, AutoCancelFails, AutoDragMax, AutoDragLosses, AutoPulled);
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
	Mesh->CreateDynamicMaterialInstance(0, MdlVisual::GetPartMaterial())->SetVectorParameterValue(TEXT("Color"), Part.GetColor());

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
