#include "MdlGameInstance.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "MdlGameMode.h"
#include "MdlPanels.h"
#include "MdlWorkbenchPawn.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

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
	// 아래에서 마우스를 쓰는 명령은 실제 창 좌표로 보냄
	if (Line.IsEmpty() || Line.StartsWith(TEXT("#")))
	{
		return true;
	}
	ScriptWait = 0.5f;
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	AMdlWorkbenchPawn* Pawn = Controller ? Cast<AMdlWorkbenchPawn>(Controller->GetPawn()) : nullptr;
	const TSharedPtr<SViewport> Widget = GetWorld()->GetGameViewport() ? GetWorld()->GetGameViewport()->GetGameViewportWidget() : nullptr;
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
	else if (Verb == TEXT("part") || Verb == TEXT("drawer") || Verb == TEXT("tray") || Verb == TEXT("empty"))
	{
		// 작업대 위의 부품이나 서랍을 실제 클릭으로 누름
		FVector2D At;
		bDone = Pawn && Widget && Pawn->FindTestSpot(Verb, FName(*Rest), At);
		if (bDone)
		{
			Pawn->SetTestCursor(At);
			MdlUi::SendClick(FVector2D(Widget->GetTickSpaceGeometry().GetAbsolutePosition()) + At);
		}
	}
	else if (Verb == TEXT("press") || Verb == TEXT("move") || Verb == TEXT("release") || Verb == TEXT("wheel"))
	{
		// press, move, release는 화면 비율로 적은 자리. wheel은 칸 수
		FString Left;
		FString Top;
		Rest.Split(TEXT(" "), &Left, &Top);
		bDone = Pawn && Widget;
		if (bDone)
		{
			const FVector2D Size(Widget->GetTickSpaceGeometry().GetAbsoluteSize());
			const FVector2D At = Verb == TEXT("wheel") ? Size * 0.5 : Size * FVector2D(FCString::Atof(*Left), FCString::Atof(*Top));
			Pawn->SetTestCursor(At);
			MdlUi::SendMouse(FVector2D(Widget->GetTickSpaceGeometry().GetAbsolutePosition()) + At, Verb == TEXT("press"), Verb == TEXT("release"), Verb == TEXT("wheel") ? FCString::Atof(*Rest) : 0.f);
		}
	}
	else if (Verb == TEXT("mark"))
	{
		ScriptMark = Mode->DescribeState();
	}
	else if (Verb == TEXT("same") || Verb == TEXT("changed"))
	{
		// 기억한 뒤로 값이 그대로인지 바뀌었는지
		const auto Read = [&Rest](const FString& State)
		{
			const int32 At = State.Find(TEXT(" ") + Rest + TEXT("="));
			FString Value = At != INDEX_NONE ? State.Mid(At + Rest.Len() + 2) : TEXT("?");
			Value.Split(TEXT(" "), &Value, nullptr);
			return Value;
		};
		const FString Old = Read(ScriptMark);
		const FString New = Read(Mode->DescribeState());
		bDone = New != TEXT("?") && (Old == New) == (Verb == TEXT("same"));
		UE_LOG(LogTemp, Display, TEXT("LogMdl 확인 %s: %s | %s -> %s"), *Line, bDone ? TEXT("통과") : TEXT("실패"), *Old, *New);
		return true;
	}
	else if (Verb == TEXT("count"))
	{
		// 서랍에 든 수. count 부품 수
		FString Id;
		FString Number;
		Rest.Split(TEXT(" "), &Id, &Number);
		const int32 Kind = Mode->IsReady() ? Mode->GetStage().PartIds.Find(FName(*Id)) : INDEX_NONE;
		const int32 Found = Mode->GetSession().GetDeposited(Kind);
		bDone = Kind != INDEX_NONE && Found == FCString::Atoi(*Number);
		UE_LOG(LogTemp, Display, TEXT("LogMdl 확인 %s: %s | 서랍 %d개"), *Line, bDone ? TEXT("통과") : TEXT("실패"), Found);
		return true;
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
