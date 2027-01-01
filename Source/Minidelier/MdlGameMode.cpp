#include "MdlGameMode.h"

#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MdlDrawerCabinet.h"
#include "MdlGameInstance.h"
#include "MdlHints.h"
#include "MdlHouse.h"
#include "MdlHud.h"
#include "MdlMusic.h"
#include "MdlPartPile.h"
#include "MdlSaveGame.h"
#include "MdlSettings.h"
#include "MdlShowcase.h"
#include "MdlViewRange.h"
#include "MdlWorkbenchPawn.h"
#include "MdlWorkbenchSet.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "TextureResource.h"
#include "UnrealClient.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogMdl, Log, All);

namespace
{
	const FVector TrayHalf(11.0, 13.0, 1.8);
	/** 집마다 불이 켜질 때의 음 */
	constexpr float LightNotes[] = { 0.f, 2.f, 4.f, 7.f, 9.f, 12.f, 14.f };
	constexpr float SorterFlight = 0.8f;
	const FVector ShowcaseLocation(4000.0, 0.0, 0.0);
	const FVector ViewerLocation(8000.0, 0.0, 0.0);
	/** 저장 칸이 생기기 전의 파일 이름 */
	const TCHAR* const OldSaveName = TEXT("Minidelier");
	/** 서랍이 닫히지 않아도 저장하는 간격(초) */
	constexpr float AutosaveSeconds = 60.f;
	constexpr int32 PictureWidth = 320;
	constexpr int32 PictureHeight = 180;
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

	FAutoConsoleCommandWithWorldAndArgs CloseCommand(
		TEXT("Mdl.CloseScreen"),
		TEXT("열린 엽서나 선물의 버튼을 누름"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APlayerController* Controller = GetMode(World) ? World->GetFirstPlayerController() : nullptr;
			if (const AMdlHud* Hud = Controller ? Cast<AMdlHud>(Controller->GetHUD()) : nullptr)
			{
				Hud->ClickContinue();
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
	// 멈춘 동안에도 배경음악 크기를 바꿀 수 있게 함
	PrimaryActorTick.bTickEvenWhenPaused = true;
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
			FMdlSaveStore::Delete(SaveSlot);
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
	bTitleShot = FParse::Param(CommandLine, TEXT("MdlTitleShot"));
	if (bTitleShot)
	{
		FParse::Value(CommandLine, TEXT("MdlStage="), StartStage);
	}
#endif

	UMdlGameInstance* Flow = GetFlow();
	const bool bDirect = bAutoRun || bTitleShot || BenchParts > 0;
	EMdlSaveState SaveState = EMdlSaveState::Empty;
	const UMdlSaveGame* Save = nullptr;
	if (!bDirect)
	{
		if (Flow->ActiveSlot == INDEX_NONE)
		{
			StartTitle();
			return;
		}
		SaveSlot = FMdlSaveStore::GetSlotName(Flow->ActiveSlot);
	}
	if (!SaveSlot.IsEmpty())
	{
		Save = LoadSave(SaveSlot, SaveState);
	}
	if (!bDirect && !Save && !Flow->bNewGame)
	{
		// 읽을 수 없는 저장 위에 새로 시작하지 않음
		SaveSlot.Reset();
		StartTitle();
		return;
	}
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
	bBonusPaid = Save && Save->bBonusPaid;
	SeenHints = Save ? Save->SeenHints : TArray<FName>();
	SavedRemaining = Session.GetRemaining();
	TotalSeconds = Save ? Save->TotalSeconds : 0.f;
	Picture = Save ? Save->Picture : TArray<uint8>();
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
		LoadSound(Name);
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
	int32 HouseStep = Session.GetHouseStep();
#if !UE_BUILD_SHIPPING
	if (bTitleShot)
	{
		// 부품이 남아 있어도 집은 완성한 모습으로
		HouseStep = Session.GetHouseSteps();
		DoneKinds.Reset();
		for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
		{
			DoneKinds.Add(Kind);
		}
	}
#endif
	House->Restore(DoneKinds, HouseStep);
	bFinished = bTourDone = Session.IsStageComplete();
	HouseLight = bFinished || bTitleShot ? 1.f : 0.f;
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
	if (Save && PayClearBonus())
	{
		// 보너스가 없던 때에 완성해 둔 저장
		SaveProgress();
	}

	// 엽서를 도입하기 전 저장은 진행한 흔적이 있으면 본 것으로 처리
	bIntroSeen = BenchParts > 0 || bTitleShot || (Save && (Save->bIntroSeen || Session.GetRemaining() < Session.GetTotal()));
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
	if (!bDirect)
	{
		if (Flow->bNewGame)
		{
			SaveProgress();
			if (!FMdlSettings::IsHelpSeen())
			{
				// 바로 멈추면 카메라가 자리를 잡기 전의 화면이 보임
				FTimerHandle Timer;
				GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					if (Menus.IsEmpty())
					{
						bFirstHelp = true;
						OpenMenu(EMdlMenu::Help);
					}
				}), 0.3f, false);
			}
		}
		Flow->bNewGame = false;
	}
}

