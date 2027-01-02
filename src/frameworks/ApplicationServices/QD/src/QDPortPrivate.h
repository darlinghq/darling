/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The port record shared by the QD sources (32-bit only).
#ifndef _QD_PORT_PRIVATE_H_
#define _QD_PORT_PRIVATE_H_
#ifndef __LP64__

#include <QD/QD.h>
#include <CoreGraphics/CGSCursor.h>
#include <CarbonCore/MacRecordHeap.h>
#include <stddef.h>
#include <stdint.h>

#pragma pack(push, 2)
typedef Pattern QDPattern;
#pragma pack(pop)

struct QDRegionRecording;

// The PixPat record of QD.h, under the names of this framework (QDPixPat.c)
typedef PixPat QDPixPatRec;
typedef PixPatHandle QDPixPatHandle;

// The CGrafPort of Inside Macintosh: Imaging With QuickDraw (chapter 4, "CGrafPort") is the start of every port, as a record
// of the 108 bytes that classic code reads and writes directly (portRect, pnLoc, txFont, ...). These fields are the
// state of the port, not a copy of it: the drawing code of this framework reads and writes them, and so does a program
// that uses a port as a record. The fields the record has that QuickDraw keeps elsewhere (the pattern fields, grafVars,
// the colors as indices, the picture, region and polygon being saved) are not in step with it. After the record come the
// 48 bytes that the Window Manager uses for the rest of a WindowRecord (a window of the Window Manager is a port that
// has this record in front of the window's own state, so that a WindowPtr is a GrafPtr), and 16 more for what a
// DialogRecord has after its WindowRecord (the Dialog Manager's: items, textH, editField, editOpen, aDefItem);
// QuickDraw does not look at them.
#define QD_PORT_RECORD_SIZE 108
#define QD_WINDOW_FIELDS_SIZE 64

struct QDPort {
	struct __attribute__((packed, aligned(2))) {
		short portDevice;              // 0: the graphics device number (not kept)
		PixMapHandle portPixMap;     // 2: the pixel map (the master pointer of pixMapPtr, or what SetPortPix gave)
		short portVersion;           // 6: 0xC000 for a color port
		Handle grafVars;             // 8
		short chExtra;               // 12: CharExtra's extra width of a character other than a space, over txSize, 4.12 fixed point
		short fracHPen;              // 14: the fraction of the pen location, as an unsigned fixed-point 0..65535 stored signed
		Rect portRect;               // 16
		RgnHandle visRgn;            // 24: what of the port is visible: drawing is limited to it and to the clip
		RgnHandle clipRgn;           // 28: NULL: wide open
		Handle bkPixPat;             // 32
		RGBColor fgColor;            // 36
		RGBColor bkColor;            // 42
		Point penLoc;                // 48
		Point penSize;               // 52
		short penMode;               // 56
		Handle pnPixPat;             // 58
		Handle fillPixPat;           // 62
		short penVis;                // 66: drawn when >= 0
		short txFont;                // 68
		Style txFace;                // 70
		UInt8 txFacePad;             // 71
		short txMode;                // 72
		short txSize;                // 74
		long spExtra;                // 76
		long fgColorIndex;           // 80
		long bkColorIndex;           // 84
		short colrBit;               // 88
		short patStretch;            // 90
		Handle picSave;              // 92
		Handle rgnSave;              // 96
		Handle polySave;             // 100
		void *grafProcs;             // 104: the port's drawing bottleneck procedures, or NULL for the standard ones
	};
	uint8_t windowFields[QD_WINDOW_FIELDS_SIZE]; // 108: the Window Manager's (see above)

	PixMap pixMap;
	PixMapPtr pixMapPtr; // the master pointer PixMapHandle points at
	Ptr pixels;
	Boolean ownsPixels;      // the port frees its pixels (not for those of NewGWorldFromPtr)
	Boolean screenMapped;    // a window port whose pixels are the main display's memory (QDScreen.c): pixels is the display's origin, rowBytes its row size
	Boolean screenMappedByMmap; // ... in a mapping of its own (else in the record heap, where a program that addresses 24 bits reaches it)
	size_t length;
	size_t rowBytes;
	int lockCount;

