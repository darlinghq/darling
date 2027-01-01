/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw utilities that work on plain memory (32-bit only, as on macOS): PackBits and UnpackBits (the run-length
// coding of Technical Note 1023), the bit image calls SeedFill and CalcMask, GetMaskTable, CopyPixMap and
// SetPortBits. Reference: Inside Macintosh: Imaging With QuickDraw ("Calculating Masks", "Bit Images") and the
// QuickDraw Reference (Carbon); the observed behavior marked QUIRK comes from probes on Mac OS X 10.14.4 (i386, tier
// 2), see tests/src/qd_utilities.c.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// StuffHex: the hexadecimal digits of the string, two for each byte, are stored at thingPtr (the digits 0 to 9, A to F and a to f; any other
// character is skipped, and so is a last digit that has no partner). Reference: Inside Macintosh volume I, QuickDraw (StuffHex).
void StuffHex(void *thingPtr, ConstStr255Param s)
{
	unsigned char *out = thingPtr;
	int high = -1;
	if (!thingPtr || !s)
		return;
	for (int i = 1; i <= s[0]; i++) {
		int c = s[i], digit;
		if (c >= '0' && c <= '9')
			digit = c - '0';
		else if (c >= 'A' && c <= 'F')
			digit = c - 'A' + 10;
		else if (c >= 'a' && c <= 'f')
			digit = c - 'a' + 10;
		else
			continue;
		if (high < 0) {
			high = digit;
		} else {
			*out++ = (unsigned char) (high << 4 | digit);
			high = -1;
		}
	}
}

// ---------------------------------------------------------------- PackBits, UnpackBits

// Packs srcBytes bytes: runs of three or more equal bytes become a run record (1 - n, byte), at most 128 long; anything
// else goes into literal records (n - 1, bytes), at most 128 long. Both pointers advance past what was read and written.
// QUIRK: a run of exactly two equal bytes is kept inside the literal record, also when it is the whole input or the
// remainder of a longer run that was cut at 128. Observed on macOS 10.14.4 (tier 2), probes pa1.c, pa2.c and pa3.c.
// Test: qd_utilities (test_packbits)
void PackBits(Ptr *srcPtr, Ptr *dstPtr, short srcBytes)
{
	if (!srcPtr || !dstPtr || !*srcPtr || !*dstPtr)
		return;
	const uint8_t *s = (const uint8_t *) *srcPtr;
	uint8_t *d = (uint8_t *) *dstPtr;
	long left = srcBytes;
	while (left > 0) {
		long run = 1;
		while (run < left && s[run] == s[0])
			run++;
		if (run >= 3) {
			long n = run > 128 ? 128 : run;
			*d++ = (uint8_t) (1 - n);
			*d++ = s[0];
			s += n;
			left -= n;
			continue;
		}
		// a literal record ends at 128 bytes, at the end of the input or before the next run of three
		long n = 1;
		while (n < 128 && n < left) {
			if (n + 2 < left && s[n] == s[n + 1] && s[n] == s[n + 2])
				break;
			n++;
		}
		*d++ = (uint8_t) (n - 1);
		memcpy(d, s, (size_t) n);
		d += n;
		s += n;
		left -= n;
	}
	*srcPtr = (Ptr) s;
	*dstPtr = (Ptr) d;
}

// Unpacks until dstBytes bytes are written; a record that does not fit is cut, and only the bytes it used are consumed.
// QUIRK: the flag byte 0x80 is a run of 129 bytes, not a no-operation. Observed on macOS 10.14.4 (tier 2), probe pa3.c.
// Test: qd_utilities (test_packbits)
void UnpackBits(Ptr *srcPtr, Ptr *dstPtr, short dstBytes)
{
	if (!srcPtr || !dstPtr || !*srcPtr || !*dstPtr)
		return;
	const uint8_t *s = (const uint8_t *) *srcPtr;
	uint8_t *d = (uint8_t *) *dstPtr;
	long left = dstBytes;
	while (left > 0) {
		int8_t flag = (int8_t) *s++;
		if (flag >= 0) {
			long n = (long) flag + 1;
			if (n > left)
				n = left;
			memcpy(d, s, (size_t) n);
			s += n;
			d += n;
			left -= n;
		} else {
			long n = 1 - (long) flag;
			if (n > left)
				n = left;
			memset(d, *s++, (size_t) n);
			d += n;
			left -= n;
		}
	}
	*srcPtr = (Ptr) s;
	*dstPtr = (Ptr) d;
}

// ---------------------------------------------------------------- GetMaskTable

// The bit mask table: the left-aligned masks of 0..16 bits, the right-aligned masks of 15..0 bits, and the single bit
// masks, as 16-bit words in the byte order of the system. Only these first 96 bytes were observed to hold data.
// QUIRK: the table has no documented layout; this is what a probe on macOS 10.14.4 (tier 2) read (probes pa1.c, pa2.c).
// Test: qd_utilities (test_mask_table)
static const uint8_t kMaskTable[128] = {
	0x00, 0x00, 0x00, 0x80, 0x00, 0xc0, 0x00, 0xe0, 0x00, 0xf0, 0x00, 0xf8, 0x00, 0xfc, 0x00, 0xfe,
	0x00, 0xff, 0x80, 0xff, 0xc0, 0xff, 0xe0, 0xff, 0xf0, 0xff, 0xf8, 0xff, 0xfc, 0xff, 0xfe, 0xff,
	0xff, 0xff, 0xff, 0x7f, 0xff, 0x3f, 0xff, 0x1f, 0xff, 0x0f, 0xff, 0x07, 0xff, 0x03, 0xff, 0x01,
	0xff, 0x00, 0x7f, 0x00, 0x3f, 0x00, 0x1f, 0x00, 0x0f, 0x00, 0x07, 0x00, 0x03, 0x00, 0x01, 0x00,
	0x00, 0x80, 0x00, 0x40, 0x00, 0x20, 0x00, 0x10, 0x00, 0x08, 0x00, 0x04, 0x00, 0x02, 0x00, 0x01,
	0x80, 0x00, 0x40, 0x00, 0x20, 0x00, 0x10, 0x00, 0x08, 0x00, 0x04, 0x00, 0x02, 0x00, 0x01, 0x00,
};

Ptr GetMaskTable(void)
{
	return (Ptr) kMaskTable;
}

// ---------------------------------------------------------------- SeedFill, CalcMask

static int bit_at(const uint8_t *img, int rowBytes, int x, int y)
{
	return (img[y * rowBytes + (x >> 3)] >> (7 - (x & 7))) & 1;
}

// Flood fill of the clear pixels (four-connected) of an image of width x height pixels from the pixels on the stack
// seeds; reached[] gets one byte per pixel.
static void flood(const uint8_t *img, int rowBytes, int width, int height, uint8_t *reached, int *stack, int sp)
{
	while (sp > 0) {
		int at = stack[--sp], x = at % width, y = at / width;
		static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
		for (int k = 0; k < 4; k++) {
			int nx = x + dx[k], ny = y + dy[k];
			if (nx < 0 || ny < 0 || nx >= width || ny >= height)
				continue;
			int i = ny * width + nx;
			if (reached[i] || bit_at(img, rowBytes, nx, ny))
				continue;
			reached[i] = 1;
			stack[sp++] = i;
		}
	}
}

static void store_mask(void *dstPtr, short dstRow, short height, int width, const uint8_t *set)
{
	uint8_t *d = dstPtr;
	for (int y = 0; y < height; y++) {
		memset(d + (size_t) y * dstRow, 0, (size_t) dstRow);
		for (int x = 0; x < width && (x >> 3) < dstRow; x++)
			if (set[y * width + x])
				d[(size_t) y * dstRow + (x >> 3)] |= (uint8_t) (0x80 >> (x & 7));
	}
}

// The clear pixels of the image that can be reached from the seed pixel without crossing a set pixel (four-connected)
// become set in the destination, which is cleared otherwise. A seed on a set pixel gives an empty result. The image is
// words 16-bit words wide and height rows high with srcRow and dstRow bytes per row; the destination is written over
// dstRow bytes of each row. Reference: Imaging With QuickDraw. The connectivity and the clearing were observed on
// macOS 10.14.4 (probes pa1.c, pa2.c), test qd_utilities (test_seed_fill).
void SeedFill(const void *srcPtr, void *dstPtr, short srcRow, short dstRow, short height, short words, short seedH, short seedV)
{
	int width = words * 16;
	if (!srcPtr || !dstPtr || height <= 0 || width <= 0 || srcRow <= 0 || dstRow <= 0)
		return;
	size_t n = (size_t) width * height;
	uint8_t *reached = calloc(n, 1);
	int *stack = malloc(n * sizeof(int));
	if (!reached || !stack) {
		free(reached);
		free(stack);
		return;
	}
	if (seedH >= 0 && seedH < width && seedV >= 0 && seedV < height && !bit_at(srcPtr, srcRow, seedH, seedV)) {
		reached[seedV * width + seedH] = 1;
		stack[0] = seedV * width + seedH;
		flood(srcPtr, srcRow, width, height, reached, stack, 1);
	}
	store_mask(dstPtr, dstRow, height, width, reached);
	free(reached);
	free(stack);
}

// Set pixels of the result: every pixel that cannot be reached from the edge of the image through clear pixels, that is
// the shape and the area it encloses. Observed on macOS 10.14.4: reachability is four-connected, so a diagonal gap in
// an outline keeps the inside closed; rows are written over dstRow bytes (probes pa1.c, pa2.c), test qd_utilities
// (test_seed_fill).
void CalcMask(const void *srcPtr, void *dstPtr, short srcRow, short dstRow, short height, short words)
{
	int width = words * 16;
	if (!srcPtr || !dstPtr || height <= 0 || width <= 0 || srcRow <= 0 || dstRow <= 0)
		return;
	size_t n = (size_t) width * height;
	uint8_t *reached = calloc(n, 1);
	int *stack = malloc(n * sizeof(int));
	if (!reached || !stack) {
		free(reached);
		free(stack);
		return;
	}
	int sp = 0;
	for (int y = 0; y < height; y++)
		for (int x = 0; x < width; x++)
			if ((x == 0 || y == 0 || x == width - 1 || y == height - 1) && !bit_at(srcPtr, srcRow, x, y) && !reached[y * width + x]) {
				reached[y * width + x] = 1;
				stack[sp++] = y * width + x;
			}
	flood(srcPtr, srcRow, width, height, reached, stack, sp);
	for (size_t i = 0; i < n; i++)
		reached[i] = !reached[i];
	store_mask(dstPtr, dstRow, height, width, reached);
	free(reached);
	free(stack);
}

// ---------------------------------------------------------------- CopyPixMap, SetPortBits

// Copies the fields of the pixel map and gives the destination a copy of the color table (a new handle; the old table
// of the destination is disposed of). The destination's pixel map extension is its own. Observed on macOS 10.14.4
// (probe pb1.c), test qd_utilities (test_copy_pixmap).
void CopyPixMap(PixMapHandle srcPM, PixMapHandle dstPM)
{
	if (!srcPM || !*srcPM || !dstPM || !*dstPM || srcPM == dstPM)
		return;
	CTabHandle old = (*dstPM)->pmTable, copy = NULL;
	void *ext = (*dstPM)->pmExt;
	CTabHandle t = (*srcPM)->pmTable;
	if (t && *t) {
		long size = GetHandleSize((Handle) t);
		copy = (CTabHandle) _RecordNewMMHandle(size > 0 ? (size_t) size : 0);
		if (!copy) {
			gQDError = cNoMemErr;
			return;
		}
		memcpy(*copy, *t, (size_t) size);
	}
	**dstPM = **srcPM;
	(*dstPM)->pmExt = ext;
	(*dstPM)->pmTable = copy;
	if (old)
		DisposeCTable(old);
}

// A GrafPort the program opened (OpenPort) draws into the given bit map from here on (Imaging With QuickDraw, "SetPortBits"): this is how a
// program draws into an offscreen bit image, for one a mask for CopyMask.
// QUIRK: on a color port SetPortBits changes nothing: the port keeps its own pixels and bounds, and drawing does not reach the bit map.
// Observed on macOS 10.14.4 (tier 2), probe pb1.c.
// Test: qd_utilities (test_set_port_bits), qd_set_port_bits
void SetPortBits(const BitMap *bm)
{
	if (bm)
		QDCallerPortSetBits(bm);
}


// ---------------------------------------------------------------- Random

// The seed of Random, qd.randSeed. It starts at 1, and the generator is the "minimal standard" one: the next seed is the
// seed times 16807 modulo 2^31 - 1, taken as an unsigned number, and the result is the low 16 bits of that seed, with
// -32768 given as 0. A seed of 0 or 2^31 - 1 stays where it is and gives 0.
// Evidence: Inside Macintosh: Imaging With QuickDraw (Random); black-box observation on Mac OS X 10.14.4 (i386) (tier
// 2) for the start value, the seeds that are not below 2^31 and the -32768 result. Test: tests/src/carbon_random_hsl_encoding.c
static uint32_t g_randSeed = 1;

short Random(void)
{
	g_randSeed = (uint32_t) (((uint64_t) g_randSeed * 16807u) % 2147483647u);

	short r = (short) (g_randSeed & 0xFFFF);

	return r == -32768 ? 0 : r;
}

long GetQDGlobalsRandomSeed(void)
{
	return (long) g_randSeed;
}

void SetQDGlobalsRandomSeed(long seed)
{
	g_randSeed = (uint32_t) seed;
}

#endif
