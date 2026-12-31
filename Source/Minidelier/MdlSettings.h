#pragma once

#include "CoreMinimal.h"

/** 진행 저장과 따로 두는 사용자 설정 */
class FMdlSettings
{
public:
	static void Load();
	static void Save();
	static float GetVolume() { return Volume; }
	static void SetVolume(float InVolume) { Volume = FMath::Clamp(InVolume, 0.f, 1.f); }

	static float GetMusicVolume() { return MusicVolume; }
	static void SetMusicVolume(float InVolume) { MusicVolume = FMath::Clamp(InVolume, 0.f, 1.f); }

	/** 에디터 안에서는 창 모드를 바꿀 수 없음 */
	static bool CanChangeWindow();
	static bool IsFullscreen();
	static void ToggleFullscreen();

private:
	static float Volume;
	static float MusicVolume;
};
