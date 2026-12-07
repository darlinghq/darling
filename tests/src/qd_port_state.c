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

// QuickDraw port fields through their accessors (i386 only: QuickDraw ports do not exist in 64-bit code): the pen,
// the colors, the clip and visible regions, the port rectangle calls and the dirty region. The expected values are
// the documented behaviour (the QuickDraw Reference, "Deprecated QuickDraw Functions") and what was observed black-box
// on Mac OS X 10.14.4 (i386).

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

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

static int rectIs(const Rect* r, short top, short left, short bottom, short right)
{
	return r->top == top && r->left == left && r->bottom == bottom && r->right == right;
}

static int colorIs(const RGBColor* c, unsigned short r, unsigned short g, unsigned short b)
{
	return c->red == r && c->green == g && c->blue == b;
}

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw ports are 32-bit only)\n");
	return 0;
#else
	GWorldPtr g1 = NULL, g2 = NULL;
	Rect r1 = {10, 20, 110, 220}, r2 = {0, 0, 50, 60};
	expect("NewGWorld 1", NewGWorld(&g1, 32, &r1, NULL, NULL, 0) == noErr);
	expect("NewGWorld 2", NewGWorld(&g2, 32, &r2, NULL, NULL, 0) == noErr);
	SetGWorld(g1, NULL);

	// The initial state of a new port
	RGBColor c = {1, 2, 3};
	RGBColor* ret = GetPortBackColor(g1, &c);
	expect("GetPortBackColor returns its argument", ret == &c);
	expect("initial back color is white", colorIs(&c, 0xFFFF, 0xFFFF, 0xFFFF));
	GetPortForeColor(g1, &c);
	expect("initial fore color is black", colorIs(&c, 0, 0, 0));
	GetPortOpColor(g1, &c);
	expect("initial op color is black", colorIs(&c, 0, 0, 0));
	GetPortHiliteColor(g1, &c);
	expect("initial hilite color is the system one", colorIs(&c, 0xB2B2, 0xD7CE, 0xFFFF));
	Point p = {99, 99};
	expect("GetPortPenLocation returns its argument", GetPortPenLocation(g1, &p) == &p);
	expect("pen starts at 0,0 whatever the port rectangle", p.h == 0 && p.v == 0);
	GetPen(&p);
	expect("GetPen agrees", p.h == 0 && p.v == 0);
	GetPortPenSize(g1, &p);
	expect("initial pen size", p.h == 1 && p.v == 1);
	expect("initial pen mode is patCopy", GetPortPenMode(g1) == patCopy);
	expect("a graphics world is a color port", IsPortColor(g1));
	expect("a graphics world is offscreen", IsPortOffscreen(g1));
	expect("no region is being defined", !IsPortRegionBeingDefined(g1));
	expect("no picture is being defined", !IsPortPictureBeingDefined(g1));
	expect("no polygon is being defined", !IsPortPolyBeingDefined(g1));
	expect("initial_frac_hpen_is_one_half", GetPortFracHPenLocation(g1) == (short) 0x8000);
	expect("initial extra space", GetPortChExtra(g1) == 0);
	RgnHandle rg = NewRgn(), q = NewRgn();
	GetPortClipRegion(g1, rg);
	expect("initial clip region is wide open", boundsAre(rg, -32767, -32767, 32767, 32767));
	GetPortVisibleRegion(g1, rg);
	expect("initial visible region is the port rectangle", boundsAre(rg, 10, 20, 110, 220));
	Rect b;
	GetPortBounds(g1, &b);
	expect("port bounds", rectIs(&b, 10, 20, 110, 220));
	LMGetHiliteRGB(&c);
	expect("system hilite color", colorIs(&c, 0xB2B2, 0xD7CE, 0xFFFF));
	expect("hilite mode starts with bit 7 set", LMGetHiliteMode() == 0x80);

	// The pen and the colors
	MoveTo(33, 44);
	GetPortPenLocation(g1, &p);
	expect("pen location after MoveTo", p.h == 33 && p.v == 44);
	PenSize(3, 4);
	GetPortPenSize(g1, &p);
	expect("pen size", p.h == 3 && p.v == 4);
	// The pen mode is kept as it was given, also when it is a source mode
	PenMode(srcXor);
	expect("pen_mode_source_mode_is_kept", GetPortPenMode(g1) == srcXor);
	PenMode(patXor);
	expect("pen mode", GetPortPenMode(g1) == patXor);
	p.h = 7; p.v = 8;
	SetPortPenSize(g1, p);
	expect("SetPortPenSize", GetPortPenSize(g1, &p)->h == 7 && p.v == 8);
	SetPortPenMode(g1, notPatCopy);
	expect("SetPortPenMode", GetPortPenMode(g1) == notPatCopy);
	SetPortFracHPenLocation(g1, 0x1234);
	expect("SetPortFracHPenLocation", GetPortFracHPenLocation(g1) == 0x1234);
	RGBColor v = {0x1111, 0x2222, 0x3333};
	OpColor(&v);
	GetPortOpColor(g1, &c);
	expect("OpColor", colorIs(&c, 0x1111, 0x2222, 0x3333));
	GetPortOpColor(g2, &c);
	expect("OpColor is per port", colorIs(&c, 0, 0, 0));
	HiliteColor(&v);
	GetPortHiliteColor(g1, &c);
	expect("HiliteColor sets the port's color", colorIs(&c, 0x1111, 0x2222, 0x3333));
	GetPortHiliteColor(g2, &c);
	expect("HiliteColor leaves other ports alone", colorIs(&c, 0xB2B2, 0xD7CE, 0xFFFF));
	LMGetHiliteRGB(&c);
	expect("HiliteColor leaves the global color alone", colorIs(&c, 0xB2B2, 0xD7CE, 0xFFFF));
	LMSetHiliteMode(0);
	expect("LMSetHiliteMode", LMGetHiliteMode() == 0);
	LMSetHiliteMode(0x80);
	LMSetHiliteRGB(&v);
	LMGetHiliteRGB(&c);
	expect("LMSetHiliteRGB", colorIs(&c, 0x1111, 0x2222, 0x3333));
	RGBColor sys = {0xB2B2, 0xD7CE, 0xFFFF};
	LMSetHiliteRGB(&sys);
	RGBColor red = {0xFFFF, 0, 0}, blue = {0, 0, 0xFFFF};
	RGBForeColor(&red);
	RGBBackColor(&blue);
	expect("GetPortForeColor", colorIs(GetPortForeColor(g1, &c), 0xFFFF, 0, 0));
	expect("GetPortBackColor", colorIs(GetPortBackColor(g1, &c), 0, 0, 0xFFFF));

	// Regions are copied in and out
	SetRectRgn(rg, 5, 6, 50, 60);
	SetPortClipRegion(g1, rg);
	SetRectRgn(rg, 0, 0, 1, 1);
	GetClip(q);
	expect("SetPortClipRegion copies the region", boundsAre(q, 6, 5, 60, 50));
	expect("GetPortClipRegion returns its argument", GetPortClipRegion(g1, rg) == rg);
	expect("GetPortClipRegion", boundsAre(rg, 6, 5, 60, 50));
	SetRectRgn(rg, 12, 13, 100, 101);
	SetPortVisibleRegion(g1, rg);
	GetPortVisibleRegion(g1, q);
	expect("SetPortVisibleRegion", boundsAre(q, 13, 12, 101, 100));

	// The port rectangle
	MovePortTo(100, 200);
	GetPortBounds(g1, &b);
	expect("move_port_to_offscreen_is_ignored", rectIs(&b, 10, 20, 110, 220));
	PortSize(30, 40);
	GetPortBounds(g1, &b);
	expect("PortSize", rectIs(&b, 10, 20, 50, 50));
	GetPortVisibleRegion(g1, q);
	expect("PortSize leaves the visible region", boundsAre(q, 13, 12, 101, 100));
	GetPortClipRegion(g1, q);
	expect("PortSize leaves the clip region", boundsAre(q, 6, 5, 60, 50));
	GetPen(&p);
	expect("PortSize leaves the pen", p.h == 33 && p.v == 44);
	Rect nb = {1, 2, 91, 92};
	SetPortBounds(g1, &nb);
	GetPortBounds(g1, &b);
	expect("SetPortBounds", rectIs(&b, 1, 2, 91, 92));
	GetPortVisibleRegion(g1, q);
	expect("SetPortBounds leaves the visible region", boundsAre(q, 13, 12, 101, 100));

	// SetOrigin moves the port rectangle and what is in local coordinates, not the pen
	SetGWorld(g2, NULL);
	SetOrigin(5, 7);
	GetPortBounds(g2, &b);
	expect("SetOrigin", rectIs(&b, 7, 5, 57, 65));
	GetPortVisibleRegion(g2, q);
	expect("SetOrigin moves the visible region", boundsAre(q, 7, 5, 57, 65));
	GetPen(&p);
	expect("SetOrigin leaves the pen", p.h == 0 && p.v == 0);
	GetPortClipRegion(g2, q);
	expect("SetOrigin leaves a wide open clip", boundsAre(q, -32767, -32767, 32767, 32767));
	// the top left pixel of the port is at the new origin
	RGBColor w = {0xFFFF, 0xFFFF, 0xFFFF}, got;
	RGBForeColor(&w);
	Rect px = {7, 5, 8, 6};
	PaintRect(&px);
	GetCPixel(5, 7, &got);
	expect("drawing at the new origin reaches the first pixel", colorIs(&got, 0xFFFF, 0xFFFF, 0xFFFF));
	SetOrigin(0, 0);
	GetCPixel(0, 0, &got);
	expect("the pixel is still the first one", colorIs(&got, 0xFFFF, 0xFFFF, 0xFFFF));
	ClipRect(&(Rect) {1, 1, 9, 9});
	SetOrigin(10, 20);
	GetPortClipRegion(g2, q);
	expect("set_origin_leaves_the_clip_region", boundsAre(q, 1, 1, 9, 9));
	SetOrigin(0, 0);
	Point g = {0, 0};
	LocalToGlobal(&g);
	expect("local to global at the origin", g.h == 0 && g.v == 0);
	SetOrigin(10, 20);
	LocalToGlobal(&g);
	expect("local to global follows the origin", g.h == -10 && g.v == -20);
	SetOrigin(0, 0);
	SetRectRgn(rg, -1000, -1000, 1000, 1000);
	SetClip(rg);

	// MovePortTo places the pixels: the offscreen port draws nothing while it is somewhere else
	EraseRect(&(Rect) {0, 0, 50, 60});
	MovePortTo(100, 200);
	g.h = g.v = 0;
	LocalToGlobal(&g);
	expect("MovePortTo sets the global position", g.h == 100 && g.v == 200);
	GetPortBounds(g2, &b);
	expect("MovePortTo leaves the port rectangle", rectIs(&b, 0, 0, 50, 60));
	Rect pixBounds;
	GetPixBounds(GetPortPixMap(g2), &pixBounds);
	expect("move_port_to_moves_the_pixel_bounds", rectIs(&pixBounds, -200, -100, -150, -40));
	RGBForeColor(&w);
	PaintRect(&(Rect) {0, 0, 50, 60});
	int painted = 0;
	for (int y = 0; y < 50; y++)
		for (int x = 0; x < 60; x++) {
			RGBColor z = {0, 0, 0};
			GetCPixel(x, y, &z);
			if (z.red == 0xFFFF)
				painted++;
		}
	expect("nothing is drawn while the pixels are elsewhere", painted == 0);
	MovePortTo(0, 0);
	PaintRect(&(Rect) {0, 0, 50, 60});
	GetCPixel(59, 49, &got);
	expect("drawing works again at 0, 0", colorIs(&got, 0xFFFF, 0xFFFF, 0xFFFF));

	// The visible region limits drawing; the port rectangle does not
	SetRectRgn(rg, 10, 10, 20, 20);
	SetPortVisibleRegion(g2, rg);
	RGBBackColor(&sys);
	EraseRect(&(Rect) {0, 0, 50, 60});
	RGBColor k = {0, 0, 0};
	RGBForeColor(&k);
	PaintRect(&(Rect) {0, 0, 50, 60});
	painted = 0;
	for (int y = 0; y < 50; y++)
		for (int x = 0; x < 60; x++) {
			RGBColor z = {0, 0, 0};
			GetCPixel(x, y, &z);
			if (z.red == 0)
				painted++;
		}
	expect("drawing is limited to the visible region", painted == 100);
	SetRectRgn(rg, 0, 0, 60, 50);
	SetPortVisibleRegion(g2, rg);
	PortSize(10, 10);
	EraseRect(&(Rect) {0, 0, 50, 60});
	RGBForeColor(&w);
	PaintRect(&(Rect) {0, 0, 50, 60});
	GetCPixel(59, 49, &got);
	expect("the port rectangle does not limit drawing", colorIs(&got, 0xFFFF, 0xFFFF, 0xFFFF));

	// What shows on the screen: a graphics world is not buffered and keeps no dirty region
	expect("a graphics world is not buffered", !QDIsPortBuffered(g1));
	expect("QDGetDirtyRegion", QDGetDirtyRegion(g1, q) == noErr && EmptyRgn(q));
	expect("nothing is dirty", !QDIsPortBufferDirty(g1));
	SetRectRgn(rg, 3, 4, 30, 40);
	expect("dirty_region_of_an_unbuffered_port", QDSetDirtyRegion(g1, rg) == paramErr);
	PortChanged(g1);
	expect("PortChanged leaves an unbuffered port alone", !QDIsPortBufferDirty(g1));
	QDGetDirtyRegion(g1, q);
	expect("the dirty region stays empty", EmptyRgn(q));
	expect("QDGetDirtyRegion rejects no region", QDGetDirtyRegion(g1, NULL) == paramErr);
	DisposeRgn(rg);
	DisposeRgn(q);
	DisposeGWorld(g1);
	DisposeGWorld(g2);

	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
