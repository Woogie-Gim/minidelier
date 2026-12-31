#include "MdlDrawerCabinet.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
	constexpr double FrontX = 24.0;
	/** 여러 줄일 때 뒤로 가는 간격과 높아지는 정도 */
	constexpr double RowGap = 30.0;
	constexpr double RowRise = 8.0;
	constexpr double BodyHeight = 12.0;
	/** 모델의 크기 */
	constexpr double TrayMeshLength = 15.0;
	constexpr double BodyMeshDepth = 14.0;
	constexpr double BodyMeshWidth = 13.0;
	constexpr double TrayWall = 0.8;
	constexpr double TrayWallHeight = 4.6;
	/** 개수 글자의 앞뒤 반폭과 높이 1마다 뒤를 가리는 길이 */
	constexpr double LabelHalf = 1.7;
	constexpr double ShadePerHeight = 0.84;
	constexpr float CloseDelay = 0.12f;
	constexpr float CloseDuration = 0.26f;
}

AMdlDrawerCabinet::AMdlDrawerCabinet()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AMdlDrawerCabinet::AddMesh(USceneComponent* Parent, const TCHAR* Name, const FVector& Location, const FVector& Scale, bool bCollision)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetStaticMesh(MdlVisual::LoadFurniture(Name));
	Mesh->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	Mesh->SetupAttachment(Parent);
	Mesh->SetRelativeLocation(Location);
	Mesh->SetRelativeScale3D(Scale);
	Mesh->RegisterComponent();
	MdlVisual::SetupMaterial(*Mesh);
	return Mesh;
}

void AMdlDrawerCabinet::Build(const TArray<FMdlPartDef>& InKinds, const TArray<int32>& InCounts, int32 InRows, double InPitch)
{
	Kinds = InKinds;
	Pitch = InPitch;
	if (InRows > 1)
	{
		TrayLength = TrayMeshLength;
		BodyDepth = BodyMeshDepth;
	}
	const int32 Columns = FMath::DivideAndRoundUp(Kinds.Num(), InRows);
	const double WidthScale = Pitch / BodyMeshWidth;

	for (int32 Index = 0; Index < Kinds.Num(); ++Index)
	{
		const int32 Row = Index / Columns;
		const int32 InRow = FMath::Min(Columns, Kinds.Num() - Row * Columns);
		FDrawer& Drawer = Drawers.AddDefaulted_GetRef();
		Drawer.Total = InCounts[Index];
		Drawer.Front = FVector(FrontX + Row * RowGap, (Index % Columns - (InRow - 1) * 0.5) * Pitch, Row * RowRise);

		const double BodyX = Drawer.Front.X + TrayLength;
		AddMesh(RootComponent, TEXT("cabinet"), FVector(BodyX, Drawer.Front.Y, Drawer.Front.Z), FVector(BodyDepth / BodyMeshDepth, WidthScale, 1.0), true);
		for (double Under = Drawer.Front.Z; Under > 0.0; Under -= RowRise)
		{
			// 뒷줄을 받치는 단
			const double Depth = BodyDepth + TrayLength;
			AddMesh(RootComponent, TEXT("cabinet"), FVector(Drawer.Front.X - 0.5, Drawer.Front.Y, Under - RowRise), FVector(Depth / BodyMeshDepth, WidthScale, RowRise / BodyHeight), true);
		}

		USceneComponent* Slider = NewObject<USceneComponent>(this);
		Slider->SetupAttachment(RootComponent);
		Slider->SetRelativeLocation(Drawer.Front);
		Slider->RegisterComponent();
		Sliders.Add(Slider);
		Trays.Add(AddMesh(Slider, TEXT("tray"), FVector::ZeroVector, FVector(TrayLength / TrayMeshLength, (Pitch - 0.6) / 12.9, 1.0)));

		const FMdlPartDef& Kind = Kinds[Index];
		UStaticMesh* Mesh = Kind.LoadMesh();
		UInstancedStaticMeshComponent* Content = NewObject<UInstancedStaticMeshComponent>(this);
		Content->SetStaticMesh(Mesh);
		Content->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Content->SetupAttachment(Slider);
		Content->RegisterComponent();
		MdlVisual::SetupMaterial(*Content);
		Contents.Add(Content);

		// 서랍장 위 견본. 칸 너비를 넘지 않고 뒤의 글자를 가리지 않게 맞춤
		const double LabelBack = InRows > 1 ? 2.4 : 6.0;
		const double SampleRoom = BodyDepth - LabelBack - LabelHalf;
		const FQuat Turn(FVector::UpVector, UE_DOUBLE_PI * 0.35);
		FMdlPartDef Shown = Kind;
		Shown.Rest = Turn * Kind.GetShownRest();
		const FVector Half = Shown.GetRestExtent();
		const double Shade = Half.X + Half.Z * 2.0 * ShadePerHeight;
		const double Grow = FMath::Min(FMath::Min3(1.35, (Pitch - 1.5) * 0.5 / Half.Y, (BodyDepth * 0.62) * 0.5 / Half.X), (SampleRoom - 0.6) / (Half.X + Shade));
		UStaticMeshComponent* Sample = NewObject<UStaticMeshComponent>(this);
		Sample->SetStaticMesh(Mesh);
		Sample->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sample->SetupAttachment(RootComponent);
		Sample->SetRelativeTransform(FTransform(
			Shown.Rest,
			FVector(BodyX + FMath::Min(BodyDepth * 0.34, SampleRoom - Shade * Grow), Drawer.Front.Y, Drawer.Front.Z + BodyHeight + Half.Z * Grow),
			Kind.GetMeshScale(Mesh) * Grow));
		Sample->RegisterComponent();
		MdlVisual::SetupMaterial(*Sample);

		UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
		Label->SetupAttachment(RootComponent);
		Label->SetRelativeLocationAndRotation(FVector(BodyX + BodyDepth - LabelBack, Drawer.Front.Y, Drawer.Front.Z + BodyHeight + 0.1), FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::ForwardVector).ToQuat());
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		// 숫자가 길면 옆 칸과 겹치지 않게 줄임
		const int32 Letters = FString::Printf(TEXT("%d/%d"), Drawer.Total, Drawer.Total).Len();
		Label->SetWorldSize(static_cast<float>(FMath::Min(InRows > 1 ? 4.2 : 4.5, (Pitch - 1.0) / (Letters * 0.6))));
		Label->RegisterComponent();
		Labels.Add(Label);
		UpdateLabel(Index);

		// 짝인 두 서랍을 고리로 이음
		if (Index > 0 && !Kind.Pair.IsNone() && Kinds[Index - 1].Id == Kind.Pair)
		{
			AddMesh(RootComponent, TEXT("bracket"), FVector(BodyX + 1.5, Drawer.Front.Y - Pitch * 0.5, Drawer.Front.Z + BodyHeight), FVector::OneVector);
		}
	}
}

