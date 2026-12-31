#include "MdlWorkbenchSet.h"

#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "MdlData.h"

namespace
{
	/** 작업대 가운데의 밝기 */
	constexpr double StandLux = 5.6;
	constexpr float SkyIntensity = 1.0f;
}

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
	Stand->SetLightColor(FLinearColor(1.f, 0.88f, 0.73f));

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = SLS_SpecifiedCubemap;
	Sky->Cubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
	Sky->SetLightColor(FLinearColor(0.72f, 0.84f, 1.f));
	Sky->SetIntensity(SkyIntensity);
}

void AMdlWorkbenchSet::Setup(double Radius, bool bSky)
{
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
	Stand->SetSourceRadius(static_cast<float>(Radius * 0.12));
	StandIntensity = static_cast<float>(StandLux * FMath::Square(At.Size() / 100.0));
	Sky->SetVisibility(bSky);
	SetEvening(0.f);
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
	Stand->SetIntensity(StandIntensity * FMath::Lerp(1.f, 0.4f, Amount));
	Sky->SetIntensity(SkyIntensity * FMath::Lerp(1.f, 0.6f, Amount));
}
