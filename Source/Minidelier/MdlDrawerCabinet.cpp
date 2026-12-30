#include "MdlDrawerCabinet.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr double DrawerPitch = 15.0;
	constexpr double TrayWidth = 13.6;
	constexpr double TrayLength = 21.0;
	constexpr double FrontX = 24.0;
	constexpr double BodyFrontX = 45.0;
	constexpr double BodyDepth = 26.0;
	constexpr double BodyHeight = 12.0;
	constexpr double TrayWall = 0.6;
	constexpr double TrayWallHeight = 4.6;
	constexpr float DrawerFlightTime = 0.16f;
	constexpr float CloseDelay = 0.12f;
	constexpr float CloseDuration = 0.26f;
	constexpr float FloorShade = 0.10f;
}

AMdlDrawerCabinet::AMdlDrawerCabinet()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AMdlDrawerCabinet::AddBox(USceneComponent* Parent, const FVector& Center, const FVector& Size, float Shade, bool bCollision)
{
	UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
	Box->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Box->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	Box->SetupAttachment(Parent);
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / 100.0);
	Box->RegisterComponent();
	Box->CreateDynamicMaterialInstance(0, MdlVisual::GetPartMaterial())->SetVectorParameterValue(TEXT("Color"), FLinearColor(Shade, Shade, Shade));
	return Box;
}

void AMdlDrawerCabinet::Build(const TArray<FMdlPartDef>& InKinds, const TArray<int32>& InCounts)
{
	Kinds = InKinds;
	const double Width = Kinds.Num() * DrawerPitch;
	AddBox(RootComponent, FVector(BodyFrontX + BodyDepth * 0.5, 0.0, BodyHeight * 0.5), FVector(BodyDepth, Width + 1.0, BodyHeight), 0.24f, true);

	for (int32 Index = 0; Index < Kinds.Num(); ++Index)
	{
		FDrawer& Drawer = Drawers.AddDefaulted_GetRef();
		Drawer.Total = InCounts[Index];
		Drawer.CenterY = (Index - (Kinds.Num() - 1) * 0.5) * DrawerPitch;

		// 서랍 원점은 앞면 바닥 가운데
		USceneComponent* Slider = NewObject<USceneComponent>(this);
		Slider->SetupAttachment(RootComponent);
		Slider->SetRelativeLocation(FVector(FrontX, Drawer.CenterY, 0.0));
		Slider->RegisterComponent();
		Sliders.Add(Slider);

		UStaticMeshComponent* Floor = AddBox(Slider, FVector(TrayLength * 0.5, 0.0, 0.4), FVector(TrayLength, TrayWidth, 0.8), FloorShade);
		Floors.Add(Cast<UMaterialInstanceDynamic>(Floor->GetMaterial(0)));
		AddBox(Slider, FVector(TrayWall * 0.5, 0.0, TrayWallHeight * 0.5), FVector(TrayWall, TrayWidth, TrayWallHeight), 0.34f);
		AddBox(Slider, FVector(-0.5, 0.0, TrayWallHeight * 0.6), FVector(1.0, 3.0, 0.9), 0.6f);
		for (const double Side : { -1.0, 1.0 })
		{
			AddBox(Slider, FVector(TrayLength * 0.5, Side * (TrayWidth - TrayWall) * 0.5, TrayWallHeight * 0.5), FVector(TrayLength, TrayWall, TrayWallHeight), 0.30f);
		}

		const FMdlPartDef& Kind = Kinds[Index];
		UStaticMesh* Mesh = Kind.LoadMesh();
		const FVector Scale = Kind.GetMeshScale(Mesh);

		UInstancedStaticMeshComponent* Content = NewObject<UInstancedStaticMeshComponent>(this);
		Content->SetStaticMesh(Mesh);
		Content->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Content->SetupAttachment(Slider);
		Content->RegisterComponent();
		Content->CreateDynamicMaterialInstance(0, MdlVisual::GetPartMaterial())->SetVectorParameterValue(TEXT("Color"), Kind.GetColor());
		Contents.Add(Content);

		// 서랍장 위 견본
		UStaticMeshComponent* Sample = NewObject<UStaticMeshComponent>(this);
		Sample->SetStaticMesh(Mesh);
		Sample->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sample->SetupAttachment(RootComponent);
		Sample->SetRelativeTransform(FTransform(
			FQuat(FVector::UpVector, UE_DOUBLE_PI * 0.35) * Kind.Rest,
			FVector(BodyFrontX + 8.0, Drawer.CenterY, BodyHeight + Kind.GetRestExtent().Z * 1.35),
			Scale * 1.35));
		Sample->RegisterComponent();
		Sample->CreateDynamicMaterialInstance(0, MdlVisual::GetPartMaterial())->SetVectorParameterValue(TEXT("Color"), Kind.GetColor());

		UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
		Label->SetupAttachment(RootComponent);
		Label->SetRelativeLocationAndRotation(FVector(BodyFrontX + 19.0, Drawer.CenterY, BodyHeight + 0.1), FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::ForwardVector).ToQuat());
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->SetWorldSize(4.5f);
		Label->RegisterComponent();
		Labels.Add(Label);
		UpdateLabel(Index);
	}
}

