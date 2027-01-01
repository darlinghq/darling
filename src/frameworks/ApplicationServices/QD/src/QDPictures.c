/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Playback of version 1 and version 2 pictures ('PICT' resources) into the current port (32-bit only).
//
// Supported opcodes: the header and no-op records, comments (given to the comment procedure of the port), clip, colors, pen and
// pattern state, rectangle, oval, round rectangle, arc and line drawing, and the pixel opcodes PackBitsRect, PackBitsRgn,
// the four text-drawing opcodes LongText, DHText, DVText and DHDVText,
// DirectBitsRect and DirectBitsRgn (1-8 bit indexed with a color table, 16 and 32 bit direct;
// the region of the *Rgn forms is skipped), the unpacked BitsRect and BitsRgn, and the QuickTime opcodes CompressedQuickTime and
// UncompressedQuickTime for images that QuickTime's Image Compression Manager decompresses (the matrix
// is taken as the identity, the matte and the mask are skipped). Any other opcode stops the playback with QDError set to
// pictureDataErr; what was drawn before it stays drawn. A version 1 picture has the same opcodes and operands, but its opcodes
// are single bytes and nothing pads its operands to even offsets.
// Reference: Imaging With QuickDraw, Appendix A; Inside Macintosh volume I, QuickDraw, "Pictures" (the version 1 format).
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/Resources.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// The unused byte of a 32-bit pixel (the high byte, which no color component uses) of the images that picture drawing creates. Inside
// Macintosh Volume VI (17-5), as Apple's technical Q&A on QuickDraw and alpha channels quotes it: "8 bits in the pixel are not part
// of any component. These bits are unused: Color QuickDraw sets them to 0 in any image it creates. If presented with a 32-bit image,
// for example in the CopyBits procedure, it passes whatever bits are there." A classic program is written for that QuickDraw, and a
// program that makes a texture of such an image takes the byte for the alpha value (an additive glow is an image whose bytes are 0),
// so the launcher of classic programs asks for 0 (_QDSetUnusedPixelByteZero). A Mac OS X program gets 0xFF, as observed on macOS
// 10.14.4 (see the QUIRK in pixels() below). Test: tests/src/qd_classic_pixel_byte.c
static Boolean gUnusedByteZero;

void _QDSetUnusedPixelByteZero(Boolean on) {
	gUnusedByteZero = on;
}

static uint8_t imageUnusedByte(void) {
	return gUnusedByteZero ? 0x00 : 0xFF;
}

enum { kQDPictUnsupportedOpcode = -11005 /* pictureDataErr */ };

typedef PicHandle QDPicHandle;

void PenSize(short, short);
void PenMode(short);
void PenPat(const QDPattern *);
void RGBForeColor(const RGBColor *);
void RGBBackColor(const RGBColor *);
void MoveTo(short, short);
void LineTo(short, short);
void DrawText(const void *, short, short);
void FrameRect(const Rect *);
void PaintRect(const Rect *);
void EraseRect(const Rect *);
void InvertRect(const Rect *);
void FillRect(const Rect *, const QDPattern *);
void TextFont(short);
void TextSize(short);
void TextMode(short);
void TextFace(StyleParameter);

// The picture that DrawPicture plays, for StdGetPic (the standard procedure of the picture input) to read from.
static __thread struct { const uint8_t *data; size_t size, pos; } gPicInput;

// Reads the next bytes of the picture that is being drawn; what lies past its end reads as zeros.
void StdGetPic(void *dataPtr, short byteCount)
{
	if (!dataPtr || byteCount <= 0) return;
	size_t want = (size_t) byteCount, have = gPicInput.pos < gPicInput.size ? gPicInput.size - gPicInput.pos : 0;
	size_t n = want < have ? want : have;
	if (n) memcpy(dataPtr, gPicInput.data + gPicInput.pos, n);
	if (n < want) memset((uint8_t *) dataPtr + n, 0, want - n);
	gPicInput.pos += want;
}

// The opcode procedure sees the header opcode of the picture; the standard one has nothing to do.
void StdOpcode(const Rect *fromRect, const Rect *toRect, UInt16 opcode, SInt16 version)
{
	(void) fromRect; (void) toRect; (void) opcode; (void) version;
}

// The comment goes to the comment procedure of the port; the standard one records it into the picture that is being defined
// (playing a comment has no effect of its own).
void StdComment(short kind, short dataSize, Handle dataHandle)
{
	QDRecordComment(PORT_FROM(gCurrentPort), kind, dataSize, dataHandle && *dataHandle ? *dataHandle : NULL);
}

void PicComment(short kind, short dataSize, Handle dataHandle)
{
	struct QDPort *p = PORT_FROM(gCurrentPort);
	if (!p || !QDPortIsLive(p)) return;
	CQDProcsPtr procs = p->grafProcs;
	if (procs && procs->commentProc) procs->commentProc(kind, dataSize, dataHandle);
	else StdComment(kind, dataSize, dataHandle);
}

// While a picture is measured (_QDPictureGetPixelDepth) the deepest pixel map that it holds is noted
static __thread short gMeasuredDepth;

// While Picture Utilities examine a picture, what is played is told to this
static __thread struct QDPictStats *gStats;

// The colors that a drawing with a pattern puts down: the foreground where the pattern has a bit, the background where not
static void note_pattern(const struct QDPort *port, const QDPattern *pat)
{
	if (!gStats) return;
	unsigned any = 0, all = 0xFF;
	for (int i = 0; i < 8; i++) { any |= pat->pat[i]; all &= pat->pat[i]; }
	if (any) QDPictStatsColor(gStats, port->fgColor);
	if (all != 0xFF) QDPictStatsColor(gStats, port->bkColor);
}

// The shape opcodes are frame, paint, erase, invert and fill (the low nibble)
static void note_shape(const struct QDPort *port, int kind, unsigned op, const QDPattern *fill)
{
	if (!gStats) return;
	QDPictStatsShape(gStats, kind);
	switch (op & 0xF) {
		case 0: case 1: note_pattern(port, &port->penPat); break;
		case 2: note_pattern(port, &port->bkPat); break;
		case 4: note_pattern(port, fill); break;
	}
}