void AMdlDrawerCabinet::UpdateLabel(int32 Index)
{
	const FDrawer& Drawer = Drawers[Index];
	Labels[Index]->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Drawer.Count, Drawer.Total)));
	Labels[Index]->SetTextRenderColor(Drawer.Count == Drawer.Total ? FColor(120, 220, 140) : FColor(240, 226, 196));
}

FBox AMdlDrawerCabinet::GetLabelBox(int32 Drawer) const
{
	return Labels[Drawer]->Bounds.GetBox();
}

int32 AMdlDrawerCabinet::Trace(const FVector& Origin, const FVector& Dir) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = UE_BIG_NUMBER;
	const double Depth = TrayLength + BodyDepth;
	for (int32 Index = 0; Index < Drawers.Num(); ++Index)
	{
		if (Drawers[Index].bLast)
		{
			continue;
		}
		// 서랍과 그 뒤 견본까지 한 덩어리로 판정
		double Distance = 0.0;
		const FVector Center = Drawers[Index].Front + FVector(Depth * 0.5, 0.0, TrayWallHeight * 0.5);
		if (MdlVisual::RayBox(Origin, Dir, Center, FQuat::Identity, FVector(Depth * 0.5 + 1.0, Pitch * 0.5, TrayWallHeight * 0.5), Distance) && Distance < BestDistance)
		{
			Best = Index;
			BestDistance = Distance;
		}
	}
	return Best;
}

FVector AMdlDrawerCabinet::GetMouth(int32 Drawer) const
{
	return Drawers[Drawer].Front + FVector(TrayLength * 0.4, 0.0, TrayWallHeight + 3.0);
}

FVector AMdlDrawerCabinet::GetLaunchPoint(int32 Drawer) const
{
	return Drawers[Drawer].Front + FVector(TrayLength + BodyDepth * 0.3, 0.0, BodyHeight + 3.0);
}

FTransform AMdlDrawerCabinet::GetSlot(int32 Drawer, int32 Index) const
{
	FMdlPartDef Kind = Kinds[Drawer];
	Kind.Rest = Kind.GetShownRest();
	const FVector Extent = Kind.GetRestExtent();
	const double InnerX = TrayLength - TrayWall * 2.0;
	const double InnerY = Pitch - 0.6 - TrayWall * 2.0;
	const int32 Rows = FMath::Max(1, FMath::FloorToInt32(InnerX / (Extent.X * 2.0 + 0.4)));
	const int32 Columns = FMath::Max(1, FMath::FloorToInt32(InnerY / (Extent.Y * 2.0 + 0.4)));
	const int32 InLayer = Index % (Rows * Columns);
	// 수량이 많으면 층 간격을 줄여 벽 안에 담음
	const int32 LayerCount = FMath::DivideAndRoundUp(FMath::Max(Drawers[Drawer].Total, 1), Rows * Columns);
	const double LayerHeight = FMath::Min(Extent.Z * 2.0, 5.0 / LayerCount);

	FRandomStream Random(Drawer * 1000 + Index);
	const FVector Location(
		TrayWall + InnerX * (InLayer / Columns + 0.5) / Rows,
		-InnerY * 0.5 + InnerY * (InLayer % Columns + 0.5) / Columns,
		0.8 + Extent.Z + LayerHeight * (Index / (Rows * Columns)));
	const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(Random.FRandRange(-5.f, 5.f)));
	return FTransform(Yaw * Kind.Rest, Location, Kind.GetMeshScale(Contents[Drawer]->GetStaticMesh()));
}

