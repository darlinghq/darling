/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// The bottleneck procedures of a port: a port that has a rectProc, rgnProc or lineProc draws through it (verbs frame, paint,
// erase, invert and fill), and StdRect, StdRgn and StdLine draw as the standard procedures do. FontMetrics gives the
// metrics of the port's font. i386 only. The behaviour is the documented one (Inside Macintosh: Imaging With QuickDraw,
// "Customizing QuickDraw Operations").

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__
static GrafVerb gVerbs[16];
static int gRects, gRgns, gLines;
static Rect gLastRect;
static Point gLastLine;
static int gForward;  // call the standard procedure from the replacement

static void myRect(GrafVerb verb, const Rect* r)
{
	if (gRects < 16)
		gVerbs[gRects] = verb;
	gRects++;
	gLastRect = *r;
	if (gForward)
		StdRect(verb, r);
}

static int gRgnVerb = -1;
static void myRgn(GrafVerb verb, RgnHandle rgn)
{
	gRgns++;
	gRgnVerb = verb;
	if (gForward)
		StdRgn(verb, rgn);
}

static void myLine(Point newPt)
{
	gLines++;
	gLastLine = newPt;
	if (gForward)
		StdLine(newPt);
}

static int countBlack(void)
{
	int n = 0;
	for (int y = 0; y < 40; y++)
		for (int x = 0; x < 40; x++) {
			RGBColor c = {0xFFFF, 0xFFFF, 0xFFFF};
			GetCPixel(x, y, &c);
			if (c.red == 0 && c.green == 0 && c.blue == 0)
				n++;
		}
	return n;
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw ports are 32-bit only)\n");
	return 0;
#else
	GWorldPtr g;
	Rect bounds = {0, 0, 40, 40};
	NewGWorld(&g, 32, &bounds, NULL, NULL, 0);
	SetGWorld(g, NULL);
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0};
	RGBBackColor(&white);
	RGBForeColor(&black);
	EraseRect(&bounds);
	expect("a port has no procedures to begin with", GetPortGrafProcs(g) == NULL);

	CQDProcs procs;
	memset(&procs, 0xAB, sizeof procs);
	SetStdCProcs(&procs);
	expect("SetStdCProcs fills the rectangle, region and line procedures", procs.rectProc != NULL && procs.rgnProc != NULL && procs.lineProc != NULL);
	SetPortGrafProcs(g, &procs);
	expect("GetPortGrafProcs", GetPortGrafProcs(g) == &procs);
	// the standard procedures draw as without procedures
	Rect r = {10, 10, 20, 20};
	PaintRect(&r);
	expect("the standard procedures paint", countBlack() == 100);
	EraseRect(&bounds);

	// Replacement procedures get the verbs
	procs.rectProc = NewQDRectUPP(myRect);
	procs.rgnProc = NewQDRgnUPP(myRgn);
	procs.lineProc = NewQDLineUPP(myLine);
	gForward = 0;
	PaintRect(&r);
	EraseRect(&r);
	InvertRect(&r);
	FrameRect(&r);
	Pattern gray = {{0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}};
	FillRect(&r, &gray);
	expect("the rectangle procedure is called for each call", gRects == 5);
	expect("with the verbs paint, erase, invert, frame and fill", gVerbs[0] == kQDGrafVerbPaint && gVerbs[1] == kQDGrafVerbErase
			&& gVerbs[2] == kQDGrafVerbInvert && gVerbs[3] == kQDGrafVerbFrame && gVerbs[4] == kQDGrafVerbFill);
	expect("and the rectangle", gLastRect.top == 10 && gLastRect.left == 10 && gLastRect.bottom == 20 && gLastRect.right == 20);
	expect("nothing is drawn when the procedure does not draw", countBlack() == 0);

	// A replacement that calls the standard procedure draws
	gForward = 1;
	gRects = 0;
	PaintRect(&r);
	expect("a replacement that forwards draws", gRects == 1 && countBlack() == 100);
	EraseRect(&r);
	// The fill verb draws with the pattern of FillRect
	FillRect(&r, &gray);
	expect("the fill verb draws the pattern", countBlack() == 50);
	EraseRect(&r);
	gForward = 0;

	RgnHandle rgn = NewRgn();
	RectRgn(rgn, &r);
	PaintRgn(rgn);
	expect("the region procedure is called with the verb", gRgns == 1 && gRgnVerb == kQDGrafVerbPaint && countBlack() == 0);
	FrameRgn(rgn);
	InvertRgn(rgn);
	EraseRgn(rgn);
	FillRgn(rgn, &gray);
	expect("for each region call", gRgns == 5 && gRgnVerb == kQDGrafVerbFill);
	gForward = 1;
	PaintRgn(rgn);
	expect("StdRgn draws", countBlack() == 100);
	EraseRect(&bounds);
	gForward = 0;

	MoveTo(5, 5);
	LineTo(30, 5);
	expect("the line procedure gets the end point", gLines == 1 && gLastLine.h == 30 && gLastLine.v == 5);
	Point pen;
	GetPen(&pen);
	expect("and the pen does not move when it does not draw", pen.h == 5 && pen.v == 5);
	expect("nothing was drawn", countBlack() == 0);
	gForward = 1;
	LineTo(30, 5);
	GetPen(&pen);
	expect("StdLine draws a line and moves the pen", pen.h == 30 && pen.v == 5 && countBlack() == 26);
	gLines = 0;
	Line(0, 10);
	expect("Line goes through the procedure too", gLines == 1 && gLastLine.h == 30 && gLastLine.v == 15);
	InvokeQDRectUPP(kQDGrafVerbFrame, &r, procs.rectProc);
	expect("InvokeQDRectUPP calls the procedure", gLastRect.top == 10);
	DisposeQDRectUPP(procs.rectProc);
	DisposeQDRgnUPP(procs.rgnProc);
	DisposeQDLineUPP(procs.lineProc);

	// A port without procedures draws again
	SetPortGrafProcs(g, NULL);
	EraseRect(&bounds);
	gRects = 0;
	PaintRect(&r);
	expect("without procedures the standard drawing is back", gRects == 0 && countBlack() == 100);
	DisposeRgn(rgn);

	// FontMetrics
	TextSize(24);
	FMetricRec metrics;
	memset(&metrics, 0xFF, sizeof metrics);
	FontMetrics(&metrics);
	expect("FontMetrics: ascent, descent and widest character of a 24 point font", metrics.ascent > 10 * 65536 && metrics.ascent < 40 * 65536
			&& metrics.descent > 0 && metrics.descent < 15 * 65536 && metrics.widMax > 10 * 65536 && metrics.leading >= 0);
	FontInfo info;
	GetFontInfo(&info);
	expect("FontMetrics agrees with GetFontInfo", info.ascent == (short) ((metrics.ascent + 32768) >> 16) && info.descent == (short) ((metrics.descent + 32768) >> 16));
	TextSize(48);
	FMetricRec bigger;
	FontMetrics(&bigger);
	expect("a bigger font has bigger metrics", bigger.ascent > metrics.ascent);
	DisposeGWorld(g);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