static void note_text(const struct QDPort *port)
{
	if (!gStats) return;
	QDPictStatsText(gStats, port->txFont, port->txFace, port->txSize);
	QDPictStatsColor(gStats, port->fgColor);
}

struct reader { const uint8_t *p, *end; Boolean bad; };

static unsigned u8(struct reader *r) { if (r->p + 1 > r->end) { r->bad = true; return 0; } return *r->p++; }
static unsigned u16(struct reader *r) { unsigned a = u8(r); return a << 8 | u8(r); }
static uint32_t u32(struct reader *r) { uint32_t a = u16(r); return a << 16 | u16(r); }
static void skip(struct reader *r, size_t n) { if ((size_t) (r->end - r->p) < n) { r->bad = true; r->p = r->end; } else r->p += n; }
static Rect rect(struct reader *r) { Rect x; x.top = (short) u16(r); x.left = (short) u16(r); x.bottom = (short) u16(r); x.right = (short) u16(r); return x; }
static Point point(struct reader *r) { Point x; x.v = (short) u16(r); x.h = (short) u16(r); return x; }

struct mapping { Rect frame, dst; };

static short mx(const struct mapping *m, int h)
{
	int fw = m->frame.right - m->frame.left, dw = m->dst.right - m->dst.left;
	return (short) (m->dst.left + (fw ? (int64_t) (h - m->frame.left) * dw / fw : 0));
}

static short my(const struct mapping *m, int v)
{
	int fh = m->frame.bottom - m->frame.top, dh = m->dst.bottom - m->dst.top;
	return (short) (m->dst.top + (fh ? (int64_t) (v - m->frame.top) * dh / fh : 0));
}

// An oval size (the diameters of the corners of a round rectangle) in the destination.
static short scaled_size(const struct mapping *m, short size, Boolean horizontal)
{
	int from = horizontal ? m->frame.right - m->frame.left : m->frame.bottom - m->frame.top;
	int to = horizontal ? m->dst.right - m->dst.left : m->dst.bottom - m->dst.top;
	return (short) (from ? (int64_t) size * to / from : size);
}

static Rect map_rect(const struct mapping *m, Rect r)
{
	Rect o;
	SetRect(&o, mx(m, r.left), my(m, r.top), mx(m, r.right), my(m, r.bottom));
	return o;
}

// Unpacks one PackBits row of `want` bytes (`unit` 1: bytes, 2: 16-bit words).
// QUIRK: a row need not unpack to exactly the bytes it has. A repeat that goes past the end of the row is cut there, and a row
// whose data ends before the row is full is no error: its other bytes stay as the row before left them. A literal run that goes
// past the end is still refused. Not in Inside Macintosh. Evidence: black-box observation on Mac OS X 10.14.4 (i386, tier 2):
// pictures with such repeats and short rows draw and leave QDError() at noErr. What the rest of a short row gets there follows
// no rule we know: keeping the row before is a GUESS. Test: tests/src/qd_picture_row_length.c
static Boolean unpack_row(struct reader *r, size_t rowBytes, uint8_t *out, size_t want, int unit)
{
	size_t count = rowBytes > 250 ? u16(r) : u8(r);
	const uint8_t *end = r->p + count;
	if (end > r->end) { r->bad = true; return false; }
	size_t n = 0;
	while (r->p < end && n < want) {
		int8_t flag = (int8_t) *r->p++;
		if (flag >= 0) {
			size_t len = ((size_t) flag + 1) * unit;
			if (r->p + len > end || n + len > want) return false;
			memcpy(out + n, r->p, len);
			r->p += len;
			n += len;
		} else if (flag != -128) {
			size_t len = (size_t) (1 - flag);
			if (r->p + unit > end) return false;
			for (size_t i = 0; i < len && n + unit <= want; i++, n += unit)
				memcpy(out + n, r->p, unit);
			r->p += unit;
		}
	}
	r->p = end;
	return true;
}

