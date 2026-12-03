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

// A hidden pen (HidePen) and the standard drawing of QuickDraw (32-bit only). QUIRK test: every verb of every shape, the
// line, the text and the copies of bits draw nothing into a port whose pen is hidden, including erase, invert and fill
// (the documentation only mentions the pen). The expected counts were observed black-box on Mac OS X 10.14.4 (i386) with
// pixel-count probes into a 40 by 30 32-bit world: every combination drew nothing with the pen hidden once and twice,
// and drew with the pen visible.

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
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

void ScrollRect(const Rect*, short, short, RgnHandle);

enum { W = 60, H = 40 };
static GWorldPtr world, source, maskWorld;
static unsigned char snapshot[W * H * 4];

static void grab(unsigned char* out)
{
	PixMapHandle pm = GetGWorldPixMap(world);
	LockPixels(pm);
	unsigned char* base = (unsigned char*) GetPixBaseAddr(pm);
	long rb = GetPixRowBytes(pm);
	for (int y = 0; y < H; y++)
		memcpy(out + y * W * 4, base + y * rb, W * 4);
	UnlockPixels(pm);
}

// the number of pixels that differ from the last setup
static int changed(void)
{
	unsigned char now[W * H * 4];
	grab(now);
	int n = 0;
	for (int i = 0; i < W * H; i++)
		if (memcmp(now + i * 4, snapshot + i * 4, 4))
			n++;
	return n;
}

// a world that is white, or black (to see an erase), with the pen visible and normal; a 2 is a white world with a black rectangle
// in it (something to scroll)
static void setup(int black)
{
	SetPort((GrafPtr) world);
	while (GetPortPenVisibility(world) < 0)
		ShowPen();
	PenNormal();
	Rect all = {0, 0, H, W};
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, ink = {0, 0, 0};
	RGBForeColor(black == 1 ? &ink : &white);
	PaintRect(&all);
	RGBForeColor(&ink);
	if (black == 2) {
		Rect inside = {10, 10, 20, 30};
		PaintRect(&inside);
	}
	RGBBackColor(&white);
	ClipRect(&all);
	Pattern whitePat = {{0, 0, 0, 0, 0, 0, 0, 0}};
	BackPat(&whitePat);
	grab(snapshot);
}

typedef void (*Drawing)(void);
static Rect box = {5, 5, 25, 35};
static RgnHandle region;
static PolyHandle poly;
static Pattern solid = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}};

static void frameRect(void) { FrameRect(&box); }
static void paintRect(void) { PaintRect(&box); }
static void eraseRect(void) { EraseRect(&box); }
static void invertRect(void) { InvertRect(&box); }
static void fillRect(void) { FillRect(&box, &solid); }
static void frameRgn(void) { FrameRgn(region); }
static void paintRgn(void) { PaintRgn(region); }
static void eraseRgn(void) { EraseRgn(region); }
static void invertRgn(void) { InvertRgn(region); }
static void fillRgn(void) { FillRgn(region, &solid); }
static void framePoly(void) { FramePoly(poly); }
static void paintPoly(void) { PaintPoly(poly); }
static void erasePoly(void) { ErasePoly(poly); }
static void invertPoly(void) { InvertPoly(poly); }
static void fillPoly(void) { FillPoly(poly, &solid); }
static void line(void) { MoveTo(2, 2); LineTo(50, 30); }
static void stdRect(void) { StdRect(kQDGrafVerbPaint, &box); }
static void stdRectErase(void) { StdRect(kQDGrafVerbErase, &box); }
static void stdRgnInvert(void) { StdRgn(kQDGrafVerbInvert, region); }
static const unsigned char hello[] = {5, 'H', 'e', 'l', 'l', 'o'};
static void drawString(void) { TextFont(1); TextSize(12); MoveTo(10, 30); DrawString(hello); }
static void copyBits(void) { CopyBits(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(world), &box, &box, srcCopy, NULL); }
static void copyMask(void) { CopyMask(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(maskWorld), GetPortBitMapForCopyBits(world), &box, &box, &box); }
static void copyDeepMask(void) { CopyDeepMask(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(maskWorld), GetPortBitMapForCopyBits(world), &box, &box, &box, srcCopy, NULL); }
static void stdBits(void) { StdBits(GetPortBitMapForCopyBits(source), &box, &box, srcCopy, NULL); }
static void scrollRect(void) { RgnHandle update = NewRgn(); ScrollRect(&box, 7, 3, update); DisposeRgn(update); }

