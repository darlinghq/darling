/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/


#ifndef _QD_H_
#define _QD_H_

#include <MacTypes.h>
#include <CoreGraphics/CGContext.h>
#include <CoreServices/CoreServices.h>

// The QuickDraw structures use 68K (2-byte) alignment.
#pragma pack(push, 2)

struct RGBColor;
struct ColorSpec;
struct GDevice;
struct ColorTable;

typedef struct GDevice GDevice;
typedef GDevice * GDPtr;
typedef GDPtr * GDHandle;

typedef struct RGBColor RGBColor;

typedef struct ColorSpec ColorSpec;
typedef ColorSpec * ColorSpecPtr;

struct RGBColor {
	unsigned short red;
	unsigned short green;
	unsigned short blue;
};

struct ColorSpec {
	short value;
	RGBColor rgb;
};

typedef ColorSpec CSpecArray[1];

typedef struct ColorTable ColorTable;
typedef ColorTable * CTabPtr;
typedef CTabPtr * CTabHandle;

struct PixMap {
	Ptr baseAddr;
	short rowBytes;
	Rect bounds;
	short pmVersion;
	short packType;
	SInt32 packSize;
	Fixed hRes;
	Fixed vRes;
	short pixelType;
	short pixelSize;
	short cmpCount;
	short cmpSize;
	OSType pixelFormat;
	CTabHandle pmTable;
	void * pmExt;
};

typedef struct PixMap PixMap;
typedef PixMap * PixMapPtr;
typedef PixMapPtr * PixMapHandle;

struct GDevice {
	short gdRefNum;
	short gdID;
	short gdType;
	Handle gdITable;
	short gdResPref;
	Handle gdSearchProc;
	Handle gdCompProc;
	short gdFlags;
	PixMapHandle gdPMap;
	SInt32 gdRefCon;
	GDHandle gdNextGD;
	Rect gdRect;
	SInt32 gdMode;
	short gdCCBytes;
	short gdCCDepth;
	Handle gdCCXData;
	Handle gdCCXMask;
	Handle gdExt;
};

struct ColorTable {
	SInt32 ctSeed;
	short ctFlags;
	short ctSize;
	CSpecArray ctTable;
};

enum {
	colReqErr = -1   /* a requested color table entry does not exist */
};

struct ReqListRec {
	short reqLSize;
	short reqLData[1];
};
typedef struct ReqListRec ReqListRec;

#pragma pack(pop)

typedef struct OpaqueWindowPtr* WindowPtr;
typedef WindowPtr WindowRef;

typedef struct OpaqueGrafPtr* GrafPtr;
typedef GrafPtr CGrafPtr;
typedef CGrafPtr GWorldPtr;

// A bitmap is 14 bytes (68K alignment), as the color icon and the picture structures that contain it expect
#pragma pack(push, 2)
struct BitMap {
  Ptr baseAddr;
  short rowBytes;
  Rect bounds;
};
#pragma pack(pop)
typedef struct BitMap BitMap;
typedef BitMap* BitMapPtr;

typedef short QDErr;
typedef unsigned long GWorldFlags;

#ifdef __cplusplus
extern "C" {
#endif

/* Cursor visibility. */
void ObscureCursor(void);
void InitCursor(void);
void HideCursor(void);
void ShowCursor(void);

/* Rectangles. */
#ifndef __LP64__
/* Point arithmetic of QuickDraw (32-bit only): AddPt adds the first point to the second */
void AddPt(Point src, Point *dst);
void SubPt(Point src, Point *dst);
void SetPt(Point *pt, short h, short v);
/* PtToAngle returns clockwise degrees from 12 o'clock, measured in the rectangle's proportions. */
void PtToAngle(const Rect *r, Point pt, short *angle);
/* DeltaPoint: ptA - ptB, the vertical difference in the high-order word and the horizontal one in the low-order word.
   SlopeFromAngle and AngleFromSlope convert between an angle (clockwise degrees from 12 o'clock, modulo 180) and a slope
   (horizontal over vertical change, a Fixed number). */
long DeltaPoint(Point ptA, Point ptB);
Fixed SlopeFromAngle(short angle);
short AngleFromSlope(Fixed slope);
#endif
void SetRect(Rect *r, short left, short top, short right, short bottom);
void OffsetRect(Rect *r, short dh, short dv);
void InsetRect(Rect *r, short dh, short dv);
Boolean EmptyRect(const Rect *r);
Boolean EqualRect(const Rect *rect1, const Rect *rect2);
Boolean PtInRect(Point pt, const Rect *r);
Boolean SectRect(const Rect *src1, const Rect *src2, Rect *dstRect);
void UnionRect(const Rect *src1, const Rect *src2, Rect *dstRect);

/* Regions. */
/* On 32-bit the region record is public, under the name MacRegion (a plain
   Region would clash with Xlib's); on 64-bit RgnHandle is opaque. The record
   is declared for source compatibility only: its contents are not meaningful
   on macOS (observed on 10.14 i386, where the bounds are not at the start of
   the block), so use GetRegionBounds. */
#ifdef __LP64__
typedef struct OpaqueRgnHandle *RgnHandle;
#else
#pragma pack(push, 2)
struct MacRegion {
	UInt16 rgnSize;
	Rect rgnBBox;
};
#pragma pack(pop)
typedef struct MacRegion MacRegion;
typedef MacRegion *RgnPtr;
typedef RgnPtr *RgnHandle;
#endif

RgnHandle NewRgn(void);
void DisposeRgn(RgnHandle rgn);
void SetEmptyRgn(RgnHandle rgn);
void SetRectRgn(RgnHandle rgn, short left, short top, short right, short bottom);
void RectRgn(RgnHandle rgn, const Rect *r);
void CopyRgn(RgnHandle srcRgn, RgnHandle dstRgn);
void OffsetRgn(RgnHandle rgn, short dh, short dv);
void InsetRgn(RgnHandle rgn, short dh, short dv);
void SectRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn);
void UnionRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn);
void DiffRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn);
void XorRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn);
void RgnToHandle(RgnHandle region, Handle flattenedRgnDataHdl);
void HandleToRgn(Handle oldRegion, RgnHandle region);
Boolean EmptyRgn(RgnHandle rgn);
Boolean EqualRgn(RgnHandle rgnA, RgnHandle rgnB);
Boolean PtInRgn(Point pt, RgnHandle rgn);
Boolean RectInRgn(const Rect *r, RgnHandle rgn);
Boolean IsRegionRectangular(RgnHandle region);
Rect *GetRegionBounds(RgnHandle region, Rect *bounds);
Boolean EqualPt(Point a, Point b);
/* The smallest rectangle that has both points as corners */
void Pt2Rect(Point pt1, Point pt2, Rect *dstRect);
void MapPt(Point *pt, const Rect *srcRect, const Rect *dstRect);
void MapRect(Rect *r, const Rect *srcRect, const Rect *dstRect);
void MapRgn(RgnHandle rgn, const Rect *srcRect, const Rect *dstRect);
void ScalePt(Point *pt, const Rect *srcRect, const Rect *dstRect);
OSErr BitMapToRegion(RgnHandle region, const BitMap *bMap);

