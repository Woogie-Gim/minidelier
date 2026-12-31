#include "MdlGameMode.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MdlDrawerCabinet.h"
#include "MdlHouse.h"
#include "MdlHud.h"
#include "MdlMusic.h"
#include "MdlPartPile.h"
#include "MdlSaveGame.h"
#include "MdlSettings.h"
#include "MdlShowcase.h"
#include "MdlWorkbenchPawn.h"
#include "MdlWorkbenchSet.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogMdl, Log, All);

namespace
{
	const FVector TrayHalf(11.0, 13.0, 1.8);
	/** 집마다 불이 켜질 때의 음 */
	constexpr float LightNotes[] = { 0.f, 2.f, 4.f, 7.f, 9.f, 12.f, 14.f };
	constexpr float SorterFlight = 0.8f;
	const FVector ShowcaseLocation(4000.0, 0.0, 0.0);
}

#if !UE_BUILD_SHIPPING
namespace
{
	AMdlGameMode* GetMode(UWorld* World)
	{
		AMdlGameMode* Mode = World ? World->GetAuthGameMode<AMdlGameMode>() : nullptr;
		return Mode && Mode->IsReady() ? Mode : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs ToolCommand(
		TEXT("Mdl.Tool"),
		TEXT("도구 단계 시험. Mdl.Tool palm|tweezers|magnet 단계"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AMdlGameMode* Mode = GetMode(World);
			if (Mode && Args.Num() == 2)
			{
				Mode->SetToolLevel(FName(*Args[0]), FCString::Atoi(*Args[1]));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CoinsCommand(
		TEXT("Mdl.Coins"),
		TEXT("코인 시험. Mdl.Coins 개수"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AMdlGameMode* Mode = GetMode(World);
			if (Mode && Args.Num() == 1)
			{
				Mode->GetSession().SetCoins(FCString::Atoi(*Args[0]));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs StageCommand(
		TEXT("Mdl.Stage"),
		TEXT("스테이지 이동. 코인과 도구는 유지. Mdl.Stage 번호"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AMdlGameMode* Mode = GetMode(World);
			if (Mode && Args.Num() == 1)
			{
				Mode->GoToStage(FCString::Atoi(*Args[0]) - 1);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ResetCommand(
		TEXT("Mdl.Reset"),
		TEXT("저장을 지우고 처음부터 시작"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (AMdlGameMode* Mode = GetMode(World))
			{
				Mode->ResetProgress();
			}
		}));
}
#endif

AMdlGameMode::AMdlGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AMdlWorkbenchPawn::StaticClass();
	HUDClass = AMdlHud::StaticClass();
}

void AMdlGameMode::StartPlay()
{
	FMdlStrings::Load(TEXT("ko"));
	FMdlSettings::Load();

	FString Error;
	if (!Database.Load(Error))
	{
		UE_LOG(LogMdl, Error, TEXT("데이터 읽기 실패: %s"), *Error);
		Super::StartPlay();
		return;
	}

	const TCHAR* CommandLine = FCommandLine::Get();
	int32 BenchParts = 0;
	int32 StartStage = 0;
#if !UE_BUILD_SHIPPING
	bAutoRun = FParse::Param(CommandLine, TEXT("MdlAuto"));
	bAutoView = FParse::Param(CommandLine, TEXT("MdlView"));
	FParse::Value(CommandLine, TEXT("MdlBench="), BenchParts);
	if (bAutoRun)
	{
		// 점검이 실제 저장을 건드리지 않게 분리
		SaveSlot = TEXT("MdlAuto");
		FParse::Value(CommandLine, TEXT("MdlSlot="), SaveSlot);
		static bool bFresh = FParse::Param(CommandLine, TEXT("MdlFresh"));
		if (bFresh)
		{
			UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
			FParse::Value(CommandLine, TEXT("MdlStage="), StartStage);
			bFresh = false;
		}
		FParse::Value(CommandLine, TEXT("MdlSpeed="), AutoSpeed);
		UGameplayStatics::SetGlobalTimeDilation(this, AutoSpeed);
	}
	if (BenchParts > 0)
	{
		SaveSlot.Reset();
		FParse::Value(CommandLine, TEXT("MdlStage="), StartStage);
	}
#endif

	const UMdlSaveGame* Save = SaveSlot.IsEmpty() ? nullptr : Cast<UMdlSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (Save)
	{
		StageIndex = FMath::Max(0, Database.Stages.IndexOfByPredicate([Save](const FMdlStageDef& Def) { return Def.Id == Save->StageId; }));
	}
	else if (Database.Stages.IsValidIndex(StartStage - 1))
	{
		StageIndex = StartStage - 1;
	}

	const FMdlStageDef& Stage = GetStage();
	Kinds = Database.GetStageParts(Stage);

	TArray<int32> Counts = Stage.Counts;
#if !UE_BUILD_SHIPPING
	if (BenchParts > 0)
	{
		int32 StageParts = 0;
		for (const int32 Count : Counts)
		{
			StageParts += Count;
		}
		// 스테이지 수량과 다르면 종류 수는 그대로 두고 수량만 바꿈
		for (int32 Kind = 0; Kind < Counts.Num() && StageParts != BenchParts; ++Kind)
		{
			Counts[Kind] = BenchParts / Counts.Num() + (Kind < BenchParts % Counts.Num() ? 1 : 0);
		}
		Benchmark.Start(BenchParts);
		if (FParse::Param(CommandLine, TEXT("MdlMax")))
		{
			for (const FMdlToolDef* Tool : GetShopTools())
			{
				Upgrades.SetLevel(*Tool, Tool->Costs.Num());
			}
		}
	}
#endif

	Session.Init(Counts, Database.GetBaseHandCapacity(), Stage.HouseSteps, MakeRules());
	if (Save)
	{
		Save->Read(Database, Stage, Session, Upgrades);
		UE_LOG(LogMdl, Display, TEXT("이어 하기: 스테이지 %d, 남은 %d, 코인 %d"), Stage.Number, Session.GetRemaining(), Session.GetCoins());
	}
	ApplyUpgrades();
#if !UE_BUILD_SHIPPING
	int32 TestHand = 0;
	if (FParse::Value(CommandLine, TEXT("MdlHand="), TestHand))
	{
		Session.SetHandCapacity(TestHand);
	}
#endif

#if !UE_BUILD_SHIPPING
	int32 LeftPerKind = 0;
	if (!Save && FParse::Value(CommandLine, TEXT("MdlLeft="), LeftPerKind))
	{
		// 끝부분 점검. 종류마다 몇 개씩만 남김
		TArray<int32> Filled;
		for (const int32 Count : Counts)
		{
			Filled.Add(FMath::Max(0, Count - LeftPerKind));
		}
		Session.Restore(Filled, 0);
	}
#endif

	TArray<int32> InPile;
	TArray<int32> DoneKinds;
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		InPile.Add(Session.GetInPile(Kind));
		if (Session.IsKindComplete(Kind))
		{
			DoneKinds.Add(Kind);
		}
	}

	TArray<FString> SoundNames = { TEXT("pick"), TEXT("wrong"), TEXT("nudge"), TEXT("drop"), TEXT("flip"), TEXT("close"), TEXT("build"), TEXT("step"), TEXT("complete"),
		TEXT("postcard"), TEXT("gift"), TEXT("buy"), TEXT("tray"), TEXT("sorter"), TEXT("light"), TEXT("waterfall") };
	for (const FMdlPartDef& Kind : Kinds)
	{
		SoundNames.AddUnique(TEXT("place_") + Kind.Sound.ToString());
	}
	for (const FString& Name : SoundNames)
	{
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/sfx_%s.sfx_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Sounds.Add(FName(*Name), Sound);
		}
	}

	UWorld* World = GetWorld();
	Bench = World->SpawnActor<AMdlWorkbenchSet>();
	Bench->Setup(Stage.ViewDistance * 0.3, true, Database.Look);
	Pile = World->SpawnActor<AMdlPartPile>();
	Pile->Build(Kinds, InPile, Stage.PileSeed, Stage.PileCenter, Stage.PileHalf);
	Cabinet = World->SpawnActor<AMdlDrawerCabinet>();
	Cabinet->Build(Kinds, Counts, Stage.CabinetRows, Stage.CabinetPitch);
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		if (Session.GetDeposited(Kind) > 0)
		{
			Cabinet->Fill(Kind, Session.GetDeposited(Kind), Session.IsKindComplete(Kind));
		}
	}
	Cabinet->OnDrawerClosed.AddUObject(this, &AMdlGameMode::HandleDrawerClosed);
	House = World->SpawnActor<AMdlHouse>(FVector(Stage.HouseLocation, 0.0), FRotator::ZeroRotator);
	House->Build(Kinds, Database.Houses.FindChecked(Stage.Id));
	House->Restore(DoneKinds, Session.GetHouseStep());
	bFinished = bTourDone = Session.IsStageComplete();
	HouseLight = bFinished ? 1.f : 0.f;
	House->SetLight(HouseLight);
	Bench->SetEvening(HouseLight);
	TrayProp = AddProp(TEXT("tool_tray"), GetTrayLocation());
	SorterProp = AddProp(TEXT("tool_autosorter"), FVector(6.0, Stage.HouseLocation.Y - Database.Houses.FindChecked(Stage.Id).BaseRadius - 18.0, 0.0));
	ApplyUpgrades();
	// 열 때 끊기지 않게 미리 만들어 숨겨 둠
	Showcase = World->SpawnActor<AMdlShowcase>(ShowcaseLocation, FRotator::ZeroRotator);
	Showcase->Build(Database, StageIndex + 1);
	Showcase->SetShown(false);
	Showcase->OnLight.AddLambda([this](int32 Index) { PlaySfx(TEXT("light"), FMath::Pow(2.f, LightNotes[Index % 7] / 12.f)); });
	Music = NewObject<UMdlMusic>(this);
	Music->Start(Stage.Number - 1);
	House->OnPartPlaced.AddUObject(this, &AMdlGameMode::HandlePartPlaced);
	House->OnStepFinished.AddUObject(this, &AMdlGameMode::HandleStepFinished);
	Pace.Init(Save ? Save->ActiveSeconds : 0.f, Stage.AverageMinutes, Database.Tuning.IdleSeconds, Database.Tuning.BoostPerMinute);
	bReady = true;

	// 엽서를 도입하기 전 저장은 진행한 흔적이 있으면 본 것으로 처리
	bIntroSeen = BenchParts > 0 || (Save && (Save->bIntroSeen || Session.GetRemaining() < Session.GetTotal()));
	if (bIntroSeen)
	{
		BeginPlayStage();
	}
	else
	{
		Screen = EMdlScreen::Postcard;
	}

	Super::StartPlay();
	if (!bIntroSeen)
	{
		// 움직이기 전의 더미는 보이지 않음. BeginPlay가 틱을 다시 켜므로 그 뒤에 끔
		Pile->SetActorTickEnabled(false);
	}
}

void AMdlGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveProgress();
	Super::EndPlay(Reason);
}

void AMdlGameMode::BeginPlayStage()
{
	Screen = EMdlScreen::None;
	bIntroSeen = true;
	Pile->SetActorTickEnabled(true);
}

void AMdlGameMode::CloseScreen()
{
	if (Screen == EMdlScreen::Postcard && !GetGiftTools().IsEmpty())
	{
		Screen = EMdlScreen::Gift;
		PlaySfx(TEXT("gift"));
		return;
	}
	if (Screen == EMdlScreen::Postcard || Screen == EMdlScreen::Gift)
	{
		// 첫 단계가 무료인 도구는 받자마자 사용
		for (const FMdlToolDef* Tool : GetGiftTools())
		{
			if (Tool->Costs[0] == 0 && Upgrades.GetLevel(Tool->Id) == 0)
			{
				BuyTool(Tool->Id);
			}
		}
		PlaySfx(TEXT("postcard"));
		BeginPlayStage();
		SaveProgress();
		return;
	}
	if (Screen == EMdlScreen::Ending)
	{
		// 저장은 그대로 두어 완성한 집을 다시 볼 수 있음
		Screen = EMdlScreen::Showcase;
		return;
	}
	Screen = EMdlScreen::None;
}

void AMdlGameMode::OpenShowcase()
{
	if (!bFinished || Screen != EMdlScreen::None)
	{
		return;
	}
	Showcase->SetShown(true);
	Showcase->StartLights(!HasNextStage());
	Screen = EMdlScreen::Showcase;
	PlaySfx(TEXT("postcard"));
}

void AMdlGameMode::LeaveShowcase()
{
	if (Screen != EMdlScreen::Showcase)
	{
		return;
	}
	if (HasNextStage())
	{
		GoToStage(StageIndex + 1);
	}
	else if (Showcase->IsDone())
	{
		Screen = EMdlScreen::Ending;
		PlaySfx(TEXT("postcard"));
	}
}

void AMdlGameMode::SetShopOpen(bool bOpen)
{
	if (bReady && Screen == (bOpen ? EMdlScreen::None : EMdlScreen::Shop))
	{
		Screen = bOpen ? EMdlScreen::Shop : EMdlScreen::None;
	}
}

FVector2D AMdlGameMode::GetTableHalf() const
{
	return Bench->GetTableHalf();
}

void AMdlGameMode::TogglePause()
{
	if (!bReady)
	{
		return;
	}
	if (Screen == EMdlScreen::None)
	{
		Screen = EMdlScreen::Pause;
	}
	else if (Screen == EMdlScreen::Pause || Screen == EMdlScreen::Shop)
	{
		Screen = EMdlScreen::None;
	}
}

void AMdlGameMode::QuitGame()
{
	// 저장은 EndPlay에서
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}

TArray<const FMdlToolDef*> AMdlGameMode::GetGiftTools() const
{
	const int32 Number = GetStage().Number;
	return Number > 1 ? GetShopTools().FilterByPredicate([Number](const FMdlToolDef* Tool) { return Tool->UnlockStage == Number; }) : TArray<const FMdlToolDef*>();
}

float AMdlGameMode::GetToolValue(FName Id) const
{
	const FMdlToolDef* Tool = Database.FindTool(Id);
	return Tool ? Tool->GetValue(Upgrades.GetLevel(Id)) : 0.f;
}

TArray<const FMdlToolDef*> AMdlGameMode::GetShopTools() const
{
	TArray<const FMdlToolDef*> Result;
	for (const TCHAR* Id : { TEXT("palm"), TEXT("tweezers"), TEXT("magnet"), TEXT("magnifier"), TEXT("tray"), TEXT("autosorter") })
	{
		if (const FMdlToolDef* Tool = Database.FindTool(Id))
		{
			Result.Add(Tool);
		}
	}
	return Result;
}

FText AMdlGameMode::GetToolName(FName Id) const
{
	const FMdlToolDef* Tool = Database.FindTool(Id);
	return FMdlStrings::Get(Tool ? Tool->NameKey : Id.ToString());
}

bool AMdlGameMode::CanBuyAny() const
{
	return GetShopTools().ContainsByPredicate([this](const FMdlToolDef* Tool) { return GetOffer(*Tool).CanBuy(); });
}

bool AMdlGameMode::BuyTool(FName Id)
{
	const FMdlToolDef* Tool = Database.FindTool(Id);
	int32 Coins = Session.GetCoins();
	if (!bReady || !Tool || !Upgrades.TryBuy(*Tool, GetStage().Number, Coins))
	{
		return false;
	}
	Session.SetCoins(Coins);
	ApplyUpgrades();
	PlaySfx(TEXT("buy"));
	return true;
}

void AMdlGameMode::ApplyUpgrades()
{
	Session.SetHandCapacity(FMath::RoundToInt32(GetToolValue(TEXT("palm"))));
	Session.SetMixLimit(FMath::RoundToInt32(GetToolValue(TEXT("tray"))));
	if (TrayProp)
	{
		TrayProp->SetVisibility(HasTray());
	}
	if (SorterProp)
	{
		SorterProp->SetVisibility(GetSorterRate() > 0.f);
	}
}

TArray<FMdlKindRule> AMdlGameMode::MakeRules() const
{
	return FMdlSortRules::Make(Kinds);
}

UStaticMeshComponent* AMdlGameMode::AddProp(const TCHAR* Name, const FVector& Location)
{
	UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(Bench);
	Prop->SetStaticMesh(MdlVisual::LoadFurniture(Name));
	Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Prop->SetupAttachment(Bench->GetRootComponent());
	Prop->SetRelativeLocation(Location);
	Prop->RegisterComponent();
	return Prop;
}

FVector AMdlGameMode::GetTrayLocation() const
{
	const FMdlStageDef& Stage = GetStage();
	return FVector(6.0, Stage.PileCenter.Y + Stage.PileHalf.Y + 20.0, 0.0);
}

bool AMdlGameMode::HasTray() const
{
	return GetToolValue(TEXT("tray")) > 0.f;
}

bool AMdlGameMode::TraceTray(const FVector& Origin, const FVector& Dir) const
{
	double Distance = 0.0;
	return HasTray() && MdlVisual::RayBox(Origin, Dir, GetTrayLocation() + FVector(0.0, 0.0, TrayHalf.Z), FQuat::Identity, TrayHalf, Distance);
}

void AMdlGameMode::SetTrayHovered(bool bHovered)
{
	TrayProp->SetCustomPrimitiveDataFloat(MdlVisual::Glow, bHovered ? 0.7f : 0.f);
}

void AMdlGameMode::StorePart(int32 Kind, const FTransform& From, EMdlDepositResult Result, float FlightTime)
{
	Cabinet->Receive(Kind, From, FlightTime);
	if (Result == EMdlDepositResult::KindCompleted || Result == EMdlDepositResult::StageCompleted)
	{
		// 짝이 있으면 둘이 함께 닫힘
		Cabinet->Close(Kind);
		if (Session.GetPartner(Kind) != INDEX_NONE)
		{
			Cabinet->Close(Session.GetPartner(Kind));
		}
	}
}

void AMdlGameMode::TickSorter(float DeltaSeconds)
{
	const float Rate = GetSorterRate();
	// 자리를 비운 동안에는 쉼
	if (Rate <= 0.f || Pace.IsIdle())
	{
		return;
	}
	SorterCharge += DeltaSeconds * Rate / 60.f;
	while (SorterCharge >= 1.f)
	{
		SorterCharge -= 1.f;
		TArray<int32> Choices;
		for (int32 Kind = 0; Kind < Session.GetNumKinds(); ++Kind)
		{
			if (Session.CanAutoSort(Kind) && Pile->FindTopmost(Kind) != INDEX_NONE)
			{
				Choices.Add(Kind);
			}
		}
		if (Choices.IsEmpty())
		{
			return;
		}
		const int32 Kind = Choices[FMath::RandHelper(Choices.Num())];
		const FTransform From = Pile->Take(Pile->FindTopmost(Kind));
		StorePart(Kind, From, Session.AutoSort(Kind), SorterFlight);
		++SorterMoved;
		PlaySfx(TEXT("sorter"), FMath::FRandRange(0.95f, 1.05f), 0.6f);
	}
}

void AMdlGameMode::TickHouseLight(float DeltaSeconds)
{
	if (bFinished && HouseLight < 1.f)
	{
		HouseLight = FMath::Min(1.f, HouseLight + DeltaSeconds / 2.f);
		House->SetLight(HouseLight);
		Bench->SetEvening(HouseLight);
	}
	if (bFinished && House->HasWater() && !Waterfall && Sounds.Contains(TEXT("waterfall")))
	{
		Waterfall = UGameplayStatics::SpawnSound2D(this, Sounds[TEXT("waterfall")], 0.5f, 1.f, 0.f, nullptr, false, false);
	}
	if (Waterfall)
	{
		Waterfall->SetVolumeMultiplier(FMath::Max(0.001f, 0.5f * HouseLight * FMdlSettings::GetVolume()));
	}
}

#if !UE_BUILD_SHIPPING
void AMdlGameMode::SetToolLevel(FName Id, int32 Level)
{
	if (const FMdlToolDef* Tool = Database.FindTool(Id))
	{
		Upgrades.SetLevel(*Tool, Level);
		ApplyUpgrades();
	}
}
#endif

void AMdlGameMode::SaveProgress(int32 NextStage)
{
	if (!bReady || SaveSlot.IsEmpty())
	{
		return;
	}
	UMdlSaveGame* Save = NewObject<UMdlSaveGame>();
	Save->Write(GetStage(), Session, Upgrades);
	Save->bIntroSeen = bIntroSeen;
	Save->ActiveSeconds = Pace.GetActiveSeconds();
	if (NextStage != INDEX_NONE)
	{
		Save->StageId = Database.Stages[NextStage].Id;
		Save->Deposited.Reset();
		Save->bIntroSeen = false;
		Save->ActiveSeconds = 0.f;
	}
	if (!UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0))
	{
		UE_LOG(LogMdl, Error, TEXT("저장 실패"));
	}
}

void AMdlGameMode::GoToStage(int32 Index)
{
	if (Database.Stages.IsValidIndex(Index))
	{
		SaveProgress(Index);
		Reload();
	}
}

void AMdlGameMode::ResetProgress()
{
	UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
	Reload();
}

void AMdlGameMode::Reload()
{
	// 떠나는 스테이지의 진행으로 덮어쓰지 않음
	SaveSlot.Reset();
	if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		Controller->RestartLevel();
	}
}

void AMdlGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bReady && !IsScreenOpen() && !Session.IsStageComplete())
	{
		Pace.Tick(DeltaSeconds, bActed);
		Pile->SetLastGlow(Session.GetRemaining() <= Database.Tuning.LastPartsGlow);
	}
	bActed = false;
	if (bReady)
	{
		if (!IsScreenOpen() && !Session.IsStageComplete() && !Benchmark.IsRunning())
		{
			TickSorter(DeltaSeconds);
		}
		TickHouseLight(DeltaSeconds);
		Music->Tick(DeltaSeconds, bFinished ? 1.f : static_cast<float>(Session.GetHouseStep()) / Session.GetHouseSteps());
	}
	if (bReady && Benchmark.IsRunning())
	{
		Benchmark.Tick(*this);
	}
#if !UE_BUILD_SHIPPING
	if (bReady && bAutoRun)
	{
		TickAutoRun();
	}
#endif
}

