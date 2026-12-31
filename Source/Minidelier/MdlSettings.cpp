#include "MdlSettings.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* Section = TEXT("Minidelier");
}

float FMdlSettings::Volume = 1.f;
float FMdlSettings::MusicVolume = 0.6f;

void FMdlSettings::Load()
{
	float Saved = 1.f;
	GConfig->GetFloat(Section, TEXT("Volume"), Saved, GGameUserSettingsIni);
	SetVolume(Saved);
	float SavedMusic = 0.6f;
	GConfig->GetFloat(Section, TEXT("MusicVolume"), SavedMusic, GGameUserSettingsIni);
	SetMusicVolume(SavedMusic);
}

void FMdlSettings::Save()
{
	GConfig->SetFloat(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool FMdlSettings::CanChangeWindow()
{
	return !GIsEditor && GEngine && GEngine->GetGameUserSettings();
}

bool FMdlSettings::IsFullscreen()
{
	return CanChangeWindow() && GEngine->GetGameUserSettings()->GetFullscreenMode() != EWindowMode::Windowed;
}

void FMdlSettings::ToggleFullscreen()
{
	if (CanChangeWindow())
	{
		UGameUserSettings* Settings = GEngine->GetGameUserSettings();
		Settings->SetFullscreenMode(IsFullscreen() ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
		Settings->ApplyResolutionSettings(false);
		Settings->SaveSettings();
	}
}