/* QuickDraw text measurements and rendering controls. */
#pragma pack(push, 2)
struct FontInfo {
	short ascent;
	short descent;
	short widMax;
	short leading;
};
#pragma pack(pop)
typedef struct FontInfo FontInfo;
enum {
	kQDUseDefaultTextRendering = 0,
	kQDUseTrueTypeScalerGlyphs = 1 << 0,
	kQDUseCGTextRendering = 1 << 1,
	kQDUseCGTextMetrics = 1 << 2,
	kQDSupportedFlags = kQDUseTrueTypeScalerGlyphs | kQDUseCGTextRendering | kQDUseCGTextMetrics,
	kQDDontChangeFlags = (int)0xFFFFFFFF
};
Boolean IsAntiAliasedTextEnabled(SInt16 *oMinFontSize);
OSStatus SetAntiAliasedTextEnabled(Boolean iEnable, SInt16 iMinFontSize);
UInt32 QDSwapTextFlags(UInt32 newFlags);
UInt32 SwapQDTextFlags(UInt32 newFlags);
UInt32 QDSwapPortTextFlags(CGrafPtr port, UInt32 newFlags);
void QDTextBounds(short byteCount, const void *textAddr, Rect *bounds);
OSErr FetchFontInfo(SInt16 fontID, SInt16 fontSize, SInt16 fontStyle, FontInfo *info);

#ifndef __LP64__
/* Pictures (32-bit only, as on macOS) */
#pragma pack(push, 2)
struct Picture {
	short picSize;
	Rect picFrame;
};
struct OpenCPicParams {
	Rect srcRect;
	Fixed hRes;
	Fixed vRes;
	short version;
	short reserved1;
	SInt32 reserved2;
};
#pragma pack(pop)
typedef struct Picture Picture;
typedef Picture *PicPtr;
typedef PicPtr *PicHandle;
typedef struct OpenCPicParams OpenCPicParams;
PicHandle OpenCPicture(const OpenCPicParams *newHeader);
void ClosePicture(void);
PicHandle OpenPicture(const Rect *picFrame);
Rect *QDGetPictureBounds(PicHandle picH, Rect *outRect);
void KillPicture(PicHandle myPicture);

/* Polygons (32-bit only, as on macOS) */
struct Pattern;
#pragma pack(push, 2)
struct Polygon {
	short polySize;
	Rect polyBBox;
	Point polyPoints[1];
};
#pragma pack(pop)
typedef struct Polygon Polygon;
typedef Polygon *PolyPtr;
typedef PolyPtr *PolyHandle;
PolyHandle OpenPoly(void);
void ClosePoly(void);
void KillPoly(PolyHandle poly);
void OffsetPoly(PolyHandle poly, short dh, short dv);
void MapPoly(PolyHandle poly, const Rect *srcRect, const Rect *dstRect);
void FramePoly(PolyHandle poly);
void PaintPoly(PolyHandle poly);
void ErasePoly(PolyHandle poly);
void InvertPoly(PolyHandle poly);
void FillPoly(PolyHandle poly, const struct Pattern *pat);
#endif

#ifndef __LP64__
/* Ports and offscreen pixel maps (32-bit only, as on macOS). */
enum {
	pixPurge = 1L << 0,
	noNewDevice = 1L << 1,
	kNativeEndianPixMap = 1L << 8,   /* 16 and 32 bit pixels in the byte order of the system (little-endian here) */
	useTempMem = 1L << 2,
	keepLocal = 1L << 3
};

QDErr NewGWorld(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect,
	CTabHandle cTable, GDHandle aGDevice, GWorldFlags flags);
/* The pixel formats of NewGWorldFromPtr (the formats of the 32-bit QuickDraw offscreen API) */
enum {
	k16BE555PixelFormat = 0x00000010,
	k32ARGBPixelFormat = 0x00000020,
	k32BGRAPixelFormat = 0x42475241, /* 'BGRA' */
	k16LE555PixelFormat = 0x4C353535, /* 'L555' */
	k8IndexedGrayPixelFormat = 0x00000028 /* 8-bit gray, 0 is white */
};
QDErr NewGWorldFromPtr(GWorldPtr *offscreenGWorld, UInt32 PixelFormat, const Rect *boundsRect,
	CTabHandle cTable, GDHandle aGDevice, GWorldFlags flags, Ptr newBuffer, SInt32 rowBytes);
void DisposeGWorld(GWorldPtr offscreenGWorld);
PixMapHandle GetGWorldPixMap(GWorldPtr offscreenGWorld);
PixMapHandle GetPortPixMap(CGrafPtr port);
#ifndef __LP64__
/* A colour graphics port of the size of the main screen, which DisposePort disposes of */
CGrafPtr CreateNewPort(void);
/* A colour graphics port covering the display identified by inCGDisplayID, which DisposePort disposes of */
CGrafPtr CreateNewPortForCGDisplayID(UInt32 inCGDisplayID);
void DisposePort(CGrafPtr port);
/* A GrafPort or CGrafPort that the program has the storage of (the record of Imaging With QuickDraw): Open makes the port in it and
   makes it current, Init gives it the defaults again, Close takes the port down and leaves the storage the program's */
void OpenPort(GrafPtr port);
void InitPort(GrafPtr port);
void ClosePort(GrafPtr port);
void OpenCPort(CGrafPtr port);
void InitCPort(CGrafPtr port);
void CloseCPort(CGrafPtr port);
GrafPtr GetQDGlobalsThePort(void);
#endif
Boolean LockPixels(PixMapHandle pm);
void UnlockPixels(PixMapHandle pm);
Ptr GetPixBaseAddr(PixMapHandle pm);
long GetPixRowBytes(PixMapHandle pm);
short GetPixDepth(PixMapHandle pm);
void GetPixBounds(PixMapHandle pixMap, Rect *bounds);
Rect *GetPortBounds(CGrafPtr port, Rect *rect);
void SetPort(GrafPtr port);
void GetPort(GrafPtr *port);
QDErr LockPortBits(GrafPtr port);
QDErr UnlockPortBits(GrafPtr port);
void QDFlushPortBuffer(CGrafPtr port, RgnHandle region);
QDErr QDError(void);

