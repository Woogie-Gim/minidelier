#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class UStaticMesh;
class UMaterialInterface;

/** 부품 1종의 정의 */
struct FMdlPartDef
{
	FName Id;
	FString MeshPath;
	/** 메시 기준 크기(cm) */
	FVector Size = FVector::OneVector;
	/** 바닥에 놓였을 때의 자세 */
	FQuat Rest = FQuat::Identity;
	FLinearColor Color = FLinearColor::Gray;

	UStaticMesh* LoadMesh() const;
	/** 메시를 Size에 맞추는 배율 */
	FVector GetMeshScale(const UStaticMesh* Mesh) const;
	/** Rest 자세의 축 정렬 반크기 */
	FVector GetRestExtent() const;
	FLinearColor GetColor() const { return Color; }
};

/** 부품 1종의 집 조립 위치 */
struct FMdlHousePart
{
	struct FSupport
	{
		/** 받침 부품. 없으면 바닥 */
		FName On;
		double Drop = 0.0;
	};

	TArray<FTransform> Slots;
	/** 앞에 적힌 받침이 우선 */
	TArray<FSupport> Supports;
};

struct FMdlHouseDef
{
	double BaseRadius = 20.0;
	TMap<FName, FMdlHousePart> Parts;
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
	TArray<FName> PartIds;
	TArray<int32> Counts;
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
};

/** Content/Data의 JSON 묶음 */
struct MINIDELIER_API FMdlDatabase
{
	TArray<FMdlPartDef> Parts;
	TArray<FMdlStageDef> Stages;
	FMdlTuning Tuning;
	TArray<FMdlToolDef> Tools;
	TMap<FName, FMdlHouseDef> Houses;

	/** 실패하면 OutError에 원인 기록 */
	bool Load(FString& OutError);
	const FMdlPartDef* FindPart(FName Id) const;
	const FMdlToolDef* FindTool(FName Id) const;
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
	/** 부품용 재질. 없으면 엔진 기본 도형 재질 */
	UMaterialInterface* GetPartMaterial();
	/** 방향이 있는 상자와 반직선 교차. 맞으면 거리 반환 */
	bool RayBox(const FVector& Origin, const FVector& Dir, const FVector& Center, const FQuat& Rotation, const FVector& Extent, double& OutDistance);
}