	// Graphics state (Inside Macintosh: Imaging With QuickDraw, chapter 3).
	struct QDPort *next;    // registry of live ports, for validation
	QDPattern penPat;
	QDPattern bkPat;
	QDPixPatHandle penPix, bkPix, fillPix; Boolean penPixOwned, bkPixOwned; // (the pen and background ones may be the caller's handle) pixel patterns that replace the pen, background and fill bit patterns, or NULL
	QDPattern fillPat;      // the pattern of the last FillRect or FillRgn, which the fill verb draws
	Point globalOrigin;     // global position of the port's top-left (window ports)

	// More graphics state (QDPortState.c).
	RGBColor opColor;       // the color of the blend, addPin and subPin transfer modes
	RGBColor hiliteColor;   // the port's highlight color (HiliteColor); starts as the system one
	long fgMapped, bkMapped; // the pixel values QuickDraw last found for fgColor and bkColor (see QDPortColorsBegin)
	RgnHandle dirtyRgn;     // changes not yet flushed, for ports that are shown on the screen
	Boolean isWindowPort;   // set by the Window Manager through QDPortSetGlobalOrigin: shown on the screen
	Boolean embedded;       // the port is in storage of the Window Manager (QDPortInitInStorage): DisposeGWorld leaves it alone
	Boolean openedPort;     // made by OpenPort, OpenCPort or CreateNewPort: no offscreen world, so SetGWorld takes the device it is given
	Boolean changed;        // a window port: QuickDraw drew into it since it was flushed
	Boolean exposed;        // a window port: the program was given the address of its pixels, which it may write directly
	uint64_t lastFlush;     // a window port: when it was flushed last (QDNow)
	Ptr flushShadow;        // a window port: its pixels as they were at the periodic flush that found them changed, or NULL (_QDFlushDirtyPorts)
	size_t flushShadowLength;
	Boolean flushShadowValid; // flushShadow is what the last flush showed; any other flush, or new pixels, take that away
	struct QDRegionRecording *rgnDef; // the region being defined with OpenRgn, or NULL
	Point patternOrigin;
	CustomXFerProcPtr customXFer;
	UInt32 customXFerFlags, customXFerRefCon;
	Boolean colorBitSelected;
	Boolean picSaveFailed; // the active picture could not grow
	GDHandle device;        // the graphics device of an offscreen world (QDDevices.c)
	SInt8 pixelsState;      // lock (0x80) and purge (0x40) flags of the pixels (GetPixelsState)
	PixMapHandle pixMapOverride; // the pixel map that SetPortPix gave the port, which GetPortPixMap returns, or NULL
	Ptr heldPixels;         // the pixels the port owned when SetPortPix replaced them, freed with the port
	// the handle in the record's portPixMap that was not taken (QDCallerPorts.c), with the master pointer and the map it led to,
	// as far as they could be read
	PixMapHandle refusedHandle;
	PixMapPtr refusedMaster;
	Boolean refusedReadable;
	PixMap refusedMap;
	Boolean colorNumbers;    // a basic port of the classic launcher: fgColor and bkColor of the record are color numbers
	Boolean grafPortLayout;  // a window port of the classic launcher made by NewWindow: the record starts as a GrafPort (portBits at offset 2), not a CGrafPort
	short chExtraState;      // chExtra and fracHPen as QuickDraw keeps them, which a GrafPort layout has no place for in the record
	short fracHPenState;
	Boolean bitsRedirected;  // SetPortBits made the port draw into a BitMap of the program: the port's own pixels are in ownBits
	struct {
		Ptr pixels;
		PixMap pixMap;
		size_t length, rowBytes;
		Boolean ownsPixels, screenMapped, screenMappedByMmap;
	} ownBits;
	PixMapPtr ownPixMapPtr;  // the master pointer of ownBits.pixMap, for the Window Manager (_QDPortPixMap) while the port is redirected
	Boolean deviceBorrowed; // the device is a screen's or one that the caller gave (noNewDevice): the port does not own it
	CTabHandle ownedTable;  // the color table of an indexed world that the world made (a copy), freed with it, or NULL
	void *callerRecord;     // the GrafPort or CGrafPort record in the program's storage that stands for this port (QDCallerPorts.c), or NULL
	UInt32 textFlags;       // the port-local QD text rendering flags (QDSwapPortTextFlags)
	Boolean textFlagsOverride; // textFlags overrides the application flags after the first port-specific change
	Rect composeArea;       // a window port whose portBits is the screen: what QuickDraw drew since it was last composed into the screen's memory
	                        // (QDWindowPortsComposeOnScreen), in the port's coordinates; empty when nothing
};

