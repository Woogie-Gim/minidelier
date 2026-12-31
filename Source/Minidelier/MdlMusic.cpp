#include "MdlMusic.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "MdlSettings.h"
#include "Sound/SoundBase.h"

namespace
{
	const TCHAR* const SongNames[] = { TEXT("workbench"), TEXT("afternoon"), TEXT("evening"), TEXT("snowlight") };
	const TCHAR* const LayerNames[] = { TEXT("piano"), TEXT("guitar"), TEXT("strings") };
	/** 악기가 들어오는 집의 진행률 */
	constexpr float LayerStarts[] = { 0.f, 0.25f, 0.6f };
	constexpr float SongSeconds = 230.f;
	constexpr float FadeSeconds = 4.f;
	/** 0이면 재생이 멈춰 박자가 어긋남 */
	constexpr float Silent = 0.0011f;
}

void UMdlMusic::Start(int32 InSong)
{
	Song = InSong % UE_ARRAY_COUNT(SongNames);
	Play();
}

void UMdlMusic::Play()
{
	for (UAudioComponent* Layer : Layers)
	{
		if (Layer)
		{
			Layer->Stop();
		}
	}
	Layers.Reset();
	Volumes.Reset();
	SongTime = 0.f;
	Fade = 0.f;
	for (const TCHAR* Name : LayerNames)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/music_%s_%s.music_%s_%s"), SongNames[Song], Name, SongNames[Song], Name);
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		UAudioComponent* Layer = Sound ? UGameplayStatics::SpawnSound2D(this, Sound, Silent, 1.f, 0.f, nullptr, false, false) : nullptr;
		if (Layer)
		{
			Layer->SetUISound(true);
		}
		Layers.Add(Layer);
		Volumes.Add(0.f);
	}
}

void UMdlMusic::Tick(float DeltaSeconds, float Progress)
{
	if (Layers.IsEmpty())
	{
		return;
	}
	SongTime += DeltaSeconds;
	Fade = FMath::Clamp(Fade + (SongTime > SongSeconds ? -1.f : 1.f) * DeltaSeconds / FadeSeconds, 0.f, 1.f);
	if (SongTime > SongSeconds && Fade <= 0.f)
	{
		Start(Song + 1);
		return;
	}
	for (int32 Index = 0; Index < Layers.Num(); ++Index)
	{
		Volumes[Index] = FMath::FInterpConstantTo(Volumes[Index], Progress >= LayerStarts[Index] ? 1.f : 0.f, DeltaSeconds, 0.25f);
		if (Layers[Index])
		{
			Layers[Index]->SetVolumeMultiplier(FMath::Max(Silent, Volumes[Index] * Fade * FMdlSettings::GetMusicVolume()));
		}
	}
}
