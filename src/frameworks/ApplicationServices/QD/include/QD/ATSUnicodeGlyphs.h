/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_ATSUnicodeGlyphs_H_
#define _QD_ATSUnicodeGlyphs_H_

#include <ATS/ATSUnicode.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef OSStatus (*ATSQuadraticNewPathProcPtr)(void *callBackDataPtr);
typedef ATSQuadraticNewPathProcPtr ATSQuadraticNewPathUPP;
typedef OSStatus (*ATSQuadraticLineProcPtr)(const Float32Point *pt1, const Float32Point *pt2, void *callBackDataPtr);
typedef ATSQuadraticLineProcPtr ATSQuadraticLineUPP;
typedef OSStatus (*ATSQuadraticCurveProcPtr)(const Float32Point *pt1, const Float32Point *controlPt, const Float32Point *pt2, void *callBackDataPtr);
typedef ATSQuadraticCurveProcPtr ATSQuadraticCurveUPP;
typedef OSStatus (*ATSQuadraticClosePathProcPtr)(void *callBackDataPtr);
typedef ATSQuadraticClosePathProcPtr ATSQuadraticClosePathUPP;
typedef OSStatus (*ATSCubicMoveToProcPtr)(const Float32Point *pt, void *callBackDataPtr);
typedef ATSCubicMoveToProcPtr ATSCubicMoveToUPP;
typedef OSStatus (*ATSCubicLineToProcPtr)(const Float32Point *pt, void *callBackDataPtr);
typedef ATSCubicLineToProcPtr ATSCubicLineToUPP;
typedef OSStatus (*ATSCubicCurveToProcPtr)(const Float32Point *pt1, const Float32Point *pt2, const Float32Point *pt3, void *callBackDataPtr);
typedef ATSCubicCurveToProcPtr ATSCubicCurveToUPP;
typedef OSStatus (*ATSCubicClosePathProcPtr)(void *callBackDataPtr);
typedef ATSCubicClosePathProcPtr ATSCubicClosePathUPP;

ATSQuadraticNewPathUPP NewATSQuadraticNewPathUPP(ATSQuadraticNewPathProcPtr userRoutine);
void DisposeATSQuadraticNewPathUPP(ATSQuadraticNewPathUPP userUPP);
OSStatus InvokeATSQuadraticNewPathUPP(void *callBackDataPtr, ATSQuadraticNewPathUPP userUPP);
ATSQuadraticLineUPP NewATSQuadraticLineUPP(ATSQuadraticLineProcPtr userRoutine);
void DisposeATSQuadraticLineUPP(ATSQuadraticLineUPP userUPP);
OSStatus InvokeATSQuadraticLineUPP(const Float32Point *pt1, const Float32Point *pt2, void *callBackDataPtr, ATSQuadraticLineUPP userUPP);
ATSQuadraticCurveUPP NewATSQuadraticCurveUPP(ATSQuadraticCurveProcPtr userRoutine);
void DisposeATSQuadraticCurveUPP(ATSQuadraticCurveUPP userUPP);
OSStatus InvokeATSQuadraticCurveUPP(const Float32Point *pt1, const Float32Point *controlPt, const Float32Point *pt2, void *callBackDataPtr, ATSQuadraticCurveUPP userUPP);
ATSQuadraticClosePathUPP NewATSQuadraticClosePathUPP(ATSQuadraticClosePathProcPtr userRoutine);
void DisposeATSQuadraticClosePathUPP(ATSQuadraticClosePathUPP userUPP);
OSStatus InvokeATSQuadraticClosePathUPP(void *callBackDataPtr, ATSQuadraticClosePathUPP userUPP);
ATSCubicMoveToUPP NewATSCubicMoveToUPP(ATSCubicMoveToProcPtr userRoutine);
void DisposeATSCubicMoveToUPP(ATSCubicMoveToUPP userUPP);
OSStatus InvokeATSCubicMoveToUPP(const Float32Point *pt, void *callBackDataPtr, ATSCubicMoveToUPP userUPP);
ATSCubicLineToUPP NewATSCubicLineToUPP(ATSCubicLineToProcPtr userRoutine);
void DisposeATSCubicLineToUPP(ATSCubicLineToUPP userUPP);
OSStatus InvokeATSCubicLineToUPP(const Float32Point *pt, void *callBackDataPtr, ATSCubicLineToUPP userUPP);
ATSCubicCurveToUPP NewATSCubicCurveToUPP(ATSCubicCurveToProcPtr userRoutine);
void DisposeATSCubicCurveToUPP(ATSCubicCurveToUPP userUPP);
OSStatus InvokeATSCubicCurveToUPP(const Float32Point *pt1, const Float32Point *pt2, const Float32Point *pt3, void *callBackDataPtr, ATSCubicCurveToUPP userUPP);
ATSCubicClosePathUPP NewATSCubicClosePathUPP(ATSCubicClosePathProcPtr userRoutine);
void DisposeATSCubicClosePathUPP(ATSCubicClosePathUPP userUPP);
OSStatus InvokeATSCubicClosePathUPP(void *callBackDataPtr, ATSCubicClosePathUPP userUPP);

