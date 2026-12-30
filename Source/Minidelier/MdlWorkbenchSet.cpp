#include "MdlWorkbenchSet.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MdlData.h"

AMdlWorkbenchSet::AMdlWorkbenchSet()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Table = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Table"));
	Table->SetupAttachment(RootComponent);
	Table->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Table->SetRelativeLocation(FVector(0.0, 0.0, -5.0));
	Table->SetRelativeScale3D(FVector(8.0, 8.0, 0.1));
	Table->SetCollisionProfileName(TEXT("BlockAll"));

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-52.0, 35.0, 0.0));
	Sun->SetIntensity(3.2f);
	Sun->SetLightColor(FLinearColor(1.f, 0.95f, 0.88f));
	// 좁은 작업대에 그림자 해상도를 집중
	Sun->DynamicShadowDistanceMovableLight = 700.f;
	Sun->DynamicShadowCascades = 2;

	USkyLightComponent* Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = SLS_SpecifiedCubemap;
	Sky->Cubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
	Sky->SetIntensity(1.0f);
}

void AMdlWorkbenchSet::BeginPlay()
{
	Super::BeginPlay();
	Table->CreateDynamicMaterialInstance(0, MdlVisual::GetPartMaterial())->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.16f, 0.16f, 0.17f));
}