#if !UE_BUILD_SHIPPING
void AMdlGameMode::TickAutoRun()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const int32 Number = GetStage().Number;
	const auto Shoot = [this, Number](const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("AutoRun") / FString::Printf(TEXT("%s_s%d_%s.png"), *SaveSlot, Number, *Name), true, false);
	};
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	AMdlWorkbenchPawn* Pawn = Controller ? Cast<AMdlWorkbenchPawn>(Controller->GetPawn()) : nullptr;
	if (Pawn)
	{
		Pawn->SetAutoPlay(Now > 5.f && !IsScreenOpen() && !bAutoView);
	}

	AMdlHud* Hud = Controller ? Cast<AMdlHud>(Controller->GetHUD()) : nullptr;

	// 엽서와 선물은 화면을 저장한 뒤 실제 버튼을 누름
	if (Hud && (Screen == EMdlScreen::Postcard || Screen == EMdlScreen::Gift))
	{
		const bool bPostcard = Screen == EMdlScreen::Postcard;
		if (Now > AutoIntroTime + AutoSpeed)
		{
			AutoIntroTime = Now;
			if (AutoIntroStep++ % 2 == 0)
			{
				Shoot(bPostcard ? TEXT("postcard") : TEXT("gift"));
			}
			else
			{
				Hud->ClickContinue();
				UE_LOG(LogMdl, Display, TEXT("%s 버튼: 닫힘 %s"), bPostcard ? TEXT("엽서") : TEXT("선물"), Screen != (bPostcard ? EMdlScreen::Postcard : EMdlScreen::Gift) ? TEXT("예") : TEXT("아니오"));
			}
		}
		return;
	}

	if (bAutoView)
	{
		if (Pawn && Now > 5.f && Pawn->TickViewTest())
		{
			bAutoRun = false;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}

	// 처음 살 수 있게 되면 부품을 든 채 실제 버튼을 누름. 그 뒤로는 바로 구매
	if (AutoShopStep == 0 && Now > 5.f && CanBuyAny() && Hud && (Session.GetHeldCount() > 0 || bFinished))
	{
		AutoShopHeld = Session.GetHeldCount();
		Hud->ClickOpenButton();
		AutoShopTime = Now;
		AutoShopStep = 1;
	}
	else if (AutoShopStep > 0 && AutoShopStep < 7 && Now > AutoShopTime + AutoSpeed)
	{
		AutoShopTime = Now;
		if (AutoShopStep == 1)
		{
			UE_LOG(LogMdl, Display, TEXT("강화 열기 버튼: 열림 %s, 손 %d -> %d개"), IsShopOpen() ? TEXT("예") : TEXT("아니오"), AutoShopHeld, Session.GetHeldCount());
			Shoot(TEXT("shop_before"));
		}
		else if (AutoShopStep == 2)
		{
			const FMdlToolDef* Tool = GetShopTools()[0];
			const int32 Before = Session.GetCoins();
			const int32 Cost = GetOffer(*Tool).CanBuy() ? GetOffer(*Tool).Cost : 0;
			if (Hud)
			{
				Hud->ClickShopButton(0);
			}
			UE_LOG(LogMdl, Display, TEXT("강화 버튼: 코인 %d -> %d (비용 %d), 손 %d개"), Before, Session.GetCoins(), Cost, Session.GetHandCapacity());
		}
		else if (AutoShopStep == 3)
		{
			Shoot(TEXT("shop_after"));
		}
		else if (AutoShopStep == 4)
		{
			SetShopOpen(false);
			TogglePause();
		}
		else if (AutoShopStep == 5)
		{
			Shoot(TEXT("pause"));
		}
		else
		{
			TogglePause();
			UE_LOG(LogMdl, Display, TEXT("일시정지: 닫힘 %s"), IsScreenOpen() ? TEXT("아니오") : TEXT("예"));
		}
		++AutoShopStep;
	}
	else if (AutoShopStep == 7 && !FParse::Param(FCommandLine::Get(), TEXT("MdlNoBuy")))
	{
		for (const FMdlToolDef* Tool : GetShopTools())
		{
			if (BuyTool(Tool->Id))
			{
				UE_LOG(LogMdl, Display, TEXT("구매 %s %d단계: 손 %d개, 간격 %.2f초, 자석 %.0fcm, 남은 코인 %d"), *Tool->Id.ToString(), Upgrades.GetLevel(Tool->Id), Session.GetHandCapacity(), GetDepositInterval(), GetMagnetRadius(), Session.GetCoins());
			}
		}
	}

	if (Now >= NextShotTime)
	{
		NextShotTime += 6.f * AutoSpeed;
		Shoot(FString::Printf(TEXT("%03d"), FMath::RoundToInt(Now)));
		UE_LOG(LogMdl, Display, TEXT("자동 진행 %d스테이지 %.0f초: 남은 %d, 코인 %d, 집 %d/%d단계"), Number, Now, Session.GetRemaining(), Session.GetCoins(), Session.GetHouseStep(), Session.GetHouseSteps());
	}
	if (bFinished && FinishTime == 0.f)
	{
		FinishTime = Now;
		NextShotTime = Now + 1.5f * AutoSpeed;
		UE_LOG(LogMdl, Display, TEXT("자동 진행 완성: %.1f초"), Now);
	}

	if (Pawn && Pawn->IsFlipped() && !bAutoFlipShot)
	{
		AutoFlipTime = AutoFlipTime > 0.f ? AutoFlipTime : Now;
		if (Now > AutoFlipTime + 0.6f)
		{
			bAutoFlipShot = true;
			Shoot(TEXT("flip"));
		}
	}
	if (bFinished && !bTourDone && AutoTourShots < 2 && Now > FinishTime + (AutoTourShots == 0 ? 3.f : 5.5f))
	{
		Shoot(FString::Printf(TEXT("tour%d"), ++AutoTourShots));
	}
	if (bFinished && bTourDone && Screen == EMdlScreen::None && AutoTourShots < 3 && Now > FinishTime + 7.f + 0.7f * AutoSpeed)
	{
		AutoTourShots = 3;
		Shoot(TEXT("after_tour"));
		return;
	}
	if (bFinished && bTourDone && Screen == EMdlScreen::None && AutoTourShots == 3)
	{
		UE_LOG(LogMdl, Display, TEXT("진열장 열기: 완성 %.1f초 뒤"), Now - FinishTime);
		OpenShowcase();
		FinishTime = Now;
		NextShotTime = Now + 4.f * AutoSpeed;
	}
	if (Screen == EMdlScreen::Showcase && !HasNextStage() && Showcase->IsDone() && Now > FinishTime + 14.f * AutoSpeed)
	{
		LeaveShowcase();
		NextShotTime = Now + AutoSpeed;
		FinishTime = Now;
	}

	int32 QuitAt = 0;
	const bool bQuit = FParse::Value(FCommandLine::Get(), TEXT("MdlQuitAt="), QuitAt) && Session.GetRemaining() <= QuitAt;
	if (bQuit || (Screen == EMdlScreen::Ending && Now > FinishTime + 3.f * AutoSpeed) || (Screen == EMdlScreen::Showcase && HasNextStage() && Now > FinishTime + 6.f * AutoSpeed) || Now > 2400.f)
	{
		UE_LOG(LogMdl, Display, TEXT("자동 진행 종료: %d스테이지 완성 %s, 제자리 부품 %d/%d, 남은 %d, 코인 %d"), Number, bFinished ? TEXT("예") : TEXT("아니오"), House->CountInPlace(), Session.GetTotal(), Session.GetRemaining(), Session.GetCoins());
		UE_LOG(LogMdl, Display, TEXT("손 %d개: %s, 자동 분류기 %d개"), Session.GetHandCapacity(), Pawn ? *Pawn->GetAutoReport() : TEXT("없음"), SorterMoved);
		if (bFinished && !bQuit && HasNextStage() && !FParse::Param(FCommandLine::Get(), TEXT("MdlOne")))
		{
			GoToStage(StageIndex + 1);
			bAutoRun = false;
			return;
		}
		bAutoRun = false;
		FPlatformMisc::RequestExit(false);
	}
}
#endif

FText AMdlGameMode::GetStageName() const
{
	return FMdlStrings::Get(GetStage().NameKey);
}

void AMdlGameMode::PlaySfx(FName Name, float Pitch, float Volume) const
{
	if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(Name))
	{
		UGameplayStatics::PlaySound2D(this, *Sound, Volume * FMdlSettings::GetVolume(), Pitch);
	}
}

void AMdlGameMode::HandleDrawerClosed(int32 Kind)
{
	PlaySfx(TEXT("close"));
	SaveProgress();
	House->Deliver(Kind, Session.GetKindTotal(Kind), Cabinet->GetLaunchPoint(Kind), Session.GetHouseStep());
}

void AMdlGameMode::HandlePartPlaced(int32 Order)
{
	PlaySfx(TEXT("build"), FMath::Pow(2.f, FMath::Min(Order, 24) * 0.5f / 12.f), 0.7f);
}

void AMdlGameMode::HandleStepFinished(int32 Step)
{
	bFinished = Step >= Session.GetHouseSteps();
	PlaySfx(bFinished ? TEXT("complete") : TEXT("step"));
}
