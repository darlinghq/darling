// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/TSMTE.h>
#include <CarbonCore/MixedModeCallable.h>

#if !__LP64__
TSMTEPreUpdateUPP NewTSMTEPreUpdateUPP(TSMTEPreUpdateProcPtr userRoutine)
{
	return userRoutine;
}

TSMTEPostUpdateUPP NewTSMTEPostUpdateUPP(TSMTEPostUpdateProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeTSMTEPreUpdateUPP(TSMTEPreUpdateUPP userUPP)
{
}

void DisposeTSMTEPostUpdateUPP(TSMTEPostUpdateUPP userUPP)
{
}

void InvokeTSMTEPreUpdateUPP(TEHandle textH, long refCon, TSMTEPreUpdateUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(textH, refCon);
}

void InvokeTSMTEPostUpdateUPP(TEHandle textH, long fixLen, long inputAreaStart, long inputAreaEnd,
	long pinStart, long pinEnd, long refCon, TSMTEPostUpdateUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(textH, fixLen, inputAreaStart, inputAreaEnd, pinStart, pinEnd, refCon);
}
#endif
