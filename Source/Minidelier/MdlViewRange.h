#pragma once

#include "CoreMinimal.h"

struct FMdlStageDef;

/** 시야를 옮길 수 있는 범위. 가까이 볼수록 넓어지고 멀리 보면 기본 위치 둘레만 허용 */
struct MINIDELIER_API FMdlViewRange
{
	static constexpr float NearDistance = 130.f;
	/** 16:9 화면의 가로 시야각 */
	static constexpr float BaseFieldOfView = 35.f;

	/** 기본 시점의 초점 */
	FVector2D Home = FVector2D::ZeroVector;
	/** 집, 더미, 서랍장이 놓인 구역 */
	FBox2D Work = FBox2D(ForceInit);
	float FarDistance = 305.f;

	void Setup(const FMdlStageDef& Stage, double HouseRadius);
	FVector2D Clamp(const FVector2D& Focus, float Distance) const;
	/** 16:9보다 넓은 화면은 위아래가 잘리지 않게 옆으로 더 보여 줌 */
	static float GetFieldOfView(double Aspect);
	/** 화면 기준 앞과 오른쪽 입력을 작업대 위의 이동으로 바꿈. 멀리 볼수록 빠름 */
	static FVector2D GetStep(const FVector2D& Input, float Yaw, float Distance, float DeltaSeconds);
};