void AMdlDrawerCabinet::UpdateLabel(int32 Index)
{
	const FDrawer& Drawer = Drawers[Index];
	Labels[Index]->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Drawer.Count, Drawer.Total)));
	Labels[Index]->SetTextRenderColor(Drawer.Count == Drawer.Total ? FColor(120, 220, 140) : FColor(230, 230, 230));
}

int32 AMdlDrawerCabinet::Trace(const FVector& Origin, const FVector& Dir) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = UE_BIG_NUMBER;
	const double BackX = BodyFrontX + BodyDepth;
	const FVector Extent((BackX - FrontX) * 0.5 + 1.0, DrawerPitch * 0.5, 0.0);
	for (int32 Index = 0; Index < Drawers.Num(); ++Index)
	{
		if (Drawers[Index].bLast)
		{
			continue;
		}
		// 서랍과 그 뒤 견본까지 한 덩어리로 판정
		double Distance = 0.0;
		const FVector Center((FrontX + BackX) * 0.5, Drawers[Index].CenterY, TrayWallHeight * 0.5);
		if (MdlVisual::RayBox(Origin, Dir, Center, FQuat::Identity, FVector(Extent.X, Extent.Y, TrayWallHeight * 0.5), Distance) && Distance < BestDistance)
		{
			Best = Index;
			BestDistance = Distance;
		}
	}
	return Best;
}

void AMdlDrawerCabinet::SetHovered(int32 Drawer)
{
	Hovered = Drawer;
}

FVector AMdlDrawerCabinet::GetMouth(int32 Drawer) const
{
	return FVector(FrontX + TrayLength * 0.4, Drawers[Drawer].CenterY, TrayWallHeight + 3.0);
}

FVector AMdlDrawerCabinet::GetLaunchPoint(int32 Drawer) const
{
	return FVector(BodyFrontX + 8.0, Drawers[Drawer].CenterY, BodyHeight + 3.0);
}

FTransform AMdlDrawerCabinet::GetSlot(int32 Drawer, int32 Index) const
{
	const FMdlPartDef& Kind = Kinds[Drawer];
	const FVector Extent = Kind.GetRestExtent();
	const double InnerX = TrayLength - TrayWall * 2.0;
	const double InnerY = TrayWidth - TrayWall * 2.0;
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

void AMdlDrawerCabinet::Receive(int32 Index, const FTransform& From, bool bLast)
{
	FDrawer& Drawer = Drawers[Index];
	FFlight Flight;
	Flight.To = GetSlot(Index, Drawer.Count);
	Flight.From = From.GetRelativeTransform(Sliders[Index]->GetComponentTransform());
	Flight.From.SetScale3D(Flight.To.GetScale3D());
	Flight.Instance = Contents[Index]->AddInstance(Flight.From);
	Drawer.Flights.Add(Flight);
	++Drawer.Count;
	Drawer.bLast = bLast;
	UpdateLabel(Index);
}

void AMdlDrawerCabinet::Fill(int32 Index, int32 Count)
{
	FDrawer& Drawer = Drawers[Index];
	Drawer.Count = Count;
	Drawer.bLast = Drawer.bClosed = Count >= Drawer.Total;
	if (Drawer.bClosed)
	{
		Sliders[Index]->SetRelativeLocation(FVector(FrontX + TrayLength, Drawer.CenterY, 0.0));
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
			const float Alpha = FMath::Min(Flight.Time / DrawerFlightTime, 1.f);
			FTransform Current;
			Current.SetLocation(FMath::Lerp(Flight.From.GetLocation(), Flight.To.GetLocation(), Alpha) + FVector(0.0, 0.0, 5.0 * FMath::Sin(Alpha * UE_PI)));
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

		float Slide = 0.f;
		if (Drawer.bLast && Drawer.Flights.IsEmpty())
		{
			Drawer.CloseTime = FMath::Max(Drawer.CloseTime, 0.f) + Step;
			const float Alpha = FMath::Clamp((Drawer.CloseTime - CloseDelay) / CloseDuration, 0.f, 1.f);
			Slide = Alpha * Alpha * TrayLength;
			Drawer.bClosed = Alpha >= 1.f;
		}
		Sliders[Index]->SetRelativeLocation(FVector(FrontX + Slide + (Drawer.bClosed ? 0.f : Drawer.Offset), Drawer.CenterY, 0.0));

		const float Glow = Index == Hovered && !Drawer.bLast ? 0.16f : 0.f;
		Floors[Index]->SetVectorParameterValue(TEXT("Color"), FLinearColor(FloorShade + Glow + Drawer.Flash * 0.5f, FloorShade + Glow, FloorShade + Glow));

		if (Drawer.bClosed)
		{
			Contents[Index]->ClearInstances();
			OnDrawerClosed.Broadcast(Index);
		}
	}
}
