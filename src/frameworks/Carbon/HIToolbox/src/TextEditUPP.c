// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/TextEdit.h>
#include <CarbonCore/MixedModeCallable.h>

#if !__LP64__
#define UPP(name) \
	name##UPP New##name##UPP(name##ProcPtr userRoutine) \
	{ \
		return userRoutine; \
	} \
	void Dispose##name##UPP(name##UPP userUPP) \
	{ \
	}

UPP(HighHook)
UPP(EOLHook)
UPP(CaretHook)
UPP(WidthHook)
UPP(TextWidthHook)
UPP(NWidthHook)
UPP(DrawHook)
UPP(HitTestHook)
UPP(TEFindWord)
UPP(TERecalc)
UPP(TEDoText)
UPP(TEClickLoop)

#undef UPP

void InvokeHighHookUPP(const Rect* r, TEPtr pTE, HighHookUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(r, pTE);
}

Boolean InvokeEOLHookUPP(char theChar, TEPtr pTE, TEHandle hTE, EOLHookUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(theChar, pTE, hTE) : 0;
}

void InvokeCaretHookUPP(const Rect* r, TEPtr pTE, CaretHookUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(r, pTE);
}

unsigned InvokeWidthHookUPP(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE, TEHandle hTE,
	WidthHookUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(textLen, textOffset, textBufferPtr, pTE, hTE) : 0;
}

unsigned InvokeTextWidthHookUPP(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE,
	TEHandle hTE, TextWidthHookUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(textLen, textOffset, textBufferPtr, pTE, hTE) : 0;
}

unsigned InvokeNWidthHookUPP(unsigned short styleRunLen, unsigned short styleRunOffset, short slop, short direction,
	void* textBufferPtr, short* lineStart, TEPtr pTE, TEHandle hTE, NWidthHookUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(styleRunLen, styleRunOffset, slop, direction, textBufferPtr, lineStart, pTE, hTE) : 0;
}

void InvokeDrawHookUPP(unsigned short textOffset, unsigned short drawLen, void* textBufferPtr, TEPtr pTE, TEHandle hTE,
	DrawHookUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(textOffset, drawLen, textBufferPtr, pTE, hTE);
}

Boolean InvokeHitTestHookUPP(unsigned short styleRunLen, unsigned short styleRunOffset, unsigned short slop,
	void* textBufferPtr, TEPtr pTE, TEHandle hTE, unsigned short* pixelWidth, unsigned short* charOffset, Boolean* pixelInChar,
	HitTestHookUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(styleRunLen, styleRunOffset, slop, textBufferPtr, pTE, hTE, pixelWidth, charOffset, pixelInChar) : 0;
}

void InvokeTEFindWordUPP(unsigned short currentPos, short caller, TEPtr pTE, TEHandle hTE, unsigned short* wordStart,
	unsigned short* wordEnd, TEFindWordUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(currentPos, caller, pTE, hTE, wordStart, wordEnd);
}

void InvokeTERecalcUPP(TEPtr pTE, unsigned short changeLength, unsigned short* lineStart, unsigned short* firstChar,
	unsigned short* lastChar, TERecalcUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(pTE, changeLength, lineStart, firstChar, lastChar);
}

void InvokeTEDoTextUPP(TEPtr pTE, unsigned short firstChar, unsigned short lastChar, short selector,
	GrafPtr* currentGrafPort, short* charPosition, TEDoTextUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(pTE, firstChar, lastChar, selector, currentGrafPort, charPosition);
}

Boolean InvokeTEClickLoopUPP(TEPtr pTE, TEClickLoopUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(pTE) : 0;
}

#endif