/* The bottleneck procedures of a port: drawing is done through them when a port has them (32-bit only) */
enum {
	kQDGrafVerbFrame = 0,
	kQDGrafVerbPaint = 1,
	kQDGrafVerbErase = 2,
	kQDGrafVerbInvert = 3,
	kQDGrafVerbFill = 4
};
typedef SInt8 GrafVerb;
typedef void (*QDTextProcPtr)(short byteCount, const void *textBuf, Point numer, Point denom);
typedef void (*QDLineProcPtr)(Point newPt);
typedef void (*QDRectProcPtr)(GrafVerb verb, const Rect *r);
typedef void (*QDRRectProcPtr)(GrafVerb verb, const Rect *r, short ovalWidth, short ovalHeight);
typedef void (*QDOvalProcPtr)(GrafVerb verb, const Rect *r);
typedef void (*QDArcProcPtr)(GrafVerb verb, const Rect *r, short startAngle, short arcAngle);
typedef void (*QDPolyProcPtr)(GrafVerb verb, PolyHandle poly);
typedef void (*QDRgnProcPtr)(GrafVerb verb, RgnHandle rgn);
typedef void (*QDBitsProcPtr)(const BitMap *srcBits, const Rect *srcRect, const Rect *dstRect, short mode, RgnHandle maskRgn);
typedef void (*QDCommentProcPtr)(short kind, short dataSize, Handle dataHandle);
struct FontInfo;
typedef short (*QDTxMeasProcPtr)(short byteCount, const void *textAddr, Point *numer, Point *denom, struct FontInfo *info);
typedef void (*QDGetPicProcPtr)(void *dataPtr, short byteCount);
typedef void (*QDPutPicProcPtr)(const void *dataPtr, short byteCount);
typedef void (*QDOpcodeProcPtr)(const Rect *fromRect, const Rect *toRect, UInt16 opcode, SInt16 version);
typedef QDTextProcPtr QDTextUPP;
typedef QDLineProcPtr QDLineUPP;
typedef QDRectProcPtr QDRectUPP;
typedef QDRRectProcPtr QDRRectUPP;
typedef QDOvalProcPtr QDOvalUPP;
typedef QDArcProcPtr QDArcUPP;
typedef QDPolyProcPtr QDPolyUPP;
typedef QDRgnProcPtr QDRgnUPP;
typedef QDBitsProcPtr QDBitsUPP;
QDBitsUPP NewQDBitsUPP(QDBitsProcPtr userRoutine);
void DisposeQDBitsUPP(QDBitsUPP userUPP);
void InvokeQDBitsUPP(const BitMap *srcBits, const Rect *srcRect, const Rect *dstRect, short mode, RgnHandle maskRgn, QDBitsUPP userUPP);
typedef QDCommentProcPtr QDCommentUPP;
typedef QDTxMeasProcPtr QDTxMeasUPP;
typedef QDGetPicProcPtr QDGetPicUPP;
typedef QDPutPicProcPtr QDPutPicUPP;
typedef QDOpcodeProcPtr QDOpcodeUPP;
#pragma pack(push, 2)
struct CQDProcs {
	QDTextUPP textProc;
	QDLineUPP lineProc;
	QDRectUPP rectProc;
	QDRRectUPP rRectProc;
	QDOvalUPP ovalProc;
	QDArcUPP arcProc;
	QDPolyUPP polyProc;
	QDRgnUPP rgnProc;
	QDBitsUPP bitsProc;
	QDCommentUPP commentProc;
	QDTxMeasUPP txMeasProc;
	QDGetPicUPP getPicProc;
	QDPutPicUPP putPicProc;
	QDOpcodeUPP opcodeProc;
	void *newProc1;
	void *newProc2;
	void *newProc3;
	void *newProc4;
	void *newProc5;
	void *newProc6;
};
#pragma pack(pop)
typedef struct CQDProcs CQDProcs;
typedef CQDProcs *CQDProcsPtr;
#pragma pack(push, 2)
struct QDProcs {
	QDTextUPP textProc;
	QDLineUPP lineProc;
	QDRectUPP rectProc;
	QDRRectUPP rRectProc;
	QDOvalUPP ovalProc;
	QDArcUPP arcProc;
	QDPolyUPP polyProc;
	QDRgnUPP rgnProc;
	QDBitsUPP bitsProc;
	QDCommentUPP commentProc;
	QDTxMeasUPP txMeasProc;
	QDGetPicUPP getPicProc;
	QDPutPicUPP putPicProc;
};
#pragma pack(pop)
typedef struct QDProcs QDProcs;
typedef QDProcs *QDProcsPtr;
void SetStdProcs(QDProcs *procs);
CQDProcsPtr GetPortGrafProcs(CGrafPtr port);
void SetPortGrafProcs(CGrafPtr port, CQDProcsPtr procs);
void SetStdCProcs(CQDProcs *procs);
void StdRect(GrafVerb verb, const Rect *r);
void StdRgn(GrafVerb verb, RgnHandle rgn);
void StdPoly(GrafVerb verb, PolyHandle poly);
void StdLine(Point newPt);
void StdText(short byteCount, const void *textAddr, Point numer, Point denom);
void StdRRect(GrafVerb verb, const Rect *r, short ovalWidth, short ovalHeight);
void StdOval(GrafVerb verb, const Rect *r);
void StdArc(GrafVerb verb, const Rect *r, short startAngle, short arcAngle);
void StdComment(short kind, short dataSize, Handle dataHandle);
short StdTxMeas(short byteCount, const void *textAddr, Point *numer, Point *denom, struct FontInfo *info);
void StdGetPic(void *dataPtr, short byteCount);
void StdPutPic(const void *dataPtr, short byteCount);
void StdOpcode(const Rect *fromRect, const Rect *toRect, UInt16 opcode, SInt16 version);
void PicComment(short kind, short dataSize, Handle dataHandle);

/* Ovals, round rectangles and arcs */
void FrameOval(const Rect *r);
void PaintOval(const Rect *r);
void EraseOval(const Rect *r);
void InvertOval(const Rect *r);
void FillOval(const Rect *r, const struct Pattern *pat);
void FrameRoundRect(const Rect *r, short ovalWidth, short ovalHeight);
void PaintRoundRect(const Rect *r, short ovalWidth, short ovalHeight);
void EraseRoundRect(const Rect *r, short ovalWidth, short ovalHeight);
void InvertRoundRect(const Rect *r, short ovalWidth, short ovalHeight);
void FillRoundRect(const Rect *r, short ovalWidth, short ovalHeight, const struct Pattern *pat);
void FrameArc(const Rect *r, short startAngle, short arcAngle);
void PaintArc(const Rect *r, short startAngle, short arcAngle);
void EraseArc(const Rect *r, short startAngle, short arcAngle);
void InvertArc(const Rect *r, short startAngle, short arcAngle);
void FillArc(const Rect *r, short startAngle, short arcAngle, const struct Pattern *pat);
QDRectUPP NewQDRectUPP(QDRectProcPtr userRoutine);
QDRgnUPP NewQDRgnUPP(QDRgnProcPtr userRoutine);
QDPolyUPP NewQDPolyUPP(QDPolyProcPtr userRoutine);
QDLineUPP NewQDLineUPP(QDLineProcPtr userRoutine);
void DisposeQDRectUPP(QDRectUPP userUPP);
void DisposeQDRgnUPP(QDRgnUPP userUPP);
void DisposeQDPolyUPP(QDPolyUPP userUPP);
void DisposeQDLineUPP(QDLineUPP userUPP);
void InvokeQDRectUPP(GrafVerb verb, const Rect *r, QDRectUPP userUPP);
void InvokeQDRgnUPP(GrafVerb verb, RgnHandle rgn, QDRgnUPP userUPP);
void InvokeQDPolyUPP(GrafVerb verb, PolyHandle poly, QDPolyUPP userUPP);
void InvokeQDLineUPP(Point newPt, QDLineUPP userUPP);
QDTextUPP NewQDTextUPP(QDTextProcPtr userRoutine);
void DisposeQDTextUPP(QDTextUPP userUPP);
void InvokeQDTextUPP(short byteCount, const void *textBuf, Point numer, Point denom, QDTextUPP userUPP);
QDRRectUPP NewQDRRectUPP(QDRRectProcPtr userRoutine);
void DisposeQDRRectUPP(QDRRectUPP userUPP);
void InvokeQDRRectUPP(GrafVerb verb, const Rect *r, short ovalWidth, short ovalHeight, QDRRectUPP userUPP);
QDOvalUPP NewQDOvalUPP(QDOvalProcPtr userRoutine);
void DisposeQDOvalUPP(QDOvalUPP userUPP);
void InvokeQDOvalUPP(GrafVerb verb, const Rect *r, QDOvalUPP userUPP);
QDArcUPP NewQDArcUPP(QDArcProcPtr userRoutine);
void DisposeQDArcUPP(QDArcUPP userUPP);
void InvokeQDArcUPP(GrafVerb verb, const Rect *r, short startAngle, short arcAngle, QDArcUPP userUPP);
QDCommentUPP NewQDCommentUPP(QDCommentProcPtr userRoutine);
void DisposeQDCommentUPP(QDCommentUPP userUPP);
void InvokeQDCommentUPP(short kind, short dataSize, Handle dataHandle, QDCommentUPP userUPP);
QDPutPicUPP NewQDPutPicUPP(QDPutPicProcPtr userRoutine);
void DisposeQDPutPicUPP(QDPutPicUPP userUPP);
void InvokeQDPutPicUPP(const void *dataPtr, short byteCount, QDPutPicUPP userUPP);