void AMdlGameMode::StartTitle()
{
	GetFlow()->ActiveSlot = INDEX_NONE;
	GetFlow()->bNewGame = false;
	if (FMdlSaveStore::MoveOld(OldSaveName, FMdlSaveStore::GetSlotName(0)))
	{
		UE_LOG(LogMdl, Display, TEXT("기존 저장을 1번 칸으로 옮김"));
	}
	RefreshSlots();
	Screen = EMdlScreen::Title;
	for (const TCHAR* Name : { TEXT("postcard"), TEXT("step"), TEXT("buy"), TEXT("drop") })
	{
		LoadSound(Name);
	}
	Music = NewObject<UMdlMusic>(this);
	Music->Start(0);
	Super::StartPlay();
}

void AMdlGameMode::LoadSound(const FString& Name)
{
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/sfx_%s.sfx_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Sounds.Add(FName(*Name), Sound);
	}
}

UMdlGameInstance* AMdlGameMode::GetFlow() const
{
	return CastChecked<UMdlGameInstance>(GetGameInstance());
}

UMdlSaveGame* AMdlGameMode::LoadSave(const FString& Name, EMdlSaveState& OutState) const
{
	UMdlSaveGame* Save = FMdlSaveStore::Load(Name, OutState);
	if (Save && !Database.Stages.ContainsByPredicate([Save](const FMdlStageDef& Def) { return Def.Id == Save->StageId; }))
	{
		OutState = EMdlSaveState::Broken;
		return nullptr;
	}
	return Save;
}

void AMdlGameMode::RefreshSlots()
{
	SlotPictures.Init(nullptr, FMdlSaveStore::NumSlots);
	for (int32 Slot = 0; Slot < FMdlSaveStore::NumSlots; ++Slot)
	{
		FMdlSlotInfo& Info = SlotInfos[Slot] = FMdlSlotInfo();
		const UMdlSaveGame* Save = LoadSave(FMdlSaveStore::GetSlotName(Slot), Info.State);
		if (!Save)
		{
			continue;
		}
		const FMdlStageDef& Stage = *Database.Stages.FindByPredicate([Save](const FMdlStageDef& Def) { return Def.Id == Save->StageId; });
		Info.StageId = Stage.Id;
		Info.StageNumber = Stage.Number;
		Info.StageName = FMdlStrings::Get(Stage.NameKey);
		Info.Total = Stage.GetTotal();
		Info.Remaining = Info.Total;
		for (int32 Kind = 0; Kind < Stage.PartIds.Num(); ++Kind)
		{
			Info.Remaining -= FMath::Clamp(Save->Deposited.FindRef(Stage.PartIds[Kind]), 0, Stage.Counts[Kind]);
		}
		Info.Houses = Save->CountHouses(Database);
		Info.Seconds = Save->TotalSeconds;
		Info.SavedAt = Save->SavedAt;
		if (!Save->Picture.IsEmpty() && FApp::CanEverRender())
		{
			SlotPictures[Slot] = FImageUtils::ImportBufferAsTexture2D(Save->Picture);
		}
	}
	++MenuVersion;
}

int32 AMdlGameMode::GetActiveSlot() const
{
	return GetFlow()->ActiveSlot;
}

bool AMdlGameMode::CanContinue() const
{
	for (const FMdlSlotInfo& Info : SlotInfos)
	{
		if (Info.CanLoad())
		{
			return true;
		}
	}
	return false;
}

void AMdlGameMode::OpenMenu(EMdlMenu Menu)
{
	if (!bReady && !IsTitle())
	{
		return;
	}
	if (Menu == EMdlMenu::Pause)
	{
		TakePicture();
	}
	if (Menu == EMdlMenu::SlotsNew || Menu == EMdlMenu::SlotsLoad || Menu == EMdlMenu::SlotsSave)
	{
		RefreshSlots();
	}
	Notice = FText::GetEmpty();
	Menus.Add(Menu);
	++MenuVersion;
	UpdatePaused();
}

