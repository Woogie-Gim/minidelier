#pragma once

#include "CoreMinimal.h"

class AMdlGameMode;

/** -MdlBench=수량 으로 실행하는 성능 측정. 결과는 Saved/Bench에 저장하고 종료 */
class FMdlBenchmark
{
public:
	void Start(int32 InParts);
	bool IsRunning() const { return Phase != EPhase::Off; }
	void Tick(AMdlGameMode& GameMode);

private:
	enum class EPhase : uint8 { Off, Pour, Idle, Play };

	struct FSamples
	{
		TArray<double> Frame;
		double Game = 0.0;
		double Render = 0.0;
		double Gpu = 0.0;
	};

	void Begin(EPhase NewPhase, double Now);
	void Finish();
	static FString Describe(const TCHAR* Name, FSamples& Samples);

	EPhase Phase = EPhase::Off;
	int32 Parts = 0;
	double PhaseStart = 0.0;
	double LastTime = 0.0;
	FSamples PourSamples;
	FSamples IdleSamples;
	FSamples PlaySamples;
};
