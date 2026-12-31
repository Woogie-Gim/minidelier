#pragma once

#include "CoreMinimal.h"

class UMdlSaveGame;

enum class EMdlSaveState : uint8
{
	Empty,
	Ok,
	/** 파일이 깨져 바로 앞 저장을 읽음 */
	Recovered,
	Broken
};

/** 저장 파일을 읽고 씀. 깨진 파일은 풀기 전에 걸러 냄 */
class MINIDELIER_API FMdlSaveStore
{
public:
	static constexpr int32 NumSlots = 3;

	/** 칸은 0부터. 파일 이름은 1부터 */
	static FString GetSlotName(int32 Slot);
	static FString GetPath(const FString& Name);
	static UMdlSaveGame* Load(const FString& Name, EMdlSaveState& OutState);
	/** 임시 파일에 쓴 뒤 바꿔 넣고 앞 저장은 .bak으로 남김 */
	static bool Save(const FString& Name, UMdlSaveGame& Game);
	static void Delete(const FString& Name);
	/** 칸이 생기기 전의 저장을 빈 칸으로 옮김 */
	static bool MoveOld(const FString& OldName, const FString& Name);

	/** 검증값을 붙여 안전하게 씀. 설정도 같은 방식으로 저장 */
	static bool WriteBytes(const FString& Name, const TArray<uint8>& Bytes);
	/** 깨졌으면 앞 파일을 읽음. 둘 다 없거나 깨졌으면 거짓 */
	static bool ReadBytes(const FString& Name, TArray<uint8>& OutBytes);

private:
	static UMdlSaveGame* Read(const FString& Path);
	static bool Unpack(const TArray<uint8>& File, TArray<uint8>& OutBytes);
};
