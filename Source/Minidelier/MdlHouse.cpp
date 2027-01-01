#include "MdlHouse.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	constexpr float HouseFlyTime = 0.65f;
	constexpr float HousePlaceTime = 0.38f;
}

AMdlHouse::AMdlHouse()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AMdlHouse* AMdlHouse::SpawnDone(UWorld& World, const FMdlDatabase& Database, const FMdlStageDef& Stage, const FVector& Location)
{
	AMdlHouse* House = World.SpawnActor<AMdlHouse>(Location, FRotator::ZeroRotator);
	TArray<int32> Done;
	for (int32 Kind = 0; Kind < Stage.PartIds.Num(); ++Kind)
	{
		Done.Add(Kind);
	}
	House->Build(Database.GetStageParts(Stage), Database.Houses.FindChecked(Stage.Id));
	House->Restore(Done, Stage.HouseSteps);
	House->SetActorTickEnabled(false);
	return House;
}

void AMdlHouse::Build(const TArray<FMdlPartDef>& InKinds, const FMdlHouseDef& InHouse)
{
	Kinds = InKinds;
	House = InHouse;

	const auto AddMesh = [this](const FString& Path)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetStaticMesh(MdlVisual::LoadMesh(Path));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetupAttachment(RootComponent);
		Mesh->RegisterComponent();
		MdlVisual::SetupMaterial(*Mesh);
		return Mesh;
	};
	AddMesh(House.BasePath);
	if (!House.WaterPath.IsEmpty())
	{
		Water = AddMesh(House.WaterPath);
		Water->SetVisibility(false);
	}

	TArray<FVector> Sizes;
	TArray<TArray<FTransform>> Slots;
	for (const FMdlPartDef& Kind : Kinds)
	{
		Sizes.Add(Kind.Size);
		Slots.Add(House.Parts.FindChecked(Kind.Id));
		for (const FTransform& Slot : Slots.Last())
		{
			Height = FMath::Max(Height, Slot.GetLocation().Z);
		}
	}
	Settle.Build(Sizes, Slots, House);

	for (const FMdlPartDef& Kind : Kinds)
	{
		UStaticMesh* StaticMesh = Kind.LoadMesh();
		UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
		Mesh->SetStaticMesh(StaticMesh);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetupAttachment(RootComponent);
		Mesh->RegisterComponent();
		MdlVisual::SetupMaterial(*Mesh);
		Meshes.Add(Mesh);
		Scales.Add(Kind.GetMeshScale(StaticMesh));
	}
}

void AMdlHouse::SetLight(float Amount)
{
	for (UInstancedStaticMeshComponent* Mesh : Meshes)
	{
		Mesh->SetCustomPrimitiveDataFloat(MdlVisual::Night, Amount);
	}
}

FTransform AMdlHouse::GetSlot(int32 Kind, int32 Slot) const
{
	FTransform Result = House.Parts.FindChecked(Kinds[Kind].Id)[Slot];
	Result.AddToTranslation(FVector(0.0, 0.0, -Settle.GetDrop(Kind, Slot)));
	return Result;
}

void AMdlHouse::Restore(const TArray<int32>& DoneKinds, int32 Step)
{
	for (const int32 Kind : DoneKinds)
	{
		Deliver(Kind, House.Parts.FindChecked(Kinds[Kind].Id).Num(), GetActorLocation(), Step);
		if (Step > 0)
		{
			PlacedKinds.Add(Kind);
		}
	}
	Settle.Update(PlacedKinds);
	if (Water)
	{
		Water->SetVisibility(DoneKinds.Num() == Kinds.Num());
	}
	for (FPart& Part : Parts)
	{
		Part.Phase = Step > 0 ? EPhase::Placed : EPhase::Waiting;
		if (Step > 0)
		{
			Part.To = GetSlot(Part.Kind, Part.Slot);
			Part.TargetZ = Part.To.GetLocation().Z;
		}
		WritePart(Part, Part.To);
	}
	ShownStep = TargetStep = Step;
}

void AMdlHouse::Deliver(int32 Kind, int32 Count, const FVector& From, int32 InTargetStep)
{
	TargetStep = FMath::Max(TargetStep, InTargetStep);
	const FVector LocalFrom = GetActorTransform().InverseTransformPosition(From);
	const double RestZ = Kinds[Kind].GetRestExtent().Z;
	const float Interval = FMath::Min(0.045f, 1.f / Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FPart& Part = Parts.AddDefaulted_GetRef();
		Part.Kind = Kind;
		Part.Slot = Index;
		Part.Instance = Meshes[Kind]->AddInstance(FTransform(FQuat::Identity, LocalFrom, FVector::ZeroVector));
		// 황금각으로 받침 둘레 마당에 고르게 배치
		const double Angle = Parts.Num() * 2.399963;
		const double Radius = House.BaseRadius + 3.0 + 4.0 * FMath::Frac(Parts.Num() * 0.618034);
		Part.From = FTransform(Kinds[Kind].Rest, LocalFrom);
		Part.To = FTransform(FQuat(FVector::UpVector, Angle) * Kinds[Kind].Rest, FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, RestZ));
		Part.Time = -Interval * Index;
	}
}

