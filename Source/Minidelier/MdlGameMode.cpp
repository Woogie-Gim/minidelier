#include "MdlGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "MdlDrawerCabinet.h"
#include "MdlHouse.h"
#include "MdlHud.h"
#include "MdlPartPile.h"
#include "MdlWorkbenchPawn.h"
#include "MdlWorkbenchSet.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogMdl, Log, All);

AMdlGameMode::AMdlGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AMdlWorkbenchPawn::StaticClass();
	HUDClass = AMdlHud::StaticClass();
}

void AMdlGameMode::StartPlay()
{
	FMdlStrings::Load(TEXT("ko"));

	FString Error;
	if (!Database.Load(Error))
	{
		UE_LOG(LogMdl, Error, TEXT("데이터 읽기 실패: %s"), *Error);
		Super::StartPlay();
		return;
	}

	const FMdlStageDef& Stage = Database.Stages[0];
	StageNameKey = Stage.NameKey;
	for (const FName PartId : Stage.PartIds)
	{
		Kinds.Add(*Database.FindPart(PartId));
	}

	TArray<int32> Counts = Stage.Counts;
#if !UE_BUILD_SHIPPING
	bAutoRun = FParse::Param(FCommandLine::Get(), TEXT("MdlAuto"));
	int32 BenchParts = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("MdlBench="), BenchParts) && BenchParts > 0)
	{
		// 종류 수는 그대로 두고 수량만 늘림
		for (int32 Kind = 0; Kind < Counts.Num(); ++Kind)
		{
			Counts[Kind] = BenchParts / Counts.Num() + (Kind < BenchParts % Counts.Num() ? 1 : 0);
		}
		Benchmark.Start(BenchParts);
	}
#endif

	Session.Init(Counts, Database.GetBaseHandCapacity(), Stage.HouseSteps);
#if !UE_BUILD_SHIPPING
	int32 TestHand = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("MdlHand="), TestHand))
	{
		Session.SetHandCapacity(TestHand);
	}
#endif

	for (const TCHAR* Name : { TEXT("pick"), TEXT("place"), TEXT("wrong"), TEXT("drop"), TEXT("close"), TEXT("build"), TEXT("step"), TEXT("complete") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Temp/sfx_%s.sfx_%s"), Name, Name);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path))
		{
			Sounds.Add(FName(Name), Sound);
		}
	}

	UWorld* World = GetWorld();
	World->SpawnActor<AMdlWorkbenchSet>();
	Pile = World->SpawnActor<AMdlPartPile>();
	Pile->Build(Kinds, Counts, Stage.PileSeed);
	Cabinet = World->SpawnActor<AMdlDrawerCabinet>();
	Cabinet->Build(Kinds, Counts);
	Cabinet->OnDrawerClosed.AddUObject(this, &AMdlGameMode::HandleDrawerClosed);
	House = World->SpawnActor<AMdlHouse>(FVector(-6.0, -72.0, 0.0), FRotator::ZeroRotator);
	House->Build(Kinds, Database.Houses.FindChecked(Stage.Id));
	House->OnPartPlaced.AddUObject(this, &AMdlGameMode::HandlePartPlaced);
	House->OnStepFinished.AddUObject(this, &AMdlGameMode::HandleStepFinished);
	bReady = true;

	Super::StartPlay();
}

void AMdlGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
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
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	AMdlWorkbenchPawn* Pawn = Controller ? Cast<AMdlWorkbenchPawn>(Controller->GetPawn()) : nullptr;
	if (Pawn)
	{
		Pawn->SetAutoPlay(Now > 5.f);
	}
	if (Now >= NextShotTime)
	{
		NextShotTime += 4.f;
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("AutoRun") / FString::Printf(TEXT("shot_%03d.png"), FMath::RoundToInt(Now)), true, false);
		UE_LOG(LogMdl, Display, TEXT("자동 진행 %.0f초: 남은 %d, 코인 %d, 집 %d/%d단계"), Now, Session.GetRemaining(), Session.GetCoins(), Session.GetHouseStep(), Session.GetHouseSteps());
	}
	if (bFinished && FinishTime == 0.f)
	{
		FinishTime = Now;
		NextShotTime = Now + 1.f;
		UE_LOG(LogMdl, Display, TEXT("자동 진행 완성: %.1f초"), Now);
	}
	if ((bFinished && Now > FinishTime + 3.f) || Now > 240.f)
	{
		UE_LOG(LogMdl, Display, TEXT("자동 진행 종료: 완성 %s, 제자리 부품 %d/%d"), bFinished ? TEXT("예") : TEXT("아니오"), House->CountInPlace(), Session.GetTotal());
		UE_LOG(LogMdl, Display, TEXT("손 %d개: %s"), Session.GetHandCapacity(), Pawn ? *Pawn->GetAutoReport() : TEXT("없음"));
		FPlatformMisc::RequestExit(false);
	}
}
#endif

FText AMdlGameMode::GetStageName() const
{
	return FMdlStrings::Get(StageNameKey);
}

void AMdlGameMode::PlaySfx(FName Name, float Pitch, float Volume) const
{
	if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(Name))
	{
		UGameplayStatics::PlaySound2D(this, *Sound, Volume, Pitch);
	}
}

void AMdlGameMode::HandleDrawerClosed(int32 Kind)
{
	PlaySfx(TEXT("close"));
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
