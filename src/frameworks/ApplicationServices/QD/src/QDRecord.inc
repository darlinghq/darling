// SPDX-License-Identifier: GPL-3.0-or-later
// Picture recording for OpenCPicture / ClosePicture (included at the end of QDDrawing.c, which owns the pixel accessors).
// While a picture is open, drawing in the port that was current when it was opened is appended to the picture handle as
// version 2 opcodes (Inside Macintosh: Imaging With QuickDraw, appendix A). Recorded: RGBFgCol 0x1A and RGBBkCol 0x1B
// (RGBForeColor, RGBBackColor, ForeColor, BackColor), PnPat 0x09, PnSize 0x07, PnMode 0x08, Line 0x20,
// frameRect..fillRect 0x30-0x34 (FillPat 0x0A before fillRect), and CopyBits into the port as DirectBitsRect 0x9A
// (32-bit pixels, packType 4: PackBits component planes; packType 1 when rowBytes < 8).
// Not recorded: clip changes (ClipRect, SetClip), BackPat, regions (FillRgn,
// PaintRgn, EraseRgn), ScrollRect, SetCPixel, FillCRect, CopyBits wider than 4095 pixels. This QuickDraw draws no
// text, ovals, arcs, round rectangles or polygons, so pictures contain none of them.
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>

static __thread struct QDPort *gPutPicPort;
// The port of the last OpenPicture: ClosePicture ends that picture when the current port has none.
static struct QDPort *gPicturePort;

// The standard procedure of the picture output: the bytes become part of the picture being defined.
static void rec_append(struct QDPort *p, const void *data, size_t n)
{
	if (!p || !p->picSave || p->picSaveFailed || !n) return;
	// the picture is a record a program dereferences, made in the heap of the records (MacRecordHeap.h)
	Size old = _RecordGetMMHandleSize(p->picSave);
	if (old < 0 || n > (size_t) (LONG_MAX - old) || _RecordSetMMHandleSize(p->picSave, (size_t) old + n) != 0) { p->picSaveFailed = true; return; }   // the resize did not happen
	memcpy(*p->picSave + old, data, n);
}

void StdPutPic(const void *dataPtr, short byteCount)
{
	if (dataPtr && byteCount > 0) rec_append(gPutPicPort ? gPutPicPort : current(), dataPtr, (size_t) byteCount);
}

// What is recorded goes through the picture procedure of the port that the picture was opened in, in pieces of up to 32767 bytes.
static void rec_bytes(struct QDPort *p, const void *data, size_t n)
{
	if (!p || !p->picSave || p->picSaveFailed || !n) return;
	CQDProcsPtr procs = p->grafProcs;
	if (!procs || !procs->putPicProc) { rec_append(p, data, n); return; }
	struct QDPort *outer = gPutPicPort;
	gPutPicPort = p;
	while (n) {
		short count = n > 32767 ? 32767 : (short) n;
		procs->putPicProc(data, count);
		data = (const char *) data + count;
		n -= (size_t) count;
	}
	gPutPicPort = outer;
}

static void rec_u16(struct QDPort *p, unsigned v) { uint8_t b[2] = {(uint8_t) (v >> 8), (uint8_t) v}; rec_bytes(p, b, 2); }
static void rec_u32(struct QDPort *p, uint32_t v) { rec_u16(p, v >> 16); rec_u16(p, v & 0xFFFF); }
static void rec_rect(struct QDPort *p, const Rect *r) { rec_u16(p, (uint16_t) r->top); rec_u16(p, (uint16_t) r->left); rec_u16(p, (uint16_t) r->bottom); rec_u16(p, (uint16_t) r->right); }
static void rec_align(struct QDPort *p) { if (p && p->picSave && !p->picSaveFailed && (_RecordGetMMHandleSize(p->picSave) & 1)) { uint8_t z = 0; rec_bytes(p, &z, 1); } }

static Boolean recording(struct QDPort *p) { return p && p->picSave; }

Boolean IsPortPictureBeingDefined(CGrafPtr port) { return QDPortIsLive(PORT_FROM(port)) && recording(PORT_FROM(port)); }

void QDRecordColor(struct QDPort *p, Boolean fore, const RGBColor *c)
{
	if (!recording(p) || !c) return;
	rec_u16(p, fore ? 0x001A : 0x001B); rec_u16(p, c->red); rec_u16(p, c->green); rec_u16(p, c->blue);
}

void QDRecordRect(struct QDPort *p, unsigned op, const Rect *r, const QDPattern *pat)
{
	if (!recording(p) || !r) return;
	if (op == 0x34 && pat) { rec_u16(p, 0x000A); rec_bytes(p, pat->pat, 8); }   // FillPat, then fillRect
	rec_u16(p, op); rec_rect(p, r);
}

