/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "QDPortPrivate.h"
#include <CarbonCore/MixedModeCallable.h>

// The Mac-prefixed entry points share the state of their QuickDraw counterparts.
void MacSetPort(GrafPtr port)
{
	SetPort(port);
}

void MacSetCursor(const Cursor *crsr)
{
	SetCursor(crsr);
}

void MacShowCursor(void)
{
	ShowCursor();
}

void MacLineTo(short h, short v)
{
	LineTo(h, v);
}

void MacSetRect(Rect *r, short left, short top, short right, short bottom)
{
	SetRect(r, left, top, right, bottom);
}

void MacOffsetRect(Rect *r, short dh, short dv)
{
	OffsetRect(r, dh, dv);
}

void MacInsetRect(Rect *r, short dh, short dv)
{
	InsetRect(r, dh, dv);
}

void MacUnionRect(const Rect *src1, const Rect *src2, Rect *dstRect)
{
	UnionRect(src1, src2, dstRect);
}

Boolean MacEqualRect(const Rect *rect1, const Rect *rect2)
{
	return EqualRect(rect1, rect2);
}

void MacFrameRect(const Rect *r)
{
	FrameRect(r);
}

void MacInvertRect(const Rect *r)
{
	InvertRect(r);
}

void MacFillRect(const Rect *r, const Pattern *pat)
{
	FillRect(r, pat);
}

void MacCopyRgn(RgnHandle srcRgn, RgnHandle dstRgn)
{
	CopyRgn(srcRgn, dstRgn);
}

void MacSetRectRgn(RgnHandle rgn, short left, short top, short right, short bottom)
{
	SetRectRgn(rgn, left, top, right, bottom);
}

void MacOffsetRgn(RgnHandle rgn, short dh, short dv)
{
	OffsetRgn(rgn, dh, dv);
}

void MacUnionRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn)
{
	UnionRgn(srcRgnA, srcRgnB, dstRgn);
}

void MacXorRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn)
{
	XorRgn(srcRgnA, srcRgnB, dstRgn);
}

Boolean MacEqualRgn(RgnHandle rgnA, RgnHandle rgnB)
{
	return EqualRgn(rgnA, rgnB);
}

void MacFrameRgn(RgnHandle rgn)
{
	FrameRgn(rgn);
}

void MacPaintRgn(RgnHandle rgn)
{
	PaintRgn(rgn);
}

void MacInvertRgn(RgnHandle rgn)
{
	InvertRgn(rgn);
}

void MacFillRgn(RgnHandle rgn, const Pattern *pat)
{
	FillRgn(rgn, pat);
}

Boolean MacGetPixel(short h, short v)
{
	return GetPixel(h, v);
}

Boolean MacPtInRect(Point pt, const Rect *r)
{
	return PtInRect(pt, r);
}

CursHandle MacGetCursor(short cursorID)
{
	return GetCursor(cursorID);
}

QDTxMeasUPP NewQDTxMeasUPP(QDTxMeasProcPtr userRoutine)
{
	return userRoutine;
}

QDGetPicUPP NewQDGetPicUPP(QDGetPicProcPtr userRoutine)
{
	return userRoutine;
}

QDOpcodeUPP NewQDOpcodeUPP(QDOpcodeProcPtr userRoutine)
{
	return userRoutine;
}

QDStdGlyphsUPP NewQDStdGlyphsUPP(QDStdGlyphsProcPtr userRoutine)
{
	return userRoutine;
}

QDJShieldCursorUPP NewQDJShieldCursorUPP(QDJShieldCursorProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeQDTxMeasUPP(QDTxMeasUPP userUPP) { }

void DisposeQDGetPicUPP(QDGetPicUPP userUPP) { }

void DisposeQDOpcodeUPP(QDOpcodeUPP userUPP) { }

void DisposeQDStdGlyphsUPP(QDStdGlyphsUPP userUPP) { }

void DisposeQDJShieldCursorUPP(QDJShieldCursorUPP userUPP) { }

short InvokeQDTxMeasUPP(short byteCount, const void *textAddr, Point *numer, Point *denom, FontInfo *info, QDTxMeasUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(byteCount, textAddr, numer, denom, info);
}

void InvokeQDGetPicUPP(void *dataPtr, short byteCount, QDGetPicUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(dataPtr, byteCount);
}

void InvokeQDOpcodeUPP(const Rect *fromRect, const Rect *toRect, UInt16 opcode, SInt16 version, QDOpcodeUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(fromRect, toRect, opcode, version);
}

OSStatus InvokeQDStdGlyphsUPP(void *dataStream, ByteCount size, QDStdGlyphsUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(dataStream, size);
}

void InvokeQDJShieldCursorUPP(short left, short top, short right, short bottom, QDJShieldCursorUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(left, top, right, bottom);
}

RegionToRectsUPP NewRegionToRectsUPP(RegionToRectsProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeRegionToRectsUPP(RegionToRectsUPP userUPP) { }

OSStatus InvokeRegionToRectsUPP(UInt16 message, RgnHandle rgn, const Rect *rect, void *refCon, RegionToRectsUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(message, rgn, rect, refCon);
}

StyleRunDirectionUPP NewStyleRunDirectionUPP(StyleRunDirectionProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeStyleRunDirectionUPP(StyleRunDirectionUPP userUPP) { }

Boolean InvokeStyleRunDirectionUPP(short styleRunIndex, void *dirParam, StyleRunDirectionUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(styleRunIndex, dirParam);
}

void MacDrawText(const void *textBuf, short firstByte, short byteCount)
{
	DrawText(textBuf, firstByte, byteCount);
}

void stdtext(short count, const void *textAddr, const Point *numer, const Point *denom)
{
	if (numer && denom)
		StdText(count, textAddr, *numer, *denom);
}

long deltapoint(Point *ptA, Point *ptB)
{
	return DeltaPoint(*ptA, *ptB);
}

void SetQDError(OSErr err)
{
	gQDError = err;
}

void AllocCursor(void)
{
	// The window system manages cursor storage.
}

void GetFormatOrder(FormatOrderPtr ordering, short firstFormat, short lastFormat, Boolean lineRight,
		StyleRunDirectionUPP rlDirProc, Ptr dirParam)
{
	if (!ordering || !rlDirProc || firstFormat > lastFormat)
		return;
	int count = lastFormat - firstFormat + 1;
	int output = lineRight ? count : 0;
	int runStart = firstFormat;
	Boolean right = InvokeStyleRunDirectionUPP(firstFormat, dirParam, rlDirProc);
	for (int i = firstFormat + 1; i <= lastFormat + 1; i++) {
		Boolean atEnd = i > lastFormat;
		Boolean nextRight = atEnd ? right : InvokeStyleRunDirectionUPP((short) i, dirParam, rlDirProc);
		if (!atEnd && right == nextRight)
			continue;

		int length = i - runStart;
		if (lineRight)
			output -= length;
		for (int j = 0; j < length; j++)
			ordering[output + j] = (short) (right ? i - j - 1 : runStart + j);
		if (!lineRight)
			output += length;
		runStart = i;
		right = nextRight;
	}
}

OSStatus StandardGlyphs(void *dataStream, ByteCount size)
{
	if (!size)
		return noErr;
	if (!dataStream)
		return paramErr;
	// QuickDraw has no interpreter for the glyph stream.
	return unimpErr;
}

#endif