/* Black and white cursors (32-bit only) */
#pragma pack(push, 2)
typedef short Bits16[16];
struct Cursor {
	Bits16 data;
	Bits16 mask;
	Point hotSpot;
};
#pragma pack(pop)
/* Sources that include the X11 headers define QD_NO_CURSOR_TYPEDEF: X11 has a Cursor of its own. Sources that
   included X.h first (they reach this header through Menus.h) are recognised by its include guard. */
#if !defined(QD_NO_CURSOR_TYPEDEF) && !defined(X_H)
typedef struct Cursor Cursor;
#endif
typedef struct Cursor *CursPtr;
typedef CursPtr *CursHandle;
void SetCursor(const struct Cursor *crsr);
struct Cursor *GetQDGlobalsArrow(struct Cursor *arrow);
void ShieldCursor(const Rect *shieldRect, Point offsetPt);
CursHandle GetCursor(short cursorID);

/* Colour cursors (32-bit only): a pixel map with a mask, and the black and white form for screens of one bit */
#pragma pack(push, 2)
struct CCrsr {
	short crsrType;           /* 0x8001 for a colour cursor */
	PixMapHandle crsrMap;
	Handle crsrData;
	Handle crsrXData;
	short crsrXValid;
	Handle crsrXHandle;
	Bits16 crsr1Data;
	Bits16 crsrMask;
	Point crsrHotSpot;
	SInt32 crsrXTable;
	SInt32 crsrID;
};
#pragma pack(pop)
typedef struct CCrsr CCrsr;
typedef CCrsr *CCrsrPtr;
typedef CCrsrPtr *CCrsrHandle;
#ifndef __LP64__
CCrsrHandle GetCCursor(short crsrID);
void SetCCursor(CCrsrHandle cCrsr);
void DisposeCCursor(CCrsrHandle cCrsr);
#endif

/* Graphics devices: the screens and the device of an offscreen world */
GDHandle GetMainDevice(void);
GDHandle GetDeviceList(void);
GDHandle GetNextDevice(GDHandle curDevice);
GDHandle GetMaxDevice(const Rect *globalRect);
GDHandle GetGDevice(void);
GDHandle LMGetTheGDevice(void);
void SetGDevice(GDHandle gd);
GDHandle GetGWorldDevice(GWorldPtr offscreenGWorld);
Boolean TestDeviceAttribute(GDHandle gdh, short attribute);
void SetDeviceAttribute(GDHandle gdh, short attribute, Boolean value);

/* DeviceLoop calls the drawing procedure once for every screen device that the region touches (32-bit only) */
typedef void (*DeviceLoopDrawingProcPtr)(short depth, short deviceFlags, GDHandle targetDevice, long userData);
typedef DeviceLoopDrawingProcPtr DeviceLoopDrawingUPP;
typedef unsigned long DeviceLoopFlags;
enum {
	singleDevices = 1 << 0,
	dontMatchSeeds = 1 << 1,
	allDevices = 1 << 2
};
DeviceLoopDrawingUPP NewDeviceLoopDrawingUPP(DeviceLoopDrawingProcPtr userRoutine);
void DisposeDeviceLoopDrawingUPP(DeviceLoopDrawingUPP userUPP);
void InvokeDeviceLoopDrawingUPP(short depth, short deviceFlags, GDHandle targetDevice, long userData, DeviceLoopDrawingUPP userUPP);
void DeviceLoop(RgnHandle drawingRgn, DeviceLoopDrawingUPP drawingProc, long userData, DeviceLoopFlags flags);

/* Color and depth of the current and of any graphics device (32-bit only) */
long Color2Index(const RGBColor *myColor);

// The inverse table of a color table (Inside Macintosh: Imaging With QuickDraw, "Color Matching"; QuickDraw Reference,
// MakeITable): iTTable has one entry for each color of iTabRes bits per component, that is 2^(3 * iTabRes) bytes, holding the
// index of the entry of the color table nearest to the color of the cell. iTabSeed is the ctSeed of the table it was made for.
#pragma pack(push, 2)
struct ITab {
	SInt32 iTabSeed;
	short iTabRes;
	UInt8 iTTable[256];
};
#pragma pack(pop)
typedef struct ITab ITab;
typedef ITab * ITabPtr;
typedef ITabPtr * ITabHandle;
void MakeITable(CTabHandle cTabH, ITabHandle iTabH, short res);
void Index2Color(long index, RGBColor *aColor);
Boolean GetGray(GDHandle device, const RGBColor *backGround, RGBColor *foreGround);
void SetEntries(short start, short count, ColorSpec *aTable);
void ProtectEntry(short index, Boolean protect);
void ReserveEntry(short index, Boolean reserve);
void SaveEntries(CTabHandle srcTable, CTabHandle resultTable, ReqListRec *selection);
void RestoreEntries(CTabHandle srcTable, CTabHandle dstTable, ReqListRec *selection);
void InvertColor(RGBColor *myColor);
Boolean RealColor(const RGBColor *color);
void GetSubTable(CTabHandle myColors, short iTabRes, CTabHandle targetTbl);
long Entry2Index(short entry);

/* Graphics devices that the program makes (they are not in the device list unless the program puts them there) */
GDHandle NewGDevice(short refNum, long mode);
void InitGDevice(short gdRefNum, long mode, GDHandle gdh);
void DisposeGDevice(GDHandle gdh);
void GDeviceChanged(GDHandle gdh);

/* Offscreen and screen buffers (32-bit only) */
Boolean QDDone(GrafPtr port);
long OffscreenVersion(void);
QDErr NewScreenBuffer(const Rect *globalRect, Boolean purgeable, GDHandle *gdh, PixMapHandle *offscreenPixMap);
QDErr NewTempScreenBuffer(const Rect *globalRect, Boolean purgeable, GDHandle *gdh, PixMapHandle *offscreenPixMap);
void DisposeScreenBuffer(PixMapHandle offscreenPixMap);
short HasDepth(GDHandle aDevice, short depth, short whichFlags, short flags);
OSErr SetDepth(GDHandle aDevice, short depth, short whichFlags, short flags);
Boolean PixMap32Bit(PixMapHandle pmHandle);

