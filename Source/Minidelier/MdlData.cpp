#include "MdlData.h"

#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FString DataPath(const FString& FileName)
	{
		return FPaths::ProjectContentDir() / TEXT("Data") / FileName;
	}

	TSharedPtr<FJsonObject> ReadJson(const FString& FileName, FString& OutError)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *DataPath(FileName)))
		{
			OutError = FString::Printf(TEXT("%s 읽기 실패"), *FileName);
			return nullptr;
		}

		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			OutError = FString::Printf(TEXT("%s 해석 실패: %s"), *FileName, *Reader->GetErrorMessage());
			return nullptr;
		}
		return Root;
	}

	bool ReadVector(const FJsonObject& Object, const TCHAR* Field, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object.TryGetArrayField(Field, Values) || Values->Num() != 3)
		{
			return false;
		}
		Out = FVector((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber(), (*Values)[2]->AsNumber());
		return true;
	}

	bool ReadVector2D(const FJsonObject& Object, const TCHAR* Field, FVector2D& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object.TryGetArrayField(Field, Values) || Values->Num() != 2)
		{
			return false;
		}
		Out = FVector2D((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber());
		return true;
	}

	void ReadColor(const FJsonObject& Object, const TCHAR* Field, FLinearColor& InOut)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (Object.TryGetArrayField(Field, Values) && Values->Num() == 3)
		{
			InOut = FLinearColor(static_cast<float>((*Values)[0]->AsNumber()), static_cast<float>((*Values)[1]->AsNumber()), static_cast<float>((*Values)[2]->AsNumber()));
		}
	}

	void ReadLook(const FJsonObject& Object, FMdlLook& Look)
	{
		Object.TryGetNumberField(TEXT("saturation"), Look.Saturation);
		Object.TryGetNumberField(TEXT("standLux"), Look.StandLux);
		Object.TryGetNumberField(TEXT("skyIntensity"), Look.SkyIntensity);
		Object.TryGetNumberField(TEXT("standSoftness"), Look.StandSoftness);
		Object.TryGetNumberField(TEXT("eveningStand"), Look.EveningStand);
		Object.TryGetNumberField(TEXT("eveningSky"), Look.EveningSky);
		ReadColor(Object, TEXT("standColor"), Look.StandColor);
		ReadColor(Object, TEXT("skyColor"), Look.SkyColor);
	}

	FName ReadName(const FJsonObject& Object, const TCHAR* Field)
	{
		FString Value;
		return Object.TryGetStringField(Field, Value) ? FName(*Value) : NAME_None;
	}

	void ReadFloat(const FJsonObject& Object, const TCHAR* Field, float& InOut)
	{
		double Value = 0.0;
		if (Object.TryGetNumberField(Field, Value))
		{
			InOut = static_cast<float>(Value);
		}
	}
}

UStaticMesh* FMdlPartDef::LoadMesh() const
{
	return MdlVisual::LoadMesh(MeshPath);
}

FVector FMdlPartDef::GetMeshScale(const UStaticMesh* Mesh) const
{
	const FVector MeshSize = Mesh ? Mesh->GetBoundingBox().GetSize() : FVector(100.0);
	return Size / MeshSize.ComponentMax(FVector(UE_KINDA_SMALL_NUMBER));
}

FVector FMdlPartDef::GetRestExtent() const
{
	return FBox(-Size * 0.5, Size * 0.5).TransformBy(FTransform(Rest)).GetExtent();
}

FQuat FMdlPartDef::GetShownRest() const
{
	return BackMark.IsNone() ? Rest : FQuat(FVector::ForwardVector, UE_DOUBLE_PI) * Rest;
}

