#pragma once

#include "CoreMinimal.h"

/** 조작한 시간만 재고 평균 시간을 넘기면 도구를 빠르게 하는 순수 로직 */
class MINIDELIER_API FMdlPace
{
public:
	void Init(float InActiveSeconds, float InAverageMinutes, float InIdleSeconds, float InBoostPerMinute);
	/** bActed는 이번 프레임에 조작이 있었는지 */
	void Tick(float DeltaSeconds, bool bActed);

	float GetActiveSeconds() const { return ActiveSeconds; }
	/** 자리를 비웠는지 */
	bool IsIdle() const { return SinceAction >= IdleSeconds; }
	/** 도구 속도 배율. 평균 시간 안에서는 1 */
	float GetBoost() const;

private:
	float ActiveSeconds = 0.f;
	/** 마지막 조작 뒤 지난 시간 */
	float SinceAction = 0.f;
	float AverageMinutes = 0.f;
	float IdleSeconds = 30.f;
	float BoostPerMinute = 0.05f;
};