/* Color tables and pixel maps */
CTabHandle GetCTable(short ctID);
void DisposeCTable(CTabHandle cTable);
SInt32 GetCTSeed(void);
void CTabChanged(CTabHandle ctab);
PixMapHandle NewPixMap(void);
void DisposePixMap(PixMapHandle pm);
GWorldFlags GetPixelsState(PixMapHandle pm);
void SetPixelsState(PixMapHandle pm, GWorldFlags state);
void AllowPurgePixels(PixMapHandle pm);
void NoPurgePixels(PixMapHandle pm);

/* The Palette Manager: palettes of colors for the windows of a screen with a color table (32-bit only). A window's
   palette takes effect when it is activated, and animated entries change on the screen at once. */
#pragma pack(push, 2)
struct ColorInfo {
	RGBColor ciRGB;
	short ciUsage;
	short ciTolerance;
	short ciDataFields[3];
};
typedef struct ColorInfo ColorInfo;
struct Palette {
	short pmEntries;
	short pmDataFields[7];
	ColorInfo pmInfo[1];
};
typedef struct Palette Palette;
typedef Palette *PalettePtr;
typedef PalettePtr *PaletteHandle;
#pragma pack(pop)
enum {
	pmCourteous = 0, pmDithered = 1, pmTolerant = 2, pmAnimated = 4, pmExplicit = 8, pmWhite = 0x10, pmBlack = 0x20,
	pmInhibitG2 = 0x100, pmInhibitC2 = 0x200, pmInhibitG4 = 0x400, pmInhibitC4 = 0x800, pmInhibitG8 = 0x1000, pmInhibitC8 = 0x2000,
	pmNoUpdates = 0x8000, pmBkUpdates = 0xA000, pmFgUpdates = 0xC000, pmAllUpdates = 0xE000
};
PaletteHandle NewPalette(short entries, CTabHandle srcColors, short srcUsage, short srcTolerance);
PaletteHandle GetNewPalette(short PaletteID);
void DisposePalette(PaletteHandle srcPalette);
void CopyPalette(PaletteHandle srcPalette, PaletteHandle dstPalette, short srcEntry, short dstEntry, short dstLength);
void SetPalette(WindowRef dstWindow, PaletteHandle srcPalette, Boolean cUpdates);
void NSetPalette(WindowRef dstWindow, PaletteHandle srcPalette, short nCUpdates);
PaletteHandle GetPalette(WindowRef srcWindow);
void ActivatePalette(WindowRef srcWindow);
void SetEntryColor(PaletteHandle dstPalette, short dstEntry, const RGBColor *srcRGB);
void GetEntryColor(PaletteHandle srcPalette, short srcEntry, RGBColor *dstRGB);
void SetEntryUsage(PaletteHandle dstPalette, short dstEntry, short srcUsage, short srcTolerance);
void GetEntryUsage(PaletteHandle srcPalette, short srcEntry, short *dstUsage, short *dstTolerance);
void AnimateEntry(WindowRef dstWindow, short dstEntry, const RGBColor *srcRGB);
void AnimatePalette(WindowRef dstWindow, CTabHandle srcCTab, short srcIndex, short dstEntry, short dstLength);
void CTab2Palette(CTabHandle srcCTab, PaletteHandle dstPalette, short srcUsage, short srcTolerance);
void Palette2CTab(PaletteHandle srcPalette, CTabHandle dstCTab);
void RestoreDeviceClut(GDHandle gd);
void PmForeColor(short dstEntry);
void PmBackColor(short dstEntry);
void InitPalettes(void);
void ResizePalette(PaletteHandle p, short size);
short PMgrVersion(void);
void SetPaletteUpdates(PaletteHandle p, short updates);
short GetPaletteUpdates(PaletteHandle p);
void SaveFore(ColorSpec *c);
void SaveBack(ColorSpec *c);
void RestoreFore(const ColorSpec *c);
void RestoreBack(const ColorSpec *c);

/* Picture Utilities: what a picture or a pixel map is made of (32-bit only). */
enum {
	returnColorTable = 0x0001, returnPalette = 0x0002, recordComments = 0x0004,
	recordFontInfo = 0x0008, suppressBlackAndWhite = 0x0010
};
enum { systemMethod = 0, popularMethod = 1, medianMethod = 2 };
#pragma pack(push, 2)
struct CommentSpec {
	short count;
	short ID;
};
typedef struct CommentSpec CommentSpec;
typedef CommentSpec *CommentSpecPtr;
typedef CommentSpecPtr *CommentSpecHandle;
struct FontSpec {
	short pictFontID;
	short sysFontID;
	SInt32 size[4];
	short style;
	SInt32 nameOffset;
};
typedef struct FontSpec FontSpec;
typedef FontSpec *FontSpecPtr;
typedef FontSpecPtr *FontSpecHandle;
struct PictInfo {
	short version;
	SInt32 uniqueColors;
	PaletteHandle thePalette;
	CTabHandle theColorTable;
	Fixed hRes;
	Fixed vRes;
	short depth;
	Rect sourceRect;
	SInt32 textCount;
	SInt32 lineCount;
	SInt32 rectCount;
	SInt32 rRectCount;
	SInt32 ovalCount;
	SInt32 arcCount;
	SInt32 polyCount;
	SInt32 regionCount;
	SInt32 bitMapCount;
	SInt32 pixMapCount;
	SInt32 commentCount;
	SInt32 uniqueComments;
	CommentSpecHandle commentHandle;
	SInt32 uniqueFonts;
	FontSpecHandle fontHandle;
	Handle fontNamesHandle;
	SInt32 reserved1;
	SInt32 reserved2;
};
#pragma pack(pop)
typedef struct PictInfo PictInfo;
typedef PictInfo *PictInfoPtr;
typedef PictInfoPtr *PictInfoHandle;
typedef SInt32 PictInfoID;
OSErr GetPictInfo(PicHandle thePictHandle, PictInfo *thePictInfo, short verb, short colorsRequested,
	short colorPickMethod, short version);
OSErr GetPixMapInfo(PixMapHandle thePixMapHandle, PictInfo *thePictInfo, short verb, short colorsRequested,
	short colorPickMethod, short version);
OSErr NewPictInfo(PictInfoID *thePictInfoID, short verb, short colorsRequested, short colorPickMethod, short version);
OSErr RecordPictInfo(PictInfoID thePictInfoID, PicHandle thePictHandle);
OSErr RecordPixMapInfo(PictInfoID thePictInfoID, PixMapHandle thePixMapHandle);
OSErr RetrievePictInfo(PictInfoID thePictInfoID, PictInfo *thePictInfo, short colorsRequested);
OSErr DisposePictInfo(PictInfoID thePictInfoID);

