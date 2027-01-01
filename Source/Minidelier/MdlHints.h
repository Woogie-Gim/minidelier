#pragma once

#include "CoreMinimal.h"

struct FMdlPartDef;

/** 눈으로 구별하기 어려운 부품에 보여 줄 안내 문구의 키. 없으면 빈 글 */
namespace FMdlHints
{
	/** 처음 집었을 때 */
	MINIDELIER_API FString ForPick(const FMdlPartDef& Part);
	/** 헷갈리기 쉬운 서랍에 잘못 넣었을 때 */
	MINIDELIER_API FString ForWrong(const FMdlPartDef& Part, const FMdlPartDef& Drawer);
	/** 분류 트레이가 받지 않을 때. 섞어 들지 못하는 이유도 같음 */
	MINIDELIER_API FString ForTray(const FMdlPartDef& Part);
}
