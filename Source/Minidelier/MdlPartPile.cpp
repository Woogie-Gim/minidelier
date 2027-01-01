#include "MdlPartPile.h"

#include "Algo/BinarySearch.h"
#include "Algo/Sort.h"
#include "Components/InstancedStaticMeshComponent.h"

namespace
{
	constexpr float PileGravity = 900.f;
	constexpr float RestoreSpeedUp = 110.f;
}

AMdlPartPile::AMdlPartPile()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AMdlPartPile::Build(const TArray<FMdlPartDef>& InKinds, const TArray<int32>& Counts, int32 Seed, const FVector2D& InCenter, const FVector2D& InHalf)
{
	PileCenter = InCenter;
	PileHalf = InHalf;
	Kinds = InKinds;
	Random.Initialize(Seed);
	Field.Init(FBox2D(PileCenter - PileHalf - 6.0, PileCenter + PileHalf + 6.0), 1.0);

	int32 Total = 0;
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		UStaticMesh* Mesh = Kinds[Kind].LoadMesh();
		UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this);
		Component->SetStaticMesh(Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetNumCustomDataFloats(1);
		Component->SetupAttachment(RootComponent);
		Component->RegisterComponent();
		MdlVisual::SetupMaterial(*Component);
		Meshes.Add(Component);
		RestExtents.Add(Kinds[Kind].GetRestExtent());
		Scales.Add(Kinds[Kind].GetMeshScale(Mesh));

		TArray<FTransform> Hidden;
		Hidden.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Counts[Kind]);
		Component->AddInstances(Hidden, false, true);

		for (int32 Index = 0; Index < Counts[Kind]; ++Index)
		{
			FItem& Item = Items.AddDefaulted_GetRef();
			Item.Kind = Kind;
			Item.Instance = Index;
			Order.Add(Total++);
		}
	}

	for (int32 Index = Order.Num() - 1; Index > 0; --Index)
	{
		Order.Swap(Index, Random.RandRange(0, Index));
	}

	// 가운데가 높은 더미. 수량이 많으면 넓게 퍼짐
	const double Radius = 19.0 * FMath::Sqrt(FMath::Max(Total, 1) / 120.0);
	const FVector2D Spread(FMath::Min(Radius, PileHalf.X), FMath::Min(Radius, PileHalf.Y));
	for (int32 Index = 0; Index < Order.Num(); ++Index)
	{
		FItem& Item = Items[Order[Index]];
		Item.Rank = NextRank++;
		const double Angle = Random.FRandRange(0.f, UE_TWO_PI);
		const double Distance = FMath::Pow(Random.FRand(), 0.62f);
		Item.Home = ClampHome(PileCenter + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Distance * Spread);
		RandomizePose(Item);
		Item.Location = FVector(Item.Home * 0.6 + PileCenter * 0.4, 90.0);
		Item.Rotation = FRotator(Random.FRandRange(-90.f, 90.f), Random.FRandRange(-180.f, 180.f), Random.FRandRange(-90.f, 90.f)).Quaternion();
		Item.Delay = 0.3f + 1.6f * Index / Order.Num();
		Item.bInPile = true;
	}
	Settle();
}

FVector2D AMdlPartPile::ClampHome(const FVector2D& Location) const
{
	return FVector2D(
		FMath::Clamp(Location.X, PileCenter.X - PileHalf.X, PileCenter.X + PileHalf.X),
		FMath::Clamp(Location.Y, PileCenter.Y - PileHalf.Y, PileCenter.Y + PileHalf.Y));
}

void AMdlPartPile::RandomizePose(FItem& Item)
{
	Item.Yaw = Random.FRandRange(-UE_PI, UE_PI);
	Item.Tilt = FRotator(Random.FRandRange(-7.f, 7.f), 0.f, Random.FRandRange(-7.f, 7.f)).Quaternion();
}

FQuat AMdlPartPile::GetTargetRotation(const FItem& Item) const
{
	// 바닥에 놓인 부품은 반듯하게
	const bool bOnTable = Item.TargetZ <= RestExtents[Item.Kind].Z + 0.05f;
	const FQuat Yaw(FVector::UpVector, Item.Yaw);
	return (bOnTable ? Yaw : Item.Tilt * Yaw) * Kinds[Item.Kind].Rest;
}

void AMdlPartPile::Settle()
{
	bDirty = false;
	Field.Reset();
	for (const int32 Index : Order)
	{
		FItem& Item = Items[Index];
		const FVector& Extent = RestExtents[Item.Kind];
		const FVector2D Foot(Extent.X, Extent.Y);
		Item.TargetZ = Field.GetSupport(Item.Home, Item.Yaw, Foot) + Extent.Z;
		Field.Stamp(Item.Home, Item.Yaw, Foot, Item.TargetZ + Extent.Z);

		if (!Item.bMoving && !FMath::IsNearlyEqual(Item.TargetZ, Item.Location.Z, 0.01))
		{
			Item.bMoving = true;
			Item.VelocityZ = 0.f;
			Moving.Add(Index);
		}
	}
}

