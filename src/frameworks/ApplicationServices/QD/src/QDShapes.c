/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw ovals, round rectangles and arcs (32-bit only): FrameOval, PaintOval, EraseOval, InvertOval, FillOval, the same for
// round rectangles and arcs, and StdOval, StdRRect and StdArc, the standard drawing that the oval, round rectangle and arc
// procedures of a port (SetPortGrafProcs) call. Each call is recorded in a picture that is open, then goes through the procedure
// of the port that has the shape's kind, or the standard drawing without one. The standard drawing makes the region of the shape
// and draws it as StdRgn does, so the verbs, the pen, the hidden pen (QDStdDrawingHidden), the clip and region definition (OpenRgn)
// behave as for regions.
//
// The shapes: the pixels of the oval of a rectangle are those whose center lies inside the ellipse that fills the rectangle. A round
// rectangle has the corners of an oval of ovalWidth by ovalHeight (an oval larger than the rectangle is cut to it). An arc is the
// part of the oval between a start angle (degrees clockwise from straight up; positive arc angles run clockwise) and the end,
// as measured in the shape that the rectangle makes into a circle: 45 degrees points to the top right corner of any rectangle.
// Painting or filling an arc covers the wedge from the center, framing draws the part of the outline that the angles cover, with no
// radial lines (inside a region definition the wedge is outlined). Reference: Inside Macintosh: Imaging With QuickDraw, chapter 3
// ("Ovals", "Rounded Rectangles", "Arcs and Wedges").
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <math.h>
#include <stdlib.h>

enum { kVerbFrame = 0, kVerbPaint = 1, kVerbErase = 2, kVerbInvert = 3, kVerbFill = 4 };
enum { kKindOval, kKindRoundRect, kKindArc };

void StdOval(GrafVerb verb, const Rect *r);
void StdRRect(GrafVerb verb, const Rect *r, short ovalWidth, short ovalHeight);
void StdArc(GrafVerb verb, const Rect *r, short startAngle, short arcAngle);

// The span [lo, hi) of the oval of a w by h rectangle in the row y (from 0), empty when hi <= lo.
static void ovalSpan(int w, int h, int y, int *lo, int *hi)
{
	double dy = (y + 0.5 - h / 2.0) / (h / 2.0), v = 1 - dy * dy;
	*lo = *hi = 0;
	if (w <= 0 || h <= 0 || v < 0)
		return;
	double half = (w / 2.0) * sqrt(v);
	int a = (int) ceil(w / 2.0 - half - 0.5 - 1e-9), b = (int) floor(w / 2.0 + half - 0.5 + 1e-9) + 1;
	*lo = a < 0 ? 0 : a;
	*hi = b > w ? w : b;
}

typedef int Runs[4];   // up to two spans of a row: [0, 1) and [2, 3)

static RgnHandle regionFromRuns(const Rect *r, const Runs *runs, int rows)
{
	RgnHandle rgn = NewRgn();
	if (!rgn) {
		gQDError = cNoMemErr;
		return NULL;
	}
	QDRegionSetRows(rgn, r->top, rows, runs);
	return rgn;
}

static RgnHandle ovalRegion(const Rect *r)
{
	int w = r->right - r->left, h = r->bottom - r->top;
	if (w <= 0 || h <= 0)
		return NewRgn();
	Runs *runs = calloc((size_t) h, sizeof(Runs));
	if (!runs) {
		gQDError = cNoMemErr;
		return NULL;
	}
	for (int y = 0; y < h; y++) {
		int lo, hi;
		ovalSpan(w, h, y, &lo, &hi);
		runs[y][0] = r->left + lo;
		runs[y][1] = r->left + hi;
	}
	RgnHandle rgn = regionFromRuns(r, runs, h);
	free(runs);
	return rgn;
}

static RgnHandle roundRectRegion(const Rect *r, short ovalWidth, short ovalHeight)
{
	int w = r->right - r->left, h = r->bottom - r->top;
	if (w <= 0 || h <= 0)
		return NewRgn();
	int ow = ovalWidth < w ? ovalWidth : w, oh = ovalHeight < h ? ovalHeight : h;
	Runs *runs = calloc((size_t) h, sizeof(Runs));
	if (!runs) {
		gQDError = cNoMemErr;
		return NULL;
	}
	for (int y = 0; y < h; y++) {
		int lo = 0, hi = w;
		if (ow > 0 && oh > 0) {
			int corner = y < oh / 2 ? y : (y >= h - oh / 2 ? h - 1 - y : -1);   // the row inside the corner oval
			if (corner >= 0) {
				int a, b;
				ovalSpan(ow, oh, corner, &a, &b);
				lo = a;
				hi = w - (ow - b);
			}
		}
		runs[y][0] = r->left + lo;
		runs[y][1] = r->left + hi;
	}
	RgnHandle rgn = regionFromRuns(r, runs, h);
	free(runs);
	return rgn;
}

