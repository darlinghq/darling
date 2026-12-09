/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The port record shared by the QD sources (32-bit only).
#ifndef _QD_PORT_PRIVATE_H_
#define _QD_PORT_PRIVATE_H_
#ifndef __LP64__

#include <QD/QD.h>
#include <stddef.h>

#pragma pack(push, 2)
typedef Pattern QDPattern;
#pragma pack(pop)

struct QDRegionRecording;
struct QDPolyRecording;

// The PixPat record of QD.h, under the names of this framework (QDPixPat.c)
typedef PixPat QDPixPatRec;
typedef PixPatHandle QDPixPatHandle;

struct QDPort {
	PixMap pixMap;
	PixMapPtr pixMapPtr; // the master pointer PixMapHandle points at
	Rect portRect;
	Ptr pixels;
	Boolean ownsPixels;      // the port frees its pixels (not for those of NewGWorldFromPtr)
	size_t length;
	size_t rowBytes;
	int lockCount;

	// Graphics state (Inside Macintosh: Imaging With QuickDraw, chapter 3).
	struct QDPort *next;    // registry of live ports, for validation
	Point penLoc;
	Point penSize;
	short penMode;
	short penVis;           // drawn when >= 0
	QDPattern penPat;
	QDPattern bkPat;
	QDPixPatHandle penPix, bkPix, fillPix; Boolean penPixOwned, bkPixOwned; // (the pen and background ones may be the caller's handle) pixel patterns that replace the pen, background and fill bit patterns, or NULL
	QDPattern fillPat;      // the pattern of the last FillRect or FillRgn, which the fill verb draws
	RGBColor fgColor;
	RGBColor bkColor;
	short txFont, txSize, txMode;
	Style txFace;
	RgnHandle clipRgn;      // NULL: wide open
	Boolean clipIsRect;
	Rect clipRect;          // valid when clipIsRect
	Point globalOrigin;     // global position of the port's top-left (window ports)

	// More graphics state (QDPortState.c).
	RGBColor opColor;       // the color of the blend, addPin and subPin transfer modes
	RGBColor hiliteColor;   // the port's highlight color (HiliteColor); starts as the system one
	RgnHandle visRgn;       // what of the port is visible: drawing is limited to it and to the clip
	RgnHandle dirtyRgn;     // changes not yet flushed, for ports that are shown on the screen
	short fracHPen;         // the fraction of the pen location, as an unsigned fixed-point 0..65535 stored signed
	short chExtra;          // extra space after each character, in whole pixels
	Boolean isWindowPort;   // set by the Window Manager through QDPortSetGlobalOrigin: shown on the screen
	void *grafProcs;        // the port's drawing bottleneck procedures, or NULL for the standard ones
	struct QDRegionRecording *rgnDef; // the region being defined with OpenRgn, or NULL
	struct QDPolyRecording *polyDef; // the polygon being defined with OpenPoly, or NULL (QDPolygons.c)
	GDHandle device;        // the graphics device of an offscreen world (QDDevices.c)
	SInt8 pixelsState;      // lock (0x80) and purge (0x40) flags of the pixels (GetPixelsState)
	PixMapHandle pixMapOverride; // the pixel map that SetPortPix gave the port, which GetPortPixMap returns, or NULL
	Ptr heldPixels;         // the pixels the port owned when SetPortPix replaced them, freed with the port
	Boolean deviceBorrowed; // the device is a screen's or one that the caller gave (noNewDevice): the port does not own it
	CTabHandle ownedTable;  // the color table of an indexed world that the world made (a copy), freed with it, or NULL
};

#define QD_HIDDEN __attribute__((visibility("hidden")))

#define PORT_FROM(p) ((struct QDPort *) (p))

extern GrafPtr gCurrentPort;
extern QDErr gQDError;

