// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/TypeSelect.h>
#include <CarbonCore/Script.h>
#include <CarbonCore/StringCompare.h>
#include <CarbonCore/MixedModeCallable.h>
#include <HIToolbox/Events.h>
#include <string.h>

#if !__LP64__
IndexToStringUPP NewIndexToStringUPP(IndexToStringProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeIndexToStringUPP(IndexToStringUPP userUPP)
{
}

Boolean InvokeIndexToStringUPP(short item, ScriptCode* itemsScript, StringPtr* itemsStringPtr, void* yourDataPtr, IndexToStringUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(item, itemsScript, itemsStringPtr, yourDataPtr) : false;
}

void TypeSelectClear(TypeSelectRecord* tsr)
{
	if (tsr)
	{
		tsr->tsrLastKeyTime = 0;
		tsr->tsrKeyStrokes[0] = 0;
		tsr->tsrScript = GetScriptManagerVariable(smKeyScript);
	}
}

Boolean TypeSelectNewKey(const EventRecord* theEvent, TypeSelectRecord* tsr)
{
	// Which events add a keystroke, and for how long keystrokes are joined, are as measured on Mac OS X 10.14.4 i386
	if (!theEvent || !tsr || theEvent->what != keyDown || (theEvent->modifiers & cmdKey))
		return false;

	UInt8 character = theEvent->message & charCodeMask;

	if (character == kBackspaceCharCode || character == kEscapeCharCode)
		return false;

	ScriptCode script = GetScriptManagerVariable(smKeyScript);
	UInt32 elapsed = theEvent->when - (UInt32) tsr->tsrLastKeyTime;

	if (elapsed > 2 * GetDblTime() || tsr->tsrScript != script)
		tsr->tsrKeyStrokes[0] = 0;
	if (tsr->tsrKeyStrokes[0] >= sizeof(tsr->tsrKeyStrokes) - 1)
		return false;
	tsr->tsrScript = script;
	tsr->tsrLastKeyTime = theEvent->when;
	UInt8 length = tsr->tsrKeyStrokes[0] + 1;

	tsr->tsrKeyStrokes[0] = length;
	tsr->tsrKeyStrokes[length] = character;
	return true;
}

static CFStringRef copyScriptString(ConstStr255Param string, ScriptCode script)
{
	return CFStringCreateWithPascalString(NULL, string, (CFStringEncoding) script);
}

// The sign of the comparison of the whole strings, ignoring case: a prefix of the item is less than it
short TypeSelectCompare(const TypeSelectRecord* tsr, ScriptCode testStringScript, StringPtr testStringPtr)
{
	if (!tsr || !testStringPtr)
		return 0;
	CFStringRef keys = copyScriptString(tsr->tsrKeyStrokes, tsr->tsrScript);
	CFStringRef test = copyScriptString(testStringPtr, testStringScript);
	short order;

	if (keys && test)
		order = (short) CFStringCompare(keys, test, kCFCompareCaseInsensitive | kCFCompareLocalized);
	else
		order = CompareString(tsr->tsrKeyStrokes, testStringPtr, NULL);
	if (keys)
		CFRelease(keys);
	if (test)
		CFRelease(test);
	return order;
}

typedef struct {
	short item;                 // 0 while there is none
	ScriptCode script;
	Str255 string;
} Candidate;

// Keeps the item if it is the first candidate or sorts before (direction -1) or after (1) the one kept; an equal one
// replaces it only when the last of equals is wanted
static void consider(Candidate* best, short item, ScriptCode script, ConstStr255Param string, int direction, Boolean lastOfEquals)
{
	if (best->item)
	{
		TypeSelectRecord kept = { 0 };
		size_t length = best->string[0] < 63 ? best->string[0] : 63;

		kept.tsrScript = best->script;
		kept.tsrKeyStrokes[0] = (UInt8) length;
		memcpy(kept.tsrKeyStrokes + 1, best->string + 1, length);
		// the order of the kept string relative to the new one
		int order = TypeSelectCompare(&kept, script, (StringPtr) string);

		if (!(order == -direction || (order == 0 && lastOfEquals)))
			return;
	}
	best->item = item;
	best->script = script;
	memcpy(best->string, string, string[0] + 1);
}

// The callback's indexes are 1 to listSize, and the list need not be sorted. Normal: the smallest item not below the keys,
// else the largest. Next: the smallest item above the keys, else the smallest. Previous: the largest item below the keys
// (the last of equal ones), else the largest. Measured on Mac OS X 10.14.4 i386. Test: tests/src/carbon_cb_type_select.c
short TypeSelectFindItem(const TypeSelectRecord* tsr, short listSize, TSCode selectMode, IndexToStringUPP getStringProc, void* yourDataPtr)
{
	if (!tsr || !getStringProc)
		return 0;
	Candidate match = { 0 }, fallback = { 0 };

	for (int item = 1; item <= listSize; item++)
	{
		ScriptCode script = smSystemScript;   // for a callback that leaves it alone
		StringPtr string = NULL;

		if (!InvokeIndexToStringUPP(item, &script, &string, yourDataPtr, getStringProc) || !string)
			continue;

		short order = TypeSelectCompare(tsr, script, string);

		if (selectMode == tsPreviousSelectMode)
		{
			if (order > 0)
				consider(&match, item, script, string, 1, true);
			consider(&fallback, item, script, string, 1, false);
		}
		else
		{
			if (order < 0 || (order == 0 && selectMode == tsNormalSelectMode))
				consider(&match, item, script, string, -1, false);
			consider(&fallback, item, script, string, selectMode == tsNormalSelectMode ? 1 : -1, false);
		}
	}
	return match.item ? match.item : fallback.item;
}
#endif
