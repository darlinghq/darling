/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw regions. A region is a handle to a block that starts with the
// documented header (size and bounding box), continues with the scan lines of
// the classic region data (QDClassicRegion.h) when the area is not a
// rectangle, and ends with the area as a list of non-overlapping rectangles in
// horizontal bands (top to bottom, left to right within a band), which is what
// the functions here work on. Bands that touch and cover the same spans are
// merged, so equal areas have equal lists. All coordinates are computed in 32
// bits and stored back as the shorts QuickDraw uses.
//
// QUIRK: the scan lines follow the header in the handle, rgnSize counting
// them. Inside Macintosh leaves a region's data past the header private, but
// programs read it to clip their own drawing to a port's visRgn. Evidence: the
// format is the one QDClassicRegion.h documents (third-party write-ups and
// region resources, tiers 1 and 2); a 68k program that drew around a window in
// front of its own read invalid addresses while the handle held anything else.
// Test: tests/src/qd_regions.c ("the data of a region").
#include <QD/QD.h>
#include "QDLines.h"
#include <CarbonCore/MacRecordHeap.h>
#include "QDPortPrivate.h"
#include "QDClassicRegion.h"
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	int32_t top, left, bottom, right;
} IRect;

#pragma pack(push, 2)
typedef struct {
	UInt16 rgnSize;
	Rect rgnBBox;
} RegionHeader;
#pragma pack(pop)

typedef struct {
	RegionHeader header;
} RegionBlock;

// The list behind the scan lines, at tailOffset(rgnSize) in the block
typedef struct {
	uint16_t marker;
	uint16_t unused;
	uint32_t sum;     // of the header and the scan lines: tells a block that a program rewrote
	int32_t count;
	int32_t capacity;
	IRect rects[];
} RegionList;

// rgnSize of a region whose scan lines do not fit in 16 bits: the block has none
enum { kTooBigForScanLines = 0xFFFF };

static size_t tailOffset(UInt16 rgnSize) {
	return rgnSize == kTooBigForScanLines ? 12 : ((size_t) rgnSize + 3) & ~(size_t) 3;
}

static RegionList *listOf(RegionBlock *block) {
	return (RegionList *) ((char *) block + tailOffset(block->header.rgnSize));
}

// FNV-1a over the header and the scan lines
static uint32_t checksum(const RegionBlock *block) {
	size_t n = block->header.rgnSize == kTooBigForScanLines ? sizeof(RegionHeader) : block->header.rgnSize;
	const unsigned char *p = (const unsigned char *) block;
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < n; i++)
		h = (h ^ p[i]) * 16777619u;
	return h;
}

// After a change of the header alone
static void seal(RegionBlock *block) {
	listOf(block)->sum = checksum(block);
}

typedef enum {
	OpUnion,
	OpSect,
	OpDiff,
	OpXor
} RegionOp;

static short clampShort(int32_t v) {
	return v > 32767 ? 32767 : (v < -32768 ? -32768 : (short) v);
}

// Which handles are ours. NewRgn registers the handle it makes and DisposeRgn forgets it; any other handle that reaches a region
// function (a resource, a handle the program made) holds classic region data, which is turned into the list of rectangles on its
// first call (adopt), in the handle itself so that it stays the program's handle, and from then on it is registered too, as an
// adopted one. A program may free an adopted handle with the Memory Manager (ReleaseResource) and the address may come back as
// another handle, so an adopted entry also has to pass the block's own consistency check (marker, a size that fits the capacity)
// to count. A handle whose size cannot be told (no record heap installed and not a handle of the Memory Manager) is never
// converted: it is one of ours.
enum { kListMarker = 0x5144 };
enum { kOurs = 1, kAdopted = 2 };

static pthread_mutex_t gRegistryLock = PTHREAD_MUTEX_INITIALIZER;
static struct { void **handle; int kind; } *gRegistry; // open addressing, linear probing; handle NULL is empty, (void **) 1 a deleted entry
static size_t gRegistryCapacity, gRegistryUsed;

static size_t registryHash(void **h) {
	uintptr_t v = (uintptr_t) h >> 3;
	return (size_t) ((v ^ (v >> 17)) * 2654435761u);
}

static int registryFind(void **h, size_t *slot) {
	if (!gRegistryCapacity)
		return 0;
	for (size_t i = registryHash(h) & (gRegistryCapacity - 1), n = 0; n < gRegistryCapacity; i = (i + 1) & (gRegistryCapacity - 1), n++) {
		if (gRegistry[i].handle == h) { *slot = i; return 1; }
		if (gRegistry[i].handle == NULL)
			return 0;
	}
	return 0;
}

// Called with the lock held
static void registryPut(void **h, int kind) {
	size_t slot;
	if (registryFind(h, &slot)) {
		gRegistry[slot].kind = kind;
		return;
	}
	if ((gRegistryUsed + 1) * 2 > gRegistryCapacity) {
		size_t capacity = gRegistryCapacity ? gRegistryCapacity * 2 : 256;
		__typeof__(gRegistry) table = calloc(capacity, sizeof *table);
		if (!table)
			return; // the handle stays unregistered: it is read as classic data when its block does not carry the marker
		for (size_t i = 0; i < gRegistryCapacity; i++)
			if (gRegistry[i].handle > (void **) 1) {
				size_t j = registryHash(gRegistry[i].handle) & (capacity - 1);
				while (table[j].handle)
					j = (j + 1) & (capacity - 1);
				table[j] = gRegistry[i];
			}
		free(gRegistry);
		gRegistry = table;
		gRegistryCapacity = capacity;
		gRegistryUsed = 0;
		for (size_t i = 0; i < capacity; i++)
			if (table[i].handle)
				gRegistryUsed++;
	}
	size_t i = registryHash(h) & (gRegistryCapacity - 1);
	while (gRegistry[i].handle > (void **) 1)
		i = (i + 1) & (gRegistryCapacity - 1);
	if (gRegistry[i].handle == NULL)
		gRegistryUsed++;
	gRegistry[i].handle = h;
	gRegistry[i].kind = kind;
}

static void registryForget(void **h) {
	pthread_mutex_lock(&gRegistryLock);
	size_t slot;
	if (registryFind(h, &slot))
		gRegistry[slot].handle = (void **) 1;
	pthread_mutex_unlock(&gRegistryLock);
}

static int resizeHandle(RegionBlock **h, size_t size);

// Whether the block is one that this file wrote and nothing has rewritten: the marker, a capacity that the block's size holds, and
// the checksum of what a program can change
static int blockIsList(RegionBlock **h, long size) {
	if ((size_t) size < sizeof(RegionHeader) + 2 + sizeof(RegionList))
		return 0;
	RegionBlock *block = *h;
	if (block->header.rgnSize < 10)
		return 0;
	size_t tail = tailOffset(block->header.rgnSize);
	if (tail + sizeof(RegionList) > (size_t) size)
		return 0;
	const RegionList *l = listOf(block);
	return l->marker == kListMarker && l->capacity >= 0 && l->count >= 0 && l->count <= l->capacity &&
		(size_t) l->capacity <= ((size_t) size - tail - sizeof(RegionList)) / sizeof(IRect) && l->sum == checksum(block);
}