static Boolean pixels(struct reader *r, unsigned op, struct QDPort *port, const struct mapping *m)
{
	Boolean direct = op == 0x9A || op == 0x9B;
	Boolean unpacked = op == 0x90 || op == 0x91;   // BitsRect, BitsRgn: the rows as they are
	if (direct) skip(r, 4); // baseAddr
	unsigned rowBytesField = u16(r);
	Boolean isPixMap = direct || (rowBytesField & 0x8000);
	size_t rowBytes = rowBytesField & 0x3FFF;
	Rect bounds = rect(r);
	unsigned packType = 0, pixelSize = 1, cmpCount = 1;
	RGBColor *ctab = NULL;
	unsigned ctabSize = 0;
	if (isPixMap) {
		u16(r); packType = u16(r); u32(r); u32(r); u32(r); u16(r);
		pixelSize = u16(r); cmpCount = u16(r); u16(r); skip(r, 12);
		if (!direct) {
			u32(r);
			unsigned flags = u16(r);
			ctabSize = u16(r) + 1;
			ctab = calloc(ctabSize < 256 ? 256 : ctabSize, sizeof(RGBColor));
			if (!ctab) return false;
			for (unsigned i = 0; i < ctabSize; i++) {
				unsigned value = u16(r);
				RGBColor c; c.red = u16(r); c.green = u16(r); c.blue = u16(r);
				unsigned index = (flags & 0x8000) ? i : value;
				if (index < 256) ctab[index] = c;
			}
		}
	}
	if (pixelSize > gMeasuredDepth)
		gMeasuredDepth = (short) pixelSize;
	if (gStats) {
		QDPictStatsShape(gStats, isPixMap ? kQDPictPixMap : kQDPictBitMap);
		QDPictStatsDepth(gStats, (short) pixelSize);
	}
	Rect src = rect(r), dst = rect(r);
	u16(r); // transfer mode: the picture is copied
	if (op == 0x91 || op == 0x99 || op == 0x9B) skip(r, u16(r) - 2); // mask region
	int width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
	if (r->bad || width <= 0 || height <= 0 || rowBytes == 0) { free(ctab); return false; }

	// The image is decoded into memory of its own rather than a world of NewGWorld, whose pixels come from the
	// application's heap when one is installed (MacRecordHeap): a picture plays in a full heap too.
	size_t tmpRowBytes = (size_t) width * 4;
	void *tmpPixels = malloc(tmpRowBytes * (size_t) height);
	GWorldPtr tmp = NULL;
	if (!tmpPixels || NewGWorldFromPtr(&tmp, k32ARGBPixelFormat, &bounds, NULL, NULL, 0, (Ptr) tmpPixels,
			(SInt32) tmpRowBytes) != noErr) {
		free(tmpPixels);
		free(ctab);
		return false;
	}
	struct QDPort *t = PORT_FROM(tmp);
	uint8_t *row = calloc(1, rowBytes * 4 + 8);
	Boolean ok = row != NULL;
	for (int y = 0; ok && y < height; y++) {
		size_t want = rowBytes;
		if (direct && packType == 2) want = (size_t) width * 3;
		if (unpacked || rowBytes < 8 || packType == 1 || (direct && packType == 2)) {
			if ((size_t) (r->end - r->p) < want) { ok = false; break; }
			memcpy(row, r->p, want);
			r->p += want;
		} else if (pixelSize == 16) {
			ok = unpack_row(r, rowBytes, row, rowBytes, 2);
		} else if (pixelSize == 32) {
			want = (size_t) width * cmpCount;
			ok = unpack_row(r, rowBytes, row, want, 1);
		} else {
			ok = unpack_row(r, rowBytes, row, rowBytes, 1);
		}
		if (!ok) break;
		uint8_t *out = (uint8_t *) t->pixels + (size_t) y * t->rowBytes;
		for (int x = 0; x < width; x++) {
			RGBColor c;
			uint8_t alpha = imageUnusedByte();
			if (!isPixMap) {
				Boolean bit = (row[x >> 3] >> (7 - (x & 7))) & 1;
				c = bit ? port->fgColor : port->bkColor;
			} else if (pixelSize <= 8) {
				unsigned per = 8 / pixelSize, shift = (per - 1 - x % per) * pixelSize;
				unsigned index = (row[x / per] >> shift) & ((1u << pixelSize) - 1);
				c = ctab[index];
			} else if (pixelSize == 16) {
				unsigned v = (unsigned) row[2 * x] << 8 | row[2 * x + 1];
				c.red = (UInt16) (((v >> 10) & 31) * 0x0842); c.green = (UInt16) (((v >> 5) & 31) * 0x0842); c.blue = (UInt16) ((v & 31) * 0x0842);
			} else if (packType == 2 || (direct && packType == 1 && rowBytes < (size_t) width * 4)) {
				c.red = row[3 * x] * 0x101; c.green = row[3 * x + 1] * 0x101; c.blue = row[3 * x + 2] * 0x101;
			} else if (unpacked || rowBytes < 8 || packType == 1) {
				c.red = row[4 * x + 1] * 0x101; c.green = row[4 * x + 2] * 0x101; c.blue = row[4 * x + 3] * 0x101;
			} else { // component planes, alpha first when there are four
				unsigned base = cmpCount == 4 ? (unsigned) width : 0;
				// QUIRK: the fourth component of packed 32-bit pixels is kept as the high byte of the pixel (it is not
				// opaque by default as the 3 component ones are); the drawing into a 32-bit pixel map keeps it
				// (see copy_core). Observed on macOS 10.14.4 (i386, tier 2): a picture whose DirectBitsRect has cmpCount 4
				// leaves its alpha plane in the high byte of the 32-bit world it is drawn in, cmpCount 3 leaves 0xFF.
				// Test: tests/src/qd_alpha_byte.c
				if (cmpCount == 4) alpha = row[x];
				c.red = row[base + x] * 0x101; c.green = row[base + width + x] * 0x101; c.blue = row[base + 2 * width + x] * 0x101;
			}
			if (gStats) QDPictStatsColor(gStats, c);
			out[0] = alpha; out[1] = c.red >> 8; out[2] = c.green >> 8; out[3] = c.blue >> 8;
			out += 4;
		}
	}
	free(row);
	free(ctab);
	if (ok) {
		Rect target = map_rect(m, dst);
		CopyBits((const BitMap *) &t->pixMap, (const BitMap *) &port->pixMap, &src, &target, 0, NULL);
	}
	DisposeGWorld(tmp);
	free(tmpPixels);
	return ok;
}


// The Image Compression Manager of QuickTime decompresses the images of pictures: when QuickTime is installed, DrawPicture
// hands the compressed image of a picture to it (Inside Macintosh: QuickTime, "Image Compression Manager", DecompressImage).
// QuickDraw sits below QuickTime and is not linked with it (neither is the QD framework of Mac OS X 10.14, by its load
// commands), so the two calls are looked up in QuickTime when the first such image is drawn. Without QuickTime the image
// cannot be drawn.
typedef OSErr (*DecompressImageProc)(Ptr data, Handle desc, PixMapHandle dst, const Rect *srcRect, const Rect *dstRect,
	short mode, RgnHandle mask);
typedef OSErr (*DescriptionToNativeProc)(Handle desc);
static DecompressImageProc gDecompressImage;
static DescriptionToNativeProc gDescriptionToNative;
static pthread_once_t gICMOnce = PTHREAD_ONCE_INIT;

static void findICM(void)
{
	void *quicktime = dlopen("/System/Library/Frameworks/QuickTime.framework/Versions/A/QuickTime", RTLD_LAZY | RTLD_LOCAL);
	if (quicktime == NULL) return;
	DecompressImageProc decompress = (DecompressImageProc) dlsym(quicktime, "DecompressImage");
	DescriptionToNativeProc toNative = (DescriptionToNativeProc) dlsym(quicktime, "EndianImageDescription_BtoN");
	if (decompress != NULL && toNative != NULL) {
		gDecompressImage = decompress;
		gDescriptionToNative = toNative;
	}
}

