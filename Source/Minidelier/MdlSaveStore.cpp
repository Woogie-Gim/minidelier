#include "MdlSaveStore.h"

#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "MdlSaveGame.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogMdlSave, Log, All);

namespace
{
	constexpr uint32 Magic = 0x534C444D;
	constexpr uint32 Version = 1;

	struct FHeader
	{
		uint32 Magic = 0;
		uint32 Version = 0;
		int32 Size = 0;
		uint32 Crc = 0;
	};

	/** 백신이나 색인 프로그램이 잠깐 잡고 있을 수 있어 몇 번 다시 시도 */
	bool MoveFile(const FString& To, const FString& From)
	{
		for (int32 Try = 0; Try < 6; ++Try)
		{
			if (IFileManager::Get().Move(*To, *From, true, false, false, true))
			{
				return true;
			}
			FPlatformProcess::Sleep(0.03f);
		}
		return false;
	}
}

FString FMdlSaveStore::GetSlotName(int32 Slot)
{
	return FString::Printf(TEXT("Minidelier_%d"), Slot + 1);
}

FString FMdlSaveStore::GetPath(const FString& Name)
{
	return FPaths::ProjectSavedDir() / TEXT("SaveGames") / Name + TEXT(".sav");
}

bool FMdlSaveStore::Unpack(const TArray<uint8>& File, TArray<uint8>& OutBytes)
{
	FHeader Header;
	if (File.Num() <= static_cast<int32>(sizeof(Header)))
	{
		return false;
	}
	FMemory::Memcpy(&Header, File.GetData(), sizeof(Header));
	if (Header.Magic == Magic)
	{
		if (Header.Version != Version || Header.Size != File.Num() - static_cast<int32>(sizeof(Header)))
		{
			return false;
		}
		OutBytes = TArray<uint8>(File.GetData() + sizeof(Header), Header.Size);
		return FCrc::MemCrc32(OutBytes.GetData(), OutBytes.Num()) == Header.Crc;
	}
	// 칸이 생기기 전의 파일. 검증값이 없어 앞뒤 모양만 확인
	const uint8 Start[] = { 'G', 'V', 'A', 'S' };
	const uint8 End[] = { 'N', 'o', 'n', 'e', 0, 0, 0, 0, 0 };
	if (FMemory::Memcmp(File.GetData(), Start, sizeof(Start)) != 0 || FMemory::Memcmp(File.GetData() + File.Num() - sizeof(End), End, sizeof(End)) != 0)
	{
		return false;
	}
	OutBytes = File;
	return true;
}

UMdlSaveGame* FMdlSaveStore::Read(const FString& Path)
{
	TArray<uint8> File;
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(File, *Path, FILEREAD_Silent) || !Unpack(File, Bytes))
	{
		return nullptr;
	}
	UMdlSaveGame* Game = Cast<UMdlSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (Game && Game->SavedAt == FDateTime())
	{
		// 시각을 적지 않던 저장은 파일의 시각을 사용
		const FTimespan Zone = FDateTime::Now() - FDateTime::UtcNow();
		Game->SavedAt = IFileManager::Get().GetTimeStamp(*Path) + Zone;
		Game->TotalSeconds = FMath::Max(Game->TotalSeconds, Game->ActiveSeconds);
	}
	return Game;
}

UMdlSaveGame* FMdlSaveStore::Load(const FString& Name, EMdlSaveState& OutState)
{
	const FString Path = GetPath(Name);
	const FString Backup = Path + TEXT(".bak");
	IFileManager& Files = IFileManager::Get();
	if (!Files.FileExists(*Path) && !Files.FileExists(*Backup))
	{
		OutState = EMdlSaveState::Empty;
		return nullptr;
	}
	if (UMdlSaveGame* Game = Read(Path))
	{
		OutState = EMdlSaveState::Ok;
		return Game;
	}
	UMdlSaveGame* Game = Read(Backup);
	OutState = Game ? EMdlSaveState::Recovered : EMdlSaveState::Broken;
	UE_LOG(LogMdlSave, Warning, TEXT("저장 파일을 읽지 못함: %s. 앞 저장 %s"), *Name, Game ? TEXT("사용") : TEXT("없음"));
	return Game;
}

bool FMdlSaveStore::Save(const FString& Name, UMdlSaveGame& Game)
{
	TArray<uint8> Bytes;
	return !Name.IsEmpty() && UGameplayStatics::SaveGameToMemory(&Game, Bytes) && WriteBytes(Name, Bytes);
}

bool FMdlSaveStore::ReadBytes(const FString& Name, TArray<uint8>& OutBytes)
{
	for (const TCHAR* Tail : { TEXT(""), TEXT(".bak") })
	{
		TArray<uint8> File;
		if (FFileHelper::LoadFileToArray(File, *(GetPath(Name) + Tail), FILEREAD_Silent) && Unpack(File, OutBytes))
		{
			return true;
		}
	}
	return false;
}

bool FMdlSaveStore::WriteBytes(const FString& Name, const TArray<uint8>& Bytes)
{
	FHeader Header;
	Header.Magic = Magic;
	Header.Version = Version;
	Header.Size = Bytes.Num();
	Header.Crc = FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
	TArray<uint8> File(reinterpret_cast<const uint8*>(&Header), sizeof(Header));
	File.Append(Bytes);

	const FString Path = GetPath(Name);
	const FString Temp = Path + TEXT(".tmp");
	const FString Backup = Path + TEXT(".bak");
	IFileManager& Files = IFileManager::Get();
	if (!FFileHelper::SaveArrayToFile(File, *Temp))
	{
		Files.Delete(*Temp, false, false, true);
		return false;
	}
	// 깨진 파일로 멀쩡한 앞 저장을 덮지 않음
	TArray<uint8> Old;
	TArray<uint8> OldBytes;
	if (FFileHelper::LoadFileToArray(Old, *Path, FILEREAD_Silent) && Unpack(Old, OldBytes))
	{
		MoveFile(Backup, Path);
	}
	return MoveFile(Path, Temp);
}

void FMdlSaveStore::Delete(const FString& Name)
{
	const FString Path = GetPath(Name);
	for (const TCHAR* Tail : { TEXT(""), TEXT(".bak"), TEXT(".tmp") })
	{
		IFileManager::Get().Delete(*(Path + Tail), false, false, true);
	}
}

bool FMdlSaveStore::MoveOld(const FString& OldName, const FString& Name)
{
	IFileManager& Files = IFileManager::Get();
	const FString From = GetPath(OldName);
	const FString To = GetPath(Name);
	if (!Files.FileExists(*From) || Files.FileExists(*To) || Files.FileExists(*(To + TEXT(".bak"))))
	{
		return false;
	}
	return Files.Move(*To, *From, false, false, false, true);
}