void AMdlGameMode::BackMenu()
{
	if (Menus.IsEmpty())
	{
		return;
	}
	if (GetMenu() == EMdlMenu::Help && bFirstHelp)
	{
		bFirstHelp = false;
		FMdlSettings::SetHelpSeen(true);
		FMdlSettings::Save();
	}
	if (IsViewing())
	{
		CloseViewer();
	}
	Notice = FText::GetEmpty();
	Menus.Pop();
	++MenuVersion;
	UpdatePaused();
}

void AMdlGameMode::UpdatePaused()
{
	if (!IsTitle())
	{
		// 감상은 완성한 뒤에만 열려 멈출 작업이 없음
		UGameplayStatics::SetGamePaused(this, !Menus.IsEmpty() && GetMenu() != EMdlMenu::Gallery && !IsViewing());
	}
}

const FText& AMdlGameMode::GetHint() const
{
	return HintTime > 0.f && !IsScreenOpen() ? Hint : FText::GetEmpty();
}

void AMdlGameMode::ShowHint(const FString& Key, float Seconds)
{
	if (!Key.IsEmpty())
	{
		Hint = FMdlStrings::Get(Key);
		HintTime = Seconds;
	}
}

void AMdlGameMode::NotifyPicked(int32 Kind)
{
	const FString Key = FMdlHints::ForPick(Kinds[Kind]);
	if (Key.IsEmpty() || SeenHints.Contains(FName(*Key)))
	{
		return;
	}
	ShowHint(Key, 12.f);
	// 표지판은 한 번 뒤집어 볼 때까지 집을 때마다 알림
	if (Kinds[Kind].BackMark.IsNone())
	{
		SeenHints.Add(FName(*Key));
	}
}

void AMdlGameMode::NotifyFlipped(int32 Kind)
{
	if (Kinds.IsValidIndex(Kind) && !Kinds[Kind].BackMark.IsNone())
	{
		SeenHints.AddUnique(FName(*FMdlHints::ForPick(Kinds[Kind])));
		HintTime = FMath::Min(HintTime, 2.f);
	}
}

void AMdlGameMode::NotifyWrong(int32 Kind, int32 Drawer)
{
	ShowHint(FMdlHints::ForWrong(Kinds[Kind], Kinds[Drawer]));
}

void AMdlGameMode::NotifyTrayRefused(int32 Kind)
{
	PlaySfx(TEXT("nudge"));
	if (Kinds.IsValidIndex(Kind))
	{
		ShowHint(FMdlHints::ForTray(Kinds[Kind]));
	}
}

void AMdlGameMode::NotifyTwin()
{
	PlaySfx(TEXT("nudge"));
	ShowHint(TEXT("hint.mark_twin"));
}

bool AMdlGameMode::PayClearBonus()
{
	const int32 Bonus = Database.GetClearBonus(StageIndex);
	if (bBonusPaid || Bonus <= 0 || !Session.IsStageComplete())
	{
		return false;
	}
	bBonusPaid = true;
	Session.SetCoins(Session.GetCoins() + Bonus);
	UE_LOG(LogMdl, Display, TEXT("완성 보너스 %d코인"), Bonus);
	return true;
}

int32 AMdlGameMode::GetNumHouses() const
{
	if (!IsTitle())
	{
		return StageIndex + (Session.IsStageComplete() ? 1 : 0);
	}
	int32 Most = 0;
	for (const FMdlSlotInfo& Info : SlotInfos)
	{
		Most = FMath::Max(Most, Info.Houses);
	}
	return Most;
}

FText AMdlGameMode::GetViewedName() const
{
	const FMdlStageDef& Stage = Database.Stages[ViewedIndex];
	return FText::Format(FMdlStrings::Get(TEXT("gallery.name")), Stage.Number, FMdlStrings::Get(Stage.NameKey));
}