double FMdlHouseDef::GetGround(const FVector2D& Location) const
{
	double Height = 0.0;
	for (const FTerrain& Area : Terrain)
	{
		bool bInside = false;
		for (int32 Index = 0, Last = Area.Points.Num() - 1; Index < Area.Points.Num(); Last = Index++)
		{
			const FVector2D& A = Area.Points[Index];
			const FVector2D& B = Area.Points[Last];
			if ((A.Y > Location.Y) != (B.Y > Location.Y) && Location.X < (B.X - A.X) * (Location.Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bInside = !bInside;
			}
		}
		Height = bInside ? FMath::Max(Height, Area.Height) : Height;
	}
	return BaseTop + Height;
}

int32 FMdlStageDef::GetTotal() const
{
	int32 Total = 0;
	for (const int32 Count : Counts)
	{
		Total += Count;
	}
	return Total;
}

bool FMdlDatabase::Load(FString& OutError)
{
	*this = FMdlDatabase();

	const TSharedPtr<FJsonObject> PartsRoot = ReadJson(TEXT("parts.json"), OutError);
	const TSharedPtr<FJsonObject> StagesRoot = PartsRoot ? ReadJson(TEXT("stages.json"), OutError) : nullptr;
	const TSharedPtr<FJsonObject> UpgradesRoot = StagesRoot ? ReadJson(TEXT("upgrades.json"), OutError) : nullptr;
	const TSharedPtr<FJsonObject> HousesRoot = UpgradesRoot ? ReadJson(TEXT("houses.json"), OutError) : nullptr;
	const TSharedPtr<FJsonObject> TuningRoot = HousesRoot ? ReadJson(TEXT("tuning.json"), OutError) : nullptr;
	if (!TuningRoot)
	{
		return false;
	}

	if (!LoadParts(*PartsRoot, OutError))
	{
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* StageValues = nullptr;
	if (!StagesRoot->TryGetArrayField(TEXT("stages"), StageValues) || StageValues->IsEmpty())
	{
		OutError = TEXT("stages.json에 stages 배열 없음");
		return false;
	}
	const TSharedPtr<FJsonObject>* LookObject = nullptr;
	if (StagesRoot->TryGetObjectField(TEXT("look"), LookObject))
	{
		ReadLook(**LookObject, Look);
	}
	for (const TSharedPtr<FJsonValue>& Value : *StageValues)
	{
		const TSharedPtr<FJsonObject> Object = Value->AsObject();
		FString Id;
		FMdlStageDef Stage;
		const TArray<TSharedPtr<FJsonValue>>* StageParts = nullptr;
		if (!Object || !Object->TryGetStringField(TEXT("id"), Id) || !Object->TryGetStringField(TEXT("nameKey"), Stage.NameKey)
			|| !Object->TryGetNumberField(TEXT("houseSteps"), Stage.HouseSteps) || !Object->TryGetArrayField(TEXT("parts"), StageParts))
		{
			OutError = FString::Printf(TEXT("stages.json 항목 오류: %s"), *Id);
			return false;
		}
		Stage.Id = FName(*Id);
		Stage.Number = Stages.Num() + 1;
		const TSharedPtr<FJsonObject>* CabinetObject = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Pile = nullptr;
		if (!Object->TryGetStringField(TEXT("postcardKey"), Stage.PostcardKey) || !Object->TryGetStringField(TEXT("rule"), Stage.NewRule))
		{
			OutError = FString::Printf(TEXT("stages.json %s의 엽서 또는 규칙 없음"), *Id);
			return false;
		}
		if (!ReadVector2D(*Object, TEXT("house"), Stage.HouseLocation) || !ReadVector2D(*Object, TEXT("viewFocus"), Stage.ViewFocus)
			|| !Object->TryGetArrayField(TEXT("pile"), Pile) || Pile->Num() != 4 || !Object->TryGetObjectField(TEXT("cabinet"), CabinetObject)
			|| !(*CabinetObject)->TryGetNumberField(TEXT("rows"), Stage.CabinetRows) || !(*CabinetObject)->TryGetNumberField(TEXT("pitch"), Stage.CabinetPitch)
			|| Stage.CabinetRows < 1)
		{
			OutError = FString::Printf(TEXT("stages.json %s의 작업대 배치 오류"), *Id);
			return false;
		}
		Stage.PileCenter = FVector2D((*Pile)[0]->AsNumber(), (*Pile)[1]->AsNumber());
		Stage.PileHalf = FVector2D((*Pile)[2]->AsNumber(), (*Pile)[3]->AsNumber());
		ReadFloat(*Object, TEXT("averageMinutes"), Stage.AverageMinutes);
		Object->TryGetNumberField(TEXT("pileSeed"), Stage.PileSeed);
		ReadFloat(*Object, TEXT("viewDistance"), Stage.ViewDistance);
		for (const TSharedPtr<FJsonValue>& PartValue : *StageParts)
		{
			const TSharedPtr<FJsonObject> PartObject = PartValue->AsObject();
			FString PartId;
			int32 Count = 0;
			if (!PartObject || !PartObject->TryGetStringField(TEXT("id"), PartId) || !PartObject->TryGetNumberField(TEXT("count"), Count)
				|| Count <= 0 || !FindPart(FName(*PartId)))
			{
				OutError = FString::Printf(TEXT("stages.json %s의 부품 오류: %s"), *Id, *PartId);
				return false;
			}
			Stage.PartIds.Add(FName(*PartId));
			Stage.Counts.Add(Count);
		}
		Stages.Add(MoveTemp(Stage));
	}

	// 수치만 있는 파일은 없는 항목에 기본값 사용
	ReadFloat(*TuningRoot, TEXT("pitchStepSemitones"), Tuning.PitchStepSemitones);
	TuningRoot->TryGetNumberField(TEXT("pitchMaxSteps"), Tuning.PitchMaxSteps);
	ReadFloat(*TuningRoot, TEXT("streakHoldSeconds"), Tuning.StreakHoldSeconds);
	ReadFloat(*TuningRoot, TEXT("holdStiffness"), Tuning.HoldStiffness);
	ReadFloat(*TuningRoot, TEXT("holdDamping"), Tuning.HoldDamping);
	ReadFloat(*TuningRoot, TEXT("bounceSpeedUp"), Tuning.BounceSpeedUp);
	ReadFloat(*TuningRoot, TEXT("bounceSpeedBack"), Tuning.BounceSpeedBack);
	ReadFloat(*TuningRoot, TEXT("idleSeconds"), Tuning.IdleSeconds);
	ReadFloat(*TuningRoot, TEXT("boostPerMinute"), Tuning.BoostPerMinute);
	TuningRoot->TryGetNumberField(TEXT("lastPartsGlow"), Tuning.LastPartsGlow);
	ReadFloat(*TuningRoot, TEXT("clearBonusRate"), Tuning.ClearBonusRate);
	return LoadTools(*UpgradesRoot, OutError) && LoadHouses(*HousesRoot, OutError);
}

bool FMdlDatabase::LoadParts(const FJsonObject& Root, FString& OutError)
{
	const TArray<TSharedPtr<FJsonValue>>* PartValues = nullptr;
	const TSharedPtr<FJsonObject>* SizeClasses = nullptr;
	if (!Root.TryGetArrayField(TEXT("parts"), PartValues) || !Root.TryGetObjectField(TEXT("sizeClasses"), SizeClasses))
	{
		OutError = TEXT("parts.json에 parts 또는 sizeClasses 없음");
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Value : *PartValues)
	{
		const TSharedPtr<FJsonObject> Object = Value->AsObject();
		FString Id;
		FMdlPartDef Part;
		FVector RestAngles = FVector::ZeroVector;
		if (!Object || !Object->TryGetStringField(TEXT("id"), Id) || !Object->TryGetStringField(TEXT("mesh"), Part.MeshPath)
			|| !ReadVector(*Object, TEXT("size"), Part.Size) || !ReadVector(*Object, TEXT("rest"), RestAngles))
		{
			OutError = FString::Printf(TEXT("parts.json 항목 오류: %s"), *Id);
			return false;
		}
		// 가장 긴 변은 소, 중, 대 중 하나
		FString SizeClass;
		double Longest = 0.0;
		if (!Object->TryGetStringField(TEXT("sizeClass"), SizeClass) || !(*SizeClasses)->TryGetNumberField(SizeClass, Longest)
			|| !FMath::IsNearlyEqual(Part.Size.GetMax(), Longest, 0.001))
		{
			OutError = FString::Printf(TEXT("parts.json %s의 크기가 sizeClass와 다름"), *Id);
			return false;
		}
		Part.Id = FName(*Id);
		Part.Rest = FRotator(RestAngles.X, RestAngles.Y, RestAngles.Z).Quaternion();
		Part.Sound = ReadName(*Object, TEXT("sound"));
		Part.Pair = ReadName(*Object, TEXT("pair"));
		Part.BackMark = ReadName(*Object, TEXT("backMark"));
		Object->TryGetBoolField(TEXT("manual"), Part.bManual);
		Parts.Add(MoveTemp(Part));
	}
	for (const FMdlPartDef& Part : Parts)
	{
		const FMdlPartDef* Other = Part.Pair.IsNone() ? nullptr : FindPart(Part.Pair);
		if (!Part.Pair.IsNone() && (!Other || Other->Pair != Part.Id))
		{
			OutError = FString::Printf(TEXT("parts.json %s의 짝이 서로 맞지 않음"), *Part.Id.ToString());
			return false;
		}
	}
	return true;
}

bool FMdlDatabase::LoadTools(const FJsonObject& Root, FString& OutError)
{
	const TArray<TSharedPtr<FJsonValue>>* ToolValues = nullptr;
	if (!Root.TryGetArrayField(TEXT("tools"), ToolValues))
	{
		OutError = TEXT("upgrades.json에 tools 배열 없음");
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Value : *ToolValues)
	{
		const TSharedPtr<FJsonObject> Object = Value->AsObject();
		FString Id;
		FMdlToolDef Tool;
		const TArray<TSharedPtr<FJsonValue>>* Costs = nullptr;
		if (!Object || !Object->TryGetStringField(TEXT("id"), Id) || !Object->TryGetNumberField(TEXT("unlockStage"), Tool.UnlockStage)
			|| !Object->TryGetArrayField(TEXT("costs"), Costs))
		{
			OutError = FString::Printf(TEXT("upgrades.json 항목 오류: %s"), *Id);
			return false;
		}
		Tool.Id = FName(*Id);
		Object->TryGetStringField(TEXT("nameKey"), Tool.NameKey);
		const TSharedPtr<FJsonObject>* Requires = nullptr;
		if (Object->TryGetObjectField(TEXT("requires"), Requires))
		{
			FString RequiredId;
			(*Requires)->TryGetStringField(TEXT("tool"), RequiredId);
			(*Requires)->TryGetNumberField(TEXT("level"), Tool.RequiredLevel);
			Tool.RequiredTool = FName(*RequiredId);
			// 표에서 먼저 나온 도구만 조건으로 쓸 수 있음
			const FMdlToolDef* Required = FindTool(Tool.RequiredTool);
			if (!Required || Tool.RequiredLevel < 1 || Tool.RequiredLevel > Required->Costs.Num())
			{
				OutError = FString::Printf(TEXT("upgrades.json %s의 requires 오류"), *Id);
				return false;
			}
		}
		for (const TSharedPtr<FJsonValue>& Cost : *Costs)
		{
			Tool.Costs.Add(static_cast<int32>(Cost->AsNumber()));
		}
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (Object->TryGetArrayField(TEXT("values"), Values))
		{
			for (const TSharedPtr<FJsonValue>& Effect : *Values)
			{
				Tool.Values.Add(static_cast<float>(Effect->AsNumber()));
			}
		}
		if (!Tool.Values.IsEmpty() && Tool.Values.Num() != Tool.Costs.Num() && Tool.Values.Num() != Tool.Costs.Num() + 1)
		{
			OutError = FString::Printf(TEXT("upgrades.json %s의 values 수가 costs와 맞지 않음"), *Id);
			return false;
		}
		Tools.Add(MoveTemp(Tool));
	}

	const FMdlToolDef* Palm = FindTool(TEXT("palm"));
	const FMdlToolDef* Tweezers = FindTool(TEXT("tweezers"));
	const FMdlToolDef* Magnet = FindTool(TEXT("magnet"));
	if (!Palm || Palm->Values.IsEmpty() || !Tweezers || Tweezers->Values.IsEmpty() || !Magnet || Magnet->Values.IsEmpty())
	{
		OutError = TEXT("upgrades.json의 palm, tweezers, magnet 값 없음");
		return false;
	}
	return true;
}

bool FMdlDatabase::LoadHouses(const FJsonObject& Root, FString& OutError)
{
	const TSharedPtr<FJsonObject>* HouseObjects = nullptr;
	if (!Root.TryGetObjectField(TEXT("houses"), HouseObjects))
	{
		OutError = TEXT("houses.json에 houses 없음");
		return false;
	}

	for (const FMdlStageDef& Stage : Stages)
	{
		const TSharedPtr<FJsonObject>* HouseObject = nullptr;
		const TSharedPtr<FJsonObject>* PartObjects = nullptr;
		FMdlHouseDef House;
		if (!(*HouseObjects)->TryGetObjectField(Stage.Id.ToString(), HouseObject) || !(*HouseObject)->TryGetObjectField(TEXT("parts"), PartObjects)
			|| !(*HouseObject)->TryGetNumberField(TEXT("baseRadius"), House.BaseRadius))
		{
			OutError = FString::Printf(TEXT("houses.json에 %s 배치 없음"), *Stage.Id.ToString());
			return false;
		}

		for (int32 Index = 0; Index < Stage.PartIds.Num(); ++Index)
		{
			const FName PartId = Stage.PartIds[Index];
			const TArray<TSharedPtr<FJsonValue>>* Slots = nullptr;
			// 모든 부품에 집 자리가 있어야 함
			if (!(*PartObjects)->TryGetArrayField(PartId.ToString(), Slots) || Slots->Num() != Stage.Counts[Index])
			{
				OutError = FString::Printf(TEXT("houses.json %s의 %s 자리 수가 부품 수와 다름"), *Stage.Id.ToString(), *PartId.ToString());
				return false;
			}

			TArray<FTransform>& Part = House.Parts.Add(PartId);
			for (const TSharedPtr<FJsonValue>& SlotValue : *Slots)
			{
				const TArray<TSharedPtr<FJsonValue>>& Slot = SlotValue->AsArray();
				if (Slot.Num() != 6)
				{
					OutError = FString::Printf(TEXT("houses.json %s의 %s 자리 형식 오류"), *Stage.Id.ToString(), *PartId.ToString());
					return false;
				}
				Part.Emplace(
					FRotator(Slot[3]->AsNumber(), Slot[4]->AsNumber(), Slot[5]->AsNumber()),
					FVector(Slot[0]->AsNumber(), Slot[1]->AsNumber(), Slot[2]->AsNumber()));
			}
		}

		(*HouseObject)->TryGetStringField(TEXT("base"), House.BasePath);
		(*HouseObject)->TryGetStringField(TEXT("water"), House.WaterPath);
		const TArray<TSharedPtr<FJsonValue>>* Areas = nullptr;
		if ((*HouseObject)->TryGetArrayField(TEXT("terrain"), Areas))
		{
			for (const TSharedPtr<FJsonValue>& AreaValue : *Areas)
			{
				FMdlHouseDef::FTerrain& Area = House.Terrain.AddDefaulted_GetRef();
				const TSharedPtr<FJsonObject> AreaObject = AreaValue->AsObject();
				AreaObject->TryGetNumberField(TEXT("height"), Area.Height);
				for (const TSharedPtr<FJsonValue>& Point : AreaObject->GetArrayField(TEXT("points")))
				{
					Area.Points.Emplace(Point->AsArray()[0]->AsNumber(), Point->AsArray()[1]->AsNumber());
				}
			}
		}
		Houses.Add(Stage.Id, MoveTemp(House));
	}
	return true;
}

float FMdlToolDef::GetValue(int32 Level) const
{
	const int32 Index = Values.Num() > Costs.Num() ? Level : Level - 1;
	return Values.IsValidIndex(Index) ? Values[Index] : 0.f;
}

const FMdlToolDef* FMdlDatabase::FindTool(FName Id) const
{
	return Tools.FindByPredicate([Id](const FMdlToolDef& Tool) { return Tool.Id == Id; });
}

int32 FMdlDatabase::GetClearBonus(int32 StageIndex) const
{
	return Stages.IsValidIndex(StageIndex + 1) && StageIndex >= 0 ? FMath::RoundToInt32(Stages[StageIndex].GetTotal() * Tuning.ClearBonusRate) : 0;
}

int32 FMdlDatabase::GetBaseHandCapacity() const
{
	const FMdlToolDef* Palm = FindTool(TEXT("palm"));
	return Palm ? FMath::RoundToInt32(Palm->GetValue(0)) : 1;
}

float FMdlDatabase::GetBaseDepositInterval() const
{
	const FMdlToolDef* Tweezers = FindTool(TEXT("tweezers"));
	return Tweezers ? Tweezers->GetValue(0) : 0.35f;
}

TArray<FMdlPartDef> FMdlDatabase::GetStageParts(const FMdlStageDef& Stage) const
{
	TArray<FMdlPartDef> Result;
	for (const FName PartId : Stage.PartIds)
	{
		Result.Add(*FindPart(PartId));
	}
	return Result;
}

const FMdlPartDef* FMdlDatabase::FindPart(FName Id) const
{
	return Parts.FindByPredicate([Id](const FMdlPartDef& Part) { return Part.Id == Id; });
}

TMap<FString, FString> FMdlStrings::Table;

bool FMdlStrings::ReadFile(const FString& Language, TMap<FString, FString>& OutTable)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *DataPath(FString::Printf(TEXT("strings_%s.csv"), *Language))))
	{
		return false;
	}

	const FCsvParser Parser(Text);
	const FCsvParser::FRows& Rows = Parser.GetRows();
	// 첫 줄은 제목
	for (int32 Index = 1; Index < Rows.Num(); ++Index)
	{
		if (Rows[Index].Num() >= 2)
		{
			OutTable.Add(Rows[Index][0], Rows[Index][1]);
		}
	}
	return true;
}

