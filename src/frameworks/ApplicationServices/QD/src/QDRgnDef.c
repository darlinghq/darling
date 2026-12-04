/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Defining a region by drawing (OpenRgn, CloseRgn). Between the two calls the drawing calls of the port that was
// current at OpenRgn draw nothing: the outlines of what they would draw are collected, and CloseRgn returns the area
// they enclose. The outlines combine with the exclusive or, so a shape that is drawn twice leaves nothing. Rectangles
// and regions contribute their shape when they are framed (FrameRect, FrameRgn); lines (LineTo, Line) make a polygon when
// they end where they started. The pen size and whether the pen is
// hidden make no difference. Reference: Inside Macintosh: Imaging With QuickDraw, "Regions", and black-box observation
// on Mac OS X 10.14.4 (tier 2), see tests/src/qd_region_define.c. Not provided: ovals, rounded rectangles and arcs,
// which this QuickDraw does not draw either.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <stdlib.h>

QD_HIDDEN void QDRegionXorPolygon(RgnHandle acc, const Point *pts, int n);

struct QDRegionRecording {
	RgnHandle area;  // what has been enclosed so far
	Point *path;     // the corners of the polygon that the lines drawn since the last MoveTo make
	int pathCount, pathCapacity;
};

// QUIRK: a polygon of lines only counts when its last line ends where its first began; an open path adds nothing.
// Observed black-box on Mac OS X 10.14.4 (i386, tier 2). Test: tests/src/qd_region_define.c (quirk_open_path_is_empty)
static void closePath(struct QDRegionRecording *rec)
{
	if (rec->pathCount >= 4 && rec->path[0].h == rec->path[rec->pathCount - 1].h && rec->path[0].v == rec->path[rec->pathCount - 1].v)
		QDRegionXorPolygon(rec->area, rec->path, rec->pathCount - 1);
	rec->pathCount = 0;
}

static void freeRecording(struct QDRegionRecording *rec)
{
	if (rec->area)
		DisposeRgn(rec->area);
	free(rec->path);
	free(rec);
}

void QDRgnDefDispose(struct QDPort *port)
{
	if (port->rgnDef)
		freeRecording(port->rgnDef);
	port->rgnDef = NULL;
}

void OpenRgn(void)
{
	struct QDPort *p = QDPortCurrent();
	if (!p)
		return;
	// A region that is still being defined in the port is given up.
	QDRgnDefDispose(p);
	struct QDRegionRecording *rec = calloc(1, sizeof(*rec));
	if (rec)
		rec->area = NewRgn();
	if (!rec || !rec->area) {
		if (rec)
			free(rec);
		gQDError = cNoMemErr;
		return;
	}
	p->rgnDef = rec;
	gQDError = noErr;
}

// Ends the definition and puts the area into dstRgn, which has to exist. Without an OpenRgn in the current port this
// does nothing.
void CloseRgn(RgnHandle dstRgn)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !p->rgnDef)
		return;
	struct QDRegionRecording *rec = p->rgnDef;
	closePath(rec);
	if (dstRgn)
		CopyRgn(rec->area, dstRgn);
	QDRgnDefDispose(p);
}

void QDRgnDefRect(struct QDPort *p, const Rect *r)
{
	struct QDRegionRecording *rec = p->rgnDef;
	if (!r || r->right <= r->left || r->bottom <= r->top)
		return;
	RgnHandle shape = NewRgn();
	if (!shape)
		return;
	RectRgn(shape, r);
	XorRgn(rec->area, shape, rec->area);
	DisposeRgn(shape);
}

void QDRgnDefRgn(struct QDPort *p, RgnHandle rgn)
{
	if (rgn)
		XorRgn(p->rgnDef->area, rgn, p->rgnDef->area);
}

// A line from one pen location to the next, as part of the polygon that is being made.
void QDRgnDefLine(struct QDPort *p, Point from, Point to)
{
	struct QDRegionRecording *rec = p->rgnDef;
	if (rec->pathCount > 0 && (rec->path[rec->pathCount - 1].h != from.h || rec->path[rec->pathCount - 1].v != from.v))
		closePath(rec); // the pen was moved without a MoveTo: a new polygon
	if (rec->pathCount + 2 > rec->pathCapacity) {
		int capacity = rec->pathCapacity ? rec->pathCapacity * 2 : 16;
		Point *grown = realloc(rec->path, (size_t) capacity * sizeof(Point));
		if (!grown) {
			gQDError = cNoMemErr;
			return;
		}
		rec->path = grown;
		rec->pathCapacity = capacity;
	}
	if (rec->pathCount == 0)
		rec->path[rec->pathCount++] = from;
	rec->path[rec->pathCount++] = to;
}

// The area of a polygon that was framed while the region is defined joins the region (exclusive or), whether or not the
// polygon ends where it began.
void QDRgnDefPolygon(struct QDPort *p, const Point *pts, int n)
{
	QDRegionXorPolygon(p->rgnDef->area, pts, n);
}

// The pen moved without drawing: the polygon so far is complete.
void QDRgnDefMove(struct QDPort *p)
{
	closePath(p->rgnDef);
}

#endif /* !__LP64__ */
