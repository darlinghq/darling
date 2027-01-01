/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_Quickdraw_H_
#define _QD_Quickdraw_H_

#include <QD/QD.h>

#ifndef __LP64__
#include <ColorSyncLegacy/CMTypes.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef OSStatus (*QDStdGlyphsProcPtr)(void *dataStream, ByteCount size);
typedef QDStdGlyphsProcPtr QDStdGlyphsUPP;
typedef void (*QDJShieldCursorProcPtr)(short left, short top, short right, short bottom);
typedef QDJShieldCursorProcPtr QDJShieldCursorUPP;

typedef UInt32 QDRegionParseDirection;
enum {
	kQDParseRegionFromTop = 1 << 0,
	kQDParseRegionFromBottom = 1 << 1,
	kQDParseRegionFromLeft = 1 << 2,
	kQDParseRegionFromRight = 1 << 3,
	kQDParseRegionFromTopLeft = kQDParseRegionFromTop | kQDParseRegionFromLeft,
	kQDParseRegionFromBottomRight = kQDParseRegionFromBottom | kQDParseRegionFromRight
};
enum {
	kQDRegionToRectsMsgInit = 1,
	kQDRegionToRectsMsgParse = 2,
	kQDRegionToRectsMsgTerminate = 3
};
typedef OSStatus (*RegionToRectsProcPtr)(UInt16 message, RgnHandle rgn, const Rect *rect, void *refCon);
typedef RegionToRectsProcPtr RegionToRectsUPP;

QDTxMeasUPP NewQDTxMeasUPP(QDTxMeasProcPtr userRoutine);
QDGetPicUPP NewQDGetPicUPP(QDGetPicProcPtr userRoutine);
QDOpcodeUPP NewQDOpcodeUPP(QDOpcodeProcPtr userRoutine);
QDStdGlyphsUPP NewQDStdGlyphsUPP(QDStdGlyphsProcPtr userRoutine);
QDJShieldCursorUPP NewQDJShieldCursorUPP(QDJShieldCursorProcPtr userRoutine);
void DisposeQDTxMeasUPP(QDTxMeasUPP userUPP);
void DisposeQDGetPicUPP(QDGetPicUPP userUPP);
void DisposeQDOpcodeUPP(QDOpcodeUPP userUPP);
void DisposeQDStdGlyphsUPP(QDStdGlyphsUPP userUPP);
void DisposeQDJShieldCursorUPP(QDJShieldCursorUPP userUPP);
short InvokeQDTxMeasUPP(short byteCount, const void *textAddr, Point *numer, Point *denom, FontInfo *info, QDTxMeasUPP userUPP);
void InvokeQDGetPicUPP(void *dataPtr, short byteCount, QDGetPicUPP userUPP);
void InvokeQDOpcodeUPP(const Rect *fromRect, const Rect *toRect, UInt16 opcode, SInt16 version, QDOpcodeUPP userUPP);
OSStatus InvokeQDStdGlyphsUPP(void *dataStream, ByteCount size, QDStdGlyphsUPP userUPP);
void InvokeQDJShieldCursorUPP(short left, short top, short right, short bottom, QDJShieldCursorUPP userUPP);
RegionToRectsUPP NewRegionToRectsUPP(RegionToRectsProcPtr userRoutine);
void DisposeRegionToRectsUPP(RegionToRectsUPP userUPP);
OSStatus InvokeRegionToRectsUPP(UInt16 message, RgnHandle rgn, const Rect *rect, void *refCon, RegionToRectsUPP userUPP);

void MacSetPort(GrafPtr port);
void MacSetCursor(const struct Cursor *crsr);
void MacShowCursor(void);
void MacLineTo(short h, short v);
void MacSetRect(Rect *r, short left, short top, short right, short bottom);
void MacOffsetRect(Rect *r, short dh, short dv);
void MacInsetRect(Rect *r, short dh, short dv);
void MacUnionRect(const Rect *src1, const Rect *src2, Rect *dstRect);
Boolean MacEqualRect(const Rect *rect1, const Rect *rect2);
void MacFrameRect(const Rect *r);
void MacInvertRect(const Rect *r);
void MacFillRect(const Rect *r, const Pattern *pat);
void MacCopyRgn(RgnHandle srcRgn, RgnHandle dstRgn);
void MacSetRectRgn(RgnHandle rgn, short left, short top, short right, short bottom);
void MacOffsetRgn(RgnHandle rgn, short dh, short dv);
void MacUnionRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn);
void MacXorRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn);
Boolean MacEqualRgn(RgnHandle rgnA, RgnHandle rgnB);
void MacFrameRgn(RgnHandle rgn);
void MacPaintRgn(RgnHandle rgn);
void MacInvertRgn(RgnHandle rgn);
void MacFillRgn(RgnHandle rgn, const Pattern *pat);
Boolean MacGetPixel(short h, short v);
Boolean MacPtInRect(Point pt, const Rect *r);
CursHandle MacGetCursor(short cursorID);

OSStatus QDRegionToRects(RgnHandle rgn, QDRegionParseDirection dir, RegionToRectsUPP proc, void *userData);
Boolean QDSwapPort(CGrafPtr inNewPort, CGrafPtr *outOldPort);
void AllocCursor(void);
void ScreenRes(short *scrnHRes, short *scrnVRes);
long deltapoint(Point *ptA, Point *ptB);
Boolean IsValidRgnHandle(RgnHandle rgn);
Fixed GetPortSpExtra(CGrafPtr port);
void SetQDGlobalsArrow(const struct Cursor *arrow);
void SetQDError(OSErr err);
RgnHandle QDLocalToGlobalRegion(CGrafPtr port, RgnHandle region);
RgnHandle QDGlobalToLocalRegion(CGrafPtr port, RgnHandle region);
OSStatus QDAddRectToDirtyRegion(CGrafPtr inPort, const Rect *inBounds);
OSStatus QDAddRegionToDirtyRegion(CGrafPtr inPort, RgnHandle inRegion);
OSStatus ClipCGContextToRegion(CGContextRef gc, const Rect *portRect, RgnHandle region);