// The bytes of a row of `width` pixels of `pixelSize` bits (1, 2, 4, 8, 16 or 32) as the ports of this framework pad them: a row
// that is already a multiple of 16 bytes still grows by 16.
static inline size_t QDPortRowBytes(size_t width, int pixelSize) {
	return ((width * (size_t) pixelSize + 7) / 8 + 16) & ~(size_t) 15;
}

// The bytes of a row of the display's memory, `width` pixels of `pixelSize` bits (1, 2, 4, 8, 16 or 32), as the screen device's pixel map
// describes it: rows of less than 8 bits a pixel are whole 16-bit words, the others are not padded. A window port that has the display's
// memory as its pixels has the same row size (Inside Macintosh: Imaging With QuickDraw, "The PixMap Record"), so that a program may use the
// row size of the main device for a window's pixels.
static inline size_t QDScreenRowBytes(size_t width, int pixelSize) {
	return pixelSize < 8 ? (width * (size_t) pixelSize + 15) / 16 * 2 : width * (size_t) (pixelSize / 8);
}

#define QD_HIDDEN __attribute__((visibility("hidden")))

// A port record that a program made in its own storage (OpenPort, OpenCPort: QDCallerPorts.c) stands for a port of this framework: the
// address the program holds resolves to that port, with what the program wrote into its record taken over. Any other pointer is itself.
QD_HIDDEN struct QDPort *QDPortResolve(const void *p);
// Takes over a row length that the program stored in the pixel map of an offscreen world
QD_HIDDEN void QDPortTakeRowBytes(struct QDPort *port);
#define PORT_FROM(p) QDPortResolve(p)

extern GrafPtr gCurrentPort;
extern QDErr gQDError;