static int writeBlock(RegionBlock **h, const IRect *rects, int32_t count);

// The rectangles of classic region data (malloc'd), none when it is not a region. False when memory ran out.
static int decodeClassic(const void *data, size_t size, IRect **rectsOut, int32_t *count) {
	struct QDClassicRect *decoded = NULL;
	*rectsOut = NULL;
	*count = 0;
	errno = 0;
	if (QDClassicRegionDecode(data, size, &decoded, count) != 0)
		return errno != ENOMEM;
	IRect *rects = *count > 0 ? malloc((size_t) *count * sizeof(IRect)) : NULL;
	if (*count > 0 && rects == NULL) {
		free(decoded);
		return 0;
	}
	for (int32_t i = 0; i < *count; i++)
		rects[i] = (IRect) { decoded[i].top, decoded[i].left, decoded[i].bottom, decoded[i].right };
	free(decoded);
	*rectsOut = rects;
	return 1;
}

static void adopt(RegionBlock **h) {
	pthread_mutex_lock(&gRegistryLock);
	size_t slot;
	int known = registryFind((void **) h, &slot);
	int kind = known ? gRegistry[slot].kind : 0;
	pthread_mutex_unlock(&gRegistryLock);
	if (kind == kOurs)
		return;
	long size = _RecordHandleBlockSize((void **) h);
	if (size < 0 || !*h)
		return;
	if (blockIsList(h, size))
		return;
	if (size < 10)
		return;
	IRect *rects;
	int32_t count;
	if (!decodeClassic(*h, (size_t) size, &rects, &count))
		return;
	int ok = writeBlock(h, rects, count);
	free(rects);
	if (!ok)
		return;
	pthread_mutex_lock(&gRegistryLock);
	registryPut((void **) h, kAdopted);
	pthread_mutex_unlock(&gRegistryLock);
}

// The one entry of every region function: the handle's block, as a list of rectangles.
static RegionBlock **handleOf(RgnHandle rgn) {
	RegionBlock **h = (RegionBlock **) rgn;
	if (h)
		adopt(h);
	return h;
}

// A handle that has a size to ask for is the Memory Manager's (a record of the installed heap, or the program's own), and is
// resized and disposed of through its variants; the others are plain blocks.
static int resizeHandle(RegionBlock **h, size_t size) {
	if (_RecordHandleBlockSize((void **) h) >= 0)
		return _RecordSetMMHandleSize((Handle) h, size);
	return _RecordSetHandleSize((void **) h, size);
}

// Appends the coordinate to the scan lines; a line cannot hold the value that ends one
static void putWord(uint16_t *words, size_t *n, int32_t v) {
	words[(*n)++] = (uint16_t) (int16_t) (v > 32766 ? 32766 : (v < -32767 ? -32767 : v));
}

// One scan line at y: the horizontal coordinates at which the area differs from the line above, which are those that only one of
// the two sorted lists of span ends has. Nothing when the two are equal.
static void putLine(uint16_t *words, size_t *n, int32_t y, const int32_t *above, int32_t nAbove, const IRect *band, int32_t nBand) {
	size_t start = *n;
	int32_t i = 0, j = 0, any = 0;
	putWord(words, n, y);
	while (i < nAbove || j < 2 * nBand) {
		int32_t a = i < nAbove ? above[i] : INT32_MAX;
		int32_t b = j < 2 * nBand ? ((j & 1) ? band[j / 2].right : band[j / 2].left) : INT32_MAX;
		if (a == b) {
			i++;
			j++;
			continue;
		}
		putWord(words, n, a < b ? a : b);
		any = 1;
		if (a < b)
			i++;
		else
			j++;
	}
	if (any)
		words[(*n)++] = 0x7FFF;
	else
		*n = start;
}

// The scan lines of the list, ended by their terminator, into words; the number of words written
static size_t scanLines(const IRect *rects, int32_t count, uint16_t *words, int32_t *above) {
	size_t n = 0;
	int32_t nAbove = 0, bottom = 0;
	for (int32_t i = 0; i < count;) {
		int32_t end = i + 1;
		while (end < count && rects[end].top == rects[i].top)
			end++;
		if (nAbove && bottom != rects[i].top) {
			putLine(words, &n, bottom, above, nAbove, NULL, 0);
			nAbove = 0;
		}
		putLine(words, &n, rects[i].top, above, nAbove, rects + i, end - i);
		nAbove = 0;
		for (int32_t k = i; k < end; k++) {
			above[nAbove++] = rects[k].left;
			above[nAbove++] = rects[k].right;
		}
		bottom = rects[i].bottom;
		i = end;
	}
	if (nAbove)
		putLine(words, &n, bottom, above, nAbove, NULL, 0);
	words[n++] = 0x7FFF;
	return n;
}

// Writes the whole block for the list, growing the handle if it must. rects must not point into the handle's block. Returns false
// when memory ran out, leaving the region unchanged.
static int writeBlock(RegionBlock **h, const IRect *rects, int32_t count) {
	uint16_t *words = NULL;
	size_t nWords = 0;
	if (count > 1) {
		// at most two lines per rectangle and four toggles, each line its coordinate and terminator
		words = malloc(((size_t) count * 8 + 8) * sizeof *words);
		int32_t *above = malloc((size_t) count * 2 * sizeof *above);
		if (words == NULL || above == NULL) {
			free(words);
			free(above);
			return 0;
		}
		nWords = scanLines(rects, count, words, above);
		free(above);
	}
	size_t data = 10 + nWords * sizeof *words;
	UInt16 rgnSize = data > 0xFFFE ? kTooBigForScanLines : (UInt16) data;
	int32_t capacity = count < 8 ? 8 : count;
	size_t needed = tailOffset(rgnSize) + sizeof(RegionList) + (size_t) capacity * sizeof(IRect);
	long size = _RecordHandleBlockSize((void **) h);
	if (size < 0 || (size_t) size < needed) {
		if (resizeHandle(h, needed) != 0) {
			free(words);
			return 0;
		}
	}
	RegionBlock *block = *h;
	IRect b = {0, 0, 0, 0};
	if (count > 0) {
		b = rects[0];
		for (int32_t i = 1; i < count; i++) {
			if (rects[i].top < b.top) b.top = rects[i].top;
			if (rects[i].left < b.left) b.left = rects[i].left;
			if (rects[i].bottom > b.bottom) b.bottom = rects[i].bottom;
			if (rects[i].right > b.right) b.right = rects[i].right;
		}
	}
	block->header.rgnSize = rgnSize;
	block->header.rgnBBox.top = clampShort(b.top);
	block->header.rgnBBox.left = clampShort(b.left);
	block->header.rgnBBox.bottom = clampShort(b.bottom);
	block->header.rgnBBox.right = clampShort(b.right);
	if (rgnSize != kTooBigForScanLines && nWords)
		memcpy((char *) block + 10, words, nWords * sizeof *words);
	free(words);
	RegionList *l = listOf(block);
	l->marker = kListMarker;
	l->unused = 0;
	l->capacity = capacity;
	l->count = count;
	if (count > 0)
		memcpy(l->rects, rects, (size_t) count * sizeof(IRect));
	l->sum = checksum(block);
	return 1;
}