typedef UInt16 GlyphID;
typedef UInt16 ATSCurveType;
enum { kATSCubicCurveType = 1, kATSQuadCurveType = 2, kATSOtherCurveType = 3 };

#pragma pack(push, 2)
typedef struct ATSUCurvePath {
	UInt32 vectors;
	UInt32 controlBits[1];
	Float32Point vector[1];
} ATSUCurvePath;
typedef struct ATSUCurvePaths {
	UInt32 contours;
	ATSUCurvePath contour[1];
} ATSUCurvePaths;
typedef struct ATSGlyphIdealMetrics {
	Float32Point advance, sideBearing, otherSideBearing;
} ATSGlyphIdealMetrics;
typedef struct ATSGlyphScreenMetrics {
	Float32Point deviceAdvance, topLeft;
	UInt32 height, width;
	Float32Point sideBearing, otherSideBearing;
} ATSGlyphScreenMetrics;
typedef struct ATSUGlyphInfo {
	GlyphID glyphID;
	UInt16 reserved;
	UInt32 layoutFlags;
	UniCharArrayOffset charIndex;
	ATSUStyle style;
	Float32 deltaY, idealX;
	SInt16 screenX, caretX;
} ATSUGlyphInfo;
typedef struct ATSUGlyphInfoArray {
	ATSUTextLayout layout;
	ItemCount numGlyphs;
	ATSUGlyphInfo glyphs[1];
} ATSUGlyphInfoArray;
#pragma pack(pop)

OSStatus ATSUGlyphGetIdealMetrics(ATSUStyle iATSUStyle, ItemCount iNumOfGlyphs, GlyphID iGlyphIDs[],
		ByteOffset iInputOffset, ATSGlyphIdealMetrics oIdealMetrics[]);
OSStatus ATSUGlyphGetScreenMetrics(ATSUStyle iATSUStyle, ItemCount iNumOfGlyphs, GlyphID iGlyphIDs[],
		ByteOffset iInputOffset, Boolean iForcingAntiAlias, Boolean iAntiAliasSwitch, ATSGlyphScreenMetrics oScreenMetrics[]);
OSStatus ATSUGetNativeCurveType(ATSUStyle iATSUStyle, ATSCurveType *oCurveType);
OSStatus ATSUGlyphGetCurvePaths(ATSUStyle iATSUStyle, GlyphID iGlyphID, ByteCount *ioBufferSize, ATSUCurvePaths *oPaths);
OSStatus ATSUGetGlyphInfo(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, UniCharCount iLineLength,
		ByteCount *ioBufferSize, ATSUGlyphInfoArray *oGlyphInfoPtr);
OSStatus ATSUDrawGlyphInfo(ATSUGlyphInfoArray *iGlyphInfoArray, Float32Point iLocation);


OSStatus ATSUGlyphGetCubicPaths(ATSUStyle iATSUStyle, GlyphID iGlyphID, ATSCubicMoveToUPP iMoveToProc,
		ATSCubicLineToUPP iLineToProc, ATSCubicCurveToUPP iCurveToProc, ATSCubicClosePathUPP iClosePathProc,
		void *iCallbackDataPtr, OSStatus *oCallbackResult);
OSStatus ATSUGlyphGetQuadraticPaths(ATSUStyle iATSUStyle, GlyphID iGlyphID, ATSQuadraticNewPathUPP iNewPathProc,
		ATSQuadraticLineUPP iLineProc, ATSQuadraticCurveUPP iCurveProc, ATSQuadraticClosePathUPP iClosePathProc,
		void *iCallbackDataPtr, OSStatus *oCallbackResult);

#ifdef __cplusplus
}
#endif
#endif
#endif