// The QuickTime picture opcodes 0x8200 (CompressedQuickTime) and 0x8201 (UncompressedQuickTime): a record with the
// transformation matrix, an optional matte, the transfer mode, the source rectangle, the accuracy, a mask region and
// then an image description followed by the image data. The image description (big-endian in the picture) is put into a
// handle in native byte order, and DecompressImage draws the image into a 32-bit world of the size of the source rectangle,
// which is then drawn at the source rectangle; an image the Image Compression Manager cannot decompress (or damage) makes
// the picture unsupported.
static Boolean quicktime_image(struct reader *r, struct QDPort *port, const struct mapping *m)
{
	uint32_t size = u32(r);
	if (r->bad || (size_t) (r->end - r->p) < size) return false;
	struct reader b = {r->p, r->p + size, false};
	skip(r, size);
	u16(&b);                    // version
	skip(&b, 36);               // matrix
	uint32_t matteSize = u32(&b);
	skip(&b, 8);                // matte rectangle
	u16(&b);                    // transfer mode
	Rect src = rect(&b);
	u32(&b);                    // accuracy
	uint32_t maskSize = u32(&b);
	skip(&b, matteSize);
	skip(&b, maskSize);
	uint32_t descriptionSize = u32(&b);
	if (b.bad || descriptionSize < 86 || (size_t) (b.end - b.p) < descriptionSize - 4) return false;
	const uint8_t *description = b.p - 4;
	b.p = description + 44;
	uint32_t dataSize = u32(&b);
	b.p = description + descriptionSize;
	size_t available = (size_t) (b.end - b.p);
	if (dataSize == 0 || dataSize > available) dataSize = (uint32_t) available;

	int width = src.right - src.left, height = src.bottom - src.top;
	if (width <= 0 || height <= 0 || dataSize == 0) return false;

	pthread_once(&gICMOnce, findICM);
	if (gDecompressImage == NULL) return false;

	// the description with the data size that was found, in native byte order
	Handle desc = NewHandle((Size) descriptionSize);
	if (desc == NULL) return false;
	memcpy(*desc, description, descriptionSize);
	uint8_t *sizeField = (uint8_t *) *desc + 44;
	sizeField[0] = dataSize >> 24; sizeField[1] = dataSize >> 16; sizeField[2] = dataSize >> 8; sizeField[3] = dataSize;
	if (gDescriptionToNative(desc) != noErr) { DisposeHandle(desc); return false; }

	GWorldPtr tmp = NULL;
	Rect bounds;
	SetRect(&bounds, 0, 0, width, height);
	if (_QDNewSystemGWorld(&tmp, 32, &bounds) != noErr) { DisposeHandle(desc); return false; }
	struct QDPort *t = PORT_FROM(tmp);
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(tmp, NULL);
	Boolean ok = gDecompressImage((Ptr) b.p, desc, GetGWorldPixMap(tmp), NULL, &bounds, srcCopy, NULL) == noErr;
	SetGWorld(savedPort, savedDevice);
	DisposeHandle(desc);
	if (ok) {
		if (gStats) {
			QDPictStatsShape(gStats, kQDPictPixMap);
			QDPictStatsDepth(gStats, 32);
			for (int y = 0; y < height; y++) {
				const uint8_t *p = (const uint8_t *) t->pixels + (size_t) y * t->rowBytes;
				for (int x = 0; x < width; x++, p += 4) {
					RGBColor c = { (unsigned short) (p[1] * 0x101), (unsigned short) (p[2] * 0x101), (unsigned short) (p[3] * 0x101) };
					QDPictStatsColor(gStats, c);
				}
			}
		}
		// the unused byte of the pixels (see gUnusedByteZero)
		const uint8_t unused = imageUnusedByte();
		for (int y = 0; y < height; y++) {
			uint8_t *p = (uint8_t *) t->pixels + (size_t) y * t->rowBytes;
			for (int x = 0; x < width; x++)
				p[4 * x] = unused;
		}
		Rect target = map_rect(m, src), from = bounds;
		CopyBits((const BitMap *) &t->pixMap, (const BitMap *) &port->pixMap, &from, &target, 0, NULL);
	}
	DisposeGWorld(tmp);
	return ok;
}

/* Passes over an operation that draws nothing here, by the data size that the table of picture opcodes gives it (Imaging With
   QuickDraw, appendix A, "Picture Opcodes"): the reserved opcodes, which a later system or another program may have written, and
   the state of text and highlighting that is not implemented (PnLocHFrac, ChExtra, HiliteMode, HiliteColor, lineJustify,
   glyphState). Opcodes $0017 to $0019 have no size in the table. False for an opcode that this does not know how to pass over. */
static bool pass_over(struct reader *r, unsigned op)
{
	uint32_t n;

	if (op == 0x001C || (op >= 0x003D && op <= 0x003F) || (op >= 0x004D && op <= 0x004F) || (op >= 0x005D && op <= 0x005F)
		|| (op >= 0x007D && op <= 0x007F) || (op >= 0x008D && op <= 0x008F) || (op >= 0x00B0 && op <= 0x00CF)
		|| (op >= 0x8000 && op <= 0x80FF))
		n = 0;
	else if (op == 0x0015 || op == 0x0016)
		n = 2;
	else if (op >= 0x006D && op <= 0x006F)
		n = 4;
	else if (op == 0x001D)
		n = 6;
	else if ((op >= 0x0035 && op <= 0x0037) || (op >= 0x0045 && op <= 0x0047) || (op >= 0x0055 && op <= 0x0057))
		n = 8;
	else if (op >= 0x0065 && op <= 0x0067)
		n = 12;
	else if ((op >= 0x0024 && op <= 0x0027) || (op >= 0x002D && op <= 0x002F) || (op >= 0x0092 && op <= 0x0097)
		|| (op >= 0x009C && op <= 0x009F) || (op >= 0x00A2 && op <= 0x00AF))
		n = u16(r);
	else if ((op >= 0x0075 && op <= 0x0077) || (op >= 0x0085 && op <= 0x0087)) {
		/* a polygon or a region: its size counts the size word */
		n = u16(r);
		if (n < 2)
			return false;
		n -= 2;
	} else if ((op >= 0x00D0 && op <= 0x00FE) || (op >= 0x8100 && op <= 0x81FF) || (op >= 0x8202 && op <= 0xFFFF))
		n = u32(r);
	else if (op >= 0x0100 && op <= 0x7FFF && op != 0x02FF && op != 0x0C00)
		n = 2 * (op >> 8);
	else
		return false;
	skip(r, n);
	return !r->bad;
}

