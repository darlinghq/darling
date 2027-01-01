// Copyright (C) 2026 Lubos Dolezel

#ifndef _HITOOLBOX_TYPESELECT_H_
#define _HITOOLBOX_TYPESELECT_H_

#include <HIToolbox/Events.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
#pragma pack(push, 2)
typedef struct TypeSelectRecord {
	unsigned long tsrLastKeyTime;
	ScriptCode tsrScript;
	Str63 tsrKeyStrokes;
} TypeSelectRecord;
#pragma pack(pop)

typedef SInt16 TSCode;
enum {
	tsPreviousSelectMode = -1,
	tsNormalSelectMode = 0,
	tsNextSelectMode = 1,
};
typedef Boolean (*IndexToStringProcPtr)(short item, ScriptCode* itemsScript, StringPtr* itemsStringPtr, void* yourDataPtr);
typedef IndexToStringProcPtr IndexToStringUPP;

void TypeSelectClear(TypeSelectRecord* tsr);
Boolean TypeSelectNewKey(const EventRecord* theEvent, TypeSelectRecord* tsr);
short TypeSelectFindItem(const TypeSelectRecord* tsr, short listSize, TSCode selectMode, IndexToStringUPP getStringProc, void* yourDataPtr);
short TypeSelectCompare(const TypeSelectRecord* tsr, ScriptCode testStringScript, StringPtr testStringPtr);
IndexToStringUPP NewIndexToStringUPP(IndexToStringProcPtr userRoutine);
void DisposeIndexToStringUPP(IndexToStringUPP userUPP);
Boolean InvokeIndexToStringUPP(short item, ScriptCode* itemsScript, StringPtr* itemsStringPtr, void* yourDataPtr, IndexToStringUPP userUPP);
#endif

#ifdef __cplusplus
}
#endif

#endif