/* The fields of a port, through accessors (the port record itself is opaque here). */
RGBColor *GetPortBackColor(CGrafPtr port, RGBColor *backColor);
RGBColor *GetPortForeColor(CGrafPtr port, RGBColor *foreColor);
RGBColor *GetPortOpColor(CGrafPtr port, RGBColor *opColor);
RGBColor *GetPortHiliteColor(CGrafPtr port, RGBColor *hiliteColor);
void OpColor(const RGBColor *color);
void HiliteColor(const RGBColor *color);
UInt8 LMGetHiliteMode(void);
void LMSetHiliteMode(UInt8 value);
void LMGetHiliteRGB(RGBColor *hiliteRGBValue);
void LMSetHiliteRGB(const RGBColor *hiliteRGBValue);
Point *GetPortPenLocation(CGrafPtr port, Point *penLocation);
Point *GetPortPenSize(CGrafPtr port, Point *penSize);
SInt32 GetPortPenMode(CGrafPtr port);
void SetPortPenSize(CGrafPtr port, Point penSize);
void SetPortPenMode(CGrafPtr port, SInt32 penMode);
short GetPortFracHPenLocation(CGrafPtr port);
void SetPortFracHPenLocation(CGrafPtr port, short pnLocHFrac);
short GetPortChExtra(CGrafPtr port);
void SetPortTextFont(CGrafPtr port, short txFont);
void SetPortTextSize(CGrafPtr port, short txSize);
void SetPortTextFace(CGrafPtr port, StyleParameter face);
RgnHandle GetPortClipRegion(CGrafPtr port, RgnHandle clipRgn);
RgnHandle GetPortVisibleRegion(CGrafPtr port, RgnHandle visRgn);
void SetPortClipRegion(CGrafPtr port, RgnHandle clipRgn);
void SetPortVisibleRegion(CGrafPtr port, RgnHandle visRgn);
void SetOrigin(short h, short v);
void MovePortTo(short leftGlobal, short topGlobal);
void PortSize(short width, short height);
void SetPortBounds(CGrafPtr port, const Rect *rect);
Boolean IsPortColor(CGrafPtr port);
Boolean IsPortOffscreen(CGrafPtr port);
Boolean IsPortRegionBeingDefined(CGrafPtr port);
Boolean IsPortPictureBeingDefined(CGrafPtr port);
Boolean IsPortPolyBeingDefined(CGrafPtr port);
Boolean QDIsPortBuffered(CGrafPtr port);
Boolean QDIsPortBufferDirty(CGrafPtr port);
short GetPortPenVisibility(CGrafPtr port);
void SetPortOpColor(CGrafPtr port, const RGBColor *opColor);
void SetPortTextMode(CGrafPtr port, short mode);
Boolean IsValidPort(CGrafPtr port);
Boolean IsPortClipRegionEmpty(CGrafPtr port);
Boolean IsPortVisibleRegionEmpty(CGrafPtr port);
void SectRegionWithPortClipRegion(CGrafPtr port, RgnHandle ioRegion);
void SectRegionWithPortVisibleRegion(CGrafPtr port, RgnHandle ioRegion);
OSStatus QDGetDirtyRegion(CGrafPtr port, RgnHandle rgn);
OSStatus QDSetDirtyRegion(CGrafPtr port, RgnHandle rgn);
void PortChanged(GrafPtr port);

/* Transfer modes of the drawing and copying calls */
enum {
	srcCopy = 0,
	srcOr = 1,
	srcXor = 2,
	srcBic = 3,
	notSrcCopy = 4,
	notSrcOr = 5,
	notSrcXor = 6,
	notSrcBic = 7,
	patCopy = 8,
	patOr = 9,
	patXor = 10,
	patBic = 11,
	notPatCopy = 12,
	notPatOr = 13,
	notPatXor = 14,
	notPatBic = 15,
	blend = 32,
	addPin = 33,
	addOver = 34,
	subPin = 35,
	transparent = 36,
	addMax = 37,
	subOver = 38,
	addMin = 39,
	grayishTextOr = 49,
	hilite = 50,
	ditherCopy = 64
};

/* The colors that ForeColor and BackColor take */
enum {
	blackColor = 33,
	whiteColor = 30,
	redColor = 205,
	greenColor = 341,
	blueColor = 409,
	cyanColor = 273,
	magentaColor = 137,
	yellowColor = 69
};

/* Patterns, the pen and the colors of the current port */
struct Pattern {
	UInt8 pat[8];
};
typedef struct Pattern Pattern;
typedef const Pattern *ConstPatternParam;

/* Pixel patterns */
#pragma pack(push, 2)
struct PixPat {
	short patType;
	PixMapHandle patMap;
	Handle patData;
	Handle patXData;
	short patXValid;
	Handle patXMap;
	Pattern pat1Data;
};
#pragma pack(pop)
typedef struct PixPat PixPat;
typedef PixPat *PixPatPtr;
typedef PixPatPtr *PixPatHandle;
/* The patterns of the resources of the classic interface: GetPattern reads a 'PAT ' resource (8 bytes), GetIndPattern one pattern of a 'PAT#' list */
typedef Pattern *PatPtr;
typedef PatPtr *PatHandle;
PatHandle GetPattern(short patternID);
void GetIndPattern(Pattern *thePattern, short patternListID, short index);
PixPatHandle NewPixPat(void);
void DisposePixPat(PixPatHandle pp);
void CopyPixPat(PixPatHandle srcPP, PixPatHandle dstPP);
void MakeRGBPat(PixPatHandle pp, const RGBColor *myColor);
PixPatHandle GetPixPat(short patID);
void PenPixPat(PixPatHandle pp);
void BackPixPat(PixPatHandle pp);
void FillCRect(const Rect *r, PixPatHandle pp);
void FillCRgn(RgnHandle rgn, PixPatHandle pp);
void FillCOval(const Rect *r, PixPatHandle pp);
void FillCRoundRect(const Rect *r, short ovalWidth, short ovalHeight, PixPatHandle pp);
void FillCArc(const Rect *r, short startAngle, short arcAngle, PixPatHandle pp);
void FillCPoly(PolyHandle poly, PixPatHandle pp);
void PixPatChanged(PixPatHandle ppat);
PixPatHandle GetPortPenPixPat(CGrafPtr port, PixPatHandle penPattern);
PixPatHandle GetPortBackPixPat(CGrafPtr port, PixPatHandle backPattern);
PixPatHandle GetPortFillPixPat(CGrafPtr port, PixPatHandle fillPattern);
void SetPortPenPixPat(CGrafPtr port, PixPatHandle penPattern);
void SetPortBackPixPat(CGrafPtr port, PixPatHandle backPattern);
void SetPortFillPixPat(CGrafPtr port, PixPatHandle fillPattern);

void PenNormal(void);
void PenSize(short width, short height);
void PenMode(short mode);
void PenPat(const Pattern *pat);
void BackPat(const Pattern *pat);
void GetPen(Point *pt);
#pragma pack(push, 2)
struct PenState {
	Point pnLoc;
	Point pnSize;
	short pnMode;
	Pattern pnPat;
};
#pragma pack(pop)
typedef struct PenState PenState;
void GetPenState(PenState *pnState);
void SetPenState(const PenState *pnState);
void ScrollRect(const Rect *r, short dh, short dv, RgnHandle updateRgn);
// The random number generator: Random returns the next number of the sequence the seed starts, in -32767...32767
short Random(void);
long GetQDGlobalsRandomSeed(void);
void SetQDGlobalsRandomSeed(long seed);
Pattern *GetQDGlobalsBlack(Pattern *black);
Pattern *GetQDGlobalsWhite(Pattern *white);
Pattern *GetQDGlobalsGray(Pattern *gray);
Pattern *GetQDGlobalsLightGray(Pattern *ltGray);
Pattern *GetQDGlobalsDarkGray(Pattern *dkGray);
void HidePen(void);
void ShowPen(void);
void MoveTo(short h, short v);
void Move(short dh, short dv);
void LineTo(short h, short v);
void Line(short dh, short dv);
void RGBForeColor(const RGBColor *color);
void RGBBackColor(const RGBColor *color);
void GetForeColor(RGBColor *color);
void GetBackColor(RGBColor *color);
void ForeColor(SInt32 color);
void BackColor(SInt32 color);
void GetCPixel(short h, short v, RGBColor *cPix);
/* Whether the pixel at the point (local coordinates of the current port) is black */
Boolean GetPixel(short h, short v);
void SetCPixel(short h, short v, const RGBColor *cPix);