void AMdlGameMode::OpenViewer(int32 Index)
{
	if (GetMenu() != EMdlMenu::Gallery || Index < 0 || Index >= GetNumHouses())
	{
		return;
	}
	ViewedIndex = Index;
	bViewBare = false;
	ViewedHouse = AMdlHouse::SpawnDone(*GetWorld(), Database, Database.Stages[Index], ViewerLocation);
	ViewedHouse->SetLight(1.f);
	ViewedRoom = GetWorld()->SpawnActor<AMdlWorkbenchSet>(ViewerLocation, FRotator::ZeroRotator);
	// 하늘빛은 세계에 하나만. 게임 중에는 작업대의 것이 비춤
	ViewedRoom->Setup(110.0, IsTitle(), Database.Look);
	ViewedRoom->SetEvening(0.5f);
	OpenMenu(EMdlMenu::Viewer);
}

void AMdlGameMode::CloseViewer()
{
	ViewedHouse->Destroy();
	ViewedRoom->Destroy();
	ViewedHouse = nullptr;
	ViewedRoom = nullptr;
}

void AMdlGameMode::SetViewBare(bool bBare)
{
	bViewBare = bBare;
	++MenuVersion;
}

void AMdlGameMode::OpenAsk(const FText& Text, const FText& Yes, TFunction<void()> OnYes)
{
	Ask = FMdlAsk{ Text, Yes, MoveTemp(OnYes) };
	++MenuVersion;
}

void AMdlGameMode::AnswerAsk(bool bYes)
{
	if (Ask.IsSet())
	{
		const TFunction<void()> OnYes = MoveTemp(Ask->OnYes);
		Ask.Reset();
		++MenuVersion;
		if (bYes)
		{
			OnYes();
		}
	}
}

void AMdlGameMode::ClickSlot(int32 Slot)
{
	const FMdlSlotInfo& Info = SlotInfos[Slot];
	const FText Number = FText::AsNumber(Slot + 1);
	if (GetMenu() == EMdlMenu::SlotsLoad)
	{
		if (Info.CanLoad())
		{
			StartSlot(Slot, false);
		}
	}
	else if (GetMenu() == EMdlMenu::SlotsNew)
	{
		if (Info.State == EMdlSaveState::Empty)
		{
			StartSlot(Slot, true);
		}
		else
		{
			OpenAsk(FText::Format(FMdlStrings::Get(TEXT("ask.new")), Number), FMdlStrings::Get(TEXT("ask.new_yes")), [this, Slot]() { StartSlot(Slot, true); });
		}
	}
	else if (GetMenu() == EMdlMenu::SlotsSave)
	{
		// 지금 하고 있는 칸은 같은 진행이라 묻지 않음
		if (Info.State == EMdlSaveState::Empty || Slot == GetActiveSlot())
		{
			SaveToSlot(Slot);
		}
		else
		{
			OpenAsk(FText::Format(FMdlStrings::Get(TEXT("ask.save")), Number), FMdlStrings::Get(TEXT("ask.save_yes")), [this, Slot]() { SaveToSlot(Slot); });
		}
	}
}

void AMdlGameMode::ClickDeleteSlot(int32 Slot)
{
	if (SlotInfos[Slot].State == EMdlSaveState::Empty)
	{
		return;
	}
	OpenAsk(FText::Format(FMdlStrings::Get(TEXT("ask.delete")), FText::AsNumber(Slot + 1)), FMdlStrings::Get(TEXT("ask.delete_yes")), [this, Slot]()
	{
		FMdlSaveStore::Delete(FMdlSaveStore::GetSlotName(Slot));
		PlaySfx(TEXT("drop"));
		RefreshSlots();
	});
}

void AMdlGameMode::StartSlot(int32 Slot, bool bNew)
{
	const FString Name = FMdlSaveStore::GetSlotName(Slot);
	if (bNew)
	{
		FMdlSaveStore::Delete(Name);
	}
	GetFlow()->ActiveSlot = Slot;
	GetFlow()->bNewGame = bNew;
	Reload();
}

void AMdlGameMode::SaveToSlot(int32 Slot)
{
	const bool bSaved = SaveTo(FMdlSaveStore::GetSlotName(Slot));
	RefreshSlots();
	Notice = bSaved ? FText::Format(FMdlStrings::Get(TEXT("save.done")), FText::AsNumber(Slot + 1)) : FMdlStrings::Get(TEXT("save.failed"));
	PlaySfx(bSaved ? TEXT("step") : TEXT("wrong"));
}

void AMdlGameMode::GoToTitle()
{
	if (!SaveProgress())
	{
		// 저장하지 못한 채로 떠나지 않음
		Notice = FMdlStrings::Get(TEXT("save.failed"));
		++MenuVersion;
		return;
	}
	GetFlow()->ActiveSlot = INDEX_NONE;
	Reload();
}

