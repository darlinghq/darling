/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The classic QuickDraw region data, as programs keep it in resources, in picture opcodes and in handles of their own:
// a 10-byte header (rgnSize, then rgnBBox as top, left, bottom, right), and, when rgnSize is more than 10, scan lines. Every
// number is a 16-bit big-endian value, whatever the host is. A scan line is its vertical coordinate followed by the
// horizontal coordinates at which the area toggles between inside and outside compared with the line above, ended by 0x7FFF;
// the data ends with a 0x7FFF where a line's vertical coordinate would be. A region of rgnSize 10 is the rectangle rgnBBox
// (empty when the rectangle is).
//
// Evidence (AGENTS.md section 3, tiers 1 and 2): Inside Macintosh vol. I (QuickDraw, "Regions") documents the header and the
// rectangle form and leaves the rest private; the scan-line body is described in third-party write-ups of the QuickDraw
// region format and in the region data that classic programs carry in their resources (observed black-box: a region resource
// of a PowerPC game demo and its octagon-shaped area) and in picture region opcodes. Not from Apple's released QuickDraw
// source. Tests: tests/src/qd_classic_region.c (decoder) and tests/m68k-classic/rgn1 (through the Toolbox).
#ifndef QD_CLASSIC_REGION_H
#define QD_CLASSIC_REGION_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct QDClassicRect {
	int32_t top, left, bottom, right;
};

static inline int32_t qdClassicS16(const uint8_t *p)
{
	return (int16_t) (uint16_t) ((p[0] << 8) | p[1]);
}

// Decodes size bytes of region data into the rectangles of its area, in horizontal bands from top to bottom and from
// left to right within a band. On success returns 0 and gives a malloc'd array (NULL when there are none) and its length; a
// size below 10, an inconsistent or truncated body or a lack of memory gives -1 and no array.
static inline int QDClassicRegionDecode(const uint8_t *data, size_t size, struct QDClassicRect **rectsOut, int32_t *countOut)
{
	struct QDClassicRect *rects = NULL;
	int32_t count = 0, capacity = 0;
	int32_t *edges = NULL;   // the horizontal coordinates that bound the inside spans of the current line, sorted
	int32_t edgeCount = 0, edgeCapacity = 0;
	int ok = 0;
	*rectsOut = NULL;
	*countOut = 0;
	if (size < 10)
		return -1;
	uint32_t declared = (uint32_t) (data[0] << 8 | data[1]);
	if (declared < 10 || declared > size)
		declared = declared < 10 ? 10 : (uint32_t) size;
	if (declared == 10) {
		struct QDClassicRect r = { qdClassicS16(data + 2), qdClassicS16(data + 4), qdClassicS16(data + 6), qdClassicS16(data + 8) };
		if (r.right > r.left && r.bottom > r.top) {
			rects = malloc(sizeof *rects);
			if (!rects)
				return -1;
			rects[0] = r;
			count = 1;
		}
		*rectsOut = rects;
		*countOut = count;
		return 0;
	}
	size_t pos = 10;
	int32_t top = 0;
	int haveTop = 0;
	for (;;) {
		if (pos + 2 > declared)
			goto done;   // truncated: no terminator
		int32_t v = qdClassicS16(data + pos);
		pos += 2;
		if (v == 0x7FFF)
			break;
		// The band above this line is complete
		if (haveTop) {
			if (v < top)
				goto done;
			if (v > top)
				for (int32_t i = 0; i + 1 < edgeCount; i += 2) {
					if (count == capacity) {
						int32_t grown = capacity ? capacity * 2 : 16;
						struct QDClassicRect *bigger = realloc(rects, (size_t) grown * sizeof *rects);
						if (!bigger)
							goto done;
						rects = bigger;
						capacity = grown;
					}
					rects[count++] = (struct QDClassicRect) { top, edges[i], v, edges[i + 1] };
				}
		}
		top = v;
		haveTop = 1;
		// The toggles of the line
		for (;;) {
			if (pos + 2 > declared)
				goto done;
			int32_t h = qdClassicS16(data + pos);
			pos += 2;
			if (h == 0x7FFF)
				break;
			int32_t at = 0;
			while (at < edgeCount && edges[at] < h)
				at++;
			if (at < edgeCount && edges[at] == h) {
				memmove(edges + at, edges + at + 1, (size_t) (edgeCount - at - 1) * sizeof *edges);
				edgeCount--;
			} else {
				if (edgeCount == edgeCapacity) {
					int32_t grown = edgeCapacity ? edgeCapacity * 2 : 16;
					int32_t *bigger = realloc(edges, (size_t) grown * sizeof *edges);
					if (!bigger)
						goto done;
					edges = bigger;
					edgeCapacity = grown;
				}
				memmove(edges + at + 1, edges + at, (size_t) (edgeCount - at) * sizeof *edges);
				edges[at] = h;
				edgeCount++;
			}
		}
	}
	// Every span has to be closed by the last line
	ok = edgeCount == 0;
done:
	free(edges);
	if (!ok) {
		free(rects);
		return -1;
	}
	*rectsOut = rects;
	*countOut = count;
	return 0;
}

#endif