static QDErr play(const uint8_t *data, size_t size, const Rect *dstRect)
{
	struct QDPort *port = PORT_FROM(gCurrentPort);
	if (!port || !QDPortIsLive(port)) return paramErr;
	struct reader r = {data, data + size, false};
	u16(&r);
	struct mapping m = {rect(&r), *dstRect};
	// The version: the bytes 0x11 0x01 in a version 1 picture, the opcode 0x0011 with 0x02FF in a version 2 picture
	Boolean version1 = r.end - r.p >= 2 && r.p[0] == 0x11 && r.p[1] == 0x01;
	if (version1) skip(&r, 2);
	else if (u16(&r) != 0x0011 || u16(&r) != 0x02FF) return kQDPictUnsupportedOpcode;
	Point pen = {0, 0};
	Point textAt = {0, 0};  // the initial PICT text location; DHText, DVText and DHDVText offset it
	CQDProcsPtr procs = port->grafProcs;
	short ovalH = 0, ovalW = 0;   // OvSize, for the round rectangles
	QDPattern fill;
	memset(&fill, 0xFF, sizeof(fill));
	while (!r.bad) {
		unsigned op;
		if (version1)
			op = u8(&r);
		else {
			if ((r.p - data) & 1) r.p++; // opcodes are word aligned
			op = u16(&r);
		}
		if (r.bad) break;
		switch (op) {
			case 0x0000: case 0x001E: break;                        // NOP, DefHilite
			case 0x001F: skip(&r, 6); break;                        // OpColor: the color of the blend modes
			case 0x0010: skip(&r, 8); break;                        // TxRatio: the scale of text (not yet implemented)
			case 0x000B: ovalH = (short) u16(&r); ovalW = (short) u16(&r); break;   // OvSize
			case 0x0006: case 0x000E: case 0x000F: skip(&r, 4); break; // SpExtra, OvSize, the color constants: no effect on the playback
			case 0x00FF: return noErr;                              // OpEndPic
			case 0x0C00: {                                          // HeaderOp
				if (gStats && r.end - r.p >= 24 && (int16_t) ((r.p[0] << 8) | r.p[1]) == -2) {
					struct reader h = {r.p + 4, r.end, false};
					Fixed hRes = (Fixed) u32(&h), vRes = (Fixed) u32(&h);
					Rect source = rect(&h);
					QDPictStatsHeader(gStats, hRes, vRes, &source);
				}
				// The extended version 2 header (version -2, OpenCPicture and OpenPicture): resolutions and the optimal
				// source rectangle, in whose coordinates the operations that follow are.
				short headerVersion = (short) u16(&r);
				skip(&r, 10);
				Rect source = rect(&r);
				skip(&r, 4);
				// QUIRK: the source rectangle fills the destination rectangle; picFrame (that rectangle at 72 dpi, as
				// recorded) plays no part, not even when the application has changed it. Not said in Inside Macintosh,
				// which has DrawPicture scale picFrame into the destination. Evidence: black-box observation on Mac OS X
				// 10.14.4 (tier 2) with OpenCPicture at 144 and 72 dpi and OpenPicture.
				// Test: tests/src/qd_picture_source_rect.c
				if (headerVersion == -2 && !r.bad && source.right > source.left && source.bottom > source.top)
					m.frame = source;
				if (procs && procs->opcodeProc) procs->opcodeProc(&m.frame, &m.dst, 0x0C00, 0x02FF);
				else StdOpcode(&m.frame, &m.dst, 0x0C00, 0x02FF);
				break;
			}
			case 0x0001: { unsigned n = u16(&r); skip(&r, n - 2); break; } // Clip: the frame clips
			case 0x0003: TextFont((short) u16(&r)); break;
			case 0x0004: TextFace((StyleParameter) u8(&r)); break;
			case 0x0005: TextMode((short) u16(&r)); break;
			case 0x000D: TextSize((short) u16(&r)); break;
			case 0x0007: { Point s = point(&r); PenSize(s.h, s.v); break; }
			case 0x0008: PenMode((short) u16(&r)); break;
			case 0x0002: { QDPattern pat; for (int i = 0; i < 8; i++) pat.pat[i] = (UInt8) u8(&r); BackPat(&pat); break; }
			case 0x0009: { QDPattern pat; for (int i = 0; i < 8; i++) pat.pat[i] = (UInt8) u8(&r); PenPat(&pat); break; }
			case 0x000A: for (int i = 0; i < 8; i++) fill.pat[i] = (UInt8) u8(&r); break;
			case 0x001A: { RGBColor c; c.red = u16(&r); c.green = u16(&r); c.blue = u16(&r); RGBForeColor(&c); break; }
			case 0x001B: { RGBColor c; c.red = u16(&r); c.green = u16(&r); c.blue = u16(&r); RGBBackColor(&c); break; }
			case 0x0020: { Point a = point(&r), b = point(&r); note_shape(port, kQDPictLine, 0, &fill); MoveTo(mx(&m, a.h), my(&m, a.v)); LineTo(mx(&m, b.h), my(&m, b.v)); pen = b; break; }
			case 0x0021: { Point b = point(&r); note_shape(port, kQDPictLine, 0, &fill); MoveTo(mx(&m, pen.h), my(&m, pen.v)); LineTo(mx(&m, b.h), my(&m, b.v)); pen = b; break; }
			case 0x0022: { Point a = point(&r); int dh = (int8_t) u8(&r), dv = (int8_t) u8(&r); note_shape(port, kQDPictLine, 0, &fill); MoveTo(mx(&m, a.h), my(&m, a.v)); LineTo(mx(&m, a.h + dh), my(&m, a.v + dv)); pen.h = a.h + dh; pen.v = a.v + dv; break; }
			case 0x0023: { int dh = (int8_t) u8(&r), dv = (int8_t) u8(&r); note_shape(port, kQDPictLine, 0, &fill); MoveTo(mx(&m, pen.h), my(&m, pen.v)); LineTo(mx(&m, pen.h + dh), my(&m, pen.v + dv)); pen.h += dh; pen.v += dv; break; }
			case 0x0030: { Rect x = map_rect(&m, rect(&r)); note_shape(port, kQDPictRect, op, &fill); FrameRect(&x); break; }
			case 0x0031: { Rect x = map_rect(&m, rect(&r)); note_shape(port, kQDPictRect, op, &fill); PaintRect(&x); break; }
			case 0x0032: { Rect x = map_rect(&m, rect(&r)); note_shape(port, kQDPictRect, op, &fill); EraseRect(&x); break; }
			case 0x0033: { Rect x = map_rect(&m, rect(&r)); note_shape(port, kQDPictRect, op, &fill); InvertRect(&x); break; }
			case 0x0034: { Rect x = map_rect(&m, rect(&r)); note_shape(port, kQDPictRect, op, &fill); FillRect(&x, &fill); break; }
			case 0x0040: case 0x0041: case 0x0042: case 0x0043: case 0x0044: {   // round rectangles
				Rect x = map_rect(&m, rect(&r));
				note_shape(port, kQDPictRRect, op, &fill);
				short ow = scaled_size(&m, ovalW, true), oh = scaled_size(&m, ovalH, false);
				switch (op) {
					case 0x0040: FrameRoundRect(&x, ow, oh); break;
					case 0x0041: PaintRoundRect(&x, ow, oh); break;
					case 0x0042: EraseRoundRect(&x, ow, oh); break;
					case 0x0043: InvertRoundRect(&x, ow, oh); break;
					default: FillRoundRect(&x, ow, oh, &fill);
				}
				break;
			}
			case 0x0050: case 0x0051: case 0x0052: case 0x0053: case 0x0054: {   // ovals
				Rect x = map_rect(&m, rect(&r));
				note_shape(port, kQDPictOval, op, &fill);
				switch (op) {
					case 0x0050: FrameOval(&x); break;
					case 0x0051: PaintOval(&x); break;
					case 0x0052: EraseOval(&x); break;
					case 0x0053: InvertOval(&x); break;
					default: FillOval(&x, &fill);
				}
				break;
			}
			case 0x0060: case 0x0061: case 0x0062: case 0x0063: case 0x0064: {   // arcs
				Rect x = map_rect(&m, rect(&r));
				short start = (short) u16(&r), arc = (short) u16(&r);
				note_shape(port, kQDPictArc, op, &fill);
				switch (op) {
					case 0x0060: FrameArc(&x, start, arc); break;
					case 0x0061: PaintArc(&x, start, arc); break;
					case 0x0062: EraseArc(&x, start, arc); break;
					case 0x0063: InvertArc(&x, start, arc); break;
					default: FillArc(&x, start, arc, &fill);
				}
				break;
			}
			case 0x0028: {                                                   // LongText
				textAt = point(&r);
				unsigned n = u8(&r);
				const uint8_t *text = r.p;
				skip(&r, n);
				if (!r.bad) { note_text(port); MoveTo(mx(&m, textAt.h), my(&m, textAt.v)); DrawText(text, 0, (short) n); }
				break;
			}
			case 0x0029: {                                                   // DHText
				unsigned dh = u8(&r), n = u8(&r);
				const uint8_t *text = r.p;
				skip(&r, n);
				textAt.h += dh;
				if (!r.bad) { note_text(port); MoveTo(mx(&m, textAt.h), my(&m, textAt.v)); DrawText(text, 0, (short) n); }
				break;
			}
			case 0x002A: {                                                   // DVText
				unsigned dv = u8(&r), n = u8(&r);
				const uint8_t *text = r.p;
				skip(&r, n);
				textAt.v += dv;
				if (!r.bad) { note_text(port); MoveTo(mx(&m, textAt.h), my(&m, textAt.v)); DrawText(text, 0, (short) n); }
				break;
			}
			case 0x002B: {                                                   // DHDVText
				unsigned dh = u8(&r), dv = u8(&r), n = u8(&r);
				const uint8_t *text = r.p;
				skip(&r, n);
				textAt.h += dh;
				textAt.v += dv;
				if (!r.bad) { note_text(port); MoveTo(mx(&m, textAt.h), my(&m, textAt.v)); DrawText(text, 0, (short) n); }
				break;
			}
			case 0x002C: {                                                   // fontName: the old font number and the name
				unsigned n = u16(&r);
				const uint8_t *bytes = r.p;
				skip(&r, n);
				if (gStats && !r.bad && n >= 3 && 3u + bytes[2] <= n)
					QDPictStatsFontName(gStats, (short) (bytes[0] << 8 | bytes[1]), bytes + 2);
				break;
			}
			case 0x00A0: {                                                    // ShortComment
				short kind = (short) u16(&r);
				if (gStats && !r.bad) QDPictStatsComment(gStats, kind);
				if (!r.bad) QDMatchPictureComment(kind, 0, NULL);
				if (procs && procs->commentProc) procs->commentProc(kind, 0, NULL);
				else StdComment(kind, 0, NULL);
				break;
			}
			case 0x00A1: {                                                    // LongComment
				short kind = (short) u16(&r);
				unsigned n = u16(&r);
				const uint8_t *bytes = r.p;
				skip(&r, n);
				if (r.bad) break;
				if (gStats) QDPictStatsComment(gStats, kind);
				QDMatchPictureComment(kind, n, bytes);
				// the comment's data goes to the program's comment procedure, which reads it
				Handle h = _RecordNewMMHandle(n);
				if (!h) return cNoMemErr;
				if (n) memcpy(*h, bytes, n);
				if (procs && procs->commentProc) procs->commentProc(kind, (short) n, h);
				else StdComment(kind, (short) n, h);
				DisposeHandle(h);
				break;
			}
			case 0x0090: case 0x0091: case 0x0098: case 0x0099: case 0x009A: case 0x009B:
				if (!pixels(&r, op, port, &m)) return kQDPictUnsupportedOpcode;
				break;
			case 0x8200: case 0x8201:
				if (!quicktime_image(&r, port, &m)) return kQDPictUnsupportedOpcode;
				// QUIRK: nothing that follows a CompressedQuickTime record in a picture is drawn: not the text that pictures
				// made with QuickTime carry for readers without it ("... decompressor are needed to see this picture"), not
				// shapes, not a second image. What came before the record stays. Not documented. Evidence: black-box
				// observation on Mac OS X 10.14.4 (tier 2) with pictures made up of these records, rectangles and text.
				// Test: tests/src/qd_picture_quicktime.c
				if (op == 0x8200) return noErr;
				break;
			default:
				if (!pass_over(&r, op))
					return kQDPictUnsupportedOpcode;
				break;
		}
	}
	return kQDPictUnsupportedOpcode;
}