void AMdlGameMode::TakePicture()
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const UCameraComponent* Camera = Controller && Controller->GetPawn() ? Controller->GetPawn()->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!bReady || !Camera || !FApp::CanEverRender())
	{
		return;
	}
	UTextureRenderTarget2D* Target = UKismetRenderingLibrary::CreateRenderTarget2D(this, PictureWidth, PictureHeight, RTF_RGBA8_SRGB);
	USceneCaptureComponent2D* Capture = NewObject<USceneCaptureComponent2D>(this);
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->CaptureSource = SCS_FinalColorLDR;
	Capture->TextureTarget = Target;
	Capture->PostProcessSettings = Camera->PostProcessSettings;
	Capture->FOVAngle = FMdlViewRange::BaseFieldOfView;
	Capture->SetWorldTransform(Camera->GetComponentTransform());
	Capture->RegisterComponent();
	Capture->CaptureScene();
	TArray<FColor> Pixels;
	FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
	if (Resource && Resource->ReadPixels(Pixels) && Pixels.Num() == PictureWidth * PictureHeight)
	{
		for (FColor& Pixel : Pixels)
		{
			// 읽은 값은 밝기 변환이 한 번 더 들어 있어 되돌림
			Pixel = FLinearColor(Pixel).ToFColor(false);
			Pixel.A = 255;
		}
		TArray64<uint8> Packed;
		if (FImageUtils::CompressImage(Packed, TEXT("jpg"), FImageView(Pixels.GetData(), PictureWidth, PictureHeight), 88))
		{
			Picture = TArray<uint8>(Packed.GetData(), static_cast<int32>(Packed.Num()));
		}
	}
	Capture->DestroyComponent();
	UKismetRenderingLibrary::ReleaseRenderTarget2D(Target);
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
	if (!bFinished || IsScreenOpen())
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
	if (Screen != EMdlScreen::Showcase || !Menus.IsEmpty())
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
	if (bReady && Menus.IsEmpty() && Screen == (bOpen ? EMdlScreen::None : EMdlScreen::Shop))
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
	if (Ask.IsSet())
	{
		AnswerAsk(false);
	}
	else if (!Menus.IsEmpty())
	{
		BackMenu();
	}
	else if (Screen == EMdlScreen::Shop)
	{
		Screen = EMdlScreen::None;
	}
	else if (bReady)
	{
		OpenMenu(EMdlMenu::Pause);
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
		PayClearBonus();
	}
	else if (Session.IsFull(Kind))
	{
		// 다 찼는데 닫히지 않는 까닭을 알림
		ShowHint(TEXT("hint.pair_full"), 7.f);
		Hint = FText::Format(Hint, FMdlStrings::Get(TEXT("part.") + Kinds[Session.GetPartner(Kind)].Id.ToString()));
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

bool AMdlGameMode::SaveProgress(int32 NextStage)
{
	AutosaveTime = 0.f;
	SavedRemaining = Session.GetRemaining();
	return SaveTo(SaveSlot, NextStage);
}

bool AMdlGameMode::SaveTo(const FString& Name, int32 NextStage)
{
	if (!bReady || Name.IsEmpty())
	{
		return false;
	}
	UMdlSaveGame* Save = NewObject<UMdlSaveGame>();
	Save->Write(GetStage(), Session, Upgrades);
	Save->bIntroSeen = bIntroSeen;
	Save->bBonusPaid = bBonusPaid;
	Save->SeenHints = SeenHints;
	Save->ActiveSeconds = Pace.GetActiveSeconds();
	Save->TotalSeconds = TotalSeconds;
	Save->SavedAt = FDateTime::Now();
	Save->Picture = Picture;
	if (NextStage != INDEX_NONE)
	{
		Save->StageId = Database.Stages[NextStage].Id;
		Save->Deposited.Reset();
		Save->bIntroSeen = false;
		Save->bBonusPaid = false;
		Save->ActiveSeconds = 0.f;
		Save->Picture.Reset();
	}
	const bool bSaved = FMdlSaveStore::Save(Name, *Save);
	UE_CLOG(!bSaved, LogMdl, Error, TEXT("저장 실패: %s"), *Name);
	return bSaved;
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
	FMdlSaveStore::Delete(SaveSlot);
	GetFlow()->bNewGame = true;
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
	if (IsTitle())
	{
		Music->Tick(DeltaSeconds, 0.3f);
		return;
	}
	if (bReady && !IsScreenOpen())
	{
		TotalSeconds += DeltaSeconds;
		HintTime = FMath::Max(0.f, HintTime - DeltaSeconds);
		AutosaveTime += DeltaSeconds;
		if (AutosaveTime > AutosaveSeconds && SavedRemaining != Session.GetRemaining())
		{
			SaveProgress();
		}
	}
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
		TickHouseLight(Menus.IsEmpty() ? DeltaSeconds : 0.f);
		Music->Tick(DeltaSeconds, bFinished ? 1.f : static_cast<float>(Session.GetHouseStep()) / Session.GetHouseSteps());
	}
	if (bReady && Benchmark.IsRunning())
	{
		Benchmark.Tick(*this);
	}
#if !UE_BUILD_SHIPPING
	if (bTitleShot && GetWorld()->GetTimeSeconds() > (AutoTourShots == 0 ? 10.f : 12.f))
	{
		if (AutoTourShots++ == 0)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("AutoRun/title_shot.png"), false, false);
		}
		else
		{
			FPlatformMisc::RequestExit(false);
		}
	}
	if (bReady && bAutoRun)
	{
		TickAutoRun();
	}
