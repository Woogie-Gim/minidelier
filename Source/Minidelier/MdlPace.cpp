#include "MdlPace.h"

void FMdlPace::Init(float InActiveSeconds, float InAverageMinutes, float InIdleSeconds, float InBoostPerMinute)
{
	ActiveSeconds = FMath::Max(0.f, InActiveSeconds);
	AverageMinutes = InAverageMinutes;
	IdleSeconds = InIdleSeconds;
	BoostPerMinute = InBoostPerMinute;
	// 첫 조작 전에는 재지 않음
	SinceAction = IdleSeconds;
}

void FMdlPace::Tick(float DeltaSeconds, bool bActed)
{
	SinceAction = bActed ? 0.f : SinceAction + DeltaSeconds;
	if (SinceAction < IdleSeconds)
	{
		ActiveSeconds += DeltaSeconds;
	}
}

float FMdlPace::GetBoost() const
{
	const float OverMinutes = AverageMinutes > 0.f ? ActiveSeconds / 60.f - AverageMinutes : 0.f;
	return 1.f + BoostPerMinute * FMath::Max(0, FMath::FloorToInt32(OverMinutes));
}