QD_HIDDEN void QDPortInitState(struct QDPort *port);
QD_HIDDEN Boolean QDTextShouldAntialias(const struct QDPort *port);
// Forgets the address another layer gave the port (_QDPortSetProgramAddress)
QD_HIDDEN void QDCallerPortsForgetPort(struct QDPort *port);
// The record of a caller-storage port is brought up to date with the port (the port's state is the truth after a drawing call)
QD_HIDDEN void QDCallerPortsPublish(void);
// The address a program knows the port by: its own record when it made one with OpenPort or OpenCPort, else the port
QD_HIDDEN GrafPtr QDPortAddress(struct QDPort *port);
// The port whose GrafPort record (made by OpenPort) has its portBits at that address, or NULL
QD_HIDDEN struct QDPort *QDPortFromBitsInRecord(const void *bits);
// The window ports of a classic application are the main display\x27s memory (QDScreen.c)
QD_HIDDEN void QDPortUpdateScreenMapping(struct QDPort *port);
QD_HIDDEN void QDPortUnmapScreen(struct QDPort *port);
QD_HIDDEN void QDPortSyncBitMapView(struct QDPort *port);
QD_HIDDEN void QDPortRestoreOwnBits(struct QDPort *port);
QD_HIDDEN void QDPortFreePixels(struct QDPort *port);
// The pixel image of an offscreen graphics world: a block of the Memory Manager (QDPorts.c). QDPixelsDispose gives back pixels that
// either call or _RecordNewPtr made.
QD_HIDDEN Ptr QDWorldPixelsNew(size_t length);
QD_HIDDEN void QDPixelsDispose(Ptr pixels);
QDErr _QDNewSystemGWorld(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect);
QD_HIDDEN Ptr QDPortOriginPixels(const struct QDPort *port);
QD_HIDDEN size_t QDPortOriginSkip(const struct QDPort *port);
QD_HIDDEN void QDPortDisposeState(struct QDPort *port);
QD_HIDDEN struct QDPort *QDPortFromPixMap(const void *bits);
QD_HIDDEN struct QDPort *QDPortFromPixMapHandle(PixMapHandle pm);
QD_HIDDEN void _QDPortAdoptPixMap(struct QDPort *p, PixMapHandle pm);
// Whether both ends of the n bytes at p can be read, without faulting where they cannot
QD_HIDDEN Boolean _QDReadable(const void *p, size_t n);
// The base address a program put in a pixel map: with 24-bit addresses it may carry flag bytes in its high byte (classic environment)
QD_HIDDEN Ptr _QDStripBaseAddress(Ptr base);
// Whether p points into pixels that a port owns or shows the screen through
QD_HIDDEN Boolean _QDIsPortPixels(const void *p);
// For the classic environment, exported on purpose like the other _QD calls (not an Apple API): the bits of an address that
// count, and whether an address is in the program's own memory
void _QDSetClassicAddressMask(uint32_t mask, Boolean (*programOwns)(const void *));
// Sets the pixel at x, y of the port (local coordinates of its pixel map) to the nearest color the map has, if the pixel is inside
// the port's visible region and clip. For the drawing that has no Quartz context to go through (the maps of fewer than 16 bits).
QD_HIDDEN void QDPortPlot(struct QDPort *p, int x, int y, RGBColor c);
// QDPortPlot for a whole rectangle, or for the pixels of it that a mask covers by half or more.
QD_HIDDEN void QDPortPlotArea(struct QDPort *p, int left, int top, int width, int height, const uint8_t *mask, int pixelStride,
		int rowStride, RGBColor c);