#endif
}

#if !UE_BUILD_SHIPPING
FString AMdlGameMode::DescribeState() const
{
	static const TCHAR* const ScreenNames[] = { TEXT("None"), TEXT("Title"), TEXT("Postcard"), TEXT("Gift"), TEXT("Shop"), TEXT("Showcase"), TEXT("Ending") };
	static const TCHAR* const MenuNames[] = { TEXT("None"), TEXT("Pause"), TEXT("SlotsNew"), TEXT("SlotsLoad"), TEXT("SlotsSave"), TEXT("Settings"), TEXT("Help"), TEXT("Gallery"), TEXT("Viewer") };
	FString Text = FString::Printf(TEXT("screen=%s menu=%s ask=%d paused=%d slot=%d"), ScreenNames[static_cast<int32>(Screen)], MenuNames[static_cast<int32>(GetMenu())], Ask.IsSet(), UGameplayStatics::IsGamePaused(this), GetActiveSlot() + 1);
	if (bReady)
	{
		Text += FString::Printf(TEXT(" stage=%d left=%d held=%d play=%.1f notice=%s"), GetStage().Number, Session.GetRemaining(), Session.GetHeldCount(), TotalSeconds, *Notice.ToString());
		Text += FString::Printf(TEXT(" coins=%d bonus=%d hold=%s levels=%s hint=%s"), Session.GetCoins(), GetPaidBonus(), Session.GetHeldKind() != INDEX_NONE ? *Kinds[Session.GetHeldKind()].Id.ToString() : TEXT("none"),
			*FString::JoinBy(Database.Tools, TEXT("/"), [this](const FMdlToolDef& Tool) { return FString::FromInt(Upgrades.GetLevel(Tool.Id)); }), *GetHint().ToString());
	}
	Text += FString::Printf(TEXT(" houses=%d turn=%d bare=%d"), GetNumHouses(), bViewTurning, bViewBare);
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (const AMdlWorkbenchPawn* Pawn = Controller ? Cast<AMdlWorkbenchPawn>(Controller->GetPawn()) : nullptr)
	{
		Text += Pawn->DescribeView();
	}
	for (int32 Slot = 0; Slot < FMdlSaveStore::NumSlots; ++Slot)
	{
		const FMdlSlotInfo& Info = SlotInfos[Slot];
		Text += FString::Printf(TEXT(" [%d state=%d stage=%d left=%d sec=%.0f pic=%d]"), Slot + 1, static_cast<int32>(Info.State), Info.StageNumber, Info.Remaining, Info.Seconds, SlotPictures.IsValidIndex(Slot) && SlotPictures[Slot] != nullptr);
	}
	return Text + FString::Printf(TEXT(" vol=%.2f music=%.2f cam=%.2f fps=%d"), FMdlSettings::GetVolume(), FMdlSettings::GetMusicVolume(), FMdlSettings::GetCameraSpeed(), FMdlSettings::GetFrameLimit());
}

void AMdlGameMode::TickAutoRun()
{
	// 메뉴가 게임을 멈춰도 점검은 이어짐
	const float Now = static_cast<float>(UGameplayStatics::GetUnpausedTimeSeconds(this));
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
