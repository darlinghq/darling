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

// Regions made by drawing (OpenRgn, CloseRgn), the outline calls FrameRgn and InvertRgn, MapPt, MapRect, MapRgn,
// ScalePt, EqualPt and BitMapToRegion. i386 only for the drawing calls. Expected values were observed black-box on
// Mac OS X 10.14.4 (i386); the shapes of sloped lines are not compared here (see the notes in QDRegions.c).

#include <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>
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

static int boundsAre(RgnHandle rgn, short top, short left, short bottom, short right)
{
	Rect r = {-1, -1, -1, -1};
	GetRegionBounds(rgn, &r);
	return r.top == top && r.left == left && r.bottom == bottom && r.right == right;
}

// One text line per row of the bounds (plus a border of one), a '#' for each point in the region
static void render(RgnHandle rgn, char* out, size_t size)
{
	Rect b;
	GetRegionBounds(rgn, &b);
	size_t n = 0;
	for (int y = b.top - 1; y <= b.bottom && n + 4 < size; y++) {
		for (int x = b.left - 1; x <= b.right && n + 4 < size; x++) {
			Point p = {(short) y, (short) x};
			out[n++] = PtInRgn(p, rgn) ? '#' : '.';
		}
		out[n++] = '\n';
	}
	out[n] = 0;
}

static int shapeIs(const char* what, RgnHandle rgn, const char* expected)
{
	char got[4000];
	render(rgn, got, sizeof got);
	if (strcmp(got, expected) != 0) {
		printf("FAIL: %s\ngot:\n%swanted:\n%s", what, got, expected);
		failures++;
		return 0;
	}
	return 1;
}

#ifndef __LP64__
static int countPixels(unsigned short red, unsigned short green, unsigned short blue)
{
	int n = 0;
	for (int y = 0; y < 100; y++)
		for (int x = 0; x < 100; x++) {
			RGBColor c = {0, 0, 0};
			GetCPixel(x, y, &c);
			if (c.red == red && c.green == green && c.blue == blue)
				n++;
		}
	return n;
}