// The color of a pixel value of a port with a color table, and the pixel value of the table's entry that is nearest to a color
// (the one QDPortPlot stores); QDBridge.c uses them to give a Quartz context to an indexed window port.
QD_HIDDEN Boolean QDPortIndexedColor(const struct QDPort *p, unsigned index, RGBColor *c);
QD_HIDDEN unsigned QDPortNearestIndex(const struct QDPort *p, RGBColor c);
// Inverts the color of the pixel at x, y of the port, if the visible region and clip let it (the xor transfer of bitmap text).
QD_HIDDEN void QDPortInvert(struct QDPort *p, int x, int y);
// Bitmap fonts of the Font Manager, the 'FONT' and 'NFNT' resources of the resource chain (QDBitmapFont.c). Open finds the font of a
// family, size (0: 12) and style and locks it; Close restores the handle's state. A glyph's strike bits are read with GlyphBit.
struct QDBitmapFont {
	Handle handle;
	SInt8 state;
	unsigned short fontType;
	short firstChar, lastChar, widMax, kernMax, fRectHeight, ascent, descent, leading, rowWords;
	const uint8_t *strike, *locTable, *owTable;
	Style synth;     // the styles that QuickDraw makes from the strike, which the font has no resource for
	short extra;     // how much wider those styles make each character
};
struct QDBitmapGlyph {
	int advance;     // the width the pen moves by
	int offset;      // the distance of the image from the origin (offset plus kernMax)
	int strikeLeft;  // the bit of the strike where the image starts
	int width;       // the width of the image in pixels (0: none)
	int strikeWidth; // the width of the image in the strike, before the style is made
};
QD_HIDDEN Boolean QDBitmapFontOpen(short family, short size, Style face, struct QDBitmapFont *f);
QD_HIDDEN void QDBitmapFontClose(struct QDBitmapFont *f);
QD_HIDDEN void QDBitmapFontGlyph(const struct QDBitmapFont *f, unsigned char c, struct QDBitmapGlyph *g);
QD_HIDDEN Boolean QDBitmapGlyphBit(const struct QDBitmapFont *f, const struct QDBitmapGlyph *g, int column, int row);
// The rows a character can cover, relative to the base line: from *top up to but not including *bottom
QD_HIDDEN void QDBitmapFontRows(const struct QDBitmapFont *f, int *top, int *bottom);
QD_HIDDEN short QDBitmapFontWidth(const struct QDBitmapFont *f, const unsigned char *text, short count);
// Whether the port is a color port (CGrafPort): a GrafPort made by OpenPort or NewWindow is not.
QD_HIDDEN Boolean QDPortIsColor(const struct QDPort *port);
// Whether SetOutlinePreferred is on and the family has an outline font, which is then used instead of a bitmap font (QDFonts.c)
QD_HIDDEN Boolean QDOutlineChosenFor(short familyID);
// Forgets the table of font families, so that it is built again (QDFonts.c)
QD_HIDDEN void QDFontFamiliesFlush(void);
// Picture recording (QDRecord.inc): OpenCPicture / ClosePicture. These are internal to the framework, not exported.
// The port record's fgColor (offset 80) and bkColor (84) after the foreground (fore) or background color of the port was set
QD_HIDDEN void QDPortUpdateColorIndex(struct QDPort *p, Boolean fore);
// Around drawing with the port's foreground and background colors: in an indexed color port they are the pixel values the
// record holds (fgColor, bkColor), which a program may have set there itself
QD_HIDDEN void QDPortColorsBegin(struct QDPort *p);
QD_HIDDEN void QDPortColorsEnd(void);
// The current port's foreground (fore) or background color is the palette entry that has the index of the device to itself
QD_HIDDEN void QDPortUsePaletteIndex(Boolean fore, short entry);
enum { kQDColorTablePalette = 0x4000 };	// ctFlags: the value fields of the table are palette entries
// Whether the port has a palette, its own or the application's default one
QD_HIDDEN Boolean QDPortHasPalette(GrafPtr port);
QD_HIDDEN Boolean QDPaletteLinkedEntry(GrafPtr port, unsigned entry, RGBColor *color, short *index);
QD_HIDDEN void QDRecordColor(struct QDPort *p, Boolean fore, const RGBColor *c);
QD_HIDDEN void QDRecordRect(struct QDPort *p, unsigned op, const Rect *r, const QDPattern *pat);
QD_HIDDEN void QDRecordLine(struct QDPort *p, Point from, Point to);
QD_HIDDEN void QDRecordCopyBits(struct QDPort *s, struct QDPort *d, const Rect *src, const Rect *dst, short mode);
QD_HIDDEN void QDRecordPenPat(struct QDPort *p, const QDPattern *pat);
QD_HIDDEN void QDRecordShape(struct QDPort *p, int kind, int verb, const Rect *r, short a, short b, const QDPattern *pat);
QD_HIDDEN void QDRecordComment(struct QDPort *p, short kind, short size, const void *data);
QD_HIDDEN void QDRegionSetRows(RgnHandle rgn, int top, int rows, const int (*runs)[4]);
// PtInRgn for a row at once: clears each mask[i] (0 or 1) whose point x0 + i, y is outside rgn; false when none is left
QD_HIDDEN Boolean QDRegionMaskRow(RgnHandle rgn, int y, int x0, int n, uint8_t *mask);
QD_HIDDEN Handle QDRecordOpen(const Rect *srcRect, Fixed hRes, Fixed vRes, short version);
QD_HIDDEN void QDRecordClose(void);
// What Picture Utilities (QDPictInfo.c) gather while a picture is played (QDPictures.c)
struct QDPictStats;
enum { kQDPictLine, kQDPictRect, kQDPictRRect, kQDPictOval, kQDPictArc, kQDPictBitMap, kQDPictPixMap };
QD_HIDDEN void QDPictStatsColor(struct QDPictStats *s, RGBColor c);
QD_HIDDEN void QDPictStatsShape(struct QDPictStats *s, int kind);
QD_HIDDEN void QDPictStatsDepth(struct QDPictStats *s, short depth);
QD_HIDDEN void QDPictStatsComment(struct QDPictStats *s, short kind);
QD_HIDDEN void QDPictStatsText(struct QDPictStats *s, short font, Style face, short size);
QD_HIDDEN void QDPictStatsFontName(struct QDPictStats *s, short font, const unsigned char *name);
QD_HIDDEN void QDPictStatsHeader(struct QDPictStats *s, Fixed hRes, Fixed vRes, const Rect *source);
// Plays the picture into a scratch world, telling s what it holds; returns pictureDataErr for one that cannot be played
QD_HIDDEN QDErr QDPictPlayForStats(PicHandle pic, struct QDPictStats *s);
QD_HIDDEN QDPixPatHandle QDPixPatNew(void);
QD_HIDDEN QDPixPatHandle QDPixPatClone(QDPixPatHandle pp);
QD_HIDDEN void QDPixPatDispose(QDPixPatHandle pp);
QD_HIDDEN void QDPixPatRelease(QDPixPatHandle *slot, Boolean *owned);
QD_HIDDEN int QDPixPatColor(QDPixPatHandle pp, GrafPtr port, int x, int y, RGBColor *color, short *index, Boolean *bit);
QD_HIDDEN Boolean QDPortIsLive(const struct QDPort *port);
QD_HIDDEN struct QDPort *QDPortCurrent(void);
QD_HIDDEN void QDPortSetClip(struct QDPort *port, RgnHandle rgn);
QD_HIDDEN void QDPortResetVisible(struct QDPort *port);
// Defining a region by drawing (QDRgnDef.c): the drawing calls hand what they draw to these while a region is open.
QD_HIDDEN void QDRgnDefDispose(struct QDPort *port);
QD_HIDDEN void QDDeviceDispose(struct QDPort *port);
// Whether pm is the pixel map of a device of this system (their base addresses are addresses, whatever their version)
QD_HIDDEN Boolean QDDeviceOwnsPixMap(PixMapHandle pm);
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
// Animated: held by the Palette Manager for an animated palette entry, apart from the program's own ReserveEntry.
enum { kQDEntryProtected = 1, kQDEntryReserved = 2, kQDEntryAnimated = 4 };
// Marks or unmarks an entry of a device's table as animated; true when that changed something.
QD_HIDDEN Boolean _QDDeviceHoldAnimatedEntry(GDHandle gd, long index, Boolean hold);
// The marks of the entries of the main screen's color table, or NULL for any other table. Color QuickDraw draws with no
// reserved or animated entry of that table.
QD_HIDDEN const unsigned char *_QDMainTableMarks(CTabHandle table);
// whether the entry of the device's color table carries the mark (ProtectEntry, ReserveEntry)
QD_HIDDEN Boolean _QDDeviceEntryMarked(GDHandle gd, long index, unsigned char mark);
// Whether the BitMap is the one of the main screen when the screen has more than one bit a pixel (qd.screenBits): it has the base
// address and the row size of the main device's pixel map. Then *screen is that pixel map with the bounds of the BitMap (QDDevices.c).
QD_HIDDEN Boolean _QDScreenPixMapOfBitMap(const BitMap *bits, PixMap *screen);
// Window ports (QDDrawing.c): the ports that are shown on the screen, converted to another pixel format and flushed.
QD_HIDDEN Boolean QDPortConvert(struct QDPort *port, const PixMap *format);
QD_HIDDEN void QDWindowPortsConvert(const PixMap *format);
QD_HIDDEN void QDWindowPortsFlush(void);
// The pixel value of black or white in a map of 1, 2, 4 or 8 bits with this color table (QDDevices.c)
QD_HIDDEN unsigned QDTableInkValue(CTabHandle table, short depth, Boolean black);
QD_HIDDEN uint64_t QDNow(void);
// A color table was changed or disposed of: the colors that were matched to it are matched again (QDColor.c)
QD_HIDDEN void QDColorTablesChanged(void);
QD_HIDDEN unsigned QDColorTablesGeneration(void);
// The last entry instead of the position of an entry when both are black (QDColor.c, QUIRK)
QD_HIDDEN long QDPreferLastBlack(CTabHandle table, long position);
QD_HIDDEN CTabHandle QDCopyColorTable(CTabHandle source);
// The system's standard color table of a depth or of the grays, never an application's 'clut' resource (QDColor.c)
QD_HIDDEN CTabHandle QDStandardColorTable(short ctID);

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
Boolean _QDIsClassicEnvironment(void);
void QDPortTakeScreenWrites(struct QDPort *p, const Rect *local);
// Whether a window port's portBits is the screen's memory (_QDSetPortBitsAreScreen) with windows of the window system, whose pixels the
// window ports keep in buffers of their own (QDPorts.c)
QD_HIDDEN Boolean QDPortBitsAreScreenMemory(void);
// The screen's memory in the coordinates of a window port, for a transfer into a part of the port that other windows cover (see QDPorts.c)
QD_HIDDEN Boolean QDPortCoveredScreenPixMap(struct QDPort *p, const Rect *local, PixMap *screen);
// Whether the window ports are the screen's memory (_QDSetWindowPortsOnScreen) with windows of the window system, whose pixels the window
// ports keep in buffers of their own, so that what QuickDraw draws in them is composed into that memory (QDPorts.c)
QD_HIDDEN Boolean QDWindowPortsAreScreenMemory(void);
// Around a drawing call of QuickDraw (QDPorts.c): what it drew in the window ports that are the screen's memory is composed into that
// memory when the outermost one ends, for a program whose calls its launcher does not compose after each one
QD_HIDDEN void QDScreenDrawingBegin(void);
QD_HIDDEN void QDScreenDrawingEnd(void);
// SetPortBits on the current port; false when that is not a GrafPort the program opened (QDCallerPorts.c)
QD_HIDDEN Boolean QDCallerPortSetBits(const BitMap *bm);
Boolean _QDWindowPortsComposeOnScreen(void);
// What the windows show changed (one was moved, shown, hidden, put in front or behind, or closed): the screen's memory is composed again
// from all of them (QDDrawing.c; the Window Manager calls it)
void _QDWindowPortsShownChanged(void);
OSStatus QDBeginCGContextIn(CGrafPtr inPort, CGContextRef *outContext, const Rect *area);
QD_HIDDEN OSStatus QDSelectCursor(CGSCursorRef cursor, CGImageRef image, Point hotSpot);
QD_HIDDEN CGImageRef QDCreateCursorImage(const Cursor *cursor);
QD_HIDDEN RGBColor QDReadPixMapColor(const PixMap *pixMap, unsigned x, unsigned y);
QD_HIDDEN void QDWritePixMapColor(PixMap *pixMap, unsigned x, unsigned y, RGBColor color);
QD_HIDDEN Boolean QDColorMatchingActive(void);
QD_HIDDEN RGBColor QDMatchRGBColor(RGBColor color);
QD_HIDDEN void QDMatchPictureComment(short kind, unsigned size, const void *bytes);

QD_HIDDEN OSStatus QDUnionRegionForPort(RgnHandle first, RgnHandle second, RgnHandle result);

// For QuickDraw drawing into a port while a context of QDBeginCGContext() is open on it (before and after)
void QDSynchronizeCGContexts(CGrafPtr port);
void QDWindowPortsTakeScreenWrites(const char *screen, const char *before, size_t screenRowBytes, size_t depth, int left, int top, int right, int bottom);
void SetCPixel(short h, short v, const RGBColor *c);
void CopyBits(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect,
		short mode, RgnHandle maskRgn);

#endif
// NewGWorld with the bounds rectangle kept as given at depth 0 too, which is how UpdateGWorld makes the replacement of a world.
__attribute__((visibility("hidden")))
QDErr QDNewWorldAt(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect, CTabHandle cTable, GDHandle aGDevice,
		GWorldFlags flags);

#endif
