#include "MdlWorkbenchSet.h"

#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"

AMdlWorkbenchSet::AMdlWorkbenchSet()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Table = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Table"));
	Table->SetupAttachment(RootComponent);
	Table->SetCollisionProfileName(TEXT("BlockAll"));

	Stand = CreateDefaultSubobject<USpotLightComponent>(TEXT("Stand"));
	Stand->SetupAttachment(RootComponent);
	Stand->SetMobility(EComponentMobility::Movable);
	Stand->SetIntensityUnits(ELightUnits::Candelas);

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = SLS_SpecifiedCubemap;
	Sky->Cubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
}

void AMdlWorkbenchSet::Setup(double Radius, bool bSky, const FMdlLook& InLook)
{
	Look = InLook;
	Stand->SetLightColor(Look.StandColor);
	Sky->SetLightColor(Look.SkyColor);
	Table->SetStaticMesh(MdlVisual::LoadFurniture(TEXT("table")));
	MdlVisual::SetupMaterial(*Table);
	if (Table->GetStaticMesh() && Table->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine/")))
	{
		Table->SetRelativeLocation(FVector(0.0, 0.0, -5.0));
		Table->SetRelativeScale3D(FVector(8.0, 8.0, 0.1));
	}

	// 왼쪽 위 앞에서 비스듬히 비춤
	const FVector At(-0.9 * Radius, -1.4 * Radius, 3.2 * Radius);
	Stand->SetRelativeLocationAndRotation(At, (-At).Rotation());
	Stand->SetOuterConeAngle(50.f);
	Stand->SetInnerConeAngle(16.f);
	Stand->SetAttenuationRadius(static_cast<float>(At.Size() * 3.0));
	Stand->SetSourceRadius(static_cast<float>(Radius * Look.StandSoftness));
	StandIntensity = static_cast<float>(Look.StandLux * FMath::Square(At.Size() / 100.0));
	Sky->SetVisibility(bSky);
	SetEvening(0.f);
}

FVector2D AMdlWorkbenchSet::GetTableHalf() const
{
	return FVector2D(Table->Bounds.BoxExtent);
}

void AMdlWorkbenchSet::AimStand(const FVector& From, const FVector& Target, float Lux)
{
	const FVector Way = Target - From;
	Stand->SetRelativeLocationAndRotation(From, Way.Rotation());
	Stand->SetAttenuationRadius(static_cast<float>(Way.Size() * 3.0));
	StandIntensity = static_cast<float>(Lux * FMath::Square(Way.Size() / 100.0));
	SetEvening(0.f);
}

void AMdlWorkbenchSet::SetEvening(float Amount)
{
	Stand->SetIntensity(StandIntensity * FMath::Lerp(1.f, static_cast<float>(Look.EveningStand), Amount));
	Sky->SetIntensity(static_cast<float>(Look.SkyIntensity * FMath::Lerp(1.0, Look.EveningSky, static_cast<double>(Amount))));
}
