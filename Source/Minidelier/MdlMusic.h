#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MdlMusic.generated.h"

class UAudioComponent;

/** 배경음악. 네 곡을 돌려 틀고 집이 지어질수록 악기를 늘림 */
UCLASS()
class UMdlMusic : public UObject
{
	GENERATED_BODY()

public:
	/** Progress는 집이 지어진 비율 */
	void Tick(float DeltaSeconds, float Progress);
	void Start(int32 InSong);

private:
	void Play();

	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> Layers;
	TArray<float> Volumes;
	int32 Song = 0;
	float SongTime = 0.f;
	/** 곡을 바꿀 때 줄었다 커지는 전체 크기 */
	float Fade = 0.f;
};
