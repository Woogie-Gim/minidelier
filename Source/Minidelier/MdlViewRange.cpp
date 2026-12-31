#include "MdlViewRange.h"

#include "MdlData.h"

namespace
{
	/** 서랍장이 차지하는 앞뒤 자리 */
	constexpr double CabinetFront = 9.0;
	/** 끝까지 올렸을 때 뒷줄 개수 글자가 화면 글자 아래에 오는 자리 */
	constexpr double CabinetBack = 57.0;
	constexpr double RowsBack = 48.0;
	constexpr double CabinetRowGap = 30.0;
	/** 가장 멀리 볼 때의 여유. 거리에 곱함 */
	constexpr double FarSlack = 0.06;
	/** 1초에 움직이는 거리. 카메라 거리에 곱함 */
	constexpr double PanSpeed = 0.5;
}

void FMdlViewRange::Setup(const FMdlStageDef& Stage, double HouseRadius)
{
	Home = Stage.ViewFocus;
	FarDistance = Stage.ViewDistance;
	const int32 Columns = FMath::DivideAndRoundUp(Stage.PartIds.Num(), FMath::Max(1, Stage.CabinetRows));
	const double HalfWidth = Columns * Stage.CabinetPitch * 0.5;
	Work = FBox2D(ForceInit);
	Work += FBox2D(Stage.HouseLocation - FVector2D(HouseRadius), Stage.HouseLocation + FVector2D(HouseRadius));
	Work += FBox2D(Stage.PileCenter - Stage.PileHalf, Stage.PileCenter + Stage.PileHalf);
	Work += FBox2D(FVector2D(CabinetFront, -HalfWidth), FVector2D(Stage.CabinetRows > 1 ? RowsBack + (Stage.CabinetRows - 1) * CabinetRowGap : CabinetBack, HalfWidth));
	Work += Home;
}

FVector2D FMdlViewRange::Clamp(const FVector2D& Focus, float Distance) const
{
	const double Open = FMath::Clamp((FarDistance - Distance) / FMath::Max(1.f, FarDistance - NearDistance), 0.f, 1.f);
	const FVector2D Slack(FarDistance * FarSlack);
	const FVector2D Low = FMath::Lerp(Home - Slack, Work.Min, Open);
	const FVector2D High = FMath::Lerp(Home + Slack, Work.Max, Open);
	return FVector2D(FMath::Clamp(Focus.X, Low.X, High.X), FMath::Clamp(Focus.Y, Low.Y, High.Y));
}

FVector2D FMdlViewRange::GetStep(const FVector2D& Input, float Yaw, float Distance, float DeltaSeconds)
{
	return Input.GetSafeNormal().GetRotated(Yaw) * (PanSpeed * Distance * DeltaSeconds);
}

float FMdlViewRange::GetFieldOfView(double Aspect)
{
	const double Half = FMath::Tan(FMath::DegreesToRadians(BaseFieldOfView * 0.5));
	return static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(Half * FMath::Max(1.0, Aspect * 9.0 / 16.0))));
}