// Replaces the area of the region with the list (which the caller owns) and
// recomputes the header. Returns false when memory ran out, leaving the
// region unchanged.
static int store(RgnHandle rgn, const IRect *rects, int32_t count) {
	return writeBlock(handleOf(rgn), rects, count);
}

RgnHandle NewRgn(void) {
	RegionBlock **h = (RegionBlock **) _RecordNewHandle(12 + sizeof(RegionList) + 8 * sizeof(IRect));
	if (h == NULL)
		return NULL;
	RegionBlock *block = *h;
	memset(block, 0, 12 + sizeof(RegionList));
	block->header.rgnSize = 10;
	listOf(block)->marker = kListMarker;
	listOf(block)->capacity = 8;
	seal(block);
	pthread_mutex_lock(&gRegistryLock);
	registryPut((void **) h, kOurs);
	pthread_mutex_unlock(&gRegistryLock);
	return (RgnHandle) h;
}

void DisposeRgn(RgnHandle rgn) {
	if (rgn == NULL)
		return;
	registryForget((void **) rgn);
	if (_RecordHandleBlockSize((void **) rgn) >= 0)
		_RecordDisposeMMHandle((Handle) rgn);
	else
		_RecordDisposeHandle((void **) rgn);
}

// The classic region data (QDClassicRegion.h); a region too large for it, or a lack of memory, leaves the handle unchanged
void RgnToHandle(RgnHandle region, Handle flattenedRgnDataHdl) {
	if (region == NULL || flattenedRgnDataHdl == NULL || (Handle) region == flattenedRgnDataHdl)
		return;
	size_t size = (*handleOf(region))->header.rgnSize;
	if (size == kTooBigForScanLines || resizeHandle((RegionBlock **) flattenedRgnDataHdl, size) != 0)
		return;
	// the header and the scan lines are native 16-bit words in the block (which the resize may have moved)
	const uint16_t *words = (const uint16_t *) *(RegionBlock **) region;
	uint8_t *out = (uint8_t *) *flattenedRgnDataHdl;
	for (size_t i = 0; i < size / 2; i++) {
		out[2 * i] = (uint8_t) (words[i] >> 8);
		out[2 * i + 1] = (uint8_t) words[i];
	}
}

// The reciprocal of RgnToHandle. No handle, or data that is not a region, gives an empty region (an inference).
void HandleToRgn(Handle oldRegion, RgnHandle region) {
	if (region == NULL)
		return;
	IRect *rects = NULL;
	int32_t count = 0;
	long size = oldRegion != NULL && *oldRegion != NULL ? _RecordHandleBlockSize((void **) oldRegion) : -1;
	if (size >= 10) {
		const uint8_t *data = (const uint8_t *) *oldRegion;
		long declared = data[0] << 8 | data[1]; // the decoder alone takes one past the handle
		if (declared >= 10 && declared <= size && !decodeClassic(data, (size_t) size, &rects, &count))
			return;
	}
	store(region, rects, count);
	free(rects);
}

void SetEmptyRgn(RgnHandle rgn) {
	if (rgn == NULL)
		return;
	store(rgn, NULL, 0);
}

// QUIRK: a rectangle with no area (right <= left or bottom <= top) leaves the
// region empty but keeps the given coordinates, unmodified, as its bounds,
// whereas SetEmptyRgn and every region operation give the all-zero bounds.
// Observed black-box on Mac OS X 10.14.4 (i386 and x86_64, tier 2): after
// SetRectRgn(rgn, 30, 40, 10, 20) GetRegionBounds returns top 40, left 30,
// bottom 20, right 10 and EmptyRgn is true.
// Test: tests/src/qd_regions.c (quirk_empty_rect_keeps_bounds)
void SetRectRgn(RgnHandle rgn, short left, short top, short right, short bottom) {
	if (rgn == NULL)
		return;
	if (right <= left || bottom <= top) {
		store(rgn, NULL, 0);
		RegionHeader *header = &(*handleOf(rgn))->header;
		header->rgnBBox.top = top;
		header->rgnBBox.left = left;
		header->rgnBBox.bottom = bottom;
		header->rgnBBox.right = right;
		seal(*handleOf(rgn));
		return;
	}
	IRect r = {top, left, bottom, right};
	store(rgn, &r, 1);
}

void RectRgn(RgnHandle rgn, const Rect *r) {
	SetRectRgn(rgn, r->left, r->top, r->right, r->bottom);
}

void CopyRgn(RgnHandle srcRgn, RgnHandle dstRgn) {
	if (srcRgn == NULL || dstRgn == NULL || srcRgn == dstRgn)
		return;
	RegionBlock *src = *handleOf(srcRgn);
	const Rect bbox = src->header.rgnBBox;
	if (!store(dstRgn, listOf(src)->rects, listOf(src)->count))
		return;
	RegionBlock *dst = *handleOf(dstRgn);
	dst->header.rgnBBox = bbox;
	seal(dst);
}

void OffsetRgn(RgnHandle rgn, short dh, short dv) {
	if (rgn == NULL)
		return;
	RegionBlock *block = *handleOf(rgn);
	Rect bbox = block->header.rgnBBox;
	int32_t count = listOf(block)->count;
	IRect *moved = count > 0 ? malloc((size_t) count * sizeof(IRect)) : NULL;
	if (count > 0 && moved == NULL)
		return;
	for (int32_t i = 0; i < count; i++) {
		moved[i] = listOf(block)->rects[i];
		moved[i].left += dh;
		moved[i].right += dh;
		moved[i].top += dv;
		moved[i].bottom += dv;
	}
	bbox.left += dh;
	bbox.right += dh;
	bbox.top += dv;
	bbox.bottom += dv;
	if (store(rgn, moved, count)) {
		block = *handleOf(rgn);
		block->header.rgnBBox = bbox;
		seal(block);
	}
	free(moved);
}

#pragma mark - Set operations on rectangle lists

typedef struct {
	int32_t *x; // pairs: start, end
	int32_t n;  // number of spans
} Spans;

static int compareInt(const void *a, const void *b) {
	int32_t x = *(const int32_t *) a, y = *(const int32_t *) b;
	return x < y ? -1 : (x > y);
}