Handle SwapPortPicSaveHandle(CGrafPtr port, Handle inPicSaveHdl);
Handle SwapPortPolySaveHandle(CGrafPtr port, Handle inPolySaveHdl);
Handle SwapPortRegionSaveHandle(CGrafPtr port, Handle inRegionSaveHdl);

enum {
	colorXorXFer = 52,
	noiseXFer = 53,
	customXFer = 54
};
enum {
	kXFer1PixelAtATime = 1,
	kXFerConvertPixelToRGB32 = 2
};

#pragma pack(push, 2)
typedef struct CustomXFerRec {
	UInt32 version;
	void *srcPixels, *destPixels, *resultPixels;
	UInt32 refCon, pixelSize, pixelCount;
	Point firstPixelHV;
	Rect destBounds;
} CustomXFerRec;
#pragma pack(pop)
typedef CustomXFerRec *CustomXFerRecPtr;
typedef void (*CustomXFerProcPtr)(CustomXFerRecPtr info);

typedef struct OpaqueQDRegionBitsRef *QDRegionBitsRef;

void GrafDevice(short device);
void ColorBit(short whichBit);
OSErr GetPortCustomXFerProc(CGrafPtr port, CustomXFerProcPtr *proc, UInt32 *flags, UInt32 *refCon);
OSErr SetPortCustomXFerProc(CGrafPtr port, CustomXFerProcPtr proc, UInt32 flags, UInt32 refCon);
QDRegionBitsRef QDSaveRegionBits(RgnHandle region);
OSStatus QDRestoreRegionBits(RgnHandle region, QDRegionBitsRef regionBits);
OSStatus QDDisposeRegionBits(QDRegionBitsRef regionBits);
void QDSetPatternOrigin(Point origin);
void QDGetPatternOrigin(Point *origin);
void LMSetMainDevice(GDHandle value);
void LMSetDeviceList(GDHandle value);

enum {
	kQDXArrowCursor, kQDXIBeamCursor, kQDXIBeamXORCursor, kQDXAliasCursor,
	kQDXCopyCursor, kQDXMoveCursor, kQDXNumberOfSystemCursors
};
typedef UInt32 QDXSystemCursorID;

enum { kCursorComponentsVersion = 0x00010001, kCursorComponentType = 'curs' };
enum {
	cursorDoesAnimate = 1, cursorDoesHardware = 2, cursorDoesUnreadableScreenBits = 4,
	kRenderCursorInHardware = 1, kRenderCursorInSoftware = 2
};
#pragma pack(push, 2)
typedef struct CursorInfo {
	long version, capabilities, animateDuration;
	Rect bounds;
	Point hotspot;
	long reserved;
} CursorInfo;
#pragma pack(pop)
enum {
	kCursorComponentInit = 1, kCursorComponentGetInfo, kCursorComponentSetOutputMode,
	kCursorComponentSetData, kCursorComponentReconfigure, kCursorComponentDraw,
	kCursorComponentErase, kCursorComponentMove, kCursorComponentAnimate,
	kCursorComponentLastReserved = 0x50
};

void QDDisplayWaitCursor(Boolean forceWaitCursor);
Boolean QDIsNamedPixMapCursorRegistered(const char name[128]);
OSStatus QDRegisterNamedPixMapCursor(PixMapHandle crsrData, PixMapHandle crsrMask, Point hotSpot, const char name[128]);
OSStatus QDUnregisterNamedPixMapCursur(const char name[128]);
OSStatus QDUnregisterNamedPixMapCursor(const char name[128]);
OSStatus QDSetNamedPixMapCursor(const char name[128]);
const char *QDGetCursorNameForSystemCursor(QDXSystemCursorID cursorID);
OSStatus QDSetCursorScale(float scale);
OSStatus QDGetCursorScale(float *outScale);
OSStatus QDGetCursorData(Boolean contextCursor, PixMapHandle *crsrData, Point *hotSpot);
OSErr OpenCursorComponent(Component c, ComponentInstance *ci);
OSErr CloseCursorComponent(ComponentInstance ci);
OSErr SetCursorComponent(ComponentInstance ci);
OSErr CursorComponentChanged(ComponentInstance ci);
OSErr CursorComponentSetData(ComponentInstance ci, long data);

CMError CWMatchPixMap(CMWorldRef cw, PixMap *myPixMap, CMBitmapCallBackUPP progressProc, void *refCon);
CMError CWCheckPixMap(CMWorldRef cw, PixMap *myPixMap, CMBitmapCallBackUPP progressProc, void *refCon, BitMap *resultBitMap);
CMError NCMBeginMatching(CMProfileRef src, CMProfileRef dst, CMMatchRef *myRef);
void CMEndMatching(CMMatchRef myRef);
void NCMDrawMatchedPicture(PicHandle myPicture, CMProfileRef dst, Rect *myRect);
void CMEnableMatchingComment(Boolean enableIt);
CMError NCMUseProfileComment(CMProfileRef prof, UInt32 flags);

#ifdef __cplusplus
}
#endif
#endif
#endif
