#include "MdlBenchmark.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "MdlGameMode.h"
#include "MdlPartPile.h"
#include "MdlWorkbenchPawn.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogMdlBench, Log, All);

namespace
{
	constexpr double WarmupSeconds = 8.0;
	constexpr double IdleSeconds = 8.0;
	constexpr double PlaySeconds = 12.0;

	void SetConsoleValue(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
		}
	}
}

void FMdlBenchmark::Start(int32 InParts)
{
	Parts = InParts;
	GEngine->bSmoothFrameRate = false;
	SetConsoleValue(TEXT("r.VSync"), 0);
	SetConsoleValue(TEXT("t.MaxFPS"), 0);
	Begin(EPhase::Pour, FPlatformTime::Seconds());
	LastTime = 0.0;
}

void FMdlBenchmark::Begin(EPhase NewPhase, double Now)
{
	Phase = NewPhase;
	PhaseStart = Now;
}

void FMdlBenchmark::Tick(AMdlGameMode& GameMode)
{
	const double Now = FPlatformTime::Seconds();
	const double FrameMs = LastTime > 0.0 ? (Now - LastTime) * 1000.0 : 0.0;
	LastTime = Now;
	const double Elapsed = Now - PhaseStart;

	FSamples& Samples = Phase == EPhase::Pour ? PourSamples : Phase == EPhase::Idle ? IdleSamples : PlaySamples;
	// 단계 전환 직후 1초는 제외
	if (FrameMs > 0.0 && Elapsed > 1.0)
	{
		Samples.Frame.Add(FrameMs);
		Samples.Game += FPlatformTime::ToMilliseconds(GGameThreadTime);
		Samples.Render += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		Samples.Gpu += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	}

	if (Phase == EPhase::Pour && Elapsed > WarmupSeconds && !GameMode.GetPile()->IsSettling())
	{
		Begin(EPhase::Idle, Now);
	}
	else if (Phase == EPhase::Idle && Elapsed > IdleSeconds)
	{
		const APlayerController* Controller = GameMode.GetWorld()->GetFirstPlayerController();
		if (AMdlWorkbenchPawn* Pawn = Controller ? Cast<AMdlWorkbenchPawn>(Controller->GetPawn()) : nullptr)
		{
			Pawn->SetAutoPlay(true);
		}
		Begin(EPhase::Play, Now);
	}
	else if (Phase == EPhase::Play && Elapsed > PlaySeconds)
	{
		Finish();
	}
}

FString FMdlBenchmark::Describe(const TCHAR* Name, FSamples& Samples)
{
	const int32 Count = FMath::Max(Samples.Frame.Num(), 1);
	double Sum = 0.0;
	for (const double Value : Samples.Frame)
	{
		Sum += Value;
	}
	Samples.Frame.Sort();
	const double P99 = Samples.Frame.IsEmpty() ? 0.0 : Samples.Frame[FMath::Min(Samples.Frame.Num() - 1, FMath::FloorToInt32(Samples.Frame.Num() * 0.99))];
	const double Max = Samples.Frame.IsEmpty() ? 0.0 : Samples.Frame.Last();
	return FString::Printf(TEXT("  \"%s\": { \"frames\": %d, \"avgMs\": %.3f, \"p99Ms\": %.3f, \"maxMs\": %.3f, \"gameMs\": %.3f, \"renderMs\": %.3f, \"gpuMs\": %.3f }"),
		Name, Samples.Frame.Num(), Sum / Count, P99, Max, Samples.Game / Count, Samples.Render / Count, Samples.Gpu / Count);
}

void FMdlBenchmark::Finish()
{
	const FIntPoint Size = GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
	const FString Report = FString::Printf(TEXT("{\n  \"parts\": %d,\n  \"resolution\": \"%dx%d\",\n  \"gpu\": \"%s\",\n%s,\n%s,\n%s\n}\n"),
		Parts, Size.X, Size.Y, *GRHIAdapterName,
		*Describe(TEXT("pour"), PourSamples), *Describe(TEXT("idle"), IdleSamples), *Describe(TEXT("play"), PlaySamples));
	UE_LOG(LogMdlBench, Display, TEXT("%s"), *Report);
	FFileHelper::SaveStringToFile(Report, *(FPaths::ProjectSavedDir() / TEXT("Bench") / FString::Printf(TEXT("bench_%d.json"), Parts)), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Phase = EPhase::Off;
	FPlatformMisc::RequestExit(false);
}