// The part of the oval that lies between the angles, as the spans of each row (the wedge of the arc, from the center).
static RgnHandle wedgeRegion(const Rect *r, short startAngle, short arcAngle)
{
	int w = r->right - r->left, h = r->bottom - r->top;
	if (w <= 0 || h <= 0)
		return NewRgn();
	double start = startAngle, length = arcAngle;
	if (length < 0) {
		start += length;
		length = -length;
	}
	if (length > 360)
		length = 360;
	start = fmod(start, 360.0);
	if (start < 0)
		start += 360;
	Runs *runs = calloc((size_t) h, sizeof(Runs));
	if (!runs) {
		gQDError = cNoMemErr;
		return NULL;
	}
	for (int y = 0; y < h; y++) {
		int lo, hi, n = 0, from = -1;
		ovalSpan(w, h, y, &lo, &hi);
		for (int x = lo; x <= hi; x++) {
			int inside = 0;
			if (x < hi) {
				double ux = (x + 0.5 - w / 2.0) / w, uy = (y + 0.5 - h / 2.0) / h;
				if (length >= 360 || (ux == 0 && uy == 0)) {
					inside = 1;
				} else {
					double angle = atan2(ux, -uy) * 180.0 / M_PI, d;
					if (angle < 0)
						angle += 360;
					d = angle - start;
					if (d < 0)
						d += 360;
					inside = d < length;
				}
			}
			if (inside && from < 0) {
				from = x;
			} else if (!inside && from >= 0 && n < 2) {
				runs[y][2 * n] = r->left + from;
				runs[y][2 * n + 1] = r->left + x;
				n++;
				from = -1;
			}
		}
	}
	RgnHandle rgn = regionFromRuns(r, runs, h);
	free(runs);
	return rgn;
}

// ---------------------------------------------------------------- the standard drawing

// A shape that draws nothing: a hidden pen, outside a definition of a region.
static Boolean drawsNothing(struct QDPort *p)
{
	return QDStdDrawingHidden(p) && !p->rgnDef;
}

void StdOval(GrafVerb verb, const Rect *r)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !r || drawsNothing(p))
		return;
	RgnHandle rgn = ovalRegion(r);
	if (!rgn)
		return;
	StdRgn(verb, rgn);
	DisposeRgn(rgn);
}

void StdRRect(GrafVerb verb, const Rect *r, short ovalWidth, short ovalHeight)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !r || drawsNothing(p))
		return;
	RgnHandle rgn = roundRectRegion(r, ovalWidth, ovalHeight);
	if (!rgn)
		return;
	StdRgn(verb, rgn);
	DisposeRgn(rgn);
}

void StdArc(GrafVerb verb, const Rect *r, short startAngle, short arcAngle)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !r || drawsNothing(p))
		return;
	RgnHandle wedge = wedgeRegion(r, startAngle, arcAngle);
	if (!wedge)
		return;
	if (verb == kVerbFrame && !p->rgnDef) {
		// the outline of the oval between the angles: what the pen would cover along the oval, cut by the wedge
		RgnHandle oval = ovalRegion(r), inner = NewRgn();
		if (oval && inner) {
			CopyRgn(oval, inner);
			InsetRgn(inner, p->penSize.h, p->penSize.v);
			DiffRgn(oval, inner, inner);
			SectRgn(inner, wedge, inner);
			if (p->penSize.h > 0 && p->penSize.v > 0)
				StdRgn(kVerbPaint, inner);
		}
		if (oval)
			DisposeRgn(oval);
		if (inner)
			DisposeRgn(inner);
	} else {
		StdRgn(verb, wedge);
	}
	DisposeRgn(wedge);
}

// ---------------------------------------------------------------- the calls

// The shape goes to the port's procedure for it, or to the standard one.
static void callShape(struct QDPort *p, int kind, int verb, const Rect *r, short a, short b)
{
	CQDProcsPtr procs = p->grafProcs;
	switch (kind) {
		case kKindOval:
			if (procs && procs->ovalProc)
				procs->ovalProc((GrafVerb) verb, r);
			else
				StdOval((GrafVerb) verb, r);
			break;
		case kKindRoundRect:
			if (procs && procs->rRectProc)
				procs->rRectProc((GrafVerb) verb, r, a, b);
			else
				StdRRect((GrafVerb) verb, r, a, b);
			break;
		default:
			if (procs && procs->arcProc)
				procs->arcProc((GrafVerb) verb, r, a, b);
			else
				StdArc((GrafVerb) verb, r, a, b);
	}
}