// The merged horizontal spans of the rectangles covering the band [y0, y1).
static void spansForBand(const IRect *rects, int32_t count, int32_t y0, int32_t y1, Spans *out) {
	int32_t *pairs = malloc((size_t) (count > 0 ? count : 1) * 2 * sizeof(int32_t));
	int32_t n = 0;
	out->x = pairs;
	out->n = 0;
	if (pairs == NULL)
		return;
	for (int32_t i = 0; i < count; i++) {
		if (rects[i].top <= y0 && rects[i].bottom >= y1 && rects[i].right > rects[i].left) {
			// insertion sort by start
			int32_t j = n++;
			while (j > 0 && pairs[2 * (j - 1)] > rects[i].left) {
				pairs[2 * j] = pairs[2 * (j - 1)];
				pairs[2 * j + 1] = pairs[2 * (j - 1) + 1];
				j--;
			}
			pairs[2 * j] = rects[i].left;
			pairs[2 * j + 1] = rects[i].right;
		}
	}
	int32_t merged = 0;
	for (int32_t i = 0; i < n; i++) {
		if (merged > 0 && pairs[2 * i] <= pairs[2 * (merged - 1) + 1]) {
			if (pairs[2 * i + 1] > pairs[2 * (merged - 1) + 1])
				pairs[2 * (merged - 1) + 1] = pairs[2 * i + 1];
		} else {
			pairs[2 * merged] = pairs[2 * i];
			pairs[2 * merged + 1] = pairs[2 * i + 1];
			merged++;
		}
	}
	out->n = merged;
}

static int inSpans(const Spans *s, int32_t x) {
	for (int32_t i = 0; i < s->n; i++) {
		if (x >= s->x[2 * i] && x < s->x[2 * i + 1])
			return 1;
	}
	return 0;
}

static int wanted(RegionOp op, int inA, int inB) {
	switch (op) {
	case OpUnion: return inA || inB;
	case OpSect: return inA && inB;
	case OpDiff: return inA && !inB;
	case OpXor: return inA != inB;
	}
	return 0;
}

static int sameSpans(const IRect *band, int32_t bandCount, const int32_t *x, int32_t n) {
	if (bandCount != n)
		return 0;
	for (int32_t i = 0; i < n; i++) {
		if (band[i].left != x[2 * i] || band[i].right != x[2 * i + 1])
			return 0;
	}
	return 1;
}

// The result of op on two canonical rectangle lists: a canonical list in
// *out (malloc'ed, possibly NULL when empty) of *outCount rectangles. False
// when memory ran out.
static int combine(const IRect *a, int32_t na, const IRect *b, int32_t nb, RegionOp op, IRect **out, int32_t *outCount) {
	int32_t ny = 0;
	int32_t *ys = malloc((size_t) (2 * (na + nb) + 1) * sizeof(int32_t));
	IRect *result = NULL;
	int32_t count = 0, capacity = 0;
	*out = NULL;
	*outCount = 0;
	if (ys == NULL)
		return 0;
	for (int32_t i = 0; i < na; i++) {
		ys[ny++] = a[i].top;
		ys[ny++] = a[i].bottom;
	}
	for (int32_t i = 0; i < nb; i++) {
		ys[ny++] = b[i].top;
		ys[ny++] = b[i].bottom;
	}
	qsort(ys, (size_t) ny, sizeof(int32_t), compareInt);

	int32_t prevStart = 0, prevCount = 0, prevBottom = 0;
	int ok = 1;
	for (int32_t k = 0; ok && k + 1 < ny; k++) {
		int32_t y0 = ys[k], y1 = ys[k + 1];
		if (y1 <= y0)
			continue;
		Spans sa, sb;
		spansForBand(a, na, y0, y1, &sa);
		spansForBand(b, nb, y0, y1, &sb);
		int32_t np = 2 * (sa.n + sb.n) + 1;
		int32_t *pts = malloc((size_t) np * sizeof(int32_t));
		int32_t *spans = malloc((size_t) (sa.n + sb.n + 1) * 2 * sizeof(int32_t));
		if (sa.x == NULL || sb.x == NULL || pts == NULL || spans == NULL) {
			ok = 0;
		} else {
			int32_t npts = 0, nspans = 0;
			for (int32_t i = 0; i < 2 * sa.n; i++) pts[npts++] = sa.x[i];
			for (int32_t i = 0; i < 2 * sb.n; i++) pts[npts++] = sb.x[i];
			qsort(pts, (size_t) npts, sizeof(int32_t), compareInt);
			// Each segment between neighbouring end points is wholly in or
			// out of each input; consecutive wanted segments make one span.
			for (int32_t i = 0; i + 1 < npts; i++) {
				if (pts[i + 1] == pts[i])
					continue;
				if (!wanted(op, inSpans(&sa, pts[i]), inSpans(&sb, pts[i])))
					continue;
				if (nspans > 0 && spans[2 * (nspans - 1) + 1] == pts[i]) {
					spans[2 * (nspans - 1) + 1] = pts[i + 1];
				} else {
					spans[2 * nspans] = pts[i];
					spans[2 * nspans + 1] = pts[i + 1];
					nspans++;
				}
			}

			if (nspans == 0) {
				prevCount = 0;
			} else {
				// A touching band with the same spans extends the previous one.
				IRect *prev = prevCount > 0 ? &result[prevStart] : NULL;
				if (prev != NULL && prevBottom == y0 && sameSpans(prev, prevCount, spans, nspans)) {
					for (int32_t i = 0; i < prevCount; i++)
						prev[i].bottom = y1;
					prevBottom = y1;
				} else {
					if (count + nspans > capacity) {
						int32_t newCapacity = capacity ? capacity * 2 : 16;
						while (newCapacity < count + nspans) newCapacity *= 2;
						IRect *grown = realloc(result, (size_t) newCapacity * sizeof(IRect));
						if (grown == NULL) {
							ok = 0;
						} else {
							result = grown;
							capacity = newCapacity;
						}
					}
					if (ok) {
						prevStart = count;
						prevCount = nspans;
						prevBottom = y1;
						for (int32_t i = 0; i < nspans; i++) {
							result[count].top = y0;
							result[count].bottom = y1;
							result[count].left = spans[2 * i];
							result[count].right = spans[2 * i + 1];
							count++;
						}
					}
				}
			}
		}
		free(sa.x);
		free(sb.x);
		free(pts);
		free(spans);
	}
	free(ys);
	if (!ok) {
		free(result);
		return 0;
	}
	*out = result;
	*outCount = count;
	return 1;
}

static void operate(RgnHandle srcA, RgnHandle srcB, RgnHandle dst, RegionOp op) {
	if (srcA == NULL || srcB == NULL || dst == NULL)
		return;
	RegionBlock *a = *handleOf(srcA), *b = *handleOf(srcB);
	IRect *result;
	int32_t count;
	if (!combine(listOf(a)->rects, listOf(a)->count, listOf(b)->rects, listOf(b)->count, op, &result, &count))
		return;
	store(dst, result, count);
	free(result);
}

void SectRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn) { operate(srcRgnA, srcRgnB, dstRgn, OpSect); }
void UnionRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn) { operate(srcRgnA, srcRgnB, dstRgn, OpUnion); }
void DiffRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn) { operate(srcRgnA, srcRgnB, dstRgn, OpDiff); }
void XorRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn) { operate(srcRgnA, srcRgnB, dstRgn, OpXor); }

#pragma mark - Insetting

