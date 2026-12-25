/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw polygons (32-bit only, as on macOS): OpenPoly and ClosePoly record the lines that the current port draws
// into a Polygon record (a size, the bounding rectangle and the end points of the lines) in a Memory Manager handle,
// FramePoly, PaintPoly, ErasePoly, InvertPoly and FillPoly draw it, OffsetPoly, MapPoly and KillPoly are the utilities.
// Reference: Inside Macintosh: Imaging With QuickDraw, "Polygons", the QuickDraw Reference (Carbon, deprecated section)
// and black-box observation on Mac OS X 10.14.4 (i386, tier 2), see tests/src/qd_polygons.c.
//
// The filled verbs make the polygon into a region (the area that the closed outline encloses, as the lines of a region
// that is defined with OpenRgn do) and draw that with StdRgn. The outline is drawn with the port's pen, with StdLine.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <stdlib.h>

QD_HIDDEN void QDRegionXorPolygon(RgnHandle acc, const Point *pts, int n);
QD_HIDDEN void QDRgnDefPolygon(struct QDPort *port, const Point *pts, int n);
void StdLine(Point newPt);
void StdRgn(SInt8 verb, RgnHandle rgn);

// A polygon holds at most as many points as its 16-bit size allows (the documentation says 64 KB; the size field is a
// signed short, so what is recorded beyond 32767 bytes is dropped).
enum { kPolyHeader = 10, kPolyMaxSize = 32767, kPolyPointSize = 4 };

struct QDPolyRecording {
	PolyHandle poly;   // the handle that OpenPoly returned
	int count;         // the points recorded so far
};

enum { kVerbFrame = 0, kVerbPaint = 1, kVerbErase = 2, kVerbInvert = 3, kVerbFill = 4 };

static int pointCount(PolyHandle poly)
{
	return poly && *poly ? ((*poly)->polySize - kPolyHeader) / kPolyPointSize : 0;
}

static void computeBounds(PolyHandle poly)
{
	int n = pointCount(poly);
	Rect *b = &(*poly)->polyBBox;
	if (n <= 0) {
		SetRect(b, 0, 0, 0, 0);
		return;
	}
	const Point *pts = (*poly)->polyPoints;
	b->top = b->bottom = pts[0].v;
	b->left = b->right = pts[0].h;
	for (int i = 1; i < n; i++) {
		if (pts[i].v < b->top) b->top = pts[i].v;
		if (pts[i].v > b->bottom) b->bottom = pts[i].v;
		if (pts[i].h < b->left) b->left = pts[i].h;
		if (pts[i].h > b->right) b->right = pts[i].h;
	}
}

// ---------------------------------------------------------------- defining a polygon

void QDPolyDefDispose(struct QDPort *port)
{
	if (port->polyDef) {
		if (port->polyDef->poly)
			DisposeHandle((Handle) port->polyDef->poly);
		free(port->polyDef);
	}
	port->polyDef = NULL;
}

static Boolean appendPoint(struct QDPolyRecording *rec, Point pt)
{
	long size = (*rec->poly)->polySize;
	if (size + kPolyPointSize > kPolyMaxSize)
		return false;
	SetHandleSize((Handle) rec->poly, size + kPolyPointSize);
	if (MemError() != noErr)
		return false;
	(*rec->poly)->polyPoints[rec->count++] = pt;
	(*rec->poly)->polySize = (short) (size + kPolyPointSize);
	return true;
}

// A line that the pen draws while the polygon is open: the first one starts the polygon at the pen's old location,
// every one adds its end point. Moving the pen without drawing adds nothing, so the polygon continues from the
// last end point whatever the pen did in between (observed on Mac OS X 10.14.4, tier 2: a MoveTo between two lines
// leaves the polygon one connected path). Test: tests/src/qd_polygons.c (polygon_moveto_is_not_recorded)
void QDPolyDefLine(struct QDPort *port, Point from, Point to)
{
	struct QDPolyRecording *rec = port->polyDef;
	if (rec->count == 0 && !appendPoint(rec, from))
		return;
	if (!appendPoint(rec, to))
		gQDError = cNoMemErr;
}

// Starts saving the lines of the current port. The pen is hidden for as long as the polygon is open (ClosePoly shows it
// again), so that the lines are not drawn. A polygon that is still open in the port is given up.
PolyHandle OpenPoly(void)
{
	struct QDPort *p = QDPortCurrent();
	if (!p)
		return NULL;
	QDPolyDefDispose(p);
	struct QDPolyRecording *rec = calloc(1, sizeof(*rec));
	if (!rec) {
		gQDError = cNoMemErr;
		return NULL;
	}
	// the program reads the polygon's handle (polySize, polyBBox, polyPoints): it is made where the program can reach it
	rec->poly = (PolyHandle) _RecordNewMMHandle(kPolyHeader);
	if (!rec->poly) {
		free(rec);
		gQDError = cNoMemErr;
		return NULL;
	}
	(*rec->poly)->polySize = kPolyHeader;
	p->polyDef = rec;
	HidePen();
	gQDError = noErr;
	return rec->poly;
}

// Ends the definition and works out the bounding rectangle, which holds the smallest and largest coordinates of the
// points (not enlarged by the pen). Without an OpenPoly in the current port this does nothing.
void ClosePoly(void)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !p->polyDef)
		return;
	PolyHandle poly = p->polyDef->poly;
	free(p->polyDef);
	p->polyDef = NULL;
	computeBounds(poly);
	SetHandleSize((Handle) poly, (*poly)->polySize);
	ShowPen();
}

