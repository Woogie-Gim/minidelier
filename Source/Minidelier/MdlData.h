#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class UStaticMesh;
class UStaticMeshComponent;

/** 부품 1종의 정의 */
struct FMdlPartDef
{
	FName Id;
	FString MeshPath;
	/** 메시 기준 크기(cm) */
	FVector Size = FVector::OneVector;
	/** 바닥에 놓였을 때의 자세 */
	FQuat Rest = FQuat::Identity;
	/** 서랍에 닿는 소리의 종류 */
	FName Sound = TEXT("wood");
	/** 함께 닫히는 짝 */
	FName Pair;
	/** 뒤집어야 보이는 표식. 표식이 있는 것끼리는 겉모습이 같음 */
	FName BackMark;
	/** 기계가 구별하지 못해 손으로만 넣는 부품 */
	bool bManual = false;

	UStaticMesh* LoadMesh() const;
	/** 메시를 Size에 맞추는 배율 */
	FVector GetMeshScale(const UStaticMesh* Mesh) const;
	/** Rest 자세의 축 정렬 반크기 */
	FVector GetRestExtent() const;
	/** 서랍과 견본에서의 자세. 표식이 있으면 뒷면이 위 */
	FQuat GetShownRest() const;
};

struct FMdlHouseDef
{
	/** 받침 밖에서 이 높이보다 높은 땅. 위에서 본 다각형 */
	struct FTerrain
	{
		double Height = 0.0;
		TArray<FVector2D> Points;
	};

	/** 받침 윗면 높이 */
	static constexpr double BaseTop = 0.6;

	FString BasePath;
	/** 완성하면 흐르는 물. 없으면 비움 */
	FString WaterPath;
	double BaseRadius = 20.0;
	TArray<FTerrain> Terrain;
	TMap<FName, TArray<FTransform>> Parts;

	double GetGround(const FVector2D& Location) const;
};

/** 화면의 빛과 색. stages.json의 look */
struct FMdlLook
{
	double Saturation = 1.0;
	/** 작업대 가운데의 밝기 */
	double StandLux = 5.0;
	double SkyIntensity = 2.2;
	FLinearColor StandColor = FLinearColor(1.f, 0.92f, 0.82f);
	FLinearColor SkyColor = FLinearColor(1.f, 0.94f, 0.86f);
	/** 광원 크기. 크면 그림자가 흐림 */
	double StandSoftness = 0.05;
	/** 집의 불을 켤 때 남기는 밝기 */
	double EveningStand = 0.55;
	double EveningSky = 0.7;
};

struct FMdlStageDef
{
	FName Id;
	FString NameKey;
	FString PostcardKey;
	/** 이 스테이지에서 새로 배우는 분류 규칙 */
	FString NewRule;
	/** 넘기면 도구가 조금씩 빨라지는 시간(분) */
	float AverageMinutes = 0.f;
	int32 Number = 1;
	int32 HouseSteps = 8;
	/** 쏟아지는 위치를 정하는 고정 씨앗 */
	int32 PileSeed = 1;
	/** 가장 멀리 본 카메라 거리와 가운데(x, y) */
	float ViewDistance = 305.f;
	FVector2D ViewFocus = FVector2D(12.0, -10.0);
	FVector2D HouseLocation = FVector2D(-6.0, -72.0);
	FVector2D PileCenter = FVector2D(-12.0, 12.0);
	FVector2D PileHalf = FVector2D(32.0, 48.0);
	int32 CabinetRows = 1;
	double CabinetPitch = 15.0;
	TArray<FName> PartIds;
	TArray<int32> Counts;

	int32 GetTotal() const;
};

/** 도구 1종의 강화 표 */
struct FMdlToolDef
{
	FName Id;
	FString NameKey;
	int32 UnlockStage = 1;
	/** 먼저 사야 하는 도구와 단계 */
	FName RequiredTool;
	int32 RequiredLevel = 0;
	TArray<int32> Costs;
	/** 단계별 효과. 비용보다 1개 많으면 첫 값은 사기 전 효과 */
	TArray<float> Values;

	float GetValue(int32 Level) const;
};

/** 손맛 수치 */
struct FMdlTuning
{
	float PitchStepSemitones = 0.5f;
	int32 PitchMaxSteps = 24;
	float StreakHoldSeconds = 8.f;
	float HoldStiffness = 420.f;
	float HoldDamping = 30.f;
	float BounceSpeedUp = 230.f;
	float BounceSpeedBack = 85.f;
	/** 조작이 없으면 자리를 비운 것으로 보는 시간 */
	float IdleSeconds = 30.f;
	/** 평균 시간을 넘긴 1분마다 더하는 도구 속도 */
	float BoostPerMinute = 0.05f;
	/** 남은 부품이 이 수 이하면 빛남 */
	int32 LastPartsGlow = 20;
	/** 집을 완성하면 부품 수에 곱해 주는 코인 */
	float ClearBonusRate = 0.f;
};

/** Content/Data의 JSON 묶음 */
struct MINIDELIER_API FMdlDatabase
{
	TArray<FMdlPartDef> Parts;
	TArray<FMdlStageDef> Stages;
	FMdlLook Look;
	FMdlTuning Tuning;
	TArray<FMdlToolDef> Tools;
	TMap<FName, FMdlHouseDef> Houses;

	/** 실패하면 OutError에 원인 기록 */
	bool Load(FString& OutError);
	const FMdlPartDef* FindPart(FName Id) const;
	/** 스테이지에 나오는 부품 */
	TArray<FMdlPartDef> GetStageParts(const FMdlStageDef& Stage) const;
	const FMdlToolDef* FindTool(FName Id) const;
	/** 스테이지를 완성하면 받는 코인. 쓸 곳이 없는 마지막 스테이지는 0 */
	int32 GetClearBonus(int32 StageIndex) const;
	/** 강화 전 한 번에 드는 개수 */
	int32 GetBaseHandCapacity() const;
	/** 강화 전 서랍에 넣는 간격(초) */
	float GetBaseDepositInterval() const;

private:
	bool LoadParts(const FJsonObject& Root, FString& OutError);
	bool LoadTools(const FJsonObject& Root, FString& OutError);
	bool LoadHouses(const FJsonObject& Root, FString& OutError);
};

/** strings_언어.csv 문구. 없는 키는 한국어, 그다음 키 이름으로 대체 */
class MINIDELIER_API FMdlStrings
{
public:
	static bool Load(const FString& Language);
	static FText Get(const FString& Key);
	static bool Contains(const FString& Key) { return Table.Contains(Key); }

private:
	static bool ReadFile(const FString& Language, TMap<FString, FString>& OutTable);
	static TMap<FString, FString> Table;
};

namespace MdlVisual
{
	/** 재질의 기본 도형별 값 번호 */
	enum EPrimitiveData { Night = 0, Glow = 1, Alert = 2 };

	/** 없으면 엔진 상자 */
	UStaticMesh* LoadMesh(const FString& Path);
	UStaticMesh* LoadFurniture(const TCHAR* Name);
	/** 엔진 기본 도형에만 회색 재질을 입힘 */
	void SetupMaterial(UStaticMeshComponent& Component);
	/** 방향이 있는 상자와 반직선 교차. 맞으면 거리 반환 */
	bool RayBox(const FVector& Origin, const FVector& Dir, const FVector& Center, const FQuat& Rotation, const FVector& Extent, double& OutDistance);
}