void AMdlDrawerCabinet::Receive(int32 Index, const FTransform& From, float FlightTime)
{
	FDrawer& Drawer = Drawers[Index];
	FFlight Flight;
	Flight.Duration = FlightTime;
	Flight.To = GetSlot(Index, Drawer.Count);
	Flight.From = From.GetRelativeTransform(Sliders[Index]->GetComponentTransform());
	Flight.From.SetScale3D(Flight.To.GetScale3D());
	Flight.Instance = Contents[Index]->AddInstance(Flight.From);
	Drawer.Flights.Add(Flight);
	++Drawer.Count;
	UpdateLabel(Index);
}

void AMdlDrawerCabinet::Fill(int32 Index, int32 Count, bool bClosed)
{
	FDrawer& Drawer = Drawers[Index];
	Drawer.Count = Count;
	Drawer.bLast = Drawer.bClosed = bClosed;
	if (Drawer.bClosed)
	{
		Sliders[Index]->SetRelativeLocation(Drawer.Front + FVector(TrayLength, 0.0, 0.0));
	}
	else
	{
		for (int32 Slot = 0; Slot < Count; ++Slot)
		{
			Contents[Index]->AddInstance(GetSlot(Index, Slot));
		}
	}
	UpdateLabel(Index);
}

void AMdlDrawerCabinet::Reject(int32 Index)
{
	Drawers[Index].Velocity -= 60.f;
	Drawers[Index].Flash = 1.f;
}

void AMdlDrawerCabinet::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Step = FMath::Min(DeltaSeconds, 0.033f);
	for (int32 Index = 0; Index < Drawers.Num(); ++Index)
	{
		FDrawer& Drawer = Drawers[Index];
		if (Drawer.bClosed)
		{
			continue;
		}

		for (int32 FlightIndex = Drawer.Flights.Num() - 1; FlightIndex >= 0; --FlightIndex)
		{
			FFlight& Flight = Drawer.Flights[FlightIndex];
			Flight.Time += Step;
			const float Alpha = FMath::Min(Flight.Time / Flight.Duration, 1.f);
			// 멀리서 오면 더 높이 떠서 날아감
			const double Arc = FMath::Max(5.0, FVector::Dist2D(Flight.From.GetLocation(), Flight.To.GetLocation()) * 0.22);
			FTransform Current;
			Current.SetLocation(FMath::Lerp(Flight.From.GetLocation(), Flight.To.GetLocation(), Alpha) + FVector(0.0, 0.0, Arc * FMath::Sin(Alpha * UE_PI)));
			Current.SetRotation(FQuat::Slerp(Flight.From.GetRotation(), Flight.To.GetRotation(), Alpha));
			Current.SetScale3D(Flight.To.GetScale3D());
			Contents[Index]->UpdateInstanceTransform(Flight.Instance, Current, false, false, true);
			if (Alpha >= 1.f)
			{
				// 착지할 때 서랍이 살짝 밀림
				Drawer.Velocity += 14.f;
				Drawer.Flights.RemoveAtSwap(FlightIndex);
			}
		}

		Drawer.Velocity += (-900.f * Drawer.Offset - 26.f * Drawer.Velocity) * Step;
		Drawer.Offset += Drawer.Velocity * Step;
		Drawer.Flash = FMath::Max(0.f, Drawer.Flash - Step * 3.f);

		double Slide = 0.0;
		if (Drawer.bLast && Drawer.Flights.IsEmpty())
		{
			Drawer.CloseTime = FMath::Max(Drawer.CloseTime, 0.f) + Step;
			const float Alpha = FMath::Clamp((Drawer.CloseTime - CloseDelay) / CloseDuration, 0.f, 1.f);
			Slide = Alpha * Alpha * TrayLength;
			Drawer.bClosed = Alpha >= 1.f;
		}
		Sliders[Index]->SetRelativeLocation(Drawer.Front + FVector(Slide + (Drawer.bClosed ? 0.f : Drawer.Offset), 0.0, 0.0));
		Trays[Index]->SetCustomPrimitiveDataFloat(MdlVisual::Glow, Index == Hovered && !Drawer.bLast ? 0.7f : 0.f);
		Trays[Index]->SetCustomPrimitiveDataFloat(MdlVisual::Alert, Drawer.Flash);

		if (Drawer.bClosed)
		{
			Contents[Index]->ClearInstances();
			OnDrawerClosed.Broadcast(Index);
		}
	}
}