bool FMdlStrings::Load(const FString& Language)
{
	Table.Reset();
	const bool bBase = ReadFile(TEXT("ko"), Table);
	return Language == TEXT("ko") ? bBase : ReadFile(Language, Table);
}

FText FMdlStrings::Get(const FString& Key)
{
	const FString* Found = Table.Find(Key);
	return FText::FromString(Found ? *Found : Key);
}

UStaticMesh* MdlVisual::LoadMesh(const FString& Path)
{
	UStaticMesh* Mesh = Path.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	return Mesh ? Mesh : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
}

UStaticMesh* MdlVisual::LoadFurniture(const TCHAR* Name)
{
	return LoadMesh(FString::Printf(TEXT("/Game/Furniture/SM_%s.SM_%s"), Name, Name));
}

void MdlVisual::SetupMaterial(UStaticMeshComponent& Component)
{
	const UStaticMesh* Mesh = Component.GetStaticMesh();
	if (!Mesh || !Mesh->GetPathName().StartsWith(TEXT("/Engine/")))
	{
		return;
	}
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_MdlPart.M_MdlPart"));
	Component.CreateDynamicMaterialInstance(0, Material ? Material : LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.33f, 0.3f));
}

bool MdlVisual::RayBox(const FVector& Origin, const FVector& Dir, const FVector& Center, const FQuat& Rotation, const FVector& Extent, double& OutDistance)
{
	const FVector O = Rotation.UnrotateVector(Origin - Center);
	const FVector D = Rotation.UnrotateVector(Dir);
	double Near = 0.0;
	double Far = UE_BIG_NUMBER;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		if (FMath::Abs(D[Axis]) < UE_DOUBLE_SMALL_NUMBER)
		{
			if (FMath::Abs(O[Axis]) > Extent[Axis])
			{
				return false;
			}
			continue;
		}
		const double A = (-Extent[Axis] - O[Axis]) / D[Axis];
		const double B = (Extent[Axis] - O[Axis]) / D[Axis];
		Near = FMath::Max(Near, FMath::Min(A, B));
		Far = FMath::Min(Far, FMath::Max(A, B));
	}
	OutDistance = Near;
	return Near <= Far;
}
