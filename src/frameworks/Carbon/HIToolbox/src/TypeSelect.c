// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/TypeSelect.h>
#include <CarbonCore/Script.h>
#include <CarbonCore/StringCompare.h>
#include <CarbonCore/MixedModeCallable.h>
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
	if (!theEvent || !tsr || (theEvent->what != keyDown && theEvent->what != autoKey) ||
		(theEvent->modifiers & (cmdKey | controlKey)))
		return false;

	UInt8 character = theEvent->message & charCodeMask;

	if (character < 0x20 || character == 0x7f)
		return false;

	ScriptCode script = GetScriptManagerVariable(smKeyScript);
	UInt32 elapsed = theEvent->when - (UInt32) tsr->tsrLastKeyTime;

	// GUESS: use the configured double-click time to decide whether two keystrokes belong to one selection.
	if (elapsed > GetDblTime() || tsr->tsrScript != script)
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

short TypeSelectCompare(const TypeSelectRecord* tsr, ScriptCode testStringScript, StringPtr testStringPtr)
{
	if (!tsr || !testStringPtr)
		return 0;
	CFStringRef keys = copyScriptString(tsr->tsrKeyStrokes, tsr->tsrScript);
	CFStringRef test = copyScriptString(testStringPtr, testStringScript);
	short order;

	if (keys && test)
	{
		CFOptionFlags options = kCFCompareCaseInsensitive | kCFCompareDiacriticInsensitive | kCFCompareLocalized;
		Boolean contains = CFStringFindWithOptions(test, keys, CFRangeMake(0, CFStringGetLength(test)), options | kCFCompareAnchored, NULL);

		order = contains ? 0 : (short) CFStringCompare(keys, test, options);
	}
	else
		order = CompareString(tsr->tsrKeyStrokes, testStringPtr, NULL);
	if (keys)
		CFRelease(keys);
	if (test)
		CFRelease(test);
	return order;
}

short TypeSelectFindItem(const TypeSelectRecord* tsr, short listSize, TSCode selectMode, IndexToStringUPP getStringProc, void* yourDataPtr)
{
	if (!tsr || !tsr->tsrKeyStrokes[0] || !getStringProc)
		return -1;
	short match = -1;

	// GUESS: directional searches use the order supplied by the list's callback.
	for (short item = 0; item < listSize; item++)
	{
		ScriptCode script;
		StringPtr string = NULL;

		if (!InvokeIndexToStringUPP(item, &script, &string, yourDataPtr, getStringProc) || !string)
			continue;

		short order = TypeSelectCompare(tsr, script, string);

		if ((selectMode == tsNormalSelectMode && order == 0) || (selectMode == tsNextSelectMode && order < 0))
			return item;
		if (selectMode == tsPreviousSelectMode && order > 0)
			match = item;
	}
	return match;
}
#endif