int32 AMdlPartPile::Trace(const FVector& Origin, const FVector& Dir, int32 PreferKind) const
{
	int32 Best = INDEX_NONE;
	int32 BestPreferred = INDEX_NONE;
	double BestDistance = UE_BIG_NUMBER;
	double BestPreferredDistance = UE_BIG_NUMBER;
	for (const int32 Index : Order)
	{
		const FItem& Item = Items[Index];
		if (Item.Delay > 0.f)
		{
			continue;
		}
		const FVector Half = Kinds[Item.Kind].Size * 0.5;
		double Distance = 0.0;
		if (MdlVisual::RayBox(Origin, Dir, Item.Location, Item.Rotation, Half + 0.15, Distance) && Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Index;
		}
		if (Item.Kind == PreferKind && MdlVisual::RayBox(Origin, Dir, Item.Location, Item.Rotation, Half + 0.8, Distance) && Distance < BestPreferredDistance)
		{
			BestPreferredDistance = Distance;
			BestPreferred = Index;
		}
	}
	// 다른 부품에 깊이 묻힌 것은 제외
	return BestPreferred != INDEX_NONE && BestPreferredDistance <= BestDistance + 2.0 ? BestPreferred : Best;
}

double AMdlPartPile::GetTopAlong(const FVector& Origin, const FVector& Dir, double Width) const
{
	double Top = 0.0;
	for (const int32 Index : Order)
	{
		const FItem& Item = Items[Index];
		const FVector Half = Kinds[Item.Kind].Size * 0.5;
		const double High = Item.Location.Z + Half.Size();
		if (Item.Delay > 0.f || High <= Top)
		{
			continue;
		}
		if (FVector::CrossProduct(Item.Location - Origin, Dir).SizeSquared() < FMath::Square(Width + Half.Size()))
		{
			// 돌아간 상태에서 위로 튀어나온 길이
			const FVector Up = Item.Rotation.UnrotateVector(FVector::UpVector).GetAbs();
			Top = FMath::Max(Top, Item.Location.Z + FVector::DotProduct(Up, Half));
		}
	}
	return Top;
}

int32 AMdlPartPile::FindTopmost(int32 Kind) const
{
	for (int32 Index = Order.Num() - 1; Index >= 0; --Index)
	{
		if (Items[Order[Index]].Kind == Kind)
		{
			return Order[Index];
		}
	}
	return INDEX_NONE;
}

TArray<int32> AMdlPartPile::FindNear(int32 Kind, const FVector2D& Center, double Radius) const
{
	const auto GetDistance = [this, &Center](int32 Index) { return FVector2D::DistSquared(FVector2D(Items[Index].Location), Center); };
	TArray<int32> Result = Order.FilterByPredicate([&](int32 Index)
	{
		return Items[Index].Kind == Kind && Items[Index].Delay <= 0.f && GetDistance(Index) <= FMath::Square(Radius);
	});
	Algo::SortBy(Result, GetDistance);
	return Result;
}

FTransform AMdlPartPile::Take(int32 Index)
{
	if (Hovered == Index)
	{
		SetHovered(INDEX_NONE);
	}

	FItem& Item = Items[Index];
	const FTransform Result(Item.Rotation, Item.Location, Scales[Item.Kind]);
	Item.bInPile = false;
	if (Item.bMoving)
	{
		Item.bMoving = false;
		Moving.RemoveSingle(Index);
	}
	Order.RemoveSingle(Index);
	WriteInstance(Item);
	bDirty = true;
	return Result;
}

void AMdlPartPile::Return(int32 Index, const FTransform& From, const FVector2D& Landing, float VelocityZ)
{
	FItem& Item = Items[Index];
	Item.Home = ClampHome(Landing);
	RandomizePose(Item);
	Item.Rank = NextRank++;
	Order.Add(Index);
	Release(Index, From, VelocityZ);
}

void AMdlPartPile::Restore(int32 Index, const FTransform& From)
{
	const int32 At = Algo::LowerBoundBy(Order, Items[Index].Rank, [this](int32 Other) { return Items[Other].Rank; });
	Order.Insert(Index, At);
	Release(Index, From, RestoreSpeedUp);
}

void AMdlPartPile::Release(int32 Index, const FTransform& From, float VelocityZ)
{
	FItem& Item = Items[Index];
	Item.bInPile = true;
	Item.Delay = 0.f;
	Item.VelocityZ = VelocityZ;
	Item.Location = From.GetLocation();
	Item.Rotation = From.GetRotation();
	if (!Item.bMoving)
	{
		Item.bMoving = true;
		Moving.Add(Index);
	}
	WriteInstance(Item);
	bDirty = true;
}