PicHandle GetPicture(short pictureID)
{
	return (PicHandle) GetResource('PICT', pictureID);
}

void DrawPicture(PicHandle pic, const Rect *dstRect)
{
	if (!pic || !*pic || !dstRect) { gQDError = paramErr; return; }
	Size size = _RecordGetMMHandleSize((Handle) pic);
	struct QDPort *port = PORT_FROM(gCurrentPort);
	CQDProcsPtr procs = port && QDPortIsLive(port) ? (CQDProcsPtr) port->grafProcs : NULL;
	const uint8_t *data = (const uint8_t *) *pic;
	uint8_t *own = NULL;
	gPicInput.data = data;
	gPicInput.size = (size_t) size;
	gPicInput.pos = 0;
	if (procs && procs->getPicProc && size > 0) {
		// The picture is read through the procedure of the port (pieces of up to 32767 bytes), which gets it from the picture
		// with StdGetPic or from somewhere else; it is read before it is played, not while.
		own = malloc((size_t) size);
		if (!own) { gQDError = cNoMemErr; return; }
		for (size_t done = 0; done < (size_t) size; ) {
			short n = size - done > 32767 ? 32767 : (short) (size - done);
			procs->getPicProc(own + done, n);
			done += (size_t) n;
		}
		data = own;
	}
	gQDError = play(data, (size_t) size, dstRect);
	free(own);
	gPicInput.data = NULL;
	gPicInput.size = gPicInput.pos = 0;
}