void AMdlHouse::WritePart(const FPart& Part, const FTransform& Transform)
{
	FTransform Scaled = Transform;
	Scaled.SetScale3D(Scales[Part.Kind] * Transform.GetScale3D());
	Meshes[Part.Kind]->UpdateInstanceTransform(Part.Instance, Scaled, false, false, true);
}

void AMdlHouse::StartAssembly()
{
	TArray<FPart*> Waiting;
	for (FPart& Part : Parts)
	{
		if (Part.Phase == EPhase::Waiting)
		{
			PlacedKinds.Add(Part.Kind);
			Waiting.Add(&Part);
		}
	}
	Settle.Update(PlacedKinds);
	for (FPart& Part : Parts)
	{
		if (Part.Phase == EPhase::Waiting)
		{
			Part.From = Part.To;
			Part.To = GetSlot(Part.Kind, Part.Slot);
			Part.TargetZ = Part.To.GetLocation().Z;
		}
		else if (Part.Phase == EPhase::Placed)
		{
			// 받침이 새로 생기면 그 위로 올라감
			Part.TargetZ = GetSlot(Part.Kind, Part.Slot).GetLocation().Z;
		}
	}

	// 아래에서 위로 쌓음
	Waiting.Sort([](const FPart& A, const FPart& B) { return A.TargetZ < B.TargetZ; });
	const float Interval = FMath::Min(0.05f, 2.f / FMath::Max(Waiting.Num(), 1));
	for (int32 Index = 0; Index < Waiting.Num(); ++Index)
	{
		Waiting[Index]->Phase = EPhase::Assembling;
		Waiting[Index]->Time = -Interval * Index;
	}
	PlacedInStep = 0;
	bAssembling = true;
}

void AMdlHouse::Move(FPart& Part, float Step)
{
	if (Part.Phase == EPhase::Placed)
	{
		FVector Location = Part.To.GetLocation();
		if (!FMath::IsNearlyEqual(Location.Z, Part.TargetZ, 0.001))
		{
			Location.Z = FMath::FInterpTo(Location.Z, Part.TargetZ, static_cast<double>(Step), 9.0);
			Location.Z = FMath::IsNearlyEqual(Location.Z, Part.TargetZ, 0.02) ? Part.TargetZ : Location.Z;
			Part.To.SetLocation(Location);
			WritePart(Part, Part.To);
		}
		return;
	}

	if (Part.Phase == EPhase::Waiting)
	{
		return;
	}

	Part.Time += Step;
	if (Part.Time < 0.f)
	{
		return;
	}

	const bool bFlying = Part.Phase == EPhase::Flying;
	const float Alpha = FMath::Min(Part.Time / (bFlying ? HouseFlyTime : HousePlaceTime), 1.f);
	const float Smooth = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 1.7f);
	FTransform Current;
	Current.SetLocation(FMath::Lerp(Part.From.GetLocation(), Part.To.GetLocation(), Smooth) + FVector(0.0, 0.0, (bFlying ? 26.0 : 10.0) * FMath::Sin(Alpha * UE_PI)));
	Current.SetRotation(bFlying
		? FQuat(FVector(0.3, 1.0, 0.0).GetSafeNormal(), (1.f - Alpha) * UE_TWO_PI * 1.5f) * Part.To.GetRotation()
		: FQuat::Slerp(Part.From.GetRotation(), Part.To.GetRotation(), Smooth));
	Current.SetScale3D(FVector(bFlying ? FMath::Min(1.f, Alpha * 6.f) : 1.f));
	WritePart(Part, Alpha >= 1.f ? Part.To : Current);

	if (Alpha >= 1.f)
	{
		Part.Phase = bFlying ? EPhase::Waiting : EPhase::Placed;
		if (!bFlying)
		{
			OnPartPlaced.Broadcast(PlacedInStep++);
		}
	}
}

int32 AMdlHouse::CountInPlace() const
{
	int32 Count = 0;
	for (const FPart& Part : Parts)
	{
		FTransform Shown;
		Meshes[Part.Kind]->GetInstanceTransform(Part.Instance, Shown, false);
		Count += Shown.GetLocation().Equals(GetSlot(Part.Kind, Part.Slot).GetLocation(), 0.05);
	}
	return Count;
}

void AMdlHouse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Step = FMath::Min(DeltaSeconds, 0.033f);
	bool bBusy = false;
	for (FPart& Part : Parts)
	{
		Move(Part, Step);
		// 조립 중에는 새로 날아오는 부품을 기다리지 않음
		bBusy |= Part.Phase == EPhase::Assembling || (!bAssembling && Part.Phase == EPhase::Flying);
	}
	if (bBusy)
	{
		return;
	}

	if (bAssembling)
	{
		bAssembling = false;
		if (Water && PlacedKinds.Num() == Kinds.Num())
		{
			Water->SetVisibility(true);
		}
		OnStepFinished.Broadcast(++ShownStep);
	}
	else if (ShownStep < TargetStep)
	{
		StartAssembly();
	}
}