// Ovals (0x50-0x54), round rectangles (0x40-0x44, after OvSize 0x0B) and arcs (0x60-0x64, with the two angles after the rectangle):
// the frame, paint, erase, invert and fill opcodes, with FillPat 0x0A before a fill.
void QDRecordShape(struct QDPort *p, int kind, int verb, const Rect *r, short a, short b, const QDPattern *pat)
{
	if (!recording(p) || !r) return;
	if (verb == 4 && pat) { rec_u16(p, 0x000A); rec_bytes(p, pat->pat, 8); }
	switch (kind) {
		case 0: rec_u16(p, 0x0050u + (unsigned) verb); rec_rect(p, r); break;
		case 1: rec_u16(p, 0x000B); rec_u16(p, (uint16_t) b); rec_u16(p, (uint16_t) a); rec_u16(p, 0x0040u + (unsigned) verb); rec_rect(p, r); break;
		default: rec_u16(p, 0x0060u + (unsigned) verb); rec_rect(p, r); rec_u16(p, (uint16_t) a); rec_u16(p, (uint16_t) b);
	}
}

// A comment: ShortComment 0xA0 (kind only) or LongComment 0xA1 (kind, size, data, padded to a word).
void QDRecordComment(struct QDPort *p, short kind, short size, const void *data)
{
	if (!recording(p)) return;
	if (size <= 0 || !data) { rec_u16(p, 0x00A0); rec_u16(p, (uint16_t) kind); return; }
	rec_u16(p, 0x00A1); rec_u16(p, (uint16_t) kind); rec_u16(p, (uint16_t) size); rec_bytes(p, data, (size_t) size);
	rec_align(p);
}

void QDRecordLine(struct QDPort *p, Point from, Point to)
{
	if (!recording(p)) return;
	rec_u16(p, 0x0007); rec_u16(p, (uint16_t) p->penSize.v); rec_u16(p, (uint16_t) p->penSize.h);   // PnSize (v, h)
	rec_u16(p, 0x0008); rec_u16(p, (uint16_t) p->penMode);                                    // PnMode
	rec_u16(p, 0x0020); rec_u16(p, (uint16_t) from.v); rec_u16(p, (uint16_t) from.h); rec_u16(p, (uint16_t) to.v); rec_u16(p, (uint16_t) to.h);
}

void QDRecordPenPat(struct QDPort *p, const QDPattern *pat)
{
	if (!recording(p) || !pat) return;
	rec_u16(p, 0x0009); rec_bytes(p, pat->pat, 8);                       // PnPat
}

// PackBits (Macintosh Technical Note 1023): runs of 2+ equal bytes as (1 - n, byte), others literal (n - 1, bytes).
static size_t packbits(const uint8_t *in, size_t n, uint8_t *out)
{
	size_t i = 0, o = 0;
	while (i < n) {
		size_t run = 1;
		while (i + run < n && run < 128 && in[i + run] == in[i]) run++;
		if (run >= 2) { out[o++] = (uint8_t) (1 - (int) run); out[o++] = in[i]; i += run; continue; }
		size_t start = i, len = 0;
		while (i < n && len < 128 && !(i + 1 < n && in[i + 1] == in[i])) { i++; len++; }
		if (len == 0) { i++; len = 1; }    // a single byte before a run
		out[o++] = (uint8_t) (len - 1);
		memcpy(out + o, in + start, len); o += len;
	}
	return o;
}

