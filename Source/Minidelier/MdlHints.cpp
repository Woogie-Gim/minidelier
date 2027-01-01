#include "MdlHints.h"

#include "MdlData.h"

FString FMdlHints::ForPick(const FMdlPartDef& Part)
{
	return !Part.BackMark.IsNone() ? TEXT("hint.mark") : !Part.Pair.IsNone() ? TEXT("hint.pair") : Part.bManual ? TEXT("hint.crack") : TEXT("");
}

FString FMdlHints::ForWrong(const FMdlPartDef& Part, const FMdlPartDef& Drawer)
{
	if (!Part.BackMark.IsNone() && !Drawer.BackMark.IsNone())
	{
		return TEXT("hint.mark_wrong");
	}
	if (!Part.Pair.IsNone() && Part.Pair == Drawer.Id)
	{
		return TEXT("hint.pair_wrong");
	}
	return Part.bManual && Drawer.bManual && Part.BackMark.IsNone() && Drawer.BackMark.IsNone() ? TEXT("hint.crack_wrong") : TEXT("");
}

FString FMdlHints::ForTray(const FMdlPartDef& Part)
{
	return !Part.bManual ? TEXT("") : Part.BackMark.IsNone() ? TEXT("hint.tray_crack") : TEXT("hint.tray_mark");
}