/* Text state of the current port */
void TextFont(short font);
void TextSize(short size);
#ifndef __LP64__
void CharExtra(Fixed extra);
void SpaceExtra(Fixed extra);
#endif
void TextMode(short mode);
void TextFace(StyleParameter face);
short GetPortTextFont(CGrafPtr port);
short GetPortTextSize(CGrafPtr port);
short GetPortTextMode(CGrafPtr port);
Style GetPortTextFace(CGrafPtr port);

/* Drawing of rectangles, clipping and coordinates */
void FrameRect(const Rect *r);
void PaintRect(const Rect *r);
void EraseRect(const Rect *r);
void InvertRect(const Rect *r);
void FillRect(const Rect *r, const Pattern *pat);
void FillRgn(RgnHandle rgn, const Pattern *pat);
void PaintRgn(RgnHandle rgn);
void EraseRgn(RgnHandle rgn);
void InvertRgn(RgnHandle rgn);
void FrameRgn(RgnHandle rgn);
void OpenRgn(void);
void CloseRgn(RgnHandle dstRgn);
void ClipRect(const Rect *r);
void SetClip(RgnHandle rgn);
void GetClip(RgnHandle rgn);
void GlobalToLocal(Point *pt);
void LocalToGlobal(Point *pt);

/* The current graphics world and the copying of pixels */
void GetGWorld(CGrafPtr *port, GDHandle *gdh);
void SetGWorld(CGrafPtr port, GDHandle gdh);
const BitMap *GetPortBitMapForCopyBits(CGrafPtr port);
void CopyBits(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect,
	short mode, RgnHandle maskRgn);
void CopyMask(const BitMap *srcBits, const BitMap *maskBits, const BitMap *dstBits, const Rect *srcRect,
	const Rect *maskRect, const Rect *dstRect);
void CopyDeepMask(const BitMap *srcBits, const BitMap *maskBits, const BitMap *dstBits, const Rect *srcRect,
	const Rect *maskRect, const Rect *dstRect, short mode, RgnHandle maskRgn);
void StdBits(const BitMap *srcBits, const Rect *srcRect, const Rect *dstRect, short mode, RgnHandle maskRgn);
void SetPortPix(PixMapHandle pm);
GWorldFlags UpdateGWorld(GWorldPtr *offscreenGWorld, short pixelDepth, const Rect *boundsRect, CTabHandle cTable,
	GDHandle aGDevice, GWorldFlags flags);

/* Run-length coding, bit images, pixel maps (32-bit only) */
void PackBits(Ptr *srcPtr, Ptr *dstPtr, short srcBytes);
/* Stores the bytes that the hexadecimal digits of the string give, two digits for a byte, at thingPtr */
void StuffHex(void *thingPtr, ConstStr255Param s);
void UnpackBits(Ptr *srcPtr, Ptr *dstPtr, short dstBytes);
Ptr GetMaskTable(void);
void SeedFill(const void *srcPtr, void *dstPtr, short srcRow, short dstRow, short height, short words, short seedH, short seedV);
void CalcMask(const void *srcPtr, void *dstPtr, short srcRow, short dstRow, short height, short words);
void CopyPixMap(PixMapHandle srcPM, PixMapHandle dstPM);
void SetPortBits(const BitMap *bm);
typedef Boolean (*ColorSearchProcPtr)(RGBColor *rgb, long *position);
typedef ColorSearchProcPtr ColorSearchUPP;
ColorSearchUPP NewColorSearchUPP(ColorSearchProcPtr userRoutine);
void DisposeColorSearchUPP(ColorSearchUPP userUPP);
Boolean InvokeColorSearchUPP(RGBColor *rgb, long *position, ColorSearchUPP userUPP);

/* The Color Manager's custom search and complement functions of the current graphics device (Inside Macintosh: Advanced Color
   Imaging, "Color Manager"): the device's gdSearchProc and gdCompProc are the heads of lists of these records */
typedef void (*ColorComplementProcPtr)(RGBColor *rgb);
typedef ColorComplementProcPtr ColorComplementUPP;
ColorComplementUPP NewColorComplementUPP(ColorComplementProcPtr userRoutine);
void DisposeColorComplementUPP(ColorComplementUPP userUPP);
void InvokeColorComplementUPP(RGBColor *rgb, ColorComplementUPP userUPP);
#pragma pack(push, 2)
struct SProcRec {
	Handle nxtSrch;
	ColorSearchUPP srchProc;
};
struct CProcRec {
	Handle nxtComp;
	ColorComplementUPP compProc;
};
#pragma pack(pop)
typedef struct SProcRec SProcRec;
typedef SProcRec * SProcPtr;
typedef SProcPtr * SProcHndl;
typedef struct CProcRec CProcRec;
typedef CProcRec * CProcPtr;
typedef CProcPtr * CProcHndl;
void AddSearch(ColorSearchUPP searchProc);
void AddComp(ColorComplementUPP compProc);
void DelSearch(ColorSearchUPP searchProc);
void DelComp(ColorComplementUPP compProc);
void SetClientID(short id);
void SeedCFill(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect, short seedH, short seedV, ColorSearchUPP matchProc, long matchData);
void CalcCMask(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect, const RGBColor *seedRGB, ColorSearchUPP matchProc, long matchData);

/* Pictures */
PicHandle GetPicture(short pictureID);
void DrawPicture(PicHandle myPicture, const Rect *dstRect);
/* Text (32-bit only, as on macOS) */
void DrawText(const void *textBuf, short firstByte, short byteCount);
void DrawString(ConstStr255Param s);
void DrawChar(CharParameter ch);
short TextWidth(const void *textBuf, short firstByte, short byteCount);
void MeasureText(short count, const void *textAddr, void *charLocs);
short StringWidth(ConstStr255Param s);
short CharWidth(CharParameter ch);
void GetFontInfo(FontInfo *info);

/* Text layout: justification, truncation and line breaks (Inside Macintosh: Text, chapters 3 and 5). The text is one byte
   per character, measured in the font of the current port. */
typedef short JustStyleCode;
enum {
	onlyStyleRun = 0, leftStyleRun = 1, rightStyleRun = 2, middleStyleRun = 3,
	smOnlyStyleRun = 0, smLeftStyleRun = 1, smRightStyleRun = 2, smMiddleStyleRun = 3
};
enum { leftCaret = 0, rightCaret = -1, smLeftCaret = 0, smRightCaret = -1 };
typedef short TruncCode;
enum { truncEnd = 0, truncMiddle = 0x4000, smTruncEnd = 0, smTruncMiddle = 0x4000 };
enum { notTruncated = 0, truncated = 1, truncErr = -1, smNotTruncated = 0, smTruncated = 1, smTruncErr = -1 };
typedef SInt8 StyledLineBreakCode;
enum { smBreakWord = 0, smBreakChar = 1, smBreakOverflow = 2 };
#ifndef __LP64__
void DrawJustified(Ptr textPtr, long textLength, Fixed slop, JustStyleCode styleRunPosition, Point numer, Point denom);
void MeasureJustified(Ptr textPtr, long textLength, Fixed slop, Ptr charLocs, JustStyleCode styleRunPosition, Point numer,
	Point denom);