bool AMdlPartPile::IsAboutToLand(int32 Index, const FVector& Location) const
{
	const int32 Kind = Items[Index].Kind;
	const double Surface = GetRestHeight(Index, FVector2D(Location)) - RestExtents[Kind].Z;
	return Location.Z <= Surface + Kinds[Kind].Size.Size() * 0.5 + 1.0;
}

float AMdlPartPile::GetRestHeight(int32 Index, const FVector2D& Location) const
{
	const FVector& Extent = RestExtents[Items[Index].Kind];
	return Field.GetSupport(ClampHome(Location), 0.0, FVector2D(Extent.X, Extent.Y)) + Extent.Z;
}

void AMdlPartPile::SetHovered(int32 Index)
{
	Hovered = Index;
}

void AMdlPartPile::SetMagnifier(int32 Kind, const FVector2D& Center, double Radius)
{
	MagnifierKind = Radius > 0.0 ? Kind : INDEX_NONE;
	MagnifierCenter = Center;
	MagnifierRadius = Radius;
}

void AMdlPartPile::UpdateGlow()
{
	const float Pulse = bLastGlow ? 0.3f + 0.2f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.5f) : 0.f;
	for (const int32 Index : Order)
	{
		FItem& Item = Items[Index];
		float Glow = Pulse;
		if (Item.Kind == MagnifierKind && FVector2D::DistSquared(FVector2D(Item.Location), MagnifierCenter) <= FMath::Square(MagnifierRadius))
		{
			Glow = FMath::Max(Glow, 0.6f);
		}
		if (Index == Hovered)
		{
			Glow = 1.f;
		}
		// 바뀐 것만 다시 씀
		if (!FMath::IsNearlyEqual(Item.Glow, Glow, 0.01f))
		{
			Item.Glow = Glow;
			Meshes[Item.Kind]->SetCustomDataValue(Item.Instance, 0, Glow, true);
		}
	}
}

void AMdlPartPile::WriteInstance(const FItem& Item)
{
	const FVector Scale = Item.bInPile ? Scales[Item.Kind] : FVector::ZeroVector;
	Meshes[Item.Kind]->UpdateInstanceTransform(Item.Instance, FTransform(Item.Rotation, Item.Location, Scale), true, false, true);
}

void AMdlPartPile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDirty)
	{
		Settle();
	}
	UpdateGlow();

	const float Step = FMath::Min(DeltaSeconds, 0.033f);
	const float Blend = 1.f - FMath::Exp(-14.f * Step);
	for (int32 Index = Moving.Num() - 1; Index >= 0; --Index)
	{
		FItem& Item = Items[Moving[Index]];
		if (Item.Delay > 0.f)
		{
			Item.Delay -= Step;
			continue;
		}

		bool bLanded = false;
		if (Item.Location.Z < Item.TargetZ)
		{
			// 묻힌 위치에서 돌아온 부품은 위로 밀어 올림
			Item.Location.Z = FMath::Lerp(Item.Location.Z, static_cast<double>(Item.TargetZ), Blend);
			Item.VelocityZ = 0.f;
			bLanded = Item.TargetZ - Item.Location.Z < 0.02;
		}
		else
		{
			Item.VelocityZ -= PileGravity * Step;
			Item.Location.Z += Item.VelocityZ * Step;
			if (Item.Location.Z <= Item.TargetZ)
			{
				Item.Location.Z = Item.TargetZ;
				bLanded = Item.VelocityZ > -70.f;
				Item.VelocityZ *= -0.22f;
			}
		}

		const FQuat TargetRotation = GetTargetRotation(Item);
		Item.Location.X = FMath::Lerp(Item.Location.X, Item.Home.X, Blend);
		Item.Location.Y = FMath::Lerp(Item.Location.Y, Item.Home.Y, Blend);
		Item.Rotation = FQuat::Slerp(Item.Rotation, TargetRotation, Blend).GetNormalized();

		const bool bAligned = FVector2D::DistSquared(FVector2D(Item.Location), Item.Home) < 0.001
			&& Item.Rotation.AngularDistance(TargetRotation) < 0.01;
		if (bLanded)
		{
			Item.Location.Z = Item.TargetZ;
			Item.VelocityZ = 0.f;
		}
		if (bLanded && bAligned)
		{
			Item.Location = FVector(Item.Home, Item.TargetZ);
			Item.Rotation = TargetRotation;
			Item.bMoving = false;
		}
		WriteInstance(Item);
		if (!Item.bMoving)
		{
			Moving.RemoveAtSwap(Index);
		}
	}
}