// OpenCPicture / ClosePicture: recording of the drawing done in the current port (QDRecord.inc in QDDrawing.c).
PicHandle OpenCPicture(const OpenCPicParams *params)
{
	if (!params) { gQDError = paramErr; return NULL; }
	if (params->version != -2) { gQDError = paramErr; return NULL; }   // the extended version 2 header is the only form
	return (PicHandle) QDRecordOpen(&params->srcRect, params->hRes, params->vRes, params->version);
}

void ClosePicture(void)
{
	QDRecordClose();
}

// OpenPicture records a picture of 72 dpi, as OpenCPicture with that resolution does (the bytes of the empty picture
// match those the system makes, probe pd1.c). KillPicture releases the picture.
PicHandle OpenPicture(const Rect *picFrame)
{
	if (!picFrame) { gQDError = paramErr; return NULL; }
	OpenCPicParams params;
	memset(&params, 0, sizeof(params));
	params.srcRect = *picFrame;
	params.hRes = params.vRes = 72 << 16;
	params.version = -2;
	return OpenCPicture(&params);
}

// The frame of a picture as a rectangle in the byte order of the program: the picture's own data, picFrame with it, is big-endian
// (the picture format, Inside Macintosh: Imaging With QuickDraw, appendix A; Mojave 10.14.4 i386 reads it so too). Returns outRect.
Rect *QDGetPictureBounds(PicHandle picH, Rect *outRect)
{
	if (!outRect)
		return NULL;
	memset(outRect, 0, sizeof(*outRect));
	if (!picH || !*picH || _RecordGetMMHandleSize((Handle) picH) < (Size) (2 + sizeof(Rect))) {
		gQDError = paramErr;
		return outRect;
	}
	const uint8_t *frame = (const uint8_t *) *picH + 2;   // after picSize
	short sides[4];

	for (int i = 0; i < 4; i++)
		sides[i] = (short) (frame[2 * i] << 8 | frame[2 * i + 1]);
	SetRect(outRect, sides[1], sides[0], sides[3], sides[2]);
	return outRect;
}

void KillPicture(PicHandle myPicture)
{
	if (myPicture)
		_RecordDisposeMMHandle((Handle) myPicture);
}


QDErr QDPictPlayForStats(PicHandle pic, struct QDPictStats *s)
{
	if (!pic || !*pic)
		return paramErr;
	GWorldPtr scratch = NULL;
	Rect bounds = { 0, 0, 1, 1 };
	if (_QDNewSystemGWorld(&scratch, 32, &bounds) != noErr)
		return cNoMemErr;
	GrafPtr saved = gCurrentPort;
	QDErr savedError = gQDError;
	short savedDepth = gMeasuredDepth;
	gCurrentPort = (GrafPtr) scratch;
	gStats = s;
	QDErr err = play((const uint8_t *) *pic, (size_t) _RecordGetMMHandleSize((Handle) pic), &bounds);
	gStats = NULL;
	gMeasuredDepth = savedDepth;
	gCurrentPort = saved;
	gQDError = savedError;
	DisposeGWorld(scratch);
	return err;
}

