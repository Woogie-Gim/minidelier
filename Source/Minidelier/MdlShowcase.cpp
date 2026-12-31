#include "MdlShowcase.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "MdlData.h"
#include "MdlHouse.h"
#include "MdlWorkbenchSet.h"

namespace
{
	/** 진열장 칸 바닥의 y와 높이. 왼쪽 위부터 */
	const FVector2D Shelves[] = { { -54, 48 }, { -18, 48 }, { 18, 48 }, { 54, 48 }, { -50, 6 }, { 0, 6 }, { 50, 6 } };
	constexpr double ShelfHeight = 40.0;
	constexpr double ShelfDepth = 40.0;
	constexpr float LightFade = 1.2f;
	constexpr float LampCandela = 0.32f;
}

AMdlShowcase::AMdlShowcase()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AMdlShowcase::Build(const FMdlDatabase& Database, int32 Count)
{
	UStaticMeshComponent* Shelf = NewObject<UStaticMeshComponent>(this);
	Shelf->SetStaticMesh(MdlVisual::LoadFurniture(TEXT("showcase")));
	Shelf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shelf->SetupAttachment(RootComponent);
	Shelf->RegisterComponent();
	MdlVisual::SetupMaterial(*Shelf);

	// 뒤쪽 벽. 작업대 판을 세워 씀
	UStaticMeshComponent* Wall = NewObject<UStaticMeshComponent>(this);
	Wall->SetStaticMesh(MdlVisual::LoadFurniture(TEXT("table")));
	Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocationAndRotation(FVector(70.0, 0.0, 0.0), FRotator(90.0, 0.0, 0.0));
	Wall->RegisterComponent();

	Room = GetWorld()->SpawnActor<AMdlWorkbenchSet>(GetActorLocation(), FRotator::ZeroRotator);
	Room->Setup(110.0, false, Database.Look);
	Room->AimStand(FVector(-330.0, -90.0, 170.0), FVector(0.0, 0.0, 44.0), 2.6f);

	for (int32 Index = 0; Index < FMath::Min<int32>(Count, UE_ARRAY_COUNT(Shelves)); ++Index)
	{
		const FMdlStageDef& Stage = Database.Stages[Index];
		const TArray<FMdlPartDef> Kinds = Database.GetStageParts(Stage);
		TArray<int32> Done;
		for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
		{
			Done.Add(Kind);
		}
		const double Width = (Index < 4 ? 34.0 : 46.0);
		AMdlHouse* House = GetWorld()->SpawnActor<AMdlHouse>(GetActorLocation() + FVector(0.0, Shelves[Index].X, Shelves[Index].Y), FRotator::ZeroRotator);
		House->Build(Kinds, Database.Houses.FindChecked(Stage.Id));
		House->Restore(Done, Stage.HouseSteps);
		const double Diameter = House->GetRadius() * 2.0;
		const double Scale = FMath::Min3((Width - 2.0) / Diameter, (ShelfDepth - 2.0) / Diameter, (ShelfHeight - 4.0) / House->GetHeight());
		House->SetActorScale3D(FVector(Scale));
		House->SetActorTickEnabled(false);
		Scales.Add(Scale);
		Houses.Add(House);

		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetRelativeLocation(FVector(-15.0, Shelves[Index].X, Shelves[Index].Y + ShelfHeight - 6.0));
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.f);
		Lamp->SetLightColor(FLinearColor(1.f, 0.72f, 0.42f));
		Lamp->SetAttenuationRadius(62.f);
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
	}
}

void AMdlShowcase::SetShown(bool bShown)
{
	SetActorHiddenInGame(!bShown);
	Room->SetActorHiddenInGame(!bShown);
	for (AMdlHouse* House : Houses)
	{
		House->SetActorHiddenInGame(!bShown);
	}
}

void AMdlShowcase::StartLights(bool bAll)
{
	bStarted = true;
	bAllLights = bAll;
	Time = 0.f;
	NextLight = 0;
	StartTimes.Reset();
	for (int32 Index = 0; Index < Houses.Num(); ++Index)
	{
		const bool bNew = Index == Houses.Num() - 1;
		// 전에 놓은 집은 처음부터 은은하게 켜져 있음
		StartTimes.Add(bAll ? 1.5f + Index * 1.3f : bNew ? 1.2f : -LightFade);
	}
	EndTime = StartTimes.IsEmpty() ? 0.f : StartTimes.Last() + LightFade;
}

FVector AMdlShowcase::GetViewFocus() const
{
	return GetActorLocation() + FVector(-20.0, 0.0, 47.0);
}

void AMdlShowcase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted)
	{
		return;
	}
	Time += DeltaSeconds;
	for (int32 Index = 0; Index < Houses.Num(); ++Index)
	{
		const float Alpha = FMath::Clamp((Time - StartTimes[Index]) / LightFade, 0.f, 1.f);
		const float Light = FMath::SmoothStep(0.f, 1.f, Alpha);
		Houses[Index]->SetLight(Light);
		Lamps[Index]->SetIntensity(LampCandela * Light);
		if (!bAllLights && Index == Houses.Num() - 1)
		{
			// 방금 완성한 집은 살짝 커지며 놓임
			const float Grow = FMath::Clamp(Time / 0.7f, 0.f, 1.f);
			Houses[Index]->SetActorScale3D(FVector(Scales[Index] * FMath::Max(0.01f, FMath::InterpEaseOut(0.f, 1.f, Grow, 3.f))));
		}
	}
	while (NextLight < StartTimes.Num() && Time >= StartTimes[NextLight])
	{
		if (StartTimes[NextLight] > 0.f)
		{
			OnLight.Broadcast(NextLight);
		}
		++NextLight;
	}
}
