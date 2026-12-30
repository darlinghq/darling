// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/Controls.h>
#include <CarbonCore/MacErrors.h>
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

UPP(ControlDef)
UPP(ControlKeyFilter)
UPP(ControlCNTLToCollection)
UPP(ControlColor)

SInt32 InvokeControlDefUPP(SInt16 varCode, ControlRef theControl, ControlDefProcMessage message, SInt32 param, ControlDefUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(varCode, theControl, message, param) : 0;
}

ControlKeyFilterResult InvokeControlKeyFilterUPP(ControlRef theControl, SInt16* keyCode, SInt16* charCode, EventModifiers* modifiers, ControlKeyFilterUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(theControl, keyCode, charCode, modifiers) : kControlKeyFilterPassKey;
}

OSStatus InvokeControlCNTLToCollectionUPP(const Rect* bounds, SInt16 value, Boolean visible, SInt16 max,
	SInt16 min, SInt16 procID, SInt32 refCon, ConstStr255Param title, struct OpaqueCollection* collection, ControlCNTLToCollectionUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(bounds, value, visible, max, min, procID, refCon, title, collection) : paramErr;
}

OSStatus InvokeControlColorUPP(ControlRef inControl, SInt16 inMessage, SInt16 inDrawDepth, Boolean inDrawInColor, ControlColorUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(inControl, inMessage, inDrawDepth, inDrawInColor) : paramErr;
}
#endif
