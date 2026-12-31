#include "MdlSettings.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MdlSaveStore.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* Section = TEXT("Minidelier");
	const TCHAR* FileName = TEXT("MdlSettings");

	constexpr int32 DefaultFrameLimit = 60;
	constexpr int32 FrameLimits[] = { 30, 60, 0 };

	float ReadFloat(const TCHAR* Key, float Default)
	{
		float Value = Default;
		GConfig->GetFloat(Section, Key, Value, GGameUserSettingsIni);
		return FMath::IsFinite(Value) ? Value : Default;
	}
}

float FMdlSettings::Volume = 1.f;
float FMdlSettings::MusicVolume = 0.6f;
float FMdlSettings::CameraSpeed = 1.f;
int32 FMdlSettings::FrameLimit = DefaultFrameLimit;
bool FMdlSettings::bHelpSeen = false;

void FMdlSettings::Load()
{
	TArray<uint8> Bytes;
	const bool bSaved = FMdlSaveStore::ReadBytes(FileName, Bytes);
	FString Text;
	if (bSaved)
	{
		Bytes.Add(0);
		Text = UTF8_TO_TCHAR(Bytes.GetData());
	}
	// 파일이 없으면 전에 엔진 설정 파일에 적던 값을 사용
	const auto Read = [&Text, bSaved](const TCHAR* Key, float Default)
	{
		float Value = Default;
		if (bSaved)
		{
			FParse::Value(*Text, *(FString(Key) + TEXT("=")), Value);
			return FMath::IsFinite(Value) ? Value : Default;
		}
		return ReadFloat(Key, Default);
	};
	SetVolume(Read(TEXT("EffectVolume"), ReadFloat(TEXT("Volume"), 1.f)));
	SetMusicVolume(Read(TEXT("MusicVolume"), 0.6f));
	SetCameraSpeed(Read(TEXT("CameraSpeed"), 1.f));
	SetFrameLimit(FMath::RoundToInt32(FMath::Clamp(Read(TEXT("FrameLimit"), DefaultFrameLimit), -1.f, 1000.f)));
	bHelpSeen = Read(TEXT("HelpSeen"), 0.f) > 0.5f;
}

void FMdlSettings::Save()
{
	// 엔진 설정 파일은 바꿔 쓰는 도중에 없어질 수 있어 저장 칸과 같은 방식으로 따로 적음
	const FString Text = FString::Printf(TEXT("EffectVolume=%f\nMusicVolume=%f\nCameraSpeed=%f\nFrameLimit=%d\nHelpSeen=%d\n"), Volume, MusicVolume, CameraSpeed, FrameLimit, bHelpSeen);
	const FTCHARToUTF8 Utf8(*Text);
	FMdlSaveStore::WriteBytes(FileName, TArray<uint8>(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length()));
}

TConstArrayView<int32> FMdlSettings::GetFrameLimits()
{
	return FrameLimits;
}

void FMdlSettings::SetFrameLimit(int32 InLimit)
{
	FrameLimit = GetFrameLimits().Contains(InLimit) ? InLimit : DefaultFrameLimit;
	if (CanChangeWindow())
	{
		// 화면 설정을 저장할 때 엔진이 다른 값으로 되돌리지 않게 함께 맞춤
		GEngine->GetGameUserSettings()->SetFrameRateLimit(FrameLimit);
		GEngine->SetMaxFPS(FrameLimit);
	}
}

bool FMdlSettings::CanChangeWindow()
{
	return !GIsEditor && GEngine && GEngine->GetGameUserSettings();
}

FMdlVideo FMdlSettings::GetVideo()
{
	FMdlVideo Video;
	if (CanChangeWindow())
	{
		const UGameUserSettings* Settings = GEngine->GetGameUserSettings();
		Video.bFull = Settings->GetFullscreenMode() != EWindowMode::Windowed;
		Video.Size = Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen ? Settings->GetDesktopResolution() : Settings->GetScreenResolution();
	}
	return Video;
}

void FMdlSettings::ApplyVideo(const FMdlVideo& Video)
{
	if (!CanChangeWindow())
	{
		return;
	}
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	// 모니터와 같은 크기면 창 전환이 빠른 테두리 없는 화면을 사용
	const bool bNative = Video.Size == Settings->GetDesktopResolution();
	Settings->SetScreenResolution(Video.Size);
	Settings->SetFullscreenMode(!Video.bFull ? EWindowMode::Windowed : bNative ? EWindowMode::WindowedFullscreen : EWindowMode::Fullscreen);
	Settings->ApplyResolutionSettings(false);
	Settings->ConfirmVideoMode();
	Settings->SaveSettings();
}

TArray<FIntPoint> FMdlSettings::GetSizes()
{
	TArray<FIntPoint> Found;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Found);
	TArray<FIntPoint> Sizes;
	for (const FIntPoint& Size : Found)
	{
		if (Size.X >= 1280 && Size.Y >= 720)
		{
			Sizes.AddUnique(Size);
		}
	}
	Sizes.AddUnique(GetVideo().Size);
	Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	return Sizes;
}