static void shapeEntry(int kind, int verb, const Rect *r, short a, short b, const Pattern *pat)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !r)
		return;
	if (verb == kVerbFill && !pat)
		return;
	QDRecordShape(p, kind, verb, r, a, b, pat);
	if (pat) {
		p->fillPat = *pat;
		QDPixPatRelease(&p->fillPix, NULL);
	}
	callShape(p, kind, verb, r, a, b);
}

void FrameOval(const Rect *r) { shapeEntry(kKindOval, kVerbFrame, r, 0, 0, NULL); }
void PaintOval(const Rect *r) { shapeEntry(kKindOval, kVerbPaint, r, 0, 0, NULL); }
void EraseOval(const Rect *r) { shapeEntry(kKindOval, kVerbErase, r, 0, 0, NULL); }
void InvertOval(const Rect *r) { shapeEntry(kKindOval, kVerbInvert, r, 0, 0, NULL); }
void FillOval(const Rect *r, const Pattern *pat) { shapeEntry(kKindOval, kVerbFill, r, 0, 0, pat); }

void FrameRoundRect(const Rect *r, short ovalWidth, short ovalHeight) { shapeEntry(kKindRoundRect, kVerbFrame, r, ovalWidth, ovalHeight, NULL); }
void PaintRoundRect(const Rect *r, short ovalWidth, short ovalHeight) { shapeEntry(kKindRoundRect, kVerbPaint, r, ovalWidth, ovalHeight, NULL); }
void EraseRoundRect(const Rect *r, short ovalWidth, short ovalHeight) { shapeEntry(kKindRoundRect, kVerbErase, r, ovalWidth, ovalHeight, NULL); }
void InvertRoundRect(const Rect *r, short ovalWidth, short ovalHeight) { shapeEntry(kKindRoundRect, kVerbInvert, r, ovalWidth, ovalHeight, NULL); }
void FillRoundRect(const Rect *r, short ovalWidth, short ovalHeight, const Pattern *pat) { shapeEntry(kKindRoundRect, kVerbFill, r, ovalWidth, ovalHeight, pat); }

void FrameArc(const Rect *r, short startAngle, short arcAngle) { shapeEntry(kKindArc, kVerbFrame, r, startAngle, arcAngle, NULL); }
void PaintArc(const Rect *r, short startAngle, short arcAngle) { shapeEntry(kKindArc, kVerbPaint, r, startAngle, arcAngle, NULL); }
void EraseArc(const Rect *r, short startAngle, short arcAngle) { shapeEntry(kKindArc, kVerbErase, r, startAngle, arcAngle, NULL); }
void InvertArc(const Rect *r, short startAngle, short arcAngle) { shapeEntry(kKindArc, kVerbInvert, r, startAngle, arcAngle, NULL); }
void FillArc(const Rect *r, short startAngle, short arcAngle, const Pattern *pat) { shapeEntry(kKindArc, kVerbFill, r, startAngle, arcAngle, pat); }

// FillCOval, FillCRoundRect and FillCArc fill the shape with a pixel pattern in pattern copy mode, as FillCRect and FillCRgn do (QDDrawing.c);
// the pattern is kept as the fill pixel pattern of the port. Reference: Inside Macintosh: Imaging With QuickDraw, "Pixel Patterns".
static void pixShapeEntry(int kind, const Rect *r, short a, short b, QDPixPatHandle pp)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !r || !pp || !*pp)
		return;
	QDPixPatHandle copy = QDPixPatClone(pp);
	if (!copy) {
		gQDError = cNoMemErr;
		return;
	}
	QDPixPatRelease(&p->fillPix, NULL);
	p->fillPix = copy;
	callShape(p, kind, kVerbFill, r, a, b);
}

void FillCOval(const Rect *r, QDPixPatHandle pp) { pixShapeEntry(kKindOval, r, 0, 0, pp); }
void FillCRoundRect(const Rect *r, short ovalWidth, short ovalHeight, QDPixPatHandle pp) { pixShapeEntry(kKindRoundRect, r, ovalWidth, ovalHeight, pp); }
void FillCArc(const Rect *r, short startAngle, short arcAngle, QDPixPatHandle pp) { pixShapeEntry(kKindArc, r, startAngle, arcAngle, pp); }

#endif /* !__LP64__ */