QD_HIDDEN void QDPortInitState(struct QDPort *port);
QD_HIDDEN void QDPortDisposeState(struct QDPort *port);
QD_HIDDEN struct QDPort *QDPortFromPixMap(const void *bits);
QD_HIDDEN struct QDPort *QDPortFromPixMapHandle(PixMapHandle pm);
// Picture recording (QDRecord.inc): OpenCPicture / ClosePicture. These are internal to the framework, not exported.
QD_HIDDEN void QDRecordColor(struct QDPort *p, Boolean fore, const RGBColor *c);
QD_HIDDEN void QDRecordRect(struct QDPort *p, unsigned op, const Rect *r, const QDPattern *pat);
QD_HIDDEN void QDRecordLine(struct QDPort *p, Point from, Point to);
QD_HIDDEN void QDRecordCopyBits(struct QDPort *s, struct QDPort *d, const Rect *src, const Rect *dst, short mode);
QD_HIDDEN void QDRecordPenPat(struct QDPort *p, const QDPattern *pat);
QD_HIDDEN void QDRecordShape(struct QDPort *p, int kind, int verb, const Rect *r, short a, short b, const QDPattern *pat);
QD_HIDDEN void QDRecordComment(struct QDPort *p, short kind, short size, const void *data);
QD_HIDDEN void QDRegionSetRows(RgnHandle rgn, int top, int rows, const int (*runs)[4]);
QD_HIDDEN Handle QDRecordOpen(const Rect *srcRect, Fixed hRes, Fixed vRes, short version);
QD_HIDDEN void QDRecordClose(void);
QD_HIDDEN QDPixPatHandle QDPixPatNew(void);
QD_HIDDEN QDPixPatHandle QDPixPatClone(QDPixPatHandle pp);
QD_HIDDEN void QDPixPatDispose(QDPixPatHandle pp);
QD_HIDDEN void QDPixPatRelease(QDPixPatHandle *slot, Boolean *owned);
QD_HIDDEN int QDPixPatColor(QDPixPatHandle pp, int x, int y, RGBColor *color, Boolean *bit);
QD_HIDDEN Boolean QDPortIsLive(const struct QDPort *port);
QD_HIDDEN struct QDPort *QDPortCurrent(void);
QD_HIDDEN void QDPortSetClip(struct QDPort *port, RgnHandle rgn);
QD_HIDDEN void QDPortResetVisible(struct QDPort *port);
// Defining a region by drawing (QDRgnDef.c): the drawing calls hand what they draw to these while a region is open.
QD_HIDDEN void QDRgnDefDispose(struct QDPort *port);
QD_HIDDEN void QDDeviceDispose(struct QDPort *port);
QD_HIDDEN void QDRgnDefRect(struct QDPort *port, const Rect *r);
QD_HIDDEN void QDRgnDefRgn(struct QDPort *port, RgnHandle rgn);
QD_HIDDEN void QDRgnDefLine(struct QDPort *port, Point from, Point to);
QD_HIDDEN void QDRgnDefMove(struct QDPort *port);
QD_HIDDEN void QDRgnDefPolygon(struct QDPort *port, const Point *pts, int n);
// Defining a polygon by drawing (QDPolygons.c)
QD_HIDDEN void QDPolyDefDispose(struct QDPort *port);
QD_HIDDEN void QDPolyDefLine(struct QDPort *port, Point from, Point to);
QD_HIDDEN extern const RGBColor kQDSystemHilite;
QD_HIDDEN void QDPortMoveOrigin(struct QDPort *port, short dh, short dv);
// The display depth of the main screen when SetDepth changed it (QDDevices.c): fills the pixel description (type, size,
// components, format and the table, which is the device's own) a port of the display depth has, and says whether it is
// not the 32-bit default.
QD_HIDDEN Boolean QDDisplayPixelFormat(PixMap *pm);
// The color table of the main screen changed: what shows it is shown again (QDDevices.c).
QD_HIDDEN void QDDeviceTableChanged(GDHandle gd);
// Window ports (QDDrawing.c): the ports that are shown on the screen, converted to another pixel format and flushed.
QD_HIDDEN Boolean QDPortConvert(struct QDPort *port, const PixMap *format);
QD_HIDDEN void QDWindowPortsConvert(const PixMap *format);
QD_HIDDEN void QDWindowPortsFlush(void);
QD_HIDDEN CTabHandle QDCopyColorTable(CTabHandle source);

// The rule of a hidden pen (HidePen, pnVis below zero), shared by every standard drawing procedure of the port: StdRect,
// StdRgn, StdPoly, StdLine, StdBits and the text. Whatever the verb (frame, paint, erase, invert, fill) and the shape, they
// draw nothing into a port whose pen is hidden, and the pen still moves. A procedure of the application that replaces a
// standard one is called all the same, it is the standard drawing it calls that is suppressed.
// QUIRK: erase, invert and fill are suppressed as well as frame and paint (the documentation speaks of the pen only), and
// so are the copies of bits (CopyBits, CopyMask, CopyDeepMask, StdBits) and ScrollRect. Observed black-box on Mac OS X
// 10.14.4 (i386, tier 2): 60 pixel-count cases (hidden once and twice) of rectangles, regions, polygons, lines, ovals, round rectangles and arcs
// in all five verbs, and of the bit copies, none of them draws with the pen hidden once or twice.
// Test: tests/src/qd_hidden_pen.c
static inline Boolean QDStdDrawingHidden(const struct QDPort *p) { return p->penVis < 0; }
GDHandle GetMainDevice(void);
void SetCPixel(short h, short v, const RGBColor *c);
void CopyBits(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect,
		short mode, RgnHandle maskRgn);

#endif
#endif