// The union of every rectangle grown by (dh, dv) on each side.
static int dilate(const IRect *rects, int32_t count, int32_t dh, int32_t dv, IRect **out, int32_t *outCount) {
	IRect *acc = NULL;
	int32_t accCount = 0;
	for (int32_t i = 0; i < count; i++) {
		IRect grown = {rects[i].top - dv, rects[i].left - dh, rects[i].bottom + dv, rects[i].right + dh};
		IRect *next;
		int32_t nextCount;
		if (!combine(acc, accCount, &grown, 1, OpUnion, &next, &nextCount)) {
			free(acc);
			return 0;
		}
		free(acc);
		acc = next;
		accCount = nextCount;
	}
	*out = acc;
	*outCount = accCount;
	return 1;
}

// Moves the region's edges inward by dh and dv (outward when negative).
//
// QUIRK: when the area vanishes, the bounds collapse to the center of the old
// bounds instead of becoming the all-zero rectangle: insetting a region
// bounded by top -5, left 3, bottom 19, right 27 by 100 leaves it empty with
// bounds top 7, left 15, bottom 7, right 15. Observed black-box on Mac OS X
// 10.14.4 (i386 and x86_64, tier 2).
// Test: tests/src/qd_regions.c (quirk_inset_to_nothing_collapses_bounds)
void InsetRgn(RgnHandle rgn, short dh, short dv) {
	if (rgn == NULL)
		return;
	RegionBlock *block = *handleOf(rgn);
	if (listOf(block)->count == 0 || (dh == 0 && dv == 0))
		return;
	const RegionHeader oldHeader = block->header;
	IRect *current = malloc((size_t) listOf(block)->count * sizeof(IRect));
	if (current == NULL)
		return;
	memcpy(current, listOf(block)->rects, (size_t) listOf(block)->count * sizeof(IRect));
	int32_t count = listOf(block)->count;

	int32_t growH = dh < 0 ? -dh : 0, growV = dv < 0 ? -dv : 0;
	int32_t shrinkH = dh > 0 ? dh : 0, shrinkV = dv > 0 ? dv : 0;
	int ok = 1;

	if (growH > 0 || growV > 0) {
		IRect *grown;
		int32_t grownCount;
		if (dilate(current, count, growH, growV, &grown, &grownCount)) {
			free(current);
			current = grown;
			count = grownCount;
		} else {
			ok = 0;
		}
	}
	if (ok && (shrinkH > 0 || shrinkV > 0)) {
		// Erosion: what remains of the bounds, inset, once everything within
		// reach of the part of the bounds that is not in the region is taken away.
		IRect box = {oldHeader.rgnBBox.top, oldHeader.rgnBBox.left, oldHeader.rgnBBox.bottom, oldHeader.rgnBBox.right};
		IRect *outside = NULL, *outsideGrown = NULL, *eroded = NULL;
		int32_t outsideCount = 0, outsideGrownCount = 0, erodedCount = 0;
		IRect inner = {box.top + shrinkV, box.left + shrinkH, box.bottom - shrinkV, box.right - shrinkH};
		ok = combine(&box, 1, current, count, OpDiff, &outside, &outsideCount) &&
		     dilate(outside, outsideCount, shrinkH, shrinkV, &outsideGrown, &outsideGrownCount) &&
		     combine(&inner, inner.bottom > inner.top && inner.right > inner.left ? 1 : 0,
		             outsideGrown, outsideGrownCount, OpDiff, &eroded, &erodedCount);
		free(outside);
		free(outsideGrown);
		free(current);
		current = eroded;
		count = erodedCount;
	}
	if (ok) {
		store(rgn, current, count);
		if (count == 0) {
			RegionHeader *header = &(*handleOf(rgn))->header;
			short v = (short) ((oldHeader.rgnBBox.top + oldHeader.rgnBBox.bottom) / 2);
			short h = (short) ((oldHeader.rgnBBox.left + oldHeader.rgnBBox.right) / 2);
			header->rgnBBox.top = header->rgnBBox.bottom = v;
			header->rgnBBox.left = header->rgnBBox.right = h;
			seal(*handleOf(rgn));
		}
	}
	free(current);
}

#pragma mark - Queries

Boolean EmptyRgn(RgnHandle rgn) {
	return rgn == NULL || listOf(*handleOf(rgn))->count == 0;
}

Boolean EqualRgn(RgnHandle rgnA, RgnHandle rgnB) {
	if (rgnA == NULL || rgnB == NULL)
		return rgnA == rgnB;
	RegionBlock *a = *handleOf(rgnA), *b = *handleOf(rgnB);
	const RegionList *la = listOf(a), *lb = listOf(b);
	return la->count == lb->count && memcmp(la->rects, lb->rects, (size_t) la->count * sizeof(IRect)) == 0;
}

Boolean PtInRgn(Point pt, RgnHandle rgn) {
	if (rgn == NULL)
		return false;
	RegionBlock *block = *handleOf(rgn);
	const RegionList *l = listOf(block);
	for (int32_t i = 0; i < l->count; i++) {
		const IRect *r = &l->rects[i];
		if (pt.h >= r->left && pt.h < r->right && pt.v >= r->top && pt.v < r->bottom)
			return true;
	}
	return false;
}

#ifndef __LP64__
static OSStatus regionRectangles(RgnHandle rgn, int32_t *count, IRect **rects)
{
	if (!rgn)
		return paramErr;
	RegionBlock **h = (RegionBlock **) rgn;
	pthread_mutex_lock(&gRegistryLock);
	size_t slot;
	Boolean owned = registryFind((void **) h, &slot) && gRegistry[slot].kind == kOurs;
	pthread_mutex_unlock(&gRegistryLock);
	long size = owned ? 0 : _RecordHandleBlockSize((void **) h);
	if ((!owned && size < (long) sizeof(RegionHeader)) || !*h)
		return paramErr;
	if (owned || blockIsList(h, size)) {
		const RegionList *list = listOf(*h);
		if (count)
			*count = list->count;
		if (rects && list->count) {
			*rects = malloc((size_t) list->count * sizeof(**rects));
			if (!*rects)
				return memFullErr;
			memcpy(*rects, list->rects, (size_t) list->count * sizeof(**rects));
		}
		return noErr;
	}

	const uint8_t *bytes = (const uint8_t *) *h;
	size_t recordedSize = (size_t) (bytes[0] << 8 | bytes[1]);
	if (recordedSize < sizeof(RegionHeader) || recordedSize > (size_t) size || recordedSize % 2)
		return paramErr;
	struct QDClassicRect *decoded;
	int32_t n;
	errno = 0;
	if (QDClassicRegionDecode(bytes, recordedSize, &decoded, &n) != 0)
		return errno == ENOMEM ? memFullErr : paramErr;
	if (count)
		*count = n;
	if (rects && n) {
		*rects = malloc((size_t) n * sizeof(**rects));
		if (!*rects) {
			free(decoded);
			return memFullErr;
		}
		for (int32_t i = 0; i < n; i++)
			(*rects)[i] = (IRect) { decoded[i].top, decoded[i].left, decoded[i].bottom, decoded[i].right };
	}
	free(decoded);
	return noErr;
}

