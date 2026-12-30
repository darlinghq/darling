/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <QD/ATSUnicodeGlyphs.h>
#include <QD/ATSUnicodeTypes.h>
#include <CarbonCore/MixedModeCallable.h>

RedrawBackgroundUPP NewRedrawBackgroundUPP(RedrawBackgroundProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeRedrawBackgroundUPP(RedrawBackgroundUPP userUPP) { }

Boolean InvokeRedrawBackgroundUPP(ATSUTextLayout iLayout, UniCharArrayOffset iTextOffset, UniCharCount iTextLength, ATSTrapezoid iUnhighlightArea[], ItemCount iTrapezoidCount, RedrawBackgroundUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(iLayout, iTextOffset, iTextLength, iUnhighlightArea, iTrapezoidCount);
}

ATSQuadraticNewPathUPP NewATSQuadraticNewPathUPP(ATSQuadraticNewPathProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSQuadraticNewPathUPP(ATSQuadraticNewPathUPP userUPP) { }

OSStatus InvokeATSQuadraticNewPathUPP(void *callBackDataPtr, ATSQuadraticNewPathUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(callBackDataPtr);
}

ATSQuadraticLineUPP NewATSQuadraticLineUPP(ATSQuadraticLineProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSQuadraticLineUPP(ATSQuadraticLineUPP userUPP) { }

OSStatus InvokeATSQuadraticLineUPP(const Float32Point *pt1, const Float32Point *pt2, void *callBackDataPtr, ATSQuadraticLineUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(pt1, pt2, callBackDataPtr);
}

ATSQuadraticCurveUPP NewATSQuadraticCurveUPP(ATSQuadraticCurveProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSQuadraticCurveUPP(ATSQuadraticCurveUPP userUPP) { }

OSStatus InvokeATSQuadraticCurveUPP(const Float32Point *pt1, const Float32Point *controlPt, const Float32Point *pt2, void *callBackDataPtr, ATSQuadraticCurveUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(pt1, controlPt, pt2, callBackDataPtr);
}

ATSQuadraticClosePathUPP NewATSQuadraticClosePathUPP(ATSQuadraticClosePathProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSQuadraticClosePathUPP(ATSQuadraticClosePathUPP userUPP) { }

OSStatus InvokeATSQuadraticClosePathUPP(void *callBackDataPtr, ATSQuadraticClosePathUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(callBackDataPtr);
}

ATSCubicMoveToUPP NewATSCubicMoveToUPP(ATSCubicMoveToProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSCubicMoveToUPP(ATSCubicMoveToUPP userUPP) { }

OSStatus InvokeATSCubicMoveToUPP(const Float32Point *pt, void *callBackDataPtr, ATSCubicMoveToUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(pt, callBackDataPtr);
}

ATSCubicLineToUPP NewATSCubicLineToUPP(ATSCubicLineToProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSCubicLineToUPP(ATSCubicLineToUPP userUPP) { }

OSStatus InvokeATSCubicLineToUPP(const Float32Point *pt, void *callBackDataPtr, ATSCubicLineToUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(pt, callBackDataPtr);
}

ATSCubicCurveToUPP NewATSCubicCurveToUPP(ATSCubicCurveToProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSCubicCurveToUPP(ATSCubicCurveToUPP userUPP) { }

OSStatus InvokeATSCubicCurveToUPP(const Float32Point *pt1, const Float32Point *pt2, const Float32Point *pt3, void *callBackDataPtr, ATSCubicCurveToUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(pt1, pt2, pt3, callBackDataPtr);
}

ATSCubicClosePathUPP NewATSCubicClosePathUPP(ATSCubicClosePathProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeATSCubicClosePathUPP(ATSCubicClosePathUPP userUPP) { }

OSStatus InvokeATSCubicClosePathUPP(void *callBackDataPtr, ATSCubicClosePathUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(callBackDataPtr);
}
#endif
