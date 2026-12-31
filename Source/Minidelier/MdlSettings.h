#pragma once

#include "CoreMinimal.h"

/** 화면 크기와 전체 화면 여부 */
struct FMdlVideo
{
	FIntPoint Size = FIntPoint(1920, 1080);
	bool bFull = false;

	bool operator==(const FMdlVideo& Other) const { return Size == Other.Size && bFull == Other.bFull; }
	bool operator!=(const FMdlVideo& Other) const { return !(*this == Other); }
};

/** 진행 저장과 따로 두는 사용자 설정 */
class MINIDELIER_API FMdlSettings
{
public:
	static constexpr float MinCameraSpeed = 0.5f;
	static constexpr float MaxCameraSpeed = 2.f;

	static void Load();
	static void Save();
	static float GetVolume() { return Volume; }
	static void SetVolume(float InVolume) { Volume = FMath::Clamp(InVolume, 0.f, 1.f); }

	static float GetMusicVolume() { return MusicVolume; }
	static void SetMusicVolume(float InVolume) { MusicVolume = FMath::Clamp(InVolume, 0.f, 1.f); }

	/** WASD 이동 속도의 배율 */
	static float GetCameraSpeed() { return CameraSpeed; }
	static void SetCameraSpeed(float InSpeed) { CameraSpeed = FMath::Clamp(InSpeed, MinCameraSpeed, MaxCameraSpeed); }

	/** 초당 프레임 제한. 0은 제한 없음 */
	static int32 GetFrameLimit() { return FrameLimit; }
	/** 목록에 없는 값은 기본값으로 바꾸고 바로 적용 */
	static void SetFrameLimit(int32 InLimit);
	static TConstArrayView<int32> GetFrameLimits();

	/** 게임 방법을 한 번 보여 줬는지 */
	static bool IsHelpSeen() { return bHelpSeen; }
	static void SetHelpSeen(bool bSeen) { bHelpSeen = bSeen; }

	/** 에디터 안에서는 창을 바꿀 수 없음 */
	static bool CanChangeWindow();
	static FMdlVideo GetVideo();
	/** 바로 적용하고 저장 */
	static void ApplyVideo(const FMdlVideo& Video);
	/** 고를 수 있는 해상도. 작은 것부터 */
	static TArray<FIntPoint> GetSizes();

private:
	static float Volume;
	static float MusicVolume;
	static float CameraSpeed;
	static int32 FrameLimit;
	static bool bHelpSeen;
};