OSStatus QDUnionRegionForPort(RgnHandle first, RgnHandle second, RgnHandle result)
{
	IRect *a = NULL, *b = NULL;
	int32_t na, nb;
	OSStatus status = regionRectangles(first, &na, &a);
	if (status == noErr)
		status = regionRectangles(second, &nb, &b);
	if (status == noErr) {
		IRect *rects;
		int32_t count;
		if (combine(a, na, b, nb, OpUnion, &rects, &count)) {
			if (!store(result, rects, count))
				status = memFullErr;
			free(rects);
		} else {
			status = memFullErr;
		}
	}
	free(b);
	free(a);
	return status;
}

Boolean IsValidRgnHandle(RgnHandle rgn)
{
	return regionRectangles(rgn, NULL, NULL) == noErr;
}

OSStatus QDRegionToRects(RgnHandle rgn, QDRegionParseDirection dir, RegionToRectsUPP proc, void *userData)
{
	QDRegionParseDirection vertical = dir & (kQDParseRegionFromTop | kQDParseRegionFromBottom);
	QDRegionParseDirection horizontal = dir & (kQDParseRegionFromLeft | kQDParseRegionFromRight);
	// QUIRK: one of each pair of directions has to be named; a callback's error on the first message ends the
	// call, one on a rectangle only ends the rectangles (the call then returns what the last message gives), and
	// the first and last messages carry no region. Black-box observation on Mac OS X 10.14.4; test
	// graphics_carbon_state.
	if (!proc || dir != (vertical | horizontal) || !vertical || !horizontal ||
			vertical == (kQDParseRegionFromTop | kQDParseRegionFromBottom) ||
			horizontal == (kQDParseRegionFromLeft | kQDParseRegionFromRight))
		return paramErr;
	// A callback may change the original region, so keep a copy of the bands.
	int32_t count;
	IRect *rects = NULL;
	OSStatus status = regionRectangles(rgn, &count, &rects);
	if (status != noErr)
		return status;

	Boolean bottomUp = vertical == kQDParseRegionFromBottom;
	Boolean rightToLeft = horizontal == kQDParseRegionFromRight;
	status = InvokeRegionToRectsUPP(kQDRegionToRectsMsgInit, NULL, NULL, userData, proc);
	if (status != noErr) {
		free(rects);
		return status;
	}
	for (int32_t next = bottomUp ? count : 0; status == noErr && (bottomUp ? next > 0 : next < count);) {
		int32_t first = bottomUp ? next - 1 : next;
		int32_t last = first + 1;
		while (bottomUp && first > 0 && rects[first - 1].top == rects[first].top)
			first--;
		while (!bottomUp && last < count && rects[last].top == rects[first].top)
			last++;
		for (int32_t j = 0; j < last - first && status == noErr; j++) {
			const IRect *r = &rects[rightToLeft ? last - j - 1 : first + j];
			Rect bounds = { clampShort(r->top), clampShort(r->left), clampShort(r->bottom), clampShort(r->right) };
			status = InvokeRegionToRectsUPP(kQDRegionToRectsMsgParse, rgn, &bounds, userData, proc);
		}
		next = bottomUp ? first : last;
	}
	free(rects);
	return InvokeRegionToRectsUPP(kQDRegionToRectsMsgTerminate, NULL, NULL, userData, proc);
}

OSStatus ClipCGContextToRegion(CGContextRef gc, const Rect *portRect, RgnHandle region)
{
	if (!gc || !portRect)
		return paramErr;
	int32_t count;
	IRect *rects = NULL;
	OSStatus status = regionRectangles(region, &count, &rects);
	if (status != noErr)
		return status;
	if (!count) { // clipping to an empty path would leave the clip as it was
		CGContextClipToRect(gc, CGRectZero);
		return noErr;
	}
	CGContextBeginPath(gc);
	for (int32_t i = 0; i < count; i++) {
		const IRect *r = &rects[i];
		CGContextAddRect(gc, CGRectMake(r->left - portRect->left, portRect->bottom - r->bottom,
			r->right - r->left, r->bottom - r->top));
	}
	free(rects);
	CGContextClip(gc);
	return noErr;
}
#endif

#ifndef __LP64__ // QDDrawing.c, 32-bit only, is the caller
Boolean QDRegionMaskRow(RgnHandle rgn, int y, int x0, int n, uint8_t *mask) {
	if (!memchr(mask, 1, (size_t) n))
		return false; // PtInRgn would not be asked, so a classic region is not converted
	const RegionList *l = listOf(*handleOf(rgn));
	// bit 1 marks the covered points, so that rectangles in any order add up
	for (int32_t i = 0; i < l->count; i++) {
		const IRect *r = &l->rects[i];
		if (y < r->top || y >= r->bottom)
			continue;
		int from = r->left > x0 ? r->left - x0 : 0, to = r->right - x0 < n ? r->right - x0 : n;
		for (int x = from; x < to; x++)
			mask[x] |= (uint8_t) ((mask[x] & 1) << 1);
	}
	uint8_t any = 0;
	for (int x = 0; x < n; x++)
		any |= mask[x] >>= 1;
	return any != 0;
}
#endif

// True when the rectangle shares area with the region itself, not just with
// its bounds.
Boolean RectInRgn(const Rect *r, RgnHandle rgn) {
	if (rgn == NULL || EmptyRect(r))
		return false;
	RegionBlock *block = *handleOf(rgn);
	const RegionList *l = listOf(block);
	for (int32_t i = 0; i < l->count; i++) {
		const IRect *c = &l->rects[i];
		if (r->left < c->right && r->right > c->left && r->top < c->bottom && r->bottom > c->top)
			return true;
	}
	return false;
}

// IsRegionRectangular: true when the region's area is its bounding rectangle, the empty region included. A region of one rectangle
// is stored as one entry of the list, an empty one as none, so both are the cases the check accepts.
// Not specified by the public reference, which only declares the function. Evidence: black-box observation on Mac OS X 10.14.4
// (i386): a new region, an empty one, a rectangle (also with inverted corners), a union of a rectangle and one inside it and one
// of two adjacent rectangles that make a rectangle answer true; a rectangle with a rectangular hole answers false.
// Test: tests/src/qd_regions.c, "IsRegionRectangular".
Boolean IsRegionRectangular(RgnHandle region) {
	if (region == NULL)
		return false;
	return listOf(*handleOf(region))->count <= 1;
}

Rect *GetRegionBounds(RgnHandle region, Rect *bounds) {
	if (region == NULL) {
		SetRect(bounds, 0, 0, 0, 0);
	} else {
		*bounds = (*handleOf(region))->header.rgnBBox;
	}
	return bounds;
}

#pragma mark - Polygons, mapping and bitmaps

typedef struct {
	int top, bottom;     // the rows of the edge: top <= y < bottom
	Boolean downRight;   // the x coordinate grows from the top end to the bottom end
	int *leftmost;       // the leftmost pixel of the line of the edge in rows top..bottom
} PolygonEdge;