void KillPoly(PolyHandle poly)
{
	if (poly)
		DisposeHandle((Handle) poly);
}

// ---------------------------------------------------------------- utilities

void OffsetPoly(PolyHandle poly, short dh, short dv)
{
	int n = pointCount(poly);
	if (n <= 0)
		return;
	for (int i = 0; i < n; i++) {
		(*poly)->polyPoints[i].h += dh;
		(*poly)->polyPoints[i].v += dv;
	}
	(*poly)->polyBBox.left += dh;
	(*poly)->polyBBox.right += dh;
	(*poly)->polyBBox.top += dv;
	(*poly)->polyBBox.bottom += dv;
}

// Maps every point from the source rectangle to the destination one (as MapPt does) and works out the bounds again.
void MapPoly(PolyHandle poly, const Rect *srcRect, const Rect *dstRect)
{
	int n = pointCount(poly);
	if (n <= 0 || !srcRect || !dstRect)
		return;
	for (int i = 0; i < n; i++)
		MapPt(&(*poly)->polyPoints[i], srcRect, dstRect);
	computeBounds(poly);
}

// ---------------------------------------------------------------- drawing

// The area that the polygon encloses, closing it from the last point to the first.
static RgnHandle polygonRegion(PolyHandle poly)
{
	RgnHandle rgn = NewRgn();
	if (!rgn) {
		gQDError = cNoMemErr;
		return NULL;
	}
	int n = pointCount(poly);
	if (n >= 3)
		QDRegionXorPolygon(rgn, (*poly)->polyPoints, n);
	return rgn;
}

// The standard drawing: the outline is drawn as lines with the pen (the pen ends on the last point; the lines do not go
// through the line procedure of the port), the other verbs fill the enclosed area. While a region is defined, a frame adds
// the area of the polygon to it and the other verbs do nothing. A hidden pen draws nothing for any verb (QDStdDrawingHidden;
// test: tests/src/qd_polygons.c, polygon_hidden_pen_draws_nothing, and tests/src/qd_hidden_pen.c).
void StdPoly(GrafVerb verb, PolyHandle poly)
{
	struct QDPort *p = QDPortCurrent();
	int n = pointCount(poly);
	if (!p || n <= 0)
		return;
	const Point *pts = (*poly)->polyPoints;
	if (p->rgnDef) {
		if (verb == kVerbFrame) {
			QDRgnDefPolygon(p, pts, n);
			p->penLoc.h = pts[n - 1].h;
			p->penLoc.v = pts[n - 1].v;
		}
		return;
	}
	if (verb == kVerbFrame) {
		// Copy the points: the lines of an outline that is recorded into an open polygon may move the handle's block.
		Point *copy = malloc((size_t) n * sizeof(Point));
		if (!copy)
			return;
		for (int i = 0; i < n; i++)
			copy[i] = pts[i];
		p->penLoc.h = copy[0].h;
		p->penLoc.v = copy[0].v;
		for (int i = 1; i < n; i++)
			StdLine(copy[i]);
		free(copy);
		return;
	}
	if (QDStdDrawingHidden(p))
		return;
	RgnHandle rgn = polygonRegion(poly);
	if (!rgn)
		return;
	StdRgn(verb, rgn);
	DisposeRgn(rgn);
}

static void polyEntry(int verb, PolyHandle poly, const Pattern *pat)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !poly || !*poly)
		return;
	if (verb == kVerbFill && !pat)
		return;
	if (pat) {
		p->fillPat = *pat;
		QDPixPatRelease(&p->fillPix, NULL);
	}
	CQDProcsPtr procs = p->grafProcs;
	if (procs && procs->polyProc) {
		procs->polyProc((GrafVerb) verb, poly);
		return;
	}
	StdPoly((SInt8) verb, poly);
}

void FramePoly(PolyHandle poly) { polyEntry(kVerbFrame, poly, NULL); }
void PaintPoly(PolyHandle poly) { polyEntry(kVerbPaint, poly, NULL); }
void ErasePoly(PolyHandle poly) { polyEntry(kVerbErase, poly, NULL); }
void InvertPoly(PolyHandle poly) { polyEntry(kVerbInvert, poly, NULL); }
void FillPoly(PolyHandle poly, const Pattern *pat) { polyEntry(kVerbFill, poly, pat); }

// FillCPoly fills the polygon with a pixel pattern in pattern copy mode, as FillCRect and FillCRgn do (QDDrawing.c); the pattern is kept
// as the fill pixel pattern of the port. Reference: Inside Macintosh: Imaging With QuickDraw (Pixel Patterns), the QuickDraw Reference (Carbon).
void FillCPoly(PolyHandle poly, QDPixPatHandle pp)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !poly || !*poly || !pp || !*pp)
		return;

	QDPixPatHandle copy = QDPixPatClone(pp);

	if (!copy) {
		gQDError = cNoMemErr;
		return;
	}
	QDPixPatRelease(&p->fillPix, NULL);
	p->fillPix = copy;

	CQDProcsPtr procs = p->grafProcs;

	if (procs && procs->polyProc) {
		procs->polyProc((GrafVerb) kVerbFill, poly);
		return;
	}
	StdPoly((SInt8) kVerbFill, poly);
}

#endif /* !__LP64__ */
