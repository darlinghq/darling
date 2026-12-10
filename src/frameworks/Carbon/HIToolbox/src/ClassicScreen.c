/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The classic screen. A program written for a Mac that it had to itself (no SIZE resource, or one without
// acceptSuspendResumeEvents: Inside Macintosh: Processes) takes the screen for its own: global coordinates are the
// screen's, the menu bar is along its top, and the Window Manager draws the windows into the screen, each over the ones
// behind it, with the desk pattern where there is no window (Inside Macintosh volume I, Window Manager: "the desktop",
// DeskPattern; Toolbox Essentials, "Window Manager"). The layer that launches such a program asks for it
// (_HIClassicScreenBegin) before the program starts.
//
// The screen is a CoreGraphics window of the process that CoreGraphics makes the main display for the process
// (_CGSDisplaySetScreenWindow): its framebuffer block is the screen's pixels (what qd.screenBits and the main graphics device
// describe), shown in that window, and the pointer is in the screen's coordinates. The windows of the Window Manager have no
// window of the window system: their pixels stay in their ports, and the Window Manager (MacWindows.c) asks this file to put
// them on the screen whenever a port is flushed or the windows change (shown, hidden, moved, sized, restacked, disposed of).
// That is done the way the Window Manager of the classic Mac OS paints: the desk where nothing covers it, then each window from
// the back to the front, its frame and then its content.

#include <HIToolbox/MacWindows.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <CoreGraphics/CGSServerSPI.h>
#include "HIToolboxInternal.h"
#include <stdlib.h>
#include <sys/param.h>
#include <string.h>

#ifndef __LP64__

static struct
{
	bool on;
	CGSWindowID surface;
	Pattern desk;
	// The screen as it was painted last: a change (the depth that InitGraf sets, ...) clears the framebuffer, and all of it is
	// painted again
	void* base;
	size_t rowBytes;
	size_t depth;
} g_screen;

// The pixels of the screen
struct ScreenPixels
{
	uint8_t* base;
	size_t rowBytes;
	int depth;
	int width, height;
};

static bool screenPixels(struct ScreenPixels* s)
{
	CGDirectDisplayID display = CGMainDisplayID();

	s->base = CGDisplayBaseAddress(display);
	s->rowBytes = CGDisplayBytesPerRow(display);
	s->depth = (int) CGDisplayBitsPerPixel(display);
	s->width = (int) CGDisplayPixelsWide(display);
	s->height = (int) CGDisplayPixelsHigh(display);
	return s->base && s->rowBytes && s->width > 0 && s->height > 0 &&
		(s->depth == 1 || s->depth == 8 || s->depth == 16 || s->depth == 32);
}

Boolean _HIClassicScreenOn(void)
{
	return g_screen.on;
}

#pragma mark Pixels

// The value of a black or a white pixel at the depth of the screen: a set bit is black at 1 bit, the standard 8-bit table has
// white at 0 and black at 255 (Imaging With QuickDraw, "Color Tables"), the direct depths are the screen's own 1-5-5-5 and
// xRGB in the byte order of the process
static uint32_t pixelValue(int depth, bool black)
{
	switch (depth)
	{
		case 1:
			return black ? 1 : 0;
		case 8:
			return black ? 0xFF : 0;
		case 16:
			return black ? 0 : 0x7FFF;
		default:
			return black ? 0xFF000000u : 0xFFFFFFFFu;
	}
}

static void putPixel(const struct ScreenPixels* s, int x, int y, uint32_t value)
{
	uint8_t* row = s->base + (size_t) y * s->rowBytes;

	switch (s->depth)
	{
		case 1:
			if (value)
				row[x >> 3] |= (uint8_t) (0x80 >> (x & 7));
			else
				row[x >> 3] &= (uint8_t) ~(0x80 >> (x & 7));
			break;
		case 8:
			row[x] = (uint8_t) value;
			break;
		case 16:
			((uint16_t*) row)[x] = (uint16_t) value;
			break;
		default:
			((uint32_t*) row)[x] = value;
			break;
	}
}

static bool clipToScreen(const struct ScreenPixels* s, Rect* r)
{
	if (r->left < 0)
		r->left = 0;
	if (r->top < 0)
		r->top = 0;
	if (r->right > s->width)
		r->right = (short) s->width;
	if (r->bottom > s->height)
		r->bottom = (short) s->height;
	return r->left < r->right && r->top < r->bottom;
}

static bool intersect(const Rect* a, const Rect* b, Rect* out)
{
	out->left = a->left > b->left ? a->left : b->left;
	out->top = a->top > b->top ? a->top : b->top;
	out->right = a->right < b->right ? a->right : b->right;
	out->bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
	return out->left < out->right && out->top < out->bottom;
}

// Fills the part of r that is in clip with the pattern (a set bit is black), whose rows and columns are aligned to the
// screen's top left, as QuickDraw aligns a pattern to the port's origin and the Window Manager's port is the whole screen
static void fillPattern(const struct ScreenPixels* s, const Rect* r, const Rect* clip, const Pattern* pattern)
{
	Rect area;
	uint32_t black = pixelValue(s->depth, true), white = pixelValue(s->depth, false);

	if (!intersect(r, clip, &area) || !clipToScreen(s, &area))
		return;
	for (int y = area.top; y < area.bottom; y++)
	{
		uint8_t bits = pattern->pat[y & 7];

		for (int x = area.left; x < area.right; x++)
			putPixel(s, x, y, (bits & (0x80 >> (x & 7))) ? black : white);
	}
}

static void fillSolid(const struct ScreenPixels* s, const Rect* r, const Rect* clip, bool black)
{
	static const Pattern kBlack = { { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } };
	static const Pattern kWhite = { { 0, 0, 0, 0, 0, 0, 0, 0 } };

	fillPattern(s, r, clip, black ? &kBlack : &kWhite);
}

// The pixel of a pixel map at (x, y) of its own coordinates, at its depth (1, 2, 4, 8, 16 or 32 bits)
static uint32_t mapPixel(const PixMap* map, int x, int y)
{
	const uint8_t* row = (const uint8_t*) map->baseAddr + (size_t) (y - map->bounds.top) * (size_t) (map->rowBytes & 0x3FFF);
	int column = x - map->bounds.left, depth = map->pixelSize;

	switch (depth)
	{
		case 1:
		case 2:
		case 4:
		{
			size_t bit = (size_t) column * (size_t) depth;

			return (row[bit / 8] >> (8 - depth - bit % 8)) & ((1u << depth) - 1);
		}
		case 8:
			return row[column];
		case 16:
			return ((const uint16_t*) row)[column];
		default:
			return ((const uint32_t*) row)[column];
	}
}

// Puts the part of the window's content that is in clip (global coordinates) on the screen. A port of the depth of the
// screen is copied pixel for pixel (rows at once from 8 bits up); a port of another depth goes through QuickDraw's CopyBits,
// which converts the colors.
static void copyContent(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect area;
	PixMapHandle handle = w->port ? GetPortPixMap(w->port) : NULL;
	Rect portRect;

	if (!handle || !*handle || !(*handle)->baseAddr || !intersect(&w->content, clip, &area) || !clipToScreen(s, &area))
		return;
	GetPortBounds(w->port, &portRect);

	const PixMap* map = *handle;
	// local = global - the content's top left + the port rectangle's top left
	int dx = portRect.left - w->content.left, dy = portRect.top - w->content.top;

	if (map->pixelSize == s->depth && s->depth >= 8)
	{
		size_t bytes = (size_t) s->depth / 8;

		for (int y = area.top; y < area.bottom; y++)
		{
			const uint8_t* from = (const uint8_t*) map->baseAddr + (size_t) (y + dy - map->bounds.top) * (size_t) (map->rowBytes & 0x3FFF) +
				(size_t) (area.left + dx - map->bounds.left) * bytes;

			memcpy(s->base + (size_t) y * s->rowBytes + (size_t) area.left * bytes, from, (size_t) (area.right - area.left) * bytes);
		}
		return;
	}
	if (map->pixelSize == s->depth)
	{
		for (int y = area.top; y < area.bottom; y++)
			for (int x = area.left; x < area.right; x++)
				putPixel(s, x, y, mapPixel(map, x + dx, y + dy));
		return;
	}

	// Another depth: CopyBits from the port's pixel map to one that describes the screen
	GDHandle device = GetMainDevice();

	if (!device || !*device || !(*device)->gdPMap || !*(*device)->gdPMap || (*(*device)->gdPMap)->baseAddr != (Ptr) s->base)
		return;

	Rect from = area;

	OffsetRect(&from, (short) dx, (short) dy);
	CopyBits((const BitMap*) map, (const BitMap*) *(*device)->gdPMap, &from, &area, srcCopy, NULL);
}

// Draws the window's title in the system font, centred in the title bar on a white space a little wider than the text. QuickDraw
// draws it into an offscreen world, whose dark pixels become black ones on the screen (at any depth of the screen).
static void drawTitle(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* bar, const Rect* clip)
{
	CFStringRef title = NULL;
	Str255 text;

	if (CopyWindowTitleAsCFString(w->window, &title) != noErr || !title)
		return;

	Boolean ok = CFStringGetPascalString(title, text, sizeof(text), kCFStringEncodingMacRoman);

	CFRelease(title);
	if (!ok || text[0] == 0)
		return;

	short height = (short) (bar->bottom - bar->top - 2), room = (short) (bar->right - bar->left - 64);
	Rect world = { 0, 0, height, room };
	GWorldPtr offscreen = NULL;
	CGrafPtr savedPort;
	GDHandle savedDevice;

	if (height <= 0 || room <= 0 || NewGWorld(&offscreen, 32, &world, NULL, NULL, 0) != noErr)
		return;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(offscreen, NULL);
	TextFont(0);	// the system font
	TextSize(12);
	TextFace(normal);
	ForeColor(blackColor);
	BackColor(whiteColor);
	EraseRect(&world);

	FontInfo info;
	short width = StringWidth(text);

	if (width > room)
		width = room;
	GetFontInfo(&info);
	MoveTo(0, (short) ((height + info.ascent - info.descent) / 2));
	DrawText(text, 1, text[0]);
	SetGWorld(savedPort, savedDevice);

	// the white space, then the text's dark pixels
	short left = (short) ((bar->left + bar->right - width) / 2), top = (short) (bar->top + 1);
	Rect space = { top, (short) (left - 6), (short) (top + height), (short) (left + width + 6) };
	PixMapHandle pixels = GetGWorldPixMap(offscreen);
	const uint8_t* base = (const uint8_t*) GetPixBaseAddr(pixels);
	long rowBytes = GetPixRowBytes(pixels);
	Rect area;
	uint32_t black = pixelValue(s->depth, true);

	fillSolid(s, &space, clip, false);
	if (base && intersect(&space, clip, &area) && clipToScreen(s, &area))
	{
		for (int y = area.top; y < area.bottom; y++)
		{
			for (int x = MAX(area.left, left); x < MIN(area.right, left + width); x++)
			{
				uint32_t pixel;

				memcpy(&pixel, base + (size_t) (y - top) * (size_t) rowBytes + (size_t) (x - left) * 4, 4);
				// an xRGB pixel: dark when its green is below the middle, whatever the byte order
				if (((pixel >> 8) & 0xFF) < 0x80)
					putPixel(s, x, y, black);
			}
		}
	}
	DisposeGWorld(offscreen);
}

// The title bar of a document window (Inside Macintosh volume I, Window Manager, "Windows and GrafPorts" and the figure of a
// document window): the active window's has six horizontal lines across it and the close box at its left; an inactive
// window's is plain. Both show the title in the middle.
static void drawTitleBar(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect bar = { (short) (w->structure.top + 1), (short) (w->structure.left + 1), (short) (w->content.top - 1),
		(short) (w->structure.right - 1) };

	if (bar.bottom - bar.top < 12 || bar.right - bar.left < 40)
		return;

	short middle = (short) ((bar.top + bar.bottom) / 2);

	if (w->hilited)
	{
		for (int i = 0; i < 6; i++)
		{
			Rect line = { (short) (middle - 5 + 2 * i), (short) (bar.left + 1), (short) (middle - 4 + 2 * i), (short) (bar.right - 1) };

			fillSolid(s, &line, clip, true);
		}

		WindowAttributes attributes = 0;

		GetWindowAttributes(w->window, &attributes);
		if (attributes & kWindowCloseBoxAttribute)
		{
			// a box of 11 by 11 points 8 points in, with a white point around it
			Rect space = { (short) (middle - 6), (short) (bar.left + 7), (short) (middle + 7), (short) (bar.left + 20) };
			Rect box = { (short) (middle - 5), (short) (bar.left + 8), (short) (middle + 6), (short) (bar.left + 19) };
			Rect inside = { (short) (box.top + 1), (short) (box.left + 1), (short) (box.bottom - 1), (short) (box.right - 1) };

			fillSolid(s, &space, clip, false);
			fillSolid(s, &box, clip, true);
			fillSolid(s, &inside, clip, false);
		}
	}
	drawTitle(s, w, &bar, clip);
}

// The frame of a window that has one (the structure region is larger than the content): white, with a black line around it
// and along the bottom of the title bar
static void drawFrame(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect st = w->structure;

	if (EqualRect(&st, &w->content))
		return;

	Rect top = { st.top, st.left, (short) (st.top + 1), st.right }, bottom = { (short) (st.bottom - 1), st.left, st.bottom, st.right };
	Rect left = { st.top, st.left, st.bottom, (short) (st.left + 1) }, right = { st.top, (short) (st.right - 1), st.bottom, st.right };

	fillSolid(s, &st, clip, false);
	fillSolid(s, &top, clip, true);
	fillSolid(s, &bottom, clip, true);
	fillSolid(s, &left, clip, true);
	fillSolid(s, &right, clip, true);
	if (w->content.top > st.top + 1)
	{
		Rect under = { (short) (w->content.top - 1), st.left, w->content.top, st.right };

		fillSolid(s, &under, clip, true);
		drawTitleBar(s, w, clip);
	}
}

// The menu bar's place along the top of the screen: white, with a black line along its bottom (Inside Macintosh volume I,
// Menu Manager). The Menu Manager draws the menus into it.
static void drawMenuBarPlace(const struct ScreenPixels* s, const Rect* clip)
{
	short height = GetMBarHeight();

	if (height <= 0)
		return;

	Rect bar = { 0, 0, height, (short) s->width }, line = { (short) (height - 1), 0, height, (short) s->width };

	fillSolid(s, &bar, clip, false);
	fillSolid(s, &line, clip, true);
}

// Paints the part of the screen in area: the desk and the menu bar (with desk), then the windows from the back to the front.
// With from, the windows behind it are left as they are (the area is in its content, which covers them).
static void paint(const Rect* area, WindowRef from, bool desk)
{
	struct ScreenPixels s;
	struct HIScreenWindow* list = NULL;
	ItemCount count;

	if (!g_screen.on || !screenPixels(&s))
		return;
	count = _HIWindowsCopyScreenList(&list);
	if (desk)
	{
		Rect all = { 0, 0, (short) s.height, (short) s.width };

		fillPattern(&s, &all, area, &g_screen.desk);
		drawMenuBarPlace(&s, area);
	}

	ItemCount first = 0;

	if (from)
	{
		for (ItemCount i = 0; i < count; i++)
		{
			if (list[i].window == from)
			{
				first = i;
				break;
			}
		}
	}
	for (ItemCount i = first; i < count; i++)
	{
		Rect part;

		if (!intersect(&list[i].structure, area, &part))
			continue;
		if (!(from && i == first))
			drawFrame(&s, &list[i], area);
		copyContent(&s, &list[i], area);
	}
	free(list);
}

void _HIClassicScreenInvalidate(const Rect* global)
{
	if (global)
		paint(global, NULL, true);
}

void _HIClassicScreenWindowDrew(WindowRef window, const Rect* global)
{
	if (global)
		paint(global, window, false);
}

// Each time through the event loop: a screen whose pixels changed under the Window Manager (a new depth, which clears them) is
// painted again as a whole
void _HIClassicScreenCheck(void)
{
	struct ScreenPixels s;

	if (!g_screen.on || !screenPixels(&s))
		return;
	if (s.base == g_screen.base && s.rowBytes == g_screen.rowBytes && (size_t) s.depth == g_screen.depth)
		return;
	g_screen.base = s.base;
	g_screen.rowBytes = s.rowBytes;
	g_screen.depth = (size_t) s.depth;

	Rect all = { 0, 0, (short) s.height, (short) s.width };

	paint(&all, NULL, true);
}

#pragma mark Starting

// For the layer that launches a classic program (the classic layer): the program gets the classic screen, width by height
// (0 for the size of the main display), shown at scale (1 to 4: each pixel of the screen is scale by scale pixels of the window;
// a scale at which the screen does not fit the display is stepped down) as a window titled title (a C string in Mac OS Roman, may be NULL), with the
// desk painted in deskPattern (NULL for the standard gray). Before any window of the program is made, and before the program
// looks at the screen. noErr, or the error of the window system (the program then gets the windows of the window system).
OSStatus _HIClassicScreenBegin(SInt16 width, SInt16 height, SInt16 scale, const char* title, const Pattern* deskPattern)
{
	static const Pattern kGray = { { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 } };

	if (g_screen.on)
		return noErr;

	CGSConnectionID cid = CGSMainConnectionID();
	CGDirectDisplayID display = CGMainDisplayID();
	CGRect real = CGDisplayBounds(display);

	if (width <= 0 || height <= 0)
	{
		width = (SInt16) real.size.width;
		height = (SInt16) real.size.height;
	}
	if (width > real.size.width || height > real.size.height)
		return paramErr;
	if (scale < 1)
		scale = 1;
	if (scale > 4)
		scale = 4;
	while (scale > 1 && (width * scale > real.size.width || height * scale > real.size.height))
		scale--;

	CGFloat shownWidth = (CGFloat) width * scale, shownHeight = (CGFloat) height * scale;
	CGRect frame = CGRectMake(real.origin.x + (real.size.width - shownWidth) / 2, real.origin.y + (real.size.height - shownHeight) / 2,
		shownWidth, shownHeight);
	CGSRegionRef region = NULL;
	CGSWindowID wid = 0;

	if (CGSNewRegionWithRect(&frame, &region) != kCGErrorSuccess)
		return memFullErr;

	CGError error = CGSNewWindow(cid, 0, 0, 0, region, &wid);

	CGSRegionRelease(region);
	if (error != kCGErrorSuccess)
		return paramErr;
	// A screen has no close box: such a program quits with its own Quit command
	_CGSWindowSetStyle(cid, wid, kCGSWindowStyleFixedSize | kCGSWindowStyleNoClose);
	if (title && title[0])
	{
		CFStringRef string = CFStringCreateWithCString(NULL, title, kCFStringEncodingMacRoman);

		if (string)
		{
			CGSSetWindowTitle(cid, wid, string);
			CFRelease(string);
		}
	}
	error = _CGSDisplaySetScreenWindow(display, cid, wid, CGSizeMake(width, height));
	if (error == kCGErrorSuccess && scale > 1)
		error = _CGSDisplaySetScreenWindowScale(display, (uint32_t) scale);
	if (error != kCGErrorSuccess)
	{
		_CGSDisplaySetScreenWindow(display, cid, 0, CGSizeZero);
		CGSReleaseWindow(cid, wid);
		return paramErr;
	}
	CGSOrderWindow(cid, wid, kCGSOrderAbove, 0);

	g_screen.on = true;
	g_screen.surface = wid;
	g_screen.desk = deskPattern ? *deskPattern : kGray;
	_HIClassicScreenCheck();
	return noErr;
}

#else

// 64-bit programs have no classic Window Manager
Boolean _HIClassicScreenOn(void)
{
	return false;
}

void _HIClassicScreenInvalidate(const Rect* global)
{
}

void _HIClassicScreenWindowDrew(WindowRef window, const Rect* global)
{
}

void _HIClassicScreenCheck(void)
{
}

#endif