// The area enclosed by the polygon whose corners are the given points, as a list of one row high rectangles
// in *out (malloc'ed). The last point joins the first. A row of the area runs between pairs of crossings, ordered by x
// (the even-odd rule), and every edge of the polygon that is not horizontal has one crossing in each row from its top
// end up to, not including, its bottom end. The crossing is the leftmost pixel that the line of the edge (the pixels
// that QDLines.c gives) has in a row: the row itself for an edge whose x falls going down, and the row below for one
// whose x grows; a span covers its first crossing and not its second. The even-odd rule, and a span that does not
// cover its end, are what QuickDraw's regions of polygons show; the choice of the row is not documented.
// QUIRK: which row's pixel is the crossing depends on the direction of the edge. Observed black-box on Mac OS X 10.14.4
// (i386, tier 2) on 160 random polygons of three to six corners (self-intersecting ones included) and on right
// triangles with all slopes up to 14 by 14, drawn with OpenPoly/PaintPoly. Test: tests/src/qd_polygons.c
// (quirk_polygon_fill_follows_the_edge_direction)
static int polygonRows(const Point *pts, int n, IRect **out, int32_t *outCount) {
	*out = NULL;
	*outCount = 0;
	if (n < 3)
		return 1;
	PolygonEdge *edges = calloc((size_t) n, sizeof(PolygonEdge));
	int *crossings = malloc((size_t) n * sizeof(int));
	IRect *rows = NULL;
	int32_t count = 0, capacity = 0;
	int edgeCount = 0, ok = 1;
	if (edges == NULL || crossings == NULL)
		ok = 0;
	for (int i = 0; ok && i < n; i++) {
		Point a = pts[i], b = pts[(i + 1) % n];
		if (a.v == b.v)
			continue;
		if (a.v > b.v) {
			Point t = a; a = b; b = t;
		}
		PolygonEdge *e = &edges[edgeCount];
		e->top = a.v;
		e->bottom = b.v;
		e->downRight = b.h > a.h;
		e->leftmost = malloc((size_t) (b.v - a.v + 1) * sizeof(int));
		if (e->leftmost == NULL || !QDLineRowLeftmost(a.h, a.v, b.h, b.v, e->leftmost)) {
			free(e->leftmost);
			e->leftmost = NULL;
			ok = 0;
			break;
		}
		edgeCount++;
	}
	if (ok && edgeCount > 0) {
		int top = edges[0].top, bottom = edges[0].bottom;
		for (int i = 1; i < edgeCount; i++) {
			if (edges[i].top < top) top = edges[i].top;
			if (edges[i].bottom > bottom) bottom = edges[i].bottom;
		}
		for (int y = top; ok && y < bottom; y++) {
			int m = 0;
			for (int i = 0; i < edgeCount; i++)
				if (y >= edges[i].top && y < edges[i].bottom)
					crossings[m++] = edges[i].leftmost[y - edges[i].top + (edges[i].downRight ? 1 : 0)];
			qsort(crossings, (size_t) m, sizeof(int), compareInt);
			for (int k = 0; k + 1 < m; k += 2) {
				if (crossings[k + 1] <= crossings[k])
					continue;
				if (count == capacity) {
					capacity = capacity ? capacity * 2 : 64;
					IRect *grown = realloc(rows, (size_t) capacity * sizeof(IRect));
					if (grown == NULL) {
						ok = 0;
						break;
					}
					rows = grown;
				}
				rows[count++] = (IRect) {y, crossings[k], y + 1, crossings[k + 1]};
			}
		}
	}
	for (int i = 0; edges != NULL && i < n; i++)
		free(edges[i].leftmost);
	free(edges);
	free(crossings);
	if (!ok) {
		free(rows);
		return 0;
	}
	*out = rows;
	*outCount = count;
	return 1;
}

// Combines the polygon (see polygonRows) into the region with the exclusive or: where a shape is drawn twice nothing is
// left, as the outlines of a region that is defined with OpenRgn combine.
__attribute__((visibility("hidden")))
void QDRegionXorPolygon(RgnHandle acc, const Point *pts, int n) {
	if (acc == NULL)
		return;
	IRect *rows;
	int32_t rowCount;
	if (!polygonRows(pts, n, &rows, &rowCount) || rowCount == 0) {
		free(rows);
		return;
	}
	IRect *shape = NULL;
	int32_t shapeCount = 0;
	RegionBlock *a = *handleOf(acc);
	IRect *result = NULL;
	int32_t resultCount = 0;
	if (combine(rows, rowCount, NULL, 0, OpUnion, &shape, &shapeCount) &&
			combine(listOf(a)->rects, listOf(a)->count, shape, shapeCount, OpXor, &result, &resultCount))
		store(acc, result, resultCount);
	free(rows);
	free(shape);
	free(result);
}

// The distance of v from the source's start, scaled and rounded to the nearest, halves away from zero.
// Makes the region from the spans of its rows (the shapes of ovals, round rectangles and arcs): row i, at the vertical position
// top + i, covers runs[i][0] up to but not including runs[i][1] and the same of runs[i][2], runs[i][3]; a span is empty when its end
// is not after its start. Rows that follow each other with the same spans are one band of the region.
void QDRegionSetRows(RgnHandle rgn, int top, int rows, const int (*runs)[4]) {
	IRect *rects = rows > 0 ? malloc((size_t) rows * 2 * sizeof(IRect)) : NULL;
	int32_t count = 0, previous = 0;   // the rectangles of the previous row are the last `previous` ones
	int previousRow = -2;
	for (int i = 0; rects && i < rows; i++) {
		int n = 0, start[2], end[2];
		for (int k = 0; k < 2; k++)
			if (runs[i][2 * k + 1] > runs[i][2 * k]) {
				start[n] = runs[i][2 * k];
				end[n] = runs[i][2 * k + 1];
				n++;
			}
		if (n == 0)
			continue;
		int same = previousRow == i - 1 && previous == n;
		for (int k = 0; same && k < n; k++)
			same = rects[count - n + k].left == start[k] && rects[count - n + k].right == end[k];
		if (same) {
			for (int k = 0; k < n; k++)
				rects[count - n + k].bottom = top + i + 1;
		} else {
			for (int k = 0; k < n; k++) {
				rects[count].top = top + i;
				rects[count].bottom = top + i + 1;
				rects[count].left = start[k];
				rects[count].right = end[k];
				count++;
			}
		}
		previous = n;
		previousRow = i;
	}
	if (rows > 0 && !rects)
		return;
	store(rgn, rects, count);
	free(rects);
}

static int32_t scaled(int32_t v, int32_t from, int32_t srcSize, int32_t dstSize) {
	int64_t num = (int64_t) (v - from) * dstSize;
	int64_t half = srcSize / 2;
	int64_t q = num >= 0 ? (num + half) / srcSize : -((-num + half) / srcSize);
	return (int32_t) q;
}

// QUIRK: a source rectangle without width or height maps every coordinate of that axis to the destination's
// start. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (tier 2): MapPt from an empty
// rectangle to 0,0,10,10 leaves a point of 5,5 at 0,0. Test: tests/src/qd_region_define.c
// (quirk_map_from_an_empty_rectangle)
static void mapAxis(short *v, short srcLo, short srcHi, short dstLo, short dstHi) {
	if (srcHi == srcLo)
		*v = dstLo;
	else
		*v = clampShort((int32_t) dstLo + scaled(*v, srcLo, srcHi - srcLo, dstHi - dstLo));
}