static void definedByDrawing(void)
{
	GWorldPtr g = NULL;
	Rect port = {0, 0, 100, 100};
	expect("NewGWorld", NewGWorld(&g, 32, &port, NULL, NULL, 0) == noErr);
	SetGWorld(g, NULL);
	RgnHandle a = NewRgn(), b = NewRgn();
	RGBColor red = {0xFFFF, 0, 0}, blue = {0, 0, 0xFFFF}, white = {0xFFFF, 0xFFFF, 0xFFFF};
	RGBForeColor(&red);

	// A frame: the area inside it, the whole rectangle
	Rect f = {5, 5, 15, 25};
	OpenRgn();
	expect("the port is defining a region", IsPortRegionBeingDefined(g));
	FrameRect(&f);
	CloseRgn(a);
	expect("the definition is over", !IsPortRegionBeingDefined(g));
	expect("a framed rectangle is its area", boundsAre(a, 5, 5, 15, 25));
	expect("the area of a frame has no hole", PtInRgn((Point) {10, 15}, a) && PtInRgn((Point) {5, 5}, a)
			&& PtInRgn((Point) {14, 24}, a) && !PtInRgn((Point) {15, 24}, a) && !PtInRgn((Point) {14, 25}, a));
	expect("nothing was drawn while the region was defined", countPixels(0xFFFF, 0, 0) == 0);
	// the same with the other rectangle calls, a thick pen and a hidden one
	PenSize(3, 2);
	OpenRgn();
	FrameRect(&f);
	CloseRgn(a);
	expect("pen size makes no difference", boundsAre(a, 5, 5, 15, 25) && PtInRgn((Point) {10, 15}, a));
	OpenRgn();
	PaintRect(&f);
	EraseRect(&f);
	InvertRect(&f);
	FillRect(&f, &(Pattern) {{0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}});
	CloseRgn(a);
	expect("quirk_only_frames_define_regions", EmptyRgn(a));
	PenNormal();
	HidePen();
	OpenRgn();
	FrameRect(&f);
	CloseRgn(a);
	ShowPen();
	expect("a hidden pen makes no difference", boundsAre(a, 5, 5, 15, 25));
	OpenRgn();
	CloseRgn(a);
	expect("nothing drawn is an empty region", EmptyRgn(a) && boundsAre(a, 0, 0, 0, 0));
	CloseRgn(a); // not open: nothing happens
	expect("CloseRgn without OpenRgn leaves the region", EmptyRgn(a));

	// Regions frame as their area
	SetRectRgn(b, 40, 40, 60, 70);
	OpenRgn();
	FrameRgn(b);
	CloseRgn(a);
	expect("a framed region is its area", EqualRgn(a, b));
	OpenRgn();
	PaintRgn(b);
	EraseRgn(b);
	CloseRgn(a);
	expect("a painted region is not part of the definition", EmptyRgn(a));

	// Lines: the polygon they close
	OpenRgn();
	MoveTo(0, 0);
	LineTo(20, 0);
	LineTo(20, 5);
	LineTo(0, 5);
	LineTo(0, 0);
	CloseRgn(a);
	expect("lines around a rectangle", boundsAre(a, 0, 0, 5, 20) && PtInRgn((Point) {4, 19}, a) && PtInRgn((Point) {0, 0}, a));
	Point pen;
	GetPen(&pen);
	expect("the pen moves along while defining", pen.h == 0 && pen.v == 0);
	OpenRgn();
	MoveTo(0, 0);
	LineTo(10, 0);
	LineTo(10, 10);
	CloseRgn(a);
	expect("quirk_open_path_is_empty", EmptyRgn(a));
	OpenRgn();
	MoveTo(0, 0);
	LineTo(10, 0);
	LineTo(10, 10);
	LineTo(0, 0);
	CloseRgn(a);
	shapeIs("a right triangle (45 degrees)", a,
			"...........\n"
			".#########.\n"
			"..########.\n"
			"...#######.\n"
			"....######.\n"
			".....#####.\n"
			"......####.\n"
			".......###.\n"
			"........##.\n"
			".........#.\n"
			"...........\n");
	OpenRgn();
	MoveTo(5, 0);
	LineTo(10, 5);
	LineTo(5, 10);
	LineTo(0, 5);
	LineTo(5, 0);
	CloseRgn(a);
	shapeIs("a diamond (45 degrees)", a,
			"...........\n"
			".....#.....\n"
			"....###....\n"
			"...#####...\n"
			"..#######..\n"
			".#########.\n"
			".#########.\n"
			"..#######..\n"
			"...#####...\n"
			"....###....\n"
			".....#.....\n"
			"...........\n");

	// FrameRgn draws the outline inside the region, InvertRgn inverts all of it
	PenNormal();
	RGBForeColor(&blue);
	EraseRect(&port);
	FrameRgn(b);
	expect("FrameRgn draws the outline", countPixels(0, 0, 0xFFFF) == 96);
	RGBBackColor(&white);
	EraseRect(&port);
	PenSize(3, 3);
	FrameRgn(b);
	expect("FrameRgn with a big pen", countPixels(0, 0, 0xFFFF) == 264);
	PenNormal();
	EraseRect(&port);
	InvertRgn(b);
	expect("InvertRgn", countPixels(0, 0, 0) == 600);
	InvertRgn(b);
	expect("InvertRgn twice", countPixels(0, 0, 0) == 0);
	DisposeRgn(a);
	DisposeRgn(b);
	DisposeGWorld(g);
}
#endif

