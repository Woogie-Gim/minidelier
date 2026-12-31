#include "MdlGameInstance.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "MdlGameMode.h"
#include "MdlPanels.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void UMdlGameInstance::Init()
{
	Super::Init();
#if !UE_BUILD_SHIPPING
	FString File;
	if (FParse::Value(FCommandLine::Get(), TEXT("MdlScript="), File))
	{
		// 읽지 못하면 빈 순서라 바로 끝남
		if (!FFileHelper::LoadFileToStringArray(Script, *(FPaths::ProjectDir() / File)))
		{
			UE_LOG(LogTemp, Error, TEXT("LogMdl 점검 순서를 읽지 못함: %s"), *File);
		}
		ScriptTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UMdlGameInstance::TickScript));
	}
#endif
}

void UMdlGameInstance::Shutdown()
{
#if !UE_BUILD_SHIPPING
	FTSTicker::RemoveTicker(ScriptTicker);
#endif
	Super::Shutdown();
}

#if !UE_BUILD_SHIPPING
bool UMdlGameInstance::TickScript(float DeltaSeconds)
{
	ScriptWait -= FMath::Min(DeltaSeconds, 0.1f);
	const AMdlGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AMdlGameMode>() : nullptr;
	if (ScriptWait > 0.f || !Mode)
	{
		return true;
	}
	if (ScriptLine >= Script.Num())
	{
		UE_LOG(LogTemp, Display, TEXT("LogMdl 메뉴 점검 끝"));
		FPlatformMisc::RequestExit(false);
		return false;
	}
	const FString Line = Script[ScriptLine++].TrimStartAndEnd();
	if (Line.IsEmpty() || Line.StartsWith(TEXT("#")))
	{
		return true;
	}
	ScriptWait = 0.5f;
	FString Verb = Line;
	FString Rest;
	Line.Split(TEXT(" "), &Verb, &Rest);
	bool bDone = true;
	if (Verb == TEXT("wait"))
	{
		ScriptWait = FCString::Atof(*Rest);
	}
	else if (Verb == TEXT("click"))
	{
		// 뒤에 붙인 값은 가로 위치. 슬라이더에 사용
		FString Name = Rest;
		FString Side;
		Rest.Split(TEXT(" "), &Name, &Side);
		bDone = MdlUi::ClickTagged(FName(*Name), Side.IsEmpty() ? 0.5f : FCString::Atof(*Side));
	}
	else if (Verb == TEXT("down") || Verb == TEXT("up") || Verb == TEXT("key"))
	{
		const FKeyEvent Event(FKey(*Rest), FModifierKeysState(), 0, false, 0, 0);
		if (Verb != TEXT("up"))
		{
			FSlateApplication::Get().ProcessKeyDownEvent(Event);
		}
		if (Verb != TEXT("down"))
		{
			FSlateApplication::Get().ProcessKeyUpEvent(Event);
		}
	}
	else if (Verb == TEXT("shot"))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("AutoRun") / Rest + TEXT(".png"), true, false);
	}
	else if (Verb == TEXT("cmd"))
	{
		GEngine->Exec(GetWorld(), *Rest);
	}
	else if (Verb == TEXT("expect"))
	{
		const FString State = Mode->DescribeState();
		bDone = State.Contains(Rest);
		UE_LOG(LogTemp, Display, TEXT("LogMdl 확인 %s: %s | %s"), *Rest, bDone ? TEXT("통과") : TEXT("실패"), *State);
		return true;
	}
	UE_LOG(LogTemp, Display, TEXT("LogMdl 메뉴 %s: %s | %s"), *Line, bDone ? TEXT("보냄") : TEXT("실패"), *Mode->DescribeState());
	return true;
}
#endif