void MapPt(Point *pt, const Rect *srcRect, const Rect *dstRect) {
	if (pt == NULL || srcRect == NULL || dstRect == NULL)
		return;
	mapAxis(&pt->h, srcRect->left, srcRect->right, dstRect->left, dstRect->right);
	mapAxis(&pt->v, srcRect->top, srcRect->bottom, dstRect->top, dstRect->bottom);
}

void MapRect(Rect *r, const Rect *srcRect, const Rect *dstRect) {
	if (r == NULL || srcRect == NULL || dstRect == NULL)
		return;
	Point topLeft = {r->top, r->left}, bottomRight = {r->bottom, r->right};
	MapPt(&topLeft, srcRect, dstRect);
	MapPt(&bottomRight, srcRect, dstRect);
	r->top = topLeft.v;
	r->left = topLeft.h;
	r->bottom = bottomRight.v;
	r->right = bottomRight.h;
}

// QUIRK: ScalePt takes the size the result keeps at least one for a positive one, and gives 0 for a size of 0 or
// less. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (tier 2): scaling 1 by 3/7 gives 1,
// scaling -3 by 6/4 gives 0. A source rectangle without width or height leaves the axis as it was.
// Test: tests/src/qd_region_define.c (quirk_scale_pt_keeps_a_positive_size)
static void scaleAxis(short *v, short srcSize, short dstSize) {
	if (*v <= 0) {
		*v = 0;
		return;
	}
	if (srcSize == 0)
		return;
	int64_t num = (int64_t) *v * dstSize;
	int64_t q = (num + srcSize / 2) / srcSize;
	*v = clampShort((int32_t) (q < 1 ? 1 : q));
}

void ScalePt(Point *pt, const Rect *srcRect, const Rect *dstRect) {
	if (pt == NULL || srcRect == NULL || dstRect == NULL)
		return;
	scaleAxis(&pt->h, (short) (srcRect->right - srcRect->left), (short) (dstRect->right - dstRect->left));
	scaleAxis(&pt->v, (short) (srcRect->bottom - srcRect->top), (short) (dstRect->bottom - dstRect->top));
}

// Maps every edge of the region's rectangles; rectangles that end up without area vanish.
void MapRgn(RgnHandle rgn, const Rect *srcRect, const Rect *dstRect) {
	if (rgn == NULL || srcRect == NULL || dstRect == NULL)
		return;
	RegionBlock *block = *handleOf(rgn);
	int32_t count = listOf(block)->count;
	if (count == 0)
		return;
	IRect *mapped = malloc((size_t) count * sizeof(IRect));
	if (mapped == NULL)
		return;
	int32_t kept = 0;
	for (int32_t i = 0; i < count; i++) {
		const IRect from = listOf(block)->rects[i];
		Rect r = {clampShort(from.top), clampShort(from.left), clampShort(from.bottom), clampShort(from.right)};
		MapRect(&r, srcRect, dstRect);
		if (r.right > r.left && r.bottom > r.top)
			mapped[kept++] = (IRect) {r.top, r.left, r.bottom, r.right};
	}
	IRect *canonical = NULL;
	int32_t canonicalCount = 0;
	if (combine(mapped, kept, NULL, 0, OpUnion, &canonical, &canonicalCount))
		store(rgn, canonical, canonicalCount);
	free(mapped);
	free(canonical);
}

// The set bits of a one bit per pixel BitMap are the area. The bits to the right of the bounds are ignored.
OSErr BitMapToRegion(RgnHandle region, const BitMap *bMap) {
	if (region == NULL || bMap == NULL)
		return paramErr;
#ifndef __LP64__
	if ((bMap->rowBytes & 0x8000) != 0) {
		// A pixel map is a BitMap when it is one bit deep (Inside Macintosh: Imaging With QuickDraw, "BitMapToRegion"). A deeper one
		// is refused with pixmapTooDeepErr in the Classic environment, whose programs are written against that documentation.
		// QUIRK: in 32-bit code of Mac OS X a pixel map deeper than one bit (a depth of 0 included) is refused with paramErr (-50),
		// not with pixmapTooDeepErr; one bit deep is accepted; in 64-bit code the flag is ignored. Not documented. Evidence:
		// black-box observation on Mac OS X 10.14.4 (i386 and x86_64, tier 2), vd-upstream/mac-probes/g8/bm2rgn.py (result in
		// bm2rgn.148.txt: depth 1 gives 0, depths 0, 2, 4, 8, 16 and 32 give -50).
		// Test: tests/src/qd_region_define.c (quirk_bitmap_to_region_arguments), tests/ppc-appservices/qdb2r.c (the classic answer)
		if (((const PixMap *) bMap)->pixelSize != 1)
			return _QDIsClassicEnvironment() ? (OSErr) -148 : paramErr;
	}
#endif
	SetEmptyRgn(region);
	int32_t rowBytes = bMap->rowBytes & 0x3FFF;
	int32_t width = bMap->bounds.right - bMap->bounds.left, height = bMap->bounds.bottom - bMap->bounds.top;
	if (rowBytes == 0 || width <= 0 || height <= 0 || bMap->baseAddr == NULL)
		return noErr;
	if (width > rowBytes * 8)
		width = rowBytes * 8;
	IRect *rows = NULL;
	int32_t count = 0, capacity = 0;
	for (int32_t y = 0; y < height; y++) {
		const unsigned char *row = (const unsigned char *) bMap->baseAddr + (size_t) y * rowBytes;
		int32_t x = 0;
		while (x < width) {
			while (x < width && !((row[x >> 3] >> (7 - (x & 7))) & 1))
				x++;
			int32_t start = x;
			while (x < width && ((row[x >> 3] >> (7 - (x & 7))) & 1))
				x++;
			if (x > start) {
				if (count == capacity) {
					capacity = capacity ? capacity * 2 : 64;
					IRect *grown = realloc(rows, (size_t) capacity * sizeof(IRect));
					if (grown == NULL) {
						free(rows);
						return memFullErr;
					}
					rows = grown;
				}
				rows[count++] = (IRect) {bMap->bounds.top + y, bMap->bounds.left + start,
					bMap->bounds.top + y + 1, bMap->bounds.left + x};
			}
		}
	}
	IRect *canonical = NULL;
	int32_t canonicalCount = 0;
	OSErr result = noErr;
	if (combine(rows, count, NULL, 0, OpUnion, &canonical, &canonicalCount))
		store(region, canonical, canonicalCount);
	else
		result = memFullErr;
	free(rows);
	free(canonical);
	return result;
}

Boolean EqualPt(Point a, Point b) {
	return a.h == b.h && a.v == b.v;
}

void Pt2Rect(Point pt1, Point pt2, Rect *dstRect) {
	dstRect->top = pt1.v < pt2.v ? pt1.v : pt2.v;
	dstRect->left = pt1.h < pt2.h ? pt1.h : pt2.h;
	dstRect->bottom = pt1.v > pt2.v ? pt1.v : pt2.v;
	dstRect->right = pt1.h > pt2.h ? pt1.h : pt2.h;
}