int main(void)
{
	Rect s = {0, 0, 100, 100}, d = {50, 50, 250, 150}, t = {10, 20, 30, 60};
	MapRect(&t, &s, &d);
	expect("MapRect", t.top == 70 && t.left == 70 && t.bottom == 110 && t.right == 110);
	Point pt = {10, 20};
	MapPt(&pt, &s, &d);
	expect("MapPt", pt.h == 70 && pt.v == 70);
	pt.h = 10;
	pt.v = 20;
	ScalePt(&pt, &s, &d);
	expect("ScalePt", pt.h == 10 && pt.v == 40);
	RgnHandle rgn = NewRgn();
	SetRectRgn(rgn, 20, 10, 60, 30);
	MapRgn(rgn, &s, &d);
	expect("MapRgn", boundsAre(rgn, 70, 70, 110, 110));

	// The result is rounded to the nearest, halves away from zero
	Rect three = {0, 0, 3, 3}, ten = {0, 0, 10, 10};
	short expectedThree[] = {-13, -10, -7, -3, 0, 3, 7, 10, 13, 17, 20, 23};
	for (int h = -4; h <= 7; h++) {
		Point p = {0, (short) h};
		MapPt(&p, &three, &ten);
		if (p.h != expectedThree[h + 4]) {
			printf("FAIL: MapPt 3 to 10 at %d gave %d\n", h, p.h);
			failures++;
		}
	}
	Rect four = {0, 0, 4, 4}, six = {0, 0, 6, 6};
	short expectedHalves[] = {-8, -6, -5, -3, -2, 0, 2, 3, 5, 6, 8};
	for (int h = -5; h <= 5; h++) {
		Point p = {0, (short) h};
		MapPt(&p, &four, &six);
		if (p.h != expectedHalves[h + 5]) {
			printf("FAIL: MapPt 4 to 6 at %d gave %d\n", h, p.h);
			failures++;
		}
	}
	// A size is at least 1 when it was positive, and 0 when it was not
	Rect seven = {0, 0, 7, 7}, small = {0, 0, 3, 3};
	short expectedScale[] = {0, 1, 1, 1, 2, 2, 3, 3, 3, 4, 4, 5, 5, 6, 6};
	for (int h = 0; h <= 14; h++) {
		Point p = {(short) h, (short) h};
		ScalePt(&p, &seven, &small);
		if (p.h != expectedScale[h] || p.v != expectedScale[h]) {
			printf("FAIL: ScalePt 7 to 3 at %d gave %d,%d\n", h, p.h, p.v);
			failures++;
		}
	}
	Point neg = {-3, -3};
	ScalePt(&neg, &four, &six);
	expect("quirk_scale_pt_keeps_a_positive_size: a negative size scales to 0", neg.h == 0 && neg.v == 0);
	Point unit = {1, 1};
	ScalePt(&unit, &seven, &small);
	expect("quirk_scale_pt_keeps_a_positive_size: 1 stays 1", unit.h == 1 && unit.v == 1);
	// QUIRK: an empty source rectangle maps to the start of the destination
	Rect empty = {0, 0, 0, 0}, place = {7, 9, 17, 29};
	Point mapped = {5, 5};
	MapPt(&mapped, &empty, &place);
	expect("quirk_map_from_an_empty_rectangle", mapped.h == 9 && mapped.v == 7);
	mapped.h = mapped.v = 5;
	ScalePt(&mapped, &empty, &ten);
	expect("scaling from an empty rectangle leaves the size", mapped.h == 5 && mapped.v == 5);
	// The rectangles of a region map one by one
	RgnHandle l = NewRgn(), part = NewRgn();
	SetRectRgn(l, 0, 0, 2, 3);
	SetRectRgn(part, 1, 1, 3, 2);
	UnionRgn(l, part, l);
	MapRgn(l, &three, &ten);
	shapeIs("MapRgn of an L shape", l,
			"............\n"
			".#######....\n"
			".#######....\n"
			".#######....\n"
			".##########.\n"
			".##########.\n"
			".##########.\n"
			".##########.\n"
			".#######....\n"
			".#######....\n"
			".#######....\n"
			"............\n");
	Point p1 = {1, 2}, p2 = {1, 2}, p3 = {2, 1};
	expect("EqualPt", EqualPt(p1, p2) && !EqualPt(p1, p3));

	// BitMapToRegion: the set bits are the area
	unsigned char bits[4] = {0xF0, 0x90, 0x9F, 0x0F};
	BitMap bm;
	memset(&bm, 0, sizeof bm);
	bm.baseAddr = (Ptr) bits;
	bm.rowBytes = 1;
	bm.bounds = (Rect) {10, 20, 14, 28};
	expect("BitMapToRegion", BitMapToRegion(rgn, &bm) == noErr);
	shapeIs("a bitmap", rgn,
			"..........\n"
			".####.....\n"
			".#..#.....\n"
			".#..#####.\n"
			".....####.\n"
			"..........\n");
	bm.bounds.right = 25;
	expect("BitMapToRegion narrower", BitMapToRegion(rgn, &bm) == noErr);
	shapeIs("the bits right of the bounds are ignored", rgn,
			".......\n"
			".####..\n"
			".#..#..\n"
			".#..##.\n"
			".....#.\n"
			".......\n");
	unsigned char wide[4] = {0xFF, 0xF0, 0x00, 0x0F};
	bm.baseAddr = (Ptr) wide;
	bm.rowBytes = 2;
	bm.bounds = (Rect) {0, 5, 2, 17};
	expect("BitMapToRegion with two bytes a row", BitMapToRegion(rgn, &bm) == noErr);
	expect("twelve pixels in one row", boundsAre(rgn, 0, 5, 1, 17));
	unsigned char none[2] = {0, 0};
	bm.baseAddr = (Ptr) none;
	bm.rowBytes = 1;
	bm.bounds = (Rect) {0, 0, 2, 8};
	expect("BitMapToRegion of nothing", BitMapToRegion(rgn, &bm) == noErr && EmptyRgn(rgn));
	expect("quirk_bitmap_to_region_arguments: no region", BitMapToRegion(NULL, &bm) == paramErr);
#ifndef __LP64__
	{
		// a pixel map (the flag in the high bit of rowBytes) is a bitmap when it is one bit deep; the observation on 10.14.4 (i386) is
		// that deeper ones, and a depth of 0, are refused with paramErr; in the Classic environment (what the classic launcher asks
		// for with _QDSetWindowPortsOnScreen) the answer is pixmapTooDeepErr, as Inside Macintosh: Imaging With QuickDraw says
		void (*request)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
		PixMap pm;
		unsigned char row[2] = {0xF0, 0x0F};
		RgnHandle one = NewRgn();
		const int depths[] = {0, 2, 4, 8, 16, 32};

		memset(&pm, 0, sizeof(pm));
		pm.baseAddr = (Ptr) row;
		pm.rowBytes = (short) 0x8002;
		pm.bounds = (Rect) {0, 0, 1, 16};
		pm.pixelSize = 1;
		expect("quirk_bitmap_to_region_arguments: a one bit pixel map", BitMapToRegion(rgn, (const BitMap *) &pm) == noErr);
		expect("a one bit pixel map gives the region of the bits", boundsAre(rgn, 0, 0, 1, 16));
		for (size_t i = 0; i < sizeof(depths) / sizeof(depths[0]); i++) {
			char what[80];
			pm.pixelSize = depths[i];
			snprintf(what, sizeof(what), "quirk_bitmap_to_region_arguments: a pixel map %d bits deep", depths[i]);
			expect(what, BitMapToRegion(rgn, (const BitMap *) &pm) == paramErr);
		}
		if (request == NULL)
			expect("_QDSetWindowPortsOnScreen is served", 0);
		else {
			request(1);
			pm.pixelSize = 1;
			expect("classic: a one bit pixel map", BitMapToRegion(one, (const BitMap *) &pm) == noErr && boundsAre(one, 0, 0, 1, 16));
			for (size_t i = 0; i < sizeof(depths) / sizeof(depths[0]); i++) {
				pm.pixelSize = depths[i];
				expect("classic: a deeper pixel map is pixmapTooDeepErr", BitMapToRegion(one, (const BitMap *) &pm) == -148);
			}
			bm.rowBytes = 1;
			expect("classic: a bitmap", BitMapToRegion(one, &bm) == noErr);
			request(0);
			pm.pixelSize = 8;
			expect("outside Classic the pixel map is paramErr again", BitMapToRegion(one, (const BitMap *) &pm) == paramErr);
		}
		DisposeRgn(one);
	}
#endif
	DisposeRgn(l);
	DisposeRgn(part);
	DisposeRgn(rgn);
#ifndef __LP64__
	definedByDrawing();
#endif
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