static const struct { const char* name; Drawing draw; int onBlack; } cases[] = {
	{"FrameRect", frameRect, 0}, {"PaintRect", paintRect, 0}, {"EraseRect", eraseRect, 1}, {"InvertRect", invertRect, 0},
	{"FillRect", fillRect, 0},
	{"FrameRgn", frameRgn, 0}, {"PaintRgn", paintRgn, 0}, {"EraseRgn", eraseRgn, 1}, {"InvertRgn", invertRgn, 0},
	{"FillRgn", fillRgn, 0},
	{"FramePoly", framePoly, 0}, {"PaintPoly", paintPoly, 0}, {"ErasePoly", erasePoly, 1}, {"InvertPoly", invertPoly, 0},
	{"FillPoly", fillPoly, 0},
	{"LineTo", line, 0}, {"StdRect", stdRect, 0}, {"StdRect(erase)", stdRectErase, 1}, {"StdRgn(invert)", stdRgnInvert, 0},
	{"DrawString", drawString, 0},
	{"CopyBits", copyBits, 0}, {"CopyMask", copyMask, 0}, {"CopyDeepMask", copyDeepMask, 0}, {"StdBits", stdBits, 0},
	{"ScrollRect", scrollRect, 2},
};

static void testVerbs(void)
{
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		char what[96];
		// the control: with the pen visible the call draws
		setup(cases[i].onBlack);
		cases[i].draw();
		snprintf(what, sizeof(what), "%s draws with a visible pen", cases[i].name);
		int visible = changed();
		expect(what, visible > 0);
		for (int hidden = 1; hidden <= 2; hidden++) {
			setup(cases[i].onBlack);
			for (int k = 0; k < hidden; k++)
				HidePen();
			cases[i].draw();
			int n = changed();
			for (int k = 0; k < hidden; k++)
				ShowPen();
			snprintf(what, sizeof(what), "quirk_hidden_pen_%s_draws_nothing (hidden %d times, %d pixels changed)", cases[i].name, hidden, n);
			expect(what, n == 0);
		}
	}
}

static void testShowAgain(void)
{
	setup(0);
	HidePen();
	HidePen();
	PaintRect(&box);
	ShowPen();
	PaintRect(&box);
	expect("one ShowPen of two HidePen leaves the pen hidden", changed() == 0);
	ShowPen();
	PaintRect(&box);
	expect("the pen draws again when the levels are balanced", changed() == 20 * 30);
}

static void testPenMovesWhileHidden(void)
{
	setup(0);
	HidePen();
	MoveTo(3, 4);
	LineTo(30, 20);
	Point pen;
	GetPen(&pen);
	ShowPen();
	expect("LineTo moves the pen while it is hidden", pen.h == 30 && pen.v == 20 && changed() == 0);
}

static int hiddenCalls, hiddenVerb;
static void countingRect(GrafVerb verb, const Rect* r)
{
	hiddenCalls++;
	hiddenVerb = verb;
	StdRect(verb, r);
}

// the procedure of the port is still called, the standard drawing it calls is what is suppressed
static void testProcedureIsCalled(void)
{
	CQDProcs procs;
	SetStdCProcs(&procs);
	procs.rectProc = countingRect;
	setup(0);
	SetPortGrafProcs(world, &procs);
	HidePen();
	hiddenCalls = 0;
	FillRect(&box, &solid);
	ShowPen();
	SetPortGrafProcs(world, NULL);
	expect("the rectangle procedure is called with a hidden pen", hiddenCalls == 1 && hiddenVerb == kQDGrafVerbFill);
	expect("and its call of StdRect draws nothing", changed() == 0);
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw is 32-bit only)\n");
	return 0;
#else
	Rect bounds = {0, 0, H, W};
	expect("NewGWorld", NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	expect("NewGWorld (source)", NewGWorld(&source, 32, &bounds, NULL, NULL, 0) == noErr);
	expect("NewGWorld (mask)", NewGWorld(&maskWorld, 32, &bounds, NULL, NULL, 0) == noErr);
	if (!world || !source || !maskWorld)
		return 1;
	Rect all = {0, 0, H, W};
	RGBColor brown = {0x8000, 0x4000, 0x2000}, black = {0, 0, 0};
	SetPort((GrafPtr) source);
	RGBForeColor(&brown);
	PaintRect(&all);
	SetPort((GrafPtr) maskWorld);
	RGBForeColor(&black);
	PaintRect(&all);
	SetPort((GrafPtr) world);
	region = NewRgn();
	RectRgn(region, &box);
	poly = OpenPoly();
	MoveTo(5, 5);
	LineTo(35, 10);
	LineTo(20, 25);
	LineTo(5, 5);
	ClosePoly();
	testVerbs();
	testShowAgain();
	testPenMovesWhileHidden();
	testProcedureIsCalled();
	DisposeGWorld(world);
	DisposeGWorld(source);
	DisposeGWorld(maskWorld);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