short PixelToChar(Ptr textBuf, long textLength, Fixed slop, Fixed pixelWidth, Boolean* leadingEdge, Fixed* widthRemaining,
	JustStyleCode styleRunPosition, Point numer, Point denom);
short CharToPixel(Ptr textBuf, long textLength, Fixed slop, long offset, short direction, JustStyleCode styleRunPosition,
	Point numer, Point denom);
// The older forms, with whole-pixel slop. HiliteText's offsets are an OffsetTable (CarbonCore/TextUtils.h).
short Pixel2Char(Ptr textBuf, short textLen, short slop, short pixelWidth, Boolean* leftSide);
short Char2Pixel(Ptr textBuf, short textLen, short slop, short offset, SInt8 direction);
void DrawJust(Ptr textPtr, short textLength, short slop);
void MeasureJust(Ptr textPtr, short textLength, short slop, Ptr charLocs);
struct OffPair;
void HiliteText(Ptr textPtr, short textLength, short firstOffset, short secondOffset, struct OffPair* offsets);
Fixed PortionLine(Ptr textPtr, long textLen, JustStyleCode styleRunPosition, Point numer, Point denom);

long VisibleLength(Ptr textPtr, long textLength);
short TruncString(short width, Str255 theString, TruncCode truncWhere);
short TruncText(short width, Ptr textPtr, short* length, TruncCode truncWhere);
StyledLineBreakCode StyledLineBreak(Ptr textPtr, long textLen, long textStart, long textEnd, long flags, Fixed* textWidth,
	long* textOffset);
#endif
#pragma pack(push, 2)
struct FMetricRec {
	Fixed ascent;
	Fixed descent;
	Fixed leading;
	Fixed widMax;
	Handle wTabHandle;
};
#pragma pack(pop)
typedef struct FMetricRec FMetricRec;
typedef FMetricRec *FMetricRecPtr;
void FontMetrics(FMetricRecPtr theMetrics);
void GetFNum(ConstStr255Param name, short *familyID);
void GetFontName(short familyID, Str255 name);
Boolean RealFont(short fontNum, short size);
short GetSysFont(void);
short GetAppFont(void);

/* The Font Manager: font families */
typedef SInt16 FMFontFamily;
typedef SInt16 FMFontStyle;
struct FMFontFamilyIterator {
	UInt32 reserved[16];
};
typedef struct FMFontFamilyIterator FMFontFamilyIterator;
struct FMFilter;
typedef struct FMFilter FMFilter;
OSStatus FMCreateFontFamilyIterator(const FMFilter *iFilter, void *iRefCon, OptionBits iOptions, FMFontFamilyIterator *ioIterator);
OSStatus FMDisposeFontFamilyIterator(FMFontFamilyIterator *ioIterator);
OSStatus FMResetFontFamilyIterator(const FMFilter *iFilter, void *iRefCon, OptionBits iOptions, FMFontFamilyIterator *ioIterator);
OSStatus FMGetNextFontFamily(FMFontFamilyIterator *ioIterator, FMFontFamily *oFontFamily);
FMFontFamily FMGetFontFamilyFromName(ConstStr255Param iName);

/* The Font Manager: a font for a request (deprecated in Mac OS X 10.4) */
#pragma pack(push, 2)
struct FMInput {
	short family;
	short size;
	Style face;
	Boolean needBits;
	short device;
	Point numer;
	Point denom;
};
typedef struct FMInput FMInput;
struct FMOutput {
	short errNum;
	Handle fontHandle;
	UInt8 boldPixels;
	UInt8 italicPixels;
	UInt8 ulOffset;
	UInt8 ulShadow;
	UInt8 ulThick;
	UInt8 shadowPixels;
	SInt8 extra;
	UInt8 ascent;
	UInt8 descent;
	UInt8 widMax;
	SInt8 leading;
	SInt8 curStyle;
	Point numer;
	Point denom;
};
#pragma pack(pop)
typedef struct FMOutput FMOutput;
typedef FMOutput *FMOutputPtr;
typedef FMOutputPtr FMOutPtr;
FMOutPtr FMSwapFont(const FMInput *inRec);
#ifndef __LP64__
/* The Font Manager's outline font routines (32-bit only, as on macOS) */
void SetOutlinePreferred(Boolean outlinePreferred);
Boolean GetOutlinePreferred(void);
Boolean IsOutline(Point numer, Point denom);
OSErr OutlineMetrics(short byteCount, const void *textPtr, Point numer, Point denom, short *yMax, short *yMin,
		Fixed *awArray, Fixed *lsbArray, Rect *boundsArray);
void SetPreserveGlyph(Boolean preserveGlyph);
Boolean GetPreserveGlyph(void);
OSErr FlushFonts(void);
#endif
OSStatus FMGetFontFamilyName(FMFontFamily iFontFamily, Str255 oName);
#ifndef __LP64__
typedef UInt32 FMGeneration;
FMGeneration FMGetGeneration(void);
struct FSSpec;
OSStatus FMActivateFonts(const struct FSSpec *iFontContainer, const FMFilter *iFilter, void *iRefCon, OptionBits iOptions);
OSStatus FMDeactivateFonts(const struct FSSpec *iFontContainer, const FMFilter *iFilter, void *iRefCon, OptionBits iOptions);
#endif
OSStatus FMGetFontFamilyTextEncoding(FMFontFamily iFontFamily, UInt32 *oTextEncoding);

/* Quartz drawing into a port (32-bit only, as on macOS) */
OSStatus QDBeginCGContext(CGrafPtr inPort, CGContextRef *outContext);
OSStatus QDEndCGContext(CGrafPtr inPort, CGContextRef *inoutContext);
OSStatus CreateCGContextForPort(CGrafPtr inPort, CGContextRef *outContext);
OSStatus SyncCGContextOriginWithPort(CGContextRef inContext, CGrafPtr port);

/* Conversion between the port's local coordinates and the screen's global ones */
void QDGlobalToLocalPoint(CGrafPtr port, Point *point);
void QDLocalToGlobalPoint(CGrafPtr port, Point *point);
void QDGlobalToLocalRect(CGrafPtr port, Rect *bounds);
void QDLocalToGlobalRect(CGrafPtr port, Rect *bounds);
#endif

#ifdef __cplusplus
}
#endif

#ifndef __cplusplus
#include <QD/ATSUnicodeTypes.h>
#include <QD/ATSUnicodeGlyphs.h>
#include <QD/ATSUnicodeDrawing.h>
#include <QD/ATSUnicodeFlattening.h>
#include <QD/ATSUnicodeDirectAccess.h>
#include <QD/ATSUnicodeFonts.h>
#include <QD/ATSUnicodeObjects.h>
#endif
#include <QD/Quickdraw.h>
#include <QD/QuickdrawText.h>
#include <QD/Palettes.h>
#include <QD/Fonts.h>
#include <QD/Displays.h>
#include <QD/PictUtils.h>
#include <QD/QDPictToCGContext.h>

#endif