// A 32-bit CopyBits is recorded as QuickDraw records it: DirectBitsRect, packType 4 (each row as red, green and blue
// planes compressed with PackBits, preceded by its byte count: 1 byte when rowBytes <= 250, else 2), cmpCount 3.
// Rows narrower than 8 bytes are stored unpacked (packType 1, X R G B), as the format requires.
static void rec_copybits(struct QDPort *p, struct QDPort *s, const Rect *src, const Rect *dst, short mode)
{
	int w = src->right - src->left, h = src->bottom - src->top;
	if (w <= 0 || h <= 0) return;
	if ((size_t) w * 4 > 0x3FFF) return;   // rowBytes field holds 14 bits
	size_t rowBytes = (size_t) w * 4;
	Boolean packed = rowBytes >= 8;
	rec_u16(p, 0x009A);
	rec_u32(p, 0x000000FF);                       // baseAddr (not used in pictures)
	rec_u16(p, 0x8000 | (unsigned) rowBytes);     // rowBytes, PixMap flag
	Rect bounds = *src;
	rec_rect(p, &bounds);
	rec_u16(p, 0);                                // pmVersion
	rec_u16(p, packed ? 4 : 1);                   // packType
	rec_u32(p, 0);                                // packSize
	rec_u32(p, 0x00480000); rec_u32(p, 0x00480000);  // hRes, vRes: 72 dpi
	rec_u16(p, 16);                               // pixelType RGBDirect
	rec_u16(p, 32); rec_u16(p, 3); rec_u16(p, 8);       // pixelSize, cmpCount, cmpSize
	rec_u32(p, 0); rec_u32(p, 0); rec_u32(p, 0);        // planeBytes, pmTable, pmReserved
	rec_rect(p, src); rec_rect(p, dst);
	rec_u16(p, (uint16_t) mode);
	uint8_t *row = malloc(rowBytes), *pk = malloc((size_t) w * 3 + (size_t) w * 3 / 128 + 8);
	if (!row || !pk) { free(row); free(pk); p->picSaveFailed = true; return; }
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			int shift;
			uint8_t *a = pixel_at(s, src->left + x, src->top + y, &shift);
			RGBColor c = a ? load(s, a, shift) : (RGBColor) {0, 0, 0};
			if (packed) { row[x] = c.red >> 8; row[w + x] = c.green >> 8; row[2 * w + x] = c.blue >> 8; }
			else { row[4 * x] = 0; row[4 * x + 1] = c.red >> 8; row[4 * x + 2] = c.green >> 8; row[4 * x + 3] = c.blue >> 8; }
		}
		if (!packed) { rec_bytes(p, row, rowBytes); continue; }
		size_t n = packbits(row, (size_t) w * 3, pk);
		if (rowBytes > 250) rec_u16(p, (unsigned) n); else { uint8_t b = (uint8_t) n; rec_bytes(p, &b, 1); }
		rec_bytes(p, pk, n);
	}
	free(row); free(pk);
	rec_align(p);
}

// Starts recording in the current port; returns the picture handle (header written) or NULL with QDError set.
Handle QDRecordOpen(const Rect *srcRect, Fixed hRes, Fixed vRes, short version)
{
	struct QDPort *p = current();
	if (!p || !srcRect) { gQDError = paramErr; return NULL; }
	if (p->picSave) { gQDError = paramErr; return NULL; }
	Handle h = _RecordNewMMHandle(0);
	if (!h) { gQDError = cNoMemErr; return NULL; }
	p->picSave = h; p->picSaveFailed = false;
	gPicturePort = p;
	Rect frame = *srcRect;
	if (version == -2 && hRes && hRes != 0x00480000) {           // picFrame is at 72 dpi
		frame.right = (short) (frame.left + (int32_t) ((int64_t) (srcRect->right - srcRect->left) * 0x00480000 / hRes));
		frame.bottom = (short) (frame.top + (int32_t) ((int64_t) (srcRect->bottom - srcRect->top) * 0x00480000 / vRes));
	}
	rec_u16(p, 0); rec_rect(p, &frame);              // picSize (set by ClosePicture), picFrame
	rec_u16(p, 0x0011); rec_u16(p, 0x02FF);          // VersionOp, version 2
	rec_u16(p, 0x0C00);                           // HeaderOp
	rec_u16(p, (uint16_t) version); rec_u16(p, 0);
	rec_u32(p, (uint32_t) hRes); rec_u32(p, (uint32_t) vRes);
	rec_rect(p, srcRect); rec_u32(p, 0);
	rec_u16(p, 0x001E);                           // DefHilite
	if (p->picSaveFailed) { _RecordDisposeMMHandle(h); p->picSave = NULL; gQDError = cNoMemErr; return NULL; }
	p->penVis--;                               // HidePen: picture drawing is not shown while recording
	gQDError = noErr;
	return h;
}

// Ends the picture: OpEndPic, picSize (low 16 bits of the size, as version 2 pictures do).
void QDRecordClose(void)
{
	struct QDPort *p = current();
	if ((!p || !p->picSave) && gPicturePort && QDPortIsLive(gPicturePort)) p = gPicturePort;
	if (!p || !p->picSave) { gQDError = paramErr; return; }
	rec_align(p);
	rec_u16(p, 0x00FF);
	Size n = _RecordGetMMHandleSize(p->picSave);
	if (!p->picSaveFailed && n >= 2) { (*p->picSave)[0] = (char) (n >> 8); (*p->picSave)[1] = (char) n; }
	if (QDPortIsLive(p)) p->penVis++;          // ShowPen
	gQDError = p->picSaveFailed ? cNoMemErr : noErr;
	p->picSave = NULL;
}

Handle SwapPortPicSaveHandle(CGrafPtr port, Handle inPicSaveHdl)
{
	struct QDPort *p = PORT_FROM(port);
	if (!p || !QDPortIsLive(p))
		return NULL;
	Handle previous = p->picSave;
	p->picSave = inPicSaveHdl;
	if (previous != inPicSaveHdl)
		p->picSaveFailed = false;
	return previous;
}