// Not an Apple API, and exported on purpose: the pixel depth of the deepest pixel map (bit map: 1) that a picture
// draws, for the graphics importer of picture files, which reports it in its image description. 0 for a picture
// with no pixel maps (it only draws shapes), or one that cannot be played.
short _QDPictureGetPixelDepth(QDPicHandle pic)
{
	if (!pic || !*pic)
		return 0;
	Rect frame = (*pic)->picFrame;
	short width = frame.right - frame.left, height = frame.bottom - frame.top;
	if (width <= 0 || height <= 0 || width > 4096 || height > 4096)
		return 0;
	GWorldPtr scratch = NULL;
	Rect bounds = { 0, 0, height, width };
	if (_QDNewSystemGWorld(&scratch, 32, &bounds) != noErr)
		return 0;
	GrafPtr saved = gCurrentPort;
	QDErr savedError = gQDError;
	gCurrentPort = (GrafPtr) scratch;
	gMeasuredDepth = 0;
	play((const uint8_t *) *pic, (size_t) _RecordGetMMHandleSize((Handle) pic), &bounds);
	short depth = gMeasuredDepth;
	gCurrentPort = saved;
	gQDError = savedError;
	DisposeGWorld(scratch);
	return depth;
}

struct QDPict {
	atomic_uint refCount;
	CFDataRef data;
	size_t offset;
	Rect frame;
	float xRes, yRes;
};

static Boolean readPictureHeader(const uint8_t *bytes, size_t size, QDPictRef picture)
{
	if (size < 12)
		return false;
	struct reader r = { bytes, bytes + size, false };
	u16(&r);
	Rect frame = rect(&r);
	unsigned version = u16(&r);
	if (version != 0x1101 && (version != 0x0011 || u16(&r) != 0x02FF))
		return false;
	if (r.bad || frame.left > frame.right || frame.top > frame.bottom)
		return false;
	picture->frame = frame;
	picture->xRes = picture->yRes = 72;
	if (version == 0x0011 && r.end - r.p >= 26 && u16(&r) == 0x0C00 && (SInt16) u16(&r) == -2) {
		skip(&r, 2);
		picture->xRes = (Fixed) u32(&r) / 65536.0f;
		picture->yRes = (Fixed) u32(&r) / 65536.0f;
	}
	return true;
}

QDPictRef QDPictCreateWithProvider(CGDataProviderRef provider)
{
	if (!provider)
		return NULL;
	CFDataRef data = CGDataProviderCopyData(provider);
	if (!data)
		return NULL;
	QDPictRef picture = calloc(1, sizeof(*picture));
	if (!picture) {
		CFRelease(data);
		return NULL;
	}
	size_t size = (size_t) CFDataGetLength(data);
	const uint8_t *bytes = CFDataGetBytePtr(data);
	// A PICT file can prefix the picture data with a 512-byte file header.
	if (!readPictureHeader(bytes, size, picture)) {
		const size_t headerSize = 512;
		if (size <= headerSize || !readPictureHeader(bytes + headerSize, size - headerSize, picture)) {
			CFRelease(data);
			free(picture);
			return NULL;
		}
		picture->offset = headerSize;
	}
	atomic_init(&picture->refCount, 1);
	picture->data = data;
	return picture;
}

QDPictRef QDPictCreateWithURL(CFURLRef url)
{
	if (!url)
		return NULL;
	CGDataProviderRef provider = CGDataProviderCreateWithURL(url);
	if (!provider)
		return NULL;
	QDPictRef picture = QDPictCreateWithProvider(provider);
	CGDataProviderRelease(provider);
	return picture;
}

QDPictRef QDPictRetain(QDPictRef pictRef)
{
	if (pictRef)
		atomic_fetch_add_explicit(&pictRef->refCount, 1, memory_order_relaxed);
	return pictRef;
}

void QDPictRelease(QDPictRef pictRef)
{
	if (pictRef && atomic_fetch_sub_explicit(&pictRef->refCount, 1, memory_order_acq_rel) == 1) {
		CFRelease(pictRef->data);
		free(pictRef);
	}
}

CGRect QDPictGetBounds(QDPictRef pictRef)
{
	if (!pictRef)
		return CGRectZero;
	Rect r = pictRef->frame;
	return CGRectMake(r.left, r.top, r.right - r.left, r.bottom - r.top);
}

void QDPictGetResolution(QDPictRef pictRef, float *xRes, float *yRes)
{
	if (!pictRef)
		return;
	if (xRes)
		*xRes = pictRef->xRes;
	if (yRes)
		*yRes = pictRef->yRes;
}

OSStatus QDPictDrawToCGContext(CGContextRef ctx, CGRect destination, QDPictRef pictRef)
{
	if (!ctx || !pictRef)
		return paramErr;
	int width = pictRef->frame.right - pictRef->frame.left;
	int height = pictRef->frame.bottom - pictRef->frame.top;
	if (width == 0 || height == 0 || CGRectIsEmpty(destination))
		return noErr;
	if (width > INT16_MAX || height > INT16_MAX)
		return paramErr;
	Rect bounds;
	SetRect(&bounds, 0, 0, (short) width, (short) height);
	GWorldPtr world;
	OSStatus status = _QDNewSystemGWorld(&world, 32, &bounds);
	if (status != noErr)
		return status;

	GrafPtr saved = gCurrentPort;
	QDErr savedError = gQDError;
	gCurrentPort = (GrafPtr) world;
	status = play(CFDataGetBytePtr(pictRef->data) + pictRef->offset,
		(size_t) CFDataGetLength(pictRef->data) - pictRef->offset, &bounds);
	gCurrentPort = saved;
	gQDError = savedError;
	if (status == noErr) {
		CGContextRef raster;
		status = CreateCGContextForPort(world, &raster);
		if (status == noErr) {
			CGImageRef image = CGBitmapContextCreateImage(raster);
			if (image) {
				CGContextDrawImage(ctx, destination, image);
				CGImageRelease(image);
			} else {
				status = memFullErr;
			}
			CGContextRelease(raster);
		}
	}
	DisposeGWorld(world);
	return status;
}

#endif /* !__LP64__ */
