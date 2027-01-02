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
#include <HIToolbox/Dialogs.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <CoreGraphics/CGSServerSPI.h>
#include "HIToolboxInternal.h"
#include "ClassicClose.h"
#include "LeafCompare.h"
#include <stdlib.h>
#include <time.h>
#include <sys/param.h>
#include <string.h>

#pragma mark The standard window definitions

// The geometry of the frames is our own reading of Inside Macintosh volume I (Window Manager: "Window Definition IDs", the
// figures of the window types and FindWindow), Macintosh Toolbox Essentials (Window Manager) and the Macintosh Human Interface
// Guidelines, which give these facts: a document window has a title bar 19 pixels high (the Guidelines; Inside Macintosh counts
// the line under it too, 20) with the title centred in the system font, a one-pixel outline and a shadow on the right and the
// bottom; its active title bar has horizontal lines across it and shows its close box at the left and its zoom box at the right,
// an inactive one shows only the title. dBoxProc has a two-pixel border two pixels in from the edge, with white space inside it;
// plainDBox is a plain outline; altDBoxProc has a two-pixel shadow; rDocProc is a document window with rounded corners (the
// diameter given by the variation code) whose whole title bar is inverted when it is active. The books give no pixel sizes of the
// shadow and the boxes: the one-pixel shadow, the 11-pixel boxes 8 pixels in from the ends of the title bar and the 7-pixel
// double border (1 black, 1 white, 2 black, 3 white) are our choices.
enum { kMenuBar = 20, kLowMenuBar = 13, kTitleBar = 19, kLowTitleBar = 13, kBoxSize = 11, kBoxInset = 8, kDBoxBorder = 7, kSizeBox = 15,
	kNarrowSizeBox = 24 };

// The height of the title bars (_HIClassicScreenSetTitleBarHeight), and of the boxes in them: 2 pixels are free above and below
static short g_titleBar = kTitleBar;
// The height of the menu bar with the line under it (_HIClassicScreenSetMenuBarHeight)
static short g_menuBar = kMenuBar;
// The shape of the pixels and the height of the screen (_HIClassicScreenSetMode)
static short g_across = 1;
static bool g_low;

SInt16 _HIClassicScreenPixelsAcross(void)
{
	return g_across;
}

Boolean _HIClassicScreenIsLow(void)
{
	return g_low;
}

// GUESS: no book gives the width for narrow pixels. 24 of them are as wide as 12 lines are high.
SInt16 _HIClassicScreenSizeBoxWidth(void)
{
	return g_across > 1 ? kNarrowSizeBox : kSizeBox;
}

static short boxSize(void)
{
	return g_titleBar - 4 < kBoxSize ? g_titleBar - 4 : kBoxSize;
}

Rect _HIClassicFrameInsets(const struct HIClassicFrame* frame)
{
	switch (frame->kind)
	{
		case kHIClassicFrameDocument:
			return (Rect) { g_titleBar, 1, 2, 2 };
		case kHIClassicFrameRounded:
			return (Rect) { g_titleBar, 1, 1, 1 };
		case kHIClassicFrameDBox:
			return (Rect) { kDBoxBorder, kDBoxBorder, kDBoxBorder, kDBoxBorder };
		case kHIClassicFramePlain:
			return (Rect) { 1, 1, 1, 1 };
		case kHIClassicFrameAltDBox:
			return (Rect) { 1, 1, 3, 3 };
		default:
			return (Rect) { 0, 0, 0, 0 };
	}
}

static bool hasTitleBar(const struct HIClassicFrame* frame)
{
	return frame->kind == kHIClassicFrameDocument || frame->kind == kHIClassicFrameRounded;
}

// The outlined rectangle of the window: the content with the outline (and the title bar) around it, without the shadow
static Rect outlineOf(const struct HIClassicFrame* frame, const Rect* content)
{
	Rect insets = _HIClassicFrameInsets(frame);

	if (frame->kind == kHIClassicFrameDocument)
		insets.bottom = insets.right = 1;
	else if (frame->kind == kHIClassicFrameAltDBox)
		insets.bottom = insets.right = 1;
	return (Rect) { (short) (content->top - insets.top), (short) (content->left - insets.left), (short) (content->bottom + insets.bottom),
		(short) (content->right + insets.right) };
}

Rect _HIClassicFramePart(const struct HIClassicFrame* frame, const Rect* content, WindowPartCode part)
{
	Rect none = { 0, 0, 0, 0 };

	if (part == inGrow)
	{
		if (!frame->grow)
			return none;
		return (Rect) { (short) (content->bottom - kSizeBox), (short) (content->right - _HIClassicScreenSizeBoxWidth()), content->bottom, content->right };
	}
	if (!hasTitleBar(frame))
		return none;

	Rect outline = outlineOf(frame, content);
	Rect bar = { outline.top, outline.left, content->top, outline.right };
	short middle = (short) ((bar.top + 1 + bar.bottom - 1) / 2), box = boxSize();

	switch (part)
	{
		case inDrag:
			return bar;
		case inGoAway:
			if (!frame->goAway)
				return none;
			return (Rect) { (short) (middle - box / 2), (short) (bar.left + kBoxInset * g_across), (short) (middle - box / 2 + box),
				(short) (bar.left + (kBoxInset + box) * g_across) };
		case inZoomIn:
		case inZoomOut:
			if (!frame->zoom)
				return none;
			return (Rect) { (short) (middle - box / 2), (short) (bar.right - (kBoxInset + box) * g_across), (short) (middle - box / 2 + box),
				(short) (bar.right - kBoxInset * g_across) };
		default:
			return none;
	}
}

static bool inRect(const Rect* r, Point p)
{
	return p.h >= r->left && p.h < r->right && p.v >= r->top && p.v < r->bottom;
}

WindowPartCode _HIClassicFrameHit(const struct HIClassicFrame* frame, const Rect* content, bool active, bool zoomed, Point where)
{
	if (inRect(content, where))
	{
		Rect grow = _HIClassicFramePart(frame, content, inGrow);

		return active && inRect(&grow, where) ? inGrow : inContent;
	}

	Rect bar = _HIClassicFramePart(frame, content, inDrag);

	if (!inRect(&bar, where))
		return inDesk;	// the rest of the frame is no part (Inside Macintosh volume I, "The Window Definition Function")
	if (active)
	{
		Rect close = _HIClassicFramePart(frame, content, inGoAway), zoom = _HIClassicFramePart(frame, content, inZoomOut);

		if (inRect(&close, where))
			return inGoAway;
		if (inRect(&zoom, where))
			return zoomed ? inZoomIn : inZoomOut;
	}
	return inDrag;
}

#ifndef __LP64__

// (QDPorts.c) the window ports are the display's memory, here the screen's
extern void _QDSetWindowPortsOnScreen(Boolean on);
extern void _QDSetPortBitsAreScreen(Boolean on);
extern void _QDSetClassicScreen(Boolean on);
// (QDPorts.c) the pixel map of the window's own pixels, which a port that draws into a BitMap of the program (SetPortBits) still has
extern PixMapHandle _QDPortPixMap(CGrafPtr port);
// (QDDevices.c) the pixel value of black or white in the color table of the main screen, at 2, 4 or 8 bits
extern unsigned _QDScreenInkValue(short depth, Boolean black);
// A world for the system's own drawing, whose pixels take no room from the program's heap (QuickDraw, QDPorts.c)
extern QDErr _QDNewSystemGWorld(GWorldPtr* offscreenGWorld, short PixelDepth, const Rect* boundsRect);

static struct
{
	bool on;
	CGSWindowID surface;
	CGSize shown;       // the size of its content in pixels of the window system
	bool squareCorners; // the desk goes into the corners of the screen (_HIClassicScreenSetSquareCorners)
	Pattern desk;
	// The screen as it was painted last: a change (the depth that InitGraf sets, ...) clears the framebuffer, and all of it is
	// painted again
	void* base;
	size_t rowBytes;
	size_t depth;
	// The Menu Manager's picture of the menu bar (B, G, R, A), or NULL
	uint8_t* bar;
	size_t barWidth, barHeight;
	// The framebuffer block as the Window Manager left it (what it painted, or accepted): a program that writes into the screen
	// directly (qd.screenBits) changes the block under it (syncDirect)
	uint8_t* shadow;
	size_t shadowLength, shadowRowBytes, shadowHeight;
	int shadowDepth;
	// _CGSDisplayFramebufferWrites when the block was last compared with the shadow, 0 when writes are not counted
	uint64_t comparedWrites;
	// A window definition function draws a frame while the Window Manager paints (paintArea)
	bool definitionDraws;
} g_screen;

// The pixels of the screen
struct ScreenPixels
{
	CGDirectDisplayID display;  // the main display, whose framebuffer the screen is
	uint8_t* base;
	size_t rowBytes;
	int depth;
	int width, height;
};

// (CoreGraphics) counts the changes of the framebuffer of the displays that the layers above make (its depth, its memory, the screen
// window and its scale): the pixels of the screen are the same while it is the same
extern uint32_t _CGSDisplayFramebufferGeneration(void);

// (CoreGraphics) counts the writes into the screen's block, whatever makes them: the count is the same while nothing was written.
// 0 when the system cannot tell, and then only comparing the block finds the writes
extern uint64_t _CGSDisplayFramebufferWrites(CGDirectDisplayID display);

// (CoreGraphics) the screen's block was written into: what shows it looks at it now, not at its next idle pass
extern void _CGSDisplayFramebufferTouched(void);
// (CoreGraphics) shows the block now when the timer of the main run loop that shows it is overdue: a program that works without asking
// for events does not run that loop
extern void _CGSDisplayFramebufferPresentDue(void);

// The pixels of the screen. Asking CoreGraphics for them builds the display's mode each time, which costs more than the work that
// wants them, so the answer is kept for as long as CoreGraphics says nothing changed.
static bool screenPixels(struct ScreenPixels* s)
{
	static struct
	{
		uint32_t generation;
		bool known, ok;
		struct ScreenPixels pixels;
	} cache;
	uint32_t generation = _CGSDisplayFramebufferGeneration();

	if (!cache.known || cache.generation != generation)
	{
		CGDirectDisplayID display = CGMainDisplayID();
		struct ScreenPixels* c = &cache.pixels;

		c->display = display;
		c->base = CGDisplayBaseAddress(display);
		c->rowBytes = CGDisplayBytesPerRow(display);
		c->depth = (int) CGDisplayBitsPerPixel(display);
		c->width = (int) CGDisplayPixelsWide(display);
		c->height = (int) CGDisplayPixelsHigh(display);
		cache.ok = c->base && c->rowBytes && c->width > 0 && c->height > 0 &&
			(c->depth == 1 || c->depth == 2 || c->depth == 4 || c->depth == 8 || c->depth == 16 || c->depth == 32);
		// only an answer that was complete is kept: a program without a block asks again
		cache.known = cache.ok;
		cache.generation = generation;
	}
	*s = cache.pixels;
	return cache.ok;
}

Boolean _HIClassicScreenOn(void)
{
	return g_screen.on;
}

#pragma mark Pixels

// The value of a black or a white pixel at the depth of the screen: a set bit is black at 1 bit, the standard tables of 2, 4 and
// 8 bits have white at 0 and black at the last entry (Imaging With QuickDraw, "Color Tables"), a table that the program gave the screen
// may have them elsewhere, the direct depths are the screen's own 1-5-5-5 and
// xRGB in the byte order of the process
static uint32_t pixelValue(int depth, bool black)
{
	switch (depth)
	{
		case 1:
			return black ? 1 : 0;
		case 2:
		case 4:
		case 8:
			return _QDScreenInkValue((short) depth, black);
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
		case 2:
		case 4:
		{
			unsigned shift = (unsigned) (8 - s->depth - ((size_t) x * (size_t) s->depth) % 8), mask = ((1u << s->depth) - 1) << shift;

			row[(size_t) x * (size_t) s->depth / 8] = (uint8_t) ((row[(size_t) x * (size_t) s->depth / 8] & ~mask) | ((value << shift) & mask));
			break;
		}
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

// Rows of the screen and of pixel maps are put together a span at a time. At 1 bit the pixels are packed with the leftmost in
// the high bit of a byte, so the ends of a span may be inside a byte.

// Sets `count` bits of a row from bit `first` on to one
static void setBitRun(uint8_t* row, size_t first, size_t count, bool on)
{
	while (count > 0 && (first & 7))
	{
		uint8_t mask = (uint8_t) (0x80 >> (first & 7));

		row[first >> 3] = on ? (uint8_t) (row[first >> 3] | mask) : (uint8_t) (row[first >> 3] & ~mask);
		first++;
		count--;
	}
	if (count >= 8)
	{
		memset(row + (first >> 3), on ? 0xFF : 0, count >> 3);
		first += count & ~(size_t) 7;
		count &= 7;
	}
	while (count > 0)
	{
		uint8_t mask = (uint8_t) (0x80 >> (first & 7));

		row[first >> 3] = on ? (uint8_t) (row[first >> 3] | mask) : (uint8_t) (row[first >> 3] & ~mask);
		first++;
		count--;
	}
}

static unsigned bitAt(const uint8_t* row, size_t bit)
{
	return (row[bit >> 3] >> (7 - (bit & 7))) & 1;
}

// Copies `count` bits of a row (src, from bit sbit) to a row (dst, from bit dbit); the rows do not overlap
static void copyBitRun(uint8_t* dst, size_t dbit, const uint8_t* src, size_t sbit, size_t count)
{
	// up to a byte boundary of dst, a bit at a time
	while (count > 0 && (dbit & 7))
	{
		uint8_t mask = (uint8_t) (0x80 >> (dbit & 7));

		dst[dbit >> 3] = bitAt(src, sbit) ? (uint8_t) (dst[dbit >> 3] | mask) : (uint8_t) (dst[dbit >> 3] & ~mask);
		dbit++;
		sbit++;
		count--;
	}
	// whole bytes of dst: bytes of src when it is aligned the same way, else each from two of its bytes
	size_t bytes = count >> 3;

	if (bytes > 0)
	{
		const uint8_t* from = src + (sbit >> 3);
		unsigned shift = (unsigned) (sbit & 7);
		uint8_t* to = dst + (dbit >> 3);

		if (shift == 0)
			memcpy(to, from, bytes);
		else
			for (size_t i = 0; i < bytes; i++)
				to[i] = (uint8_t) ((from[i] << shift) | (from[i + 1] >> (8 - shift)));
		dbit += bytes * 8;
		sbit += bytes * 8;
		count &= 7;
	}
	while (count > 0)
	{
		uint8_t mask = (uint8_t) (0x80 >> (dbit & 7));

		dst[dbit >> 3] = bitAt(src, sbit) ? (uint8_t) (dst[dbit >> 3] | mask) : (uint8_t) (dst[dbit >> 3] & ~mask);
		dbit++;
		sbit++;
		count--;
	}
}

// Sets the pixels x0 <= x < x1 of row y of the screen to one value
static void fillSpan(const struct ScreenPixels* s, int y, int x0, int x1, uint32_t value)
{
	uint8_t* row = s->base + (size_t) y * s->rowBytes;

	switch (s->depth)
	{
		case 1:
			setBitRun(row, (size_t) x0, (size_t) (x1 - x0), value != 0);
			break;
		case 2:
		case 4:
			for (int x = x0; x < x1; x++)
				putPixel(s, x, y, value);
			break;
		case 8:
			memset(row + x0, (int) (uint8_t) value, (size_t) (x1 - x0));
			break;
		case 16:
			for (int x = x0; x < x1; x++)
				((uint16_t*) row)[x] = (uint16_t) value;
			break;
		default:
			for (int x = x0; x < x1; x++)
				((uint32_t*) row)[x] = value;
			break;
	}
}

// Copies the pixels x0 <= x < x1 of row `from` of the screen to the same pixels of row y
static void copySpan(const struct ScreenPixels* s, int y, int from, int x0, int x1)
{
	uint8_t* dst = s->base + (size_t) y * s->rowBytes;
	const uint8_t* src = s->base + (size_t) from * s->rowBytes;

	if (s->depth < 8)
		copyBitRun(dst, (size_t) x0 * (size_t) s->depth, src, (size_t) x0 * (size_t) s->depth, (size_t) (x1 - x0) * (size_t) s->depth);
	else
	{
		size_t bytes = (size_t) s->depth / 8;

		memcpy(dst + (size_t) x0 * bytes, src + (size_t) x0 * bytes, (size_t) (x1 - x0) * bytes);
	}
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
		int same = -1;

		if (bits == 0 || bits == 0xFF)
		{
			fillSpan(s, y, area.left, area.right, bits ? black : white);
			continue;
		}
		// the pattern repeats every eight rows: a row of this area that has the same bits is copied
		for (int k = 1; k <= 8 && y - k >= area.top; k++)
		{
			if (pattern->pat[(y - k) & 7] == bits)
			{
				same = y - k;
				break;
			}
		}
		if (same >= 0)
		{
			copySpan(s, y, same, area.left, area.right);
			continue;
		}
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

// The pixel of the screen at (x, y)
static uint32_t screenPixel(const struct ScreenPixels* s, int x, int y)
{
	const uint8_t* row = s->base + (size_t) y * s->rowBytes;

	switch (s->depth)
	{
		case 1:
			return (row[x >> 3] >> (7 - (x & 7))) & 1;
		case 2:
		case 4:
			return (row[(size_t) x * (size_t) s->depth / 8] >> (8 - s->depth - ((size_t) x * (size_t) s->depth) % 8)) & ((1u << s->depth) - 1);
		case 8:
			return row[x];
		case 16:
			return ((const uint16_t*) row)[x];
		default:
			return ((const uint32_t*) row)[x];
	}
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

// Whether the pixel (x, y) is inside the rectangle with corners rounded to the diameter (QuickDraw's round rectangles: a quarter
// of an ellipse of the diameter in each corner)
static bool insideRounded(const Rect* r, int diameter, int x, int y)
{
	if (x < r->left || x >= r->right || y < r->top || y >= r->bottom)
		return false;
	if (diameter <= 1)
		return true;

	double radius = diameter / 2.0;
	double cx = x + 0.5 < r->left + radius ? r->left + radius : (x + 0.5 > r->right - radius ? r->right - radius : x + 0.5);
	double cy = y + 0.5 < r->top + radius ? r->top + radius : (y + 0.5 > r->bottom - radius ? r->bottom - radius : y + 0.5);
	double dx = x + 0.5 - cx, dy = y + 0.5 - cy;

	return dx * dx + dy * dy <= radius * radius;
}

// The outline of a rounded window follows its curve into the two lower corners of the content rectangle. The number of
// content pixels at each end of the row y that are on or beyond the curve: what the program draws is kept off them, or
// its background would wipe the curve out. 0 for a row without such pixels and for other frames.
// GUESS: Inside Macintosh says nothing of the content pixels beyond the curve.
static int cornerInset(const struct HIClassicFrame* frame, const Rect* content, int y)
{
	if (frame->kind != kHIClassicFrameRounded || y < content->bottom - frame->diameter / 2 || y >= content->bottom)
		return 0;

	Rect o = outlineOf(frame, content);
	int n = 0;

	while (n < frame->diameter / 2 && !(insideRounded(&o, frame->diameter, content->left + n - 1, y) &&
		insideRounded(&o, frame->diameter, content->left + n, y + 1)))
		n++;
	return n;
}

void _HIClassicFrameClipContent(const struct HIClassicFrame* frame, const Rect* content, RgnHandle visible)
{
	if (frame->kind != kHIClassicFrameRounded)
		return;

	RgnHandle outside = NewRgn(), row = NewRgn();

	for (int y = content->bottom - frame->diameter / 2; y < content->bottom; y++)
	{
		int n = cornerInset(frame, content, y);

		if (n == 0)
			continue;
		SetRectRgn(row, content->left, (short) y, (short) (content->left + n), (short) (y + 1));
		UnionRgn(outside, row, outside);
		SetRectRgn(row, (short) (content->right - n), (short) y, content->right, (short) (y + 1));
		UnionRgn(outside, row, outside);
	}
	DiffRgn(visible, outside, visible);
	DisposeRgn(row);
	DisposeRgn(outside);
}

// Puts the part of the window's content that is in clip (global coordinates) on the screen. A port of the depth of the
// screen is copied a row at a time; a port of another depth goes through QuickDraw's CopyBits,
// which converts the colors.
static void copyContentRect(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect area;
	PixMapHandle handle = w->port ? _QDPortPixMap(w->port) : NULL;
	Rect portRect;

	if (!handle || !*handle || !(*handle)->baseAddr || !intersect(&w->content, clip, &area) || !clipToScreen(s, &area))
		return;
	GetPortBounds(w->port, &portRect);

	const PixMap* map = *handle;
	// local = global - the content's top left + the port rectangle's top left
	int dx = portRect.left - w->content.left, dy = portRect.top - w->content.top;

	if (map->pixelSize == s->depth)
	{
		size_t bytes = (size_t) s->depth / 8;

		for (int y = area.top; y < area.bottom; y++)
		{
			const uint8_t* row = (const uint8_t*) map->baseAddr + (size_t) (y + dy - map->bounds.top) * (size_t) (map->rowBytes & 0x3FFF);
			uint8_t* to = s->base + (size_t) y * s->rowBytes;

			if (s->depth < 8)
				copyBitRun(s->base + (size_t) y * s->rowBytes, (size_t) area.left * (size_t) s->depth, row,
					(size_t) (area.left + dx - map->bounds.left) * (size_t) s->depth, (size_t) (area.right - area.left) * (size_t) s->depth);
			else
				memcpy(to + (size_t) area.left * bytes, row + (size_t) (area.left + dx - map->bounds.left) * bytes,
					(size_t) (area.right - area.left) * bytes);
		}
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

// The content without the pixels on and beyond the curve of a rounded window: the rows of its lower corners one by one
static void copyContent(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	int curved = w->frame.kind == kHIClassicFrameRounded ? w->content.bottom - w->frame.diameter / 2 : w->content.bottom;
	Rect part = *clip;

	if (part.bottom > curved)
		part.bottom = (short) curved;
	if (part.top < part.bottom)
		copyContentRect(s, w, &part);
	for (int y = clip->top > curved ? clip->top : curved; y < clip->bottom && y < w->content.bottom; y++)
	{
		int n = cornerInset(&w->frame, &w->content, y);
		Rect row = { (short) y, (short) (w->content.left + n), (short) (y + 1), (short) (w->content.right - n) };

		if (row.left < clip->left)
			row.left = clip->left;
		if (row.right > clip->right)
			row.right = clip->right;
		if (row.left < row.right)
			copyContentRect(s, w, &row);
	}
}

// Draws the window's title in the system font, centred in the title bar on a space a little wider than the text: black text on
// white, or white text on black (inverted, the active title bar of a rounded window). QuickDraw draws it into an offscreen world,
// whose dark pixels are the text on the screen (at any depth of the screen).
static void drawTitle(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* bar, const Rect* clip, bool inverted)
{
	CFStringRef title = NULL;
	Str255 text;

	if (CopyWindowTitleAsCFString(w->window, &title) != noErr || !title)
		return;

	Boolean ok = CFStringGetPascalString(title, text, sizeof(text), kCFStringEncodingMacRoman);

	CFRelease(title);
	if (!ok || text[0] == 0)
		return;

	short height = (short) (bar->bottom - bar->top), room = (short) (bar->right - bar->left - 64);
	Rect world = { 0, 0, height, room };
	GWorldPtr offscreen = NULL;
	CGrafPtr savedPort;
	GDHandle savedDevice;

	if (height <= 0 || room <= 0 || _QDNewSystemGWorld(&offscreen, 32, &world) != noErr)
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
	_HIRestorePortAndDevice(savedPort, savedDevice);

	// the space, then the text's dark pixels
	short left = (short) ((bar->left + bar->right - width) / 2), top = bar->top;
	Rect space = { top, (short) (left - 6 * g_across), (short) (top + height), (short) (left + width + 6 * g_across) };
	PixMapHandle pixels = GetGWorldPixMap(offscreen);
	const uint8_t* base = (const uint8_t*) GetPixBaseAddr(pixels);
	long rowBytes = GetPixRowBytes(pixels);
	Rect area;
	uint32_t ink = pixelValue(s->depth, !inverted);

	fillSolid(s, &space, clip, inverted);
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
					putPixel(s, x, y, ink);
			}
		}
	}
	DisposeGWorld(offscreen);
}

// A box of the title bar (close or zoom): white space around it, then its outline; the zoom box has a smaller box in its top left
static void drawBox(const struct ScreenPixels* s, const Rect* box, const Rect* clip, bool zoom)
{
	Rect space = *box, inside = *box;

	InsetRect(&space, (short) -g_across, -1);
	InsetRect(&inside, g_across, 1);

	fillSolid(s, &space, clip, false);
	fillSolid(s, box, clip, true);
	fillSolid(s, &inside, clip, false);
	if (zoom)
	{
		Rect small = { box->top, box->left, (short) (box->top + 7), (short) (box->left + 7 * g_across) };
		Rect smallInside = small;

		InsetRect(&smallInside, g_across, 1);

		fillSolid(s, &small, clip, true);
		fillSolid(s, &smallInside, clip, false);
	}
}

// The title bar of a document window: the active window's has six horizontal lines across it (five in a low one) and its boxes; an
// inactive window's is plain. Both show the title in the middle.
static void drawDocumentTitleBar(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* outline, const Rect* clip)
{
	Rect bar = { (short) (outline->top + 1), (short) (outline->left + 1), (short) (w->content.top - 1), (short) (outline->right - 1) };

	if (bar.bottom - bar.top < kLowTitleBar - 2 || bar.right - bar.left < 40)
		return;

	short middle = (short) ((bar.top + bar.bottom) / 2);
	int lines = bar.bottom - bar.top < 14 ? 5 : 6;

	if (w->hilited)
	{
		for (int i = 0; i < lines; i++)
		{
			Rect line = { (short) (middle - lines + 1 + 2 * i), (short) (bar.left + 1), (short) (middle - lines + 2 + 2 * i), (short) (bar.right - 1) };

			fillSolid(s, &line, clip, true);
		}

		Rect close = _HIClassicFramePart(&w->frame, &w->content, inGoAway), zoom = _HIClassicFramePart(&w->frame, &w->content, inZoomOut);

		if (!EmptyRect(&close))
			drawBox(s, &close, clip, false);
		if (!EmptyRect(&zoom))
			drawBox(s, &zoom, clip, true);
	}
	drawTitle(s, w, &bar, clip, false);
}

static void drawDocument(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect o = outlineOf(&w->frame, &w->content);
	Rect top = { o.top, o.left, (short) (o.top + 1), o.right }, bottom = { (short) (o.bottom - 1), o.left, o.bottom, o.right };
	Rect left = { o.top, o.left, o.bottom, (short) (o.left + 1) }, right = { o.top, (short) (o.right - 1), o.bottom, o.right };
	Rect under = { (short) (w->content.top - 1), o.left, w->content.top, o.right };
	// the shadow: one pixel along the right and the bottom, one pixel down and to the right of the outline
	Rect shadowRight = { (short) (o.top + 1), o.right, (short) (o.bottom + 1), (short) (o.right + 1) };
	Rect shadowBottom = { o.bottom, (short) (o.left + 1), (short) (o.bottom + 1), (short) (o.right + 1) };

	fillSolid(s, &o, clip, false);
	fillSolid(s, &top, clip, true);
	fillSolid(s, &bottom, clip, true);
	fillSolid(s, &left, clip, true);
	fillSolid(s, &right, clip, true);
	fillSolid(s, &under, clip, true);
	fillSolid(s, &shadowRight, clip, true);
	fillSolid(s, &shadowBottom, clip, true);
	drawDocumentTitleBar(s, w, &o, clip);
}

// A rounded window: the outline follows the rounded corners; the title bar is black with a white title when the window is active
static void drawRounded(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect o = outlineOf(&w->frame, &w->content), area;
	int diameter = w->frame.diameter;
	uint32_t black = pixelValue(s->depth, true), white = pixelValue(s->depth, false);

	if (!intersect(&o, clip, &area) || !clipToScreen(s, &area))
		return;
	for (int y = area.top; y < area.bottom; y++)
	{
		for (int x = area.left; x < area.right; x++)
		{
			if (!insideRounded(&o, diameter, x, y))
				continue;

			bool edge = !insideRounded(&o, diameter, x - 1, y) || !insideRounded(&o, diameter, x + 1, y) ||
				!insideRounded(&o, diameter, x, y - 1) || !insideRounded(&o, diameter, x, y + 1);
			bool inBar = y < w->content.top - 1;

			putPixel(s, x, y, edge || y == w->content.top - 1 || (inBar && w->hilited) ? black : white);
		}
	}

	Rect bar = { (short) (o.top + 1), (short) (o.left + 1), (short) (w->content.top - 1), (short) (o.right - 1) };

	if (bar.bottom - bar.top >= 12 && bar.right - bar.left >= 40)
		drawTitle(s, w, &bar, clip, w->hilited);
}

// dBoxProc: one black pixel at the edge, one white, two black, then white up to the content
static void drawDBox(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect r = w->structure;

	fillSolid(s, &r, clip, true);
	InsetRect(&r, 1, 1);
	fillSolid(s, &r, clip, false);
	InsetRect(&r, 1, 1);
	fillSolid(s, &r, clip, true);
	InsetRect(&r, 2, 2);
	fillSolid(s, &r, clip, false);
}

// plainDBox and altDBoxProc: an outline, and for altDBoxProc a shadow of two pixels along the right and the bottom
static void drawPlain(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	Rect o = outlineOf(&w->frame, &w->content), inside = w->content;

	fillSolid(s, &o, clip, true);
	fillSolid(s, &inside, clip, false);
	if (w->frame.kind == kHIClassicFrameAltDBox)
	{
		Rect right = { (short) (o.top + 2), o.right, (short) (o.bottom + 2), (short) (o.right + 2) };
		Rect bottom = { o.bottom, (short) (o.left + 2), (short) (o.bottom + 2), (short) (o.right + 2) };

		fillSolid(s, &right, clip, true);
		fillSolid(s, &bottom, clip, true);
	}
}

static void drawFrame(const struct ScreenPixels* s, const struct HIScreenWindow* w, const Rect* clip)
{
	switch (w->frame.kind)
	{
		case kHIClassicFrameDocument:
			drawDocument(s, w, clip);
			break;
		case kHIClassicFrameRounded:
			drawRounded(s, w, clip);
			break;
		case kHIClassicFrameDBox:
			drawDBox(s, w, clip);
			break;
		case kHIClassicFramePlain:
		case kHIClassicFrameAltDBox:
			drawPlain(s, w, clip);
			break;
		default:
			break;
	}
}

// The screen's pixel for a 32-bit pixel of a picture (B, G, R, A in memory): at 1 and 8 bits black when it is dark, else white
static uint32_t imagePixel(int depth, const uint8_t* bgra)
{
	unsigned b = bgra[0], g = bgra[1], r = bgra[2];

	switch (depth)
	{
		case 1:
		case 2:
		case 4:
		case 8:
			return pixelValue(depth, (r * 30 + g * 59 + b * 11) / 100 < 0x80);
		case 16:
			return (uint32_t) (((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
		default:
			return 0xFF000000u | (r << 16) | (g << 8) | b;
	}
}

// The same in the nearest colour of the screen's colour table (the caller made the screen's device the current one)
static uint32_t imageColorPixel(int depth, const uint8_t* bgra)
{
	if (depth == 2 || depth == 4 || depth == 8)
	{
		RGBColor color = { bgra[2] * 0x101, bgra[1] * 0x101, bgra[0] * 0x101 };

		return (uint32_t) Color2Index(&color);
	}
	return imagePixel(depth, bgra);
}

// Puts the picture whose top left pixel is at (left, top) on the screen, where it is in clip: in colour, or at 8 bits and less
// in black and white
static void putImage(const struct ScreenPixels* s, short left, short top, size_t width, size_t height, const uint8_t* pixels,
	size_t rowBytes, const Rect* clip, bool color)
{
	Rect r = { top, left, (short) (top + (short) height), (short) (left + (short) width) }, area;
	const uint8_t* last = NULL;   // the pixel before and what it is on the screen: neighbours are often the same
	uint32_t value = 0;

	if (!intersect(&r, clip, &area) || !clipToScreen(s, &area))
		return;
	for (int y = area.top; y < area.bottom; y++)
	{
		for (int x = area.left; x < area.right; x++)
		{
			const uint8_t* pixel = pixels + (size_t) (y - top) * rowBytes + (size_t) (x - left) * 4;

			// a transparent pixel leaves the screen as it is (the corners that a menu's shadow leaves out)
			if (pixel[3] == 0)
				continue;
			if (!last || memcmp(last, pixel, 3) != 0)
				value = color ? imageColorPixel(s->depth, pixel) : imagePixel(s->depth, pixel);
			last = pixel;
			putPixel(s, x, y, value);
		}
	}
}

// The menu bar's place along the top of the screen: the Menu Manager's picture of the menu bar, or white with a black line along
// its bottom (Inside Macintosh volume I, Menu Manager)
static void drawMenuBarPlace(const struct ScreenPixels* s, const Rect* clip)
{
	short height = GetMBarHeight();

	if (height <= 0)
		return;
	if (g_screen.bar)
	{
		putImage(s, 0, 0, g_screen.barWidth, g_screen.barHeight, g_screen.bar, g_screen.barWidth * 4, clip, false);
		return;
	}

	Rect bar = { 0, 0, height, (short) s->width }, line = { (short) (height - 1), 0, height, (short) s->width };

	fillSolid(s, &bar, clip, false);
	fillSolid(s, &line, clip, true);
}

// The screen's corners are rounded (Inside Macintosh volume I, InitWindows: the desktop is a rounded rectangle with corners of
// 16 by 16): black outside the rounded rectangle
static void drawScreenCorners(const struct ScreenPixels* s, const Rect* clip)
{
	enum { kCorner = 16 };
	Rect all = { 0, 0, (short) s->height, (short) s->width };
	uint32_t black = pixelValue(s->depth, true);

	if (g_screen.squareCorners)
		return;
	for (int y = 0; y < s->height; y++)
	{
		if (y >= kCorner / 2 && y < s->height - kCorner / 2)
		{
			y = s->height - kCorner / 2 - 1;
			continue;
		}
		if (y < clip->top || y >= clip->bottom)
			continue;
		for (int x = 0; x < s->width; x++)
		{
			if (x >= kCorner / 2 && x < s->width - kCorner / 2)
				x = s->width - kCorner / 2;
			if (x >= clip->left && x < clip->right && !insideRounded(&all, kCorner, x, y))
				putPixel(s, x, y, black);
		}
	}
}

// The bits behind a menu that is down (_HIClassicScreenSaveBits)
struct SavedBits
{
	Rect area;
	size_t rowBytes;    // of the copy
	uint8_t* base;      // the screen's base address when they were saved
	int depth;
	bool changed;       // the Window Manager left changed's part of the area alone while the menu was down
	Rect changedArea;
	uint8_t bytes[];
};

// The menus that are down, the first the one pulled down first
enum { kMaxMenusDown = 16 };
static struct SavedBits* g_menusDown[kMaxMenusDown];
static unsigned g_menuDownCount;

#pragma mark Direct writes into the screen

// A program of the classic Mac OS draws straight into the screen's memory, qd.screenBits.baseAddr (Inside Macintosh volume I,
// QuickDraw: ShieldCursor, "the cursor is hidden while the program draws directly on the screen"; Imaging With QuickDraw: BitMap),
// where a window shows what is drawn in it. Here the windows' pixels are in their ports and the Window Manager paints them into the
// screen's block, so what a program wrote into the block has to become what the windows have: the window that shows a pixel of the
// block (the front one whose structure covers it) takes the pixel into its port, where the Window Manager paints from; a pixel
// that no window's content shows (the desk, the frames, the menu bar) stays in the block until the Window Manager paints there.
// The block is compared with what the Window Manager left (shadow) each time through the event loop and before the Window Manager
// writes into it, which finds every change, whatever way it was made; the comparison is left out while CoreGraphics says that
// nothing was written since the last one. Nothing the Window Manager
// itself draws is taken for a program's: it is accepted into the shadow when drawn (acceptScreen), and the part under a menu that is
// down, which the Menu Manager draws through QuickDraw, is accepted as it stands.

static bool shadowEnsure(const struct ScreenPixels* s)
{
	size_t length = s->rowBytes * (size_t) s->height;

	if (g_screen.shadow && g_screen.shadowLength == length && g_screen.shadowRowBytes == s->rowBytes &&
		g_screen.shadowHeight == (size_t) s->height && g_screen.shadowDepth == s->depth)
		return true;
	free(g_screen.shadow);
	g_screen.shadow = malloc(length);
	g_screen.shadowLength = g_screen.shadow ? length : 0;
	g_screen.shadowRowBytes = s->rowBytes;
	g_screen.shadowHeight = (size_t) s->height;
	g_screen.shadowDepth = s->depth;
	if (!g_screen.shadow)
		return false;
	memcpy(g_screen.shadow, s->base, length);
	return true;
}

static void pullOutside(const struct ScreenPixels* s, const Rect* area, const struct HIScreenWindow* list, ItemCount count);

// The Window Manager drew in area (global coordinates): what is there is what it left
static void acceptScreen(const struct ScreenPixels* s, const Rect* r)
{
	Rect area;

	_CGSDisplayFramebufferTouched();
	if (!shadowEnsure(s) || !intersect(r, &(Rect) { 0, 0, (short) s->height, (short) s->width }, &area))
		return;

	size_t first = (size_t) area.left * (size_t) s->depth / 8, last = ((size_t) area.right * (size_t) s->depth + 7) / 8;

	for (int y = area.top; y < area.bottom; y++)
		memcpy(g_screen.shadow + (size_t) y * s->rowBytes + first, s->base + (size_t) y * s->rowBytes + first, last - first);
	pullOutside(s, &area, NULL, 0);
}

// A window's port has the screen's pixels laid out for it (QDPorts.c: a window of the classic launcher gets a buffer of the display's
// size, its pixel map's bounds the display in the window's local coordinates), because on a Mac a window's pixel map is the screen's
// memory (Inside Macintosh: Imaging With QuickDraw, "The PixMap Record"): a program that computes the address of a pixel from the pixel
// map of its window may write anywhere on the screen through it, also outside the window. Here only the window's content of that buffer
// is shown, so the rest of it is kept equal to the screen: it takes what the screen has wherever the screen is accepted (pullOutside),
// and a pixel there that differs from what the screen had (the shadow) is one the program wrote, which goes into the screen's block as a
// direct write does (pushOutside, from syncDirect). A window whose buffer, place or size changed takes the whole screen again first.

// The pixel map of a window's port when it has the screen's depth, and what to add to a global point to have the map's local one
static const PixMap* outsideMap(const struct ScreenPixels* s, const struct HIScreenWindow* w, int* dx, int* dy)
{
	PixMapHandle handle = w->port ? _QDPortPixMap(w->port) : NULL;
	Rect portRect;

	if (!handle || !*handle || !(*handle)->baseAddr || (*handle)->pixelSize != s->depth)
		return NULL;
	GetPortBounds(w->port, &portRect);
	*dx = portRect.left - w->content.left;
	*dy = portRect.top - w->content.top;
	return *handle;
}

static uint8_t* mapRow(const PixMap* map, int ly)
{
	return (uint8_t*) map->baseAddr + (size_t) (ly - map->bounds.top) * (size_t) (map->rowBytes & 0x3FFF);
}

// Gives the pixels of row y between x0 and x1 that a program wrote to the windows that show them, a visible span at a time
static void takeDirectRow(const struct ScreenPixels* s, int y, int x0, int x1, const struct HIScreenWindow* list, ItemCount count)
{
	int x = x0;

	while (x < x1)
	{
		int end = x1;
		bool coveredByMenu = false;

		for (unsigned m = 0; m < g_menuDownCount; m++)
		{
			const Rect* a = &g_menusDown[m]->area;

			if (y < a->top || y >= a->bottom)
				continue;
			if (x >= a->left && x < a->right)
			{
				if (a->right < end)
					end = a->right;
				coveredByMenu = true;
				break;
			}
			if (a->left > x && a->left < end)
				end = a->left;
		}
		if (coveredByMenu)
		{
			x = end;
			continue;
		}

		const struct HIScreenWindow* hit = NULL;

		for (ItemCount i = count; i > 0; i--)
		{
			const struct HIScreenWindow* w = &list[i - 1];

			if (y < w->structure.top || y >= w->structure.bottom)
				continue;
			if (x >= w->structure.left && x < w->structure.right)
			{
				if (w->structure.right < end)
					end = w->structure.right;
				hit = w;
				break;
			}
			if (w->structure.left > x && w->structure.left < end)
				end = w->structure.left;
		}
		if (!hit)
		{
			x = end;
			continue;
		}
		if (y >= hit->content.top && y < hit->content.bottom)
		{
			if (x < hit->content.left)
			{
				if (hit->content.left < end)
					end = hit->content.left;
				x = end;
				continue;
			}
			if (x < hit->content.right)
			{
				if (hit->content.right < end)
					end = hit->content.right;

				int dx, dy;
				const PixMap* map = outsideMap(s, hit, &dx, &dy);

				if (map)
				{
					int ly = y + dy;

					if (ly >= map->bounds.top && ly < map->bounds.bottom)
					{
						int cx0 = x, cx1 = end;

						if (cx0 < map->bounds.left - dx)
							cx0 = map->bounds.left - dx;
						if (cx1 > map->bounds.right - dx)
							cx1 = map->bounds.right - dx;
						if (cx0 < cx1)
						{
							uint8_t* dst = mapRow(map, ly);
							const uint8_t* src = s->base + (size_t) y * s->rowBytes;

							if (s->depth < 8)
								copyBitRun(dst, (size_t) (cx0 + dx - map->bounds.left) * (size_t) s->depth,
									src, (size_t) cx0 * (size_t) s->depth, (size_t) (cx1 - cx0) * (size_t) s->depth);
							else
							{
								size_t bytes = (size_t) s->depth / 8;

								memcpy(dst + (size_t) (cx0 + dx - map->bounds.left) * bytes,
									src + (size_t) cx0 * bytes, (size_t) (cx1 - cx0) * bytes);
							}
						}
					}
				}
			}
		}
		x = end;
	}
}

// The global rectangle where map overlaps area, in [x0, x1) x [y0, y1); false if empty or wholly inside w->content
static bool outsideClip(const struct HIScreenWindow* w, const PixMap* map, int dx, int dy, const Rect* area,
	int* x0, int* x1, int* y0, int* y1)
{
	int left = map->bounds.left - dx, right = map->bounds.right - dx;
	int top = map->bounds.top - dy, bottom = map->bounds.bottom - dy;

	*x0 = area->left > left ? area->left : left;
	*x1 = area->right < right ? area->right : right;
	*y0 = area->top > top ? area->top : top;
	*y1 = area->bottom < bottom ? area->bottom : bottom;
	if (*x0 >= *x1 || *y0 >= *y1)
		return false;
	return !(*x0 >= w->content.left && *x1 <= w->content.right && *y0 >= w->content.top && *y1 <= w->content.bottom);
}

// The spans of row y between x0 and x1 (global) that are outside the window's content and inside its pixel map: up to two, in spans[]
static int outsideSpans(const struct HIScreenWindow* w, const PixMap* map, int dx, int dy, int y, int x0, int x1, int spans[2][2])
{
	int ly = y + dy, n = 0;

	if (ly < map->bounds.top || ly >= map->bounds.bottom)
		return 0;
	if (x0 < map->bounds.left - dx)
		x0 = map->bounds.left - dx;
	if (x1 > map->bounds.right - dx)
		x1 = map->bounds.right - dx;
	if (x0 >= x1)
		return 0;
	if (y < w->content.top || y >= w->content.bottom || x1 <= w->content.left || x0 >= w->content.right)
	{
		spans[0][0] = x0, spans[0][1] = x1;
		return 1;
	}
	if (x0 < w->content.left)
		spans[n][0] = x0, spans[n][1] = w->content.left, n++;
	if (x1 > w->content.right)
		spans[n][0] = w->content.right, spans[n][1] = x1, n++;
	return n;
}

// The window ports whose buffers outside the content are known to hold the screen, with what they were when they took it
enum { kMaxOutside = 64 };
static struct OutsideState
{
	CGrafPtr port;
	const void* base;
	int originH, originV;  // the global point of the map's top left
	Rect content;
} g_outside[kMaxOutside];
static unsigned g_outsideCount;

static struct OutsideState* outsideState(CGrafPtr port)
{
	for (unsigned i = 0; i < g_outsideCount; i++)
		if (g_outside[i].port == port)
			return &g_outside[i];
	return NULL;
}

// Whether the window's buffer took the screen and is where it was then
static bool outsideCurrent(const struct HIScreenWindow* w, const PixMap* map, int dx, int dy)
{
	const struct OutsideState* o = outsideState(w->port);

	return o && o->base == map->baseAddr && o->originH == map->bounds.left - dx && o->originV == map->bounds.top - dy &&
		EqualRect(&o->content, &w->content);
}

static void outsideRemember(const struct HIScreenWindow* w, const PixMap* map, int dx, int dy)
{
	struct OutsideState* o = outsideState(w->port);

	if (!o)
	{
		if (g_outsideCount == kMaxOutside)
			memmove(&g_outside[0], &g_outside[1], (kMaxOutside - 1) * sizeof(g_outside[0]));
		else
			g_outsideCount++;
		o = &g_outside[g_outsideCount - 1];
	}
	*o = (struct OutsideState) { w->port, map->baseAddr, map->bounds.left - dx, map->bounds.top - dy, w->content };
}

// Copies the screen in area (global) into the buffers of the windows outside their content (all the windows of the screen when list is NULL)
static void pullOutside(const struct ScreenPixels* s, const Rect* area, const struct HIScreenWindow* list, ItemCount count)
{
	struct HIScreenWindow* own = NULL;
	Rect r;

	if (!intersect(area, &(Rect) { 0, 0, (short) s->height, (short) s->width }, &r))
		return;
	if (!list)
	{
		count = _HIWindowsCopyScreenList(&own);
		list = own;
	}
	for (ItemCount i = 0; i < count; i++)
	{
		if (r.left >= list[i].content.left && r.right <= list[i].content.right &&
			r.top >= list[i].content.top && r.bottom <= list[i].content.bottom)
			continue;
		int dx, dy, x0, x1, y0, y1, spans[2][2];
		const PixMap* map = outsideMap(s, &list[i], &dx, &dy);

		if (!map || !outsideClip(&list[i], map, dx, dy, &r, &x0, &x1, &y0, &y1))
			continue;
		bool fullWidth = x0 >= list[i].content.left && x1 <= list[i].content.right;

		for (int y = y0; y < y1; y++)
		{
			if (fullWidth && y >= list[i].content.top && y < list[i].content.bottom)
			{
				y = list[i].content.bottom - 1;
				continue;
			}
			int n = outsideSpans(&list[i], map, dx, dy, y, x0, x1, spans);
			uint8_t* row = n ? mapRow(map, y + dy) : NULL;
			const uint8_t* screen = s->base + (size_t) y * s->rowBytes;

			for (int k = 0; k < n; k++)
			{
				size_t from = (size_t) (spans[k][0] + dx - map->bounds.left) * (size_t) s->depth;

				if (s->depth < 8)
					copyBitRun(row, from, screen, (size_t) spans[k][0] * (size_t) s->depth, (size_t) (spans[k][1] - spans[k][0]) * (size_t) s->depth);
				else
					memcpy(row + from / 8, screen + (size_t) spans[k][0] * (size_t) s->depth / 8,
						(size_t) (spans[k][1] - spans[k][0]) * (size_t) s->depth / 8);
			}
		}
	}
	free(own);
}

// Puts the pixels the program wrote into the windows' buffers outside their content into the screen's block (the shadow is what the screen
// had); a window that has not taken the screen, or whose buffer or place changed, takes it now instead. Says whether it wrote any.
static bool pushPixels(const struct ScreenPixels* s, const struct ScreenPixels* shadow, const PixMap* map, int dx, int dy, int y, int x0, int x1)
{
	bool wrote = false;

	for (int x = x0; x < x1; x++)
	{
		uint32_t value = mapPixel(map, x + dx, y + dy);

		if (value != screenPixel(shadow, x, y))
		{
			putPixel(s, x, y, value);
			wrote = true;
		}
	}
	return wrote;
}

static bool pushOutside(const struct ScreenPixels* s, const struct HIScreenWindow* list, ItemCount count)
{
	Rect all = { 0, 0, (short) s->height, (short) s->width };
	struct ScreenPixels shadow = *s;
	bool wrote = false;
	const size_t depth = (size_t) s->depth;

	shadow.base = g_screen.shadow;
	for (ItemCount i = 0; i < count; i++)
	{
		int dx, dy, x0, x1, y0, y1, spans[2][2];
		const PixMap* map = outsideMap(s, &list[i], &dx, &dy);

		if (!map)
			continue;
		bool hasOutside = outsideClip(&list[i], map, dx, dy, &all, &x0, &x1, &y0, &y1);

		if (!outsideCurrent(&list[i], map, dx, dy))
		{
			if (hasOutside)
				pullOutside(s, &all, &list[i], 1);
			outsideRemember(&list[i], map, dx, dy);
			continue;
		}
		if (!hasOutside)
			continue;
		// the bit of the map where a global x is, less the screen's: the same in both when it is a multiple of 8
		bool aligned = (((size_t) (dx - map->bounds.left) * depth) & 7) == 0 && dx >= map->bounds.left;
		bool fullWidth = x0 >= list[i].content.left && x1 <= list[i].content.right;

		for (int y = y0; y < y1; y++)
		{
			if (fullWidth && y >= list[i].content.top && y < list[i].content.bottom)
			{
				y = list[i].content.bottom - 1;
				continue;
			}
			int n = outsideSpans(&list[i], map, dx, dy, y, x0, x1, spans);
			const uint8_t* row = n ? mapRow(map, y + dy) : NULL;
			const uint8_t* then = g_screen.shadow + (size_t) y * s->rowBytes;

			for (int k = 0; k < n; k++)
			{
				int x = spans[k][0], x1Span = spans[k][1];

				if (!aligned)
				{
					wrote |= pushPixels(s, &shadow, map, dx, dy, y, x, x1Span);
					continue;
				}
				// pixels up to a byte boundary, then whole bytes compared at once, then the rest
				int head = x;

				while (head < x1Span && ((size_t) head * depth) & 7)
					head++;
				wrote |= pushPixels(s, &shadow, map, dx, dy, y, x, head);
				int tail = head + (int) ((((size_t) (x1Span - head) * depth) / 8) * 8 / depth);

				if (tail > head && memcmp(row + ((size_t) (head + dx - map->bounds.left) * depth) / 8,
						then + ((size_t) head * depth) / 8, ((size_t) (tail - head) * depth) / 8) != 0)
					wrote |= pushPixels(s, &shadow, map, dx, dy, y, head, tail);
				wrote |= pushPixels(s, &shadow, map, dx, dy, y, tail, x1Span);
			}
		}
	}
	// the windows that are not on the screen take it again when they are
	for (unsigned j = 0; j < g_outsideCount;)
	{
		ItemCount i;

		for (i = 0; i < count && list[i].port != g_outside[j].port; i++)
			;
		if (i == count)
			g_outside[j] = g_outside[--g_outsideCount];
		else
			j++;
	}
	return wrote;
}

// Whether pixel x of two rows of the screen's layout differs
static inline bool pixelDiffers(const uint8_t* a, const uint8_t* b, int depth, int x)
{
	switch (depth)
	{
		case 8:
			return a[x] != b[x];
		case 16:
			return ((const uint16_t*) a)[x] != ((const uint16_t*) b)[x];
		case 32:
			return ((const uint32_t*) a)[x] != ((const uint32_t*) b)[x];
		default:
		{
			size_t bit = (size_t) x * (size_t) depth;
			unsigned mask = ((1u << depth) - 1) << (8 - (size_t) depth - bit % 8);

			return ((a[bit / 8] ^ b[bit / 8]) & mask) != 0;
		}
	}
}

// Says whether the program had written into the block
static bool syncDirect(void)
{
	struct ScreenPixels s;
	struct HIScreenWindow* list = NULL;
	ItemCount count;
	bool changed = false;

	// The calls that a definition function makes come here too. What the Window Manager has painted by then, of windows that others
	// cover, is not the program's: paint accepts it at the end.
	if (g_screen.definitionDraws)
		return false;
	if (!g_screen.on || !screenPixels(&s) || !shadowEnsure(&s))
		return false;
	count = _HIWindowsCopyScreenList(&list);
	bool pushed = pushOutside(&s, list, count);

	// asked before the comparison, so that a write made during it counts for the next one
	uint64_t writes = _CGSDisplayFramebufferWrites(s.display);

	if (writes && writes == g_screen.comparedWrites && !pushed)
	{
		free(list);
		return false;
	}
	g_screen.comparedWrites = writes;
	// the shadow has the block's layout (shadowEnsure)
	for (int y = 0; (y = leafNextDifferentRow(s.base, g_screen.shadow, s.rowBytes, y, s.height)) < s.height; y++)
	{
		const uint8_t* now = s.base + (size_t) y * s.rowBytes;
		uint8_t* then = g_screen.shadow + (size_t) y * s.rowBytes;
		size_t first = 0, last = s.rowBytes;

		changed = true;
		while (now[first] == then[first])
			first++;
		while (now[last - 1] == then[last - 1])
			last--;
		// the pixels of the bytes that differ
		int x0 = (int) (first * 8 / (size_t) s.depth), x1 = (int) ((last * 8 + (size_t) s.depth - 1) / (size_t) s.depth);

		if (x1 > s.width)
			x1 = s.width;
		// Only the pixels that differ were written. Between two of them the block may be older than the port of the window there,
		// which drew something that is not painted yet.
		for (int x = x0; x < x1;)
		{
			while (x < x1 && !pixelDiffers(now, then, s.depth, x))
				x++;

			int end = x;

			while (end < x1 && pixelDiffers(now, then, s.depth, end))
				end++;
			if (x < end)
				takeDirectRow(&s, y, x, end, list, count);
			x = end;
		}
		memcpy(then + first, now + first, last - first);
		// and the windows' buffers outside their content have it, as they have the rest of the screen
		if (count > 0)
			pullOutside(&s, &(Rect) { (short) y, (short) x0, (short) (y + 1), (short) x1 }, list, count);
	}
	free(list);
	if (changed)
		_CGSDisplayFramebufferTouched();
	return changed;
}

// Paints the part of the screen in area: the desk and the menu bar (with desk), then the windows from the back to the front.
// With from, the windows behind it are left as they are (the area is in its content, which covers them).
static void paintArea(const Rect* area, WindowRef from, bool desk)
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
		drawScreenCorners(&s, area);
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
	// The windows are shown on the desk only: the gray region is the screen less the menu bar (Macintosh Toolbox Essentials,
	// Window Manager, "Windows on the Desktop" and ClipAbove: the Window Manager clips what it draws to the desktop region).
	// A window that covers the menu bar's place, or a screen corner, leaves them as they are.
	Rect gray = *area;
	short bar = GetMBarHeight();
	bool drew = false;

	if (gray.top < bar)
		gray.top = bar;
	for (ItemCount i = first; i < count && gray.top < gray.bottom; i++)
	{
		Rect part;

		if (!intersect(&list[i].structure, &gray, &part))
			continue;
		if (!(from && i == first))
		{
			if (list[i].definition)
			{
				bool nested = g_screen.definitionDraws;

				g_screen.definitionDraws = true;
				_HIWindowDrawWithDefinition(list[i].window, &part);
				g_screen.definitionDraws = nested;
			}
			else
				drawFrame(&s, &list[i], &gray);
		}
		copyContent(&s, &list[i], &gray);
		drew = true;
	}
	if (drew)
		drawScreenCorners(&s, &gray);
	free(list);
}

// paintArea, except where a menu is down from the menu at index `first` on: a menu stays on top of the screen until the Menu
// Manager takes it away (Inside Macintosh volume I, Menu Manager: the bits behind a menu are saved and restored), so a window that
// shows what it drew meanwhile leaves the menu alone; the part left out is painted when the menu goes.
static void paintBelowMenus(const Rect* area, WindowRef from, bool desk, unsigned first)
{
	for (unsigned i = first; i < g_menuDownCount; i++)
	{
		struct SavedBits* menu = g_menusDown[i];
		Rect hidden;

		if (!intersect(area, &menu->area, &hidden))
			continue;
		if (menu->changed)
			UnionRect(&menu->changedArea, &hidden, &menu->changedArea);
		else
			menu->changedArea = hidden;
		menu->changed = true;

		// the bands of area above, below, left and right of the menu
		Rect bands[4] = {
			{ area->top, area->left, hidden.top, area->right },
			{ hidden.bottom, area->left, area->bottom, area->right },
			{ hidden.top, area->left, hidden.bottom, hidden.left },
			{ hidden.top, hidden.right, hidden.bottom, area->right },
		};

		for (int b = 0; b < 4; b++)
		{
			if (bands[b].top < bands[b].bottom && bands[b].left < bands[b].right)
				paintBelowMenus(&bands[b], from, desk, i + 1);
		}
		return;
	}
	paintArea(area, from, desk);
}

static void paint(const Rect* area, WindowRef from, bool desk)
{
	struct ScreenPixels s;

	syncDirect();
	paintBelowMenus(area, from, desk, 0);
	if (g_screen.on && screenPixels(&s))
		acceptScreen(&s, area);
}

#pragma mark The Menu Manager

void _HIClassicScreenSetMenuBar(const void* pixels, size_t width, size_t height, size_t rowBytes)
{
	struct ScreenPixels s;

	if (!g_screen.on)
		return;
	free(g_screen.bar);
	g_screen.bar = NULL;
	if (pixels && width && height && (g_screen.bar = malloc(width * height * 4)) != NULL)
	{
		for (size_t y = 0; y < height; y++)
			memcpy(g_screen.bar + y * width * 4, (const uint8_t*) pixels + y * rowBytes, width * 4);
		g_screen.barWidth = width;
		g_screen.barHeight = height;
	}
	if (screenPixels(&s))
	{
		Rect all = { 0, 0, (short) s.height, (short) s.width };

		syncDirect();
		drawMenuBarPlace(&s, &all);
		drawScreenCorners(&s, &all);
		acceptScreen(&s, &all);
	}
}

void _HIClassicScreenPutImage(const Rect* r, const void* pixels, size_t rowBytes, bool color)
{
	struct ScreenPixels s;
	GDHandle device = GetGDevice();

	if (!g_screen.on || !r || !pixels || !screenPixels(&s))
		return;
	syncDirect();
	SetGDevice(GetMainDevice());
	putImage(&s, r->left, r->top, (size_t) (r->right - r->left), (size_t) (r->bottom - r->top), pixels, rowBytes, r, color);
	SetGDevice(device);
	acceptScreen(&s, r);
}

void* _HIClassicScreenSaveBits(const Rect* r)
{
	struct ScreenPixels s;
	Rect area;

	if (!g_screen.on || !r || !screenPixels(&s) || !intersect(r, &(Rect) { 0, 0, (short) s.height, (short) s.width }, &area))
		return NULL;

	// whole bytes of the screen's rows, from the byte of the left edge to the byte of the right one
	size_t first = (size_t) area.left * (size_t) s.depth / 8, last = ((size_t) area.right * (size_t) s.depth + 7) / 8;
	size_t rowBytes = last - first, height = (size_t) (area.bottom - area.top);
	struct SavedBits* saved = malloc(sizeof(*saved) + rowBytes * height);

	if (!saved)
		return NULL;
	saved->area = area;
	saved->rowBytes = rowBytes;
	saved->base = s.base;
	saved->depth = s.depth;
	saved->changed = false;
	for (size_t y = 0; y < height; y++)
		memcpy(saved->bytes + y * rowBytes, s.base + (size_t) (area.top + (int) y) * s.rowBytes + first, rowBytes);
	if (g_menuDownCount < kMaxMenusDown)
		g_menusDown[g_menuDownCount++] = saved;
	return saved;
}

void _HIClassicScreenRestoreBits(void* bits)
{
	struct SavedBits* saved = bits;
	struct ScreenPixels s;

	if (!saved)
		return;
	for (unsigned i = 0; i < g_menuDownCount; i++)
	{
		if (g_menusDown[i] == saved)
		{
			memmove(&g_menusDown[i], &g_menusDown[i + 1], (g_menuDownCount - i - 1) * sizeof(g_menusDown[0]));
			g_menuDownCount--;
			break;
		}
	}
	// A screen that changed in the meantime (another depth) is painted again instead
	if (g_screen.on && screenPixels(&s) && s.base == saved->base && s.depth == saved->depth)
	{
		size_t first = (size_t) saved->area.left * (size_t) s.depth / 8;

		for (int y = saved->area.top; y < saved->area.bottom; y++)
			memcpy(s.base + (size_t) y * s.rowBytes + first, saved->bytes + (size_t) (y - saved->area.top) * saved->rowBytes, saved->rowBytes);
		acceptScreen(&s, &saved->area);
	}
	else
		_HIClassicScreenInvalidate(&saved->area);
	// What the Window Manager left alone under the menu is painted now
	if (saved->changed)
		paint(&saved->changedArea, NULL, true);
	free(saved);
}

#pragma mark Tracking

// Inverts a pixel: black and white change places at every depth (the other colours become their complements)
static void invertPixel(const struct ScreenPixels* s, int x, int y)
{
	uint8_t* row = s->base + (size_t) y * s->rowBytes;

	switch (s->depth)
	{
		case 1:
			row[x >> 3] ^= (uint8_t) (0x80 >> (x & 7));
			break;
		case 2:
		case 4:
			row[(size_t) x * (size_t) s->depth / 8] ^= (uint8_t) (((1u << s->depth) - 1) << (8 - s->depth - ((size_t) x * (size_t) s->depth) % 8));
			break;
		case 8:
			row[x] ^= 0xFF;
			break;
		case 16:
			((uint16_t*) row)[x] ^= 0x7FFF;
			break;
		default:
			((uint32_t*) row)[x] ^= 0x00FFFFFFu;
			break;
	}
}

void _HIClassicScreenInvert(const Rect* r)
{
	struct ScreenPixels s;
	Rect area = *r;

	if (!g_screen.on || !r || !screenPixels(&s) || !clipToScreen(&s, &area))
		return;
	syncDirect();
	for (int y = area.top; y < area.bottom; y++)
		for (int x = area.left; x < area.right; x++)
			invertPixel(&s, x, y);
	acceptScreen(&s, &area);
}

// Inverts the pixels of the line (a rectangle one pixel high or wide) where the gray pattern has a black pixel
static void invertGray(const struct ScreenPixels* s, Rect line)
{
	if (!clipToScreen(s, &line))
		return;
	for (int y = line.top; y < line.bottom; y++)
		for (int x = line.left; x < line.right; x++)
			if (((x + y) & 1) == 0)
				invertPixel(s, x, y);
}

// The outline is drawn as QuickDraw draws with the gray pattern in the XOR mode (Inside Macintosh volume I, DragGrayRgn and
// GrowWindow): drawing it again takes it away
void _HIClassicScreenGrayOutline(const Rect* r, short titleRow, short scrollColumn, short scrollRow)
{
	struct ScreenPixels s;

	if (!g_screen.on || !r || r->right - r->left < 2 || r->bottom - r->top < 2 || !screenPixels(&s))
		return;
	syncDirect();
	invertGray(&s, (Rect) { r->top, r->left, (short) (r->top + 1), r->right });
	invertGray(&s, (Rect) { (short) (r->bottom - 1), r->left, r->bottom, r->right });
	invertGray(&s, (Rect) { (short) (r->top + 1), r->left, (short) (r->bottom - 1), (short) (r->left + 1) });
	invertGray(&s, (Rect) { (short) (r->top + 1), (short) (r->right - 1), (short) (r->bottom - 1), r->right });
	if (titleRow > r->top && titleRow < r->bottom - 1)
		invertGray(&s, (Rect) { titleRow, (short) (r->left + 1), (short) (titleRow + 1), (short) (r->right - 1) });
	if (scrollColumn > r->left && scrollColumn < r->right - 1)
		invertGray(&s, (Rect) { (short) (titleRow > r->top ? titleRow + 1 : r->top + 1), scrollColumn, (short) (r->bottom - 1),
			(short) (scrollColumn + 1) });
	if (scrollRow > r->top && scrollRow < r->bottom - 1)
		invertGray(&s, (Rect) { scrollRow, (short) (r->left + 1), (short) (scrollRow + 1), (short) (r->right - 1) });
	acceptScreen(&s, r);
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
// The end of a call of the program. What the Window Manager painted into the screen's block is already accepted (paint,
// acceptScreen). What else changed there during the call the program drew, through a port whose bit image is the screen (Inside
// Macintosh volume I, QuickDraw, "GrafPorts"): it goes into the windows that show those pixels, as the program's own writes into
// the block do, so that a later paint of the windows keeps it.
void _HIClassicScreenAcceptBlock(void)
{
	// (not in the middle of the Window Manager's painting: a window may show there that the next one to be painted covers)
	if (!g_screen.on || g_screen.definitionDraws)
		return;
	syncDirect();
	// what was drawn is shown even while the program does not come back to its event loop
	_CGSDisplayFramebufferPresentDue();
}

// Paints the screen again as a whole when its pixels changed under the Window Manager (another depth, or another block), which clears
// them. Says whether it did.
Boolean _HIClassicScreenRepaintChanged(void)
{
	struct ScreenPixels s;

	if (!g_screen.on || !screenPixels(&s))
		return false;
	if (s.base == g_screen.base && s.rowBytes == g_screen.rowBytes && (size_t) s.depth == g_screen.depth)
		return false;
	g_screen.base = s.base;
	g_screen.rowBytes = s.rowBytes;
	g_screen.depth = (size_t) s.depth;

	Rect all = { 0, 0, (short) s.height, (short) s.width };

	paint(&all, NULL, true);
	return true;
}

// When the screen's block was last compared with its shadow, and whether the program had written into it then
static uint64_t g_checkedAt;
static bool g_checkedChanged;

// The look at the screen from the event loop, which runs many times a second in a program that waits for events. Where writes into
// the block are counted the look costs little. Elsewhere it compares the whole block, which is costly in an emulated program, so
// while the program does not write into the screen it is done ten times a second.
// A write is not lost meanwhile: the block differs from the shadow until it is looked at, and whatever paints or draws over the
// block looks first.
void _HIClassicScreenPoll(void)
{
	if (!g_screen.on)
		return;
	if (!g_screen.comparedWrites && !g_checkedChanged && clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - g_checkedAt < 100 * NSEC_PER_MSEC)
	{
		_HIClassicScreenRepaintChanged();
		return;
	}
	_HIClassicScreenCheck();
}

// Says whether the program wrote into the screen's block or the screen was painted again as a whole
Boolean _HIClassicScreenCheck(void)
{
	if (_HIClassicScreenRepaintChanged())
		return true;
	g_checkedAt = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
	g_checkedChanged = syncDirect();
	return g_checkedChanged;
}

#pragma mark Closing

// The window system's close button of the screen asks the program to quit (ClassicClose.h decides). A program that takes Apple events
// gets the quit Apple event through the Apple Event Manager, as WaitNextEvent hands it out. The question to the user is a standard
// alert on the screen, run from the main run loop: a program that is not running the run loop (stuck in a loop of its own)
// cannot answer it, and then the window system's own "not responding" handling is what the user has, the same as for any window
// that the main thread does not service (the pings of the window system are answered from the main run loop only).
static struct HIClassicClose g_close;
static CFRunLoopTimerRef g_closeTimer;

static void scheduleClose(CFAbsoluteTime when, CFRunLoopTimerCallBack callback)
{
	if (g_closeTimer)
	{
		CFRunLoopTimerInvalidate(g_closeTimer);
		CFRelease(g_closeTimer);
	}
	g_closeTimer = CFRunLoopTimerCreate(NULL, when, 0, 0, 0, callback, NULL);
	if (g_closeTimer)
		CFRunLoopAddTimer(CFRunLoopGetMain(), g_closeTimer, kCFRunLoopCommonModes);
}

// Ends the program as ExitToShell does: the program is done, and the process with it
static void forceQuit(void)
{
	exit(0);
}

static void askForceQuit(CFRunLoopTimerRef timer, void* info)
{
	AlertStdCFStringAlertParamRec param;
	DialogRef alert = NULL;
	DialogItemIndex hit = 0;

	GetStandardAlertDefaultParams(&param, kStdCFStringAlertVersionOne);
	param.defaultText = CFSTR("Force Quit");
	param.cancelText = CFSTR("Cancel");
	param.defaultButton = kAlertStdAlertOKButton;
	param.cancelButton = kAlertStdAlertCancelButton;
	if (CreateStandardAlert(kAlertCautionAlert, CFSTR("Do you want to force this program to quit?"),
		CFSTR("Any unsaved work in it will be lost."), &param, &alert) == noErr)
		RunStandardAlert(alert, NULL, &hit);
	if (hit == kAlertStdAlertOKButton)
		forceQuit();
	HIClassicCloseCancelled(&g_close);
}

static void waitedForQuit(CFRunLoopTimerRef timer, void* info)
{
	if (HIClassicCloseWaitOver(&g_close, CFAbsoluteTimeGetCurrent()))
		askForceQuit(timer, info);
}

// For the layer that runs a program on the screen and closes it in its own way: handler is called on the main thread for each close
// request, instead of the quit Apple event and the question above. NULL goes back to these.
static void (*g_closeHandler)(void);

void _HIClassicScreenSetCloseHandler(void (*handler)(void))
{
	g_closeHandler = handler;
}

// A close request of the window system for the screen
void _HIClassicScreenCloseRequested(void)
{
	if (g_closeHandler)
	{
		g_closeHandler();
		return;
	}
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();

	switch (HIClassicCloseRequest(&g_close, now))
	{
		case kHIClassicCloseSendQuit:
			if (_HISendQuitAppleEvent(true) == noErr)
				scheduleClose(now + kHIClassicCloseWait, waitedForQuit);
			else
			{
				HIClassicCloseQuitNotSent(&g_close);
				scheduleClose(now, askForceQuit);
			}
			break;
		case kHIClassicCloseAsk:
			scheduleClose(now, askForceQuit);
			break;
		default:
			break;
	}
}

Boolean _HIClassicScreenIsSurface(CGSWindowID window)
{
	return g_screen.on && window == g_screen.surface;
}

#pragma mark Starting

// For the layer that launches a classic program whose windows are windows of the window system (it does not get the classic
// screen): its main screen (qd.screenBits, the main device, the low-memory screen globals, the pointer and the windows'
// global coordinates) is width by height, centred on the host display, instead of the host display's size. The windows stay windows
// of the window system; the Window Manager and the Menu Manager add the screen's place (_HIClassicHostOffset) to the places they
// give the window system and take it from the ones they are told. Before any window of the program is made and before the program
// looks at the screen. noErr; paramErr when the size does not fit the host display (the program then has the host display's size).
static CGPoint g_hostOffset;

CGPoint _HIClassicHostOffset(void)
{
	return g_hostOffset;
}

OSStatus _HIClassicDisplaySetSize(SInt16 width, SInt16 height)
{
	CGDirectDisplayID display = CGMainDisplayID();
	CGPoint origin;

	if (g_screen.on || width <= 0 || height <= 0)
		return noErr;
	if (_CGSDisplaySetLogicalSize(display, CGSizeMake(width, height)) != kCGErrorSuccess ||
		_CGSDisplayGetLogicalOrigin(display, &origin) != kCGErrorSuccess)
		return paramErr;
	g_hostOffset = origin;
	return noErr;
}

// For the layer that launches a classic program (the classic layer): the program gets the classic screen, width by height
// (0 for the size of the main display), shown at scale (1 to 4: each pixel of the screen is scale by scale pixels of the window;
// a scale at which the screen does not fit the display is stepped down) as a window titled title (a C string in Mac OS Roman, may be NULL), with the
// desk painted in deskPattern (NULL for the standard gray). Before any window of the program is made, and before the program
// looks at the screen. appleEventAware: the program takes Apple events (the highLevelEventAware flag of its SIZE resource), which is how
// the window system's close button asks it to quit. noErr, or the error of the window system (the program then gets the windows of the window system).
OSStatus _HIClassicScreenBegin(SInt16 width, SInt16 height, SInt16 scale, const char* title, const Pattern* deskPattern, Boolean appleEventAware)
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
	// The window system's close button asks the program to quit (see closeRequested)
	_CGSWindowSetStyle(cid, wid, kCGSWindowStyleFixedSize);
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

	_QDSetWindowPortsOnScreen(true);
	_QDSetPortBitsAreScreen(true);
	_QDSetClassicScreen(true);
	g_screen.on = true;
	g_screen.surface = wid;
	g_screen.shown = frame.size;
	memset(&g_close, 0, sizeof(g_close));
	g_close.aware = appleEventAware;
	_HIWindowsObserveWindowSystem();
	g_screen.desk = deskPattern ? *deskPattern : kGray;
	_HIClassicScreenCheck();
	return noErr;
}

// Another size of the classic screen, for a program that switches the mode of its monitor: width by height pixels, each across by down
// pixels of the window, which keeps its size (so width * across and height * down stay what they are). A scale in each direction, because
// the modes of a monitor need not all have square pixels. The depth is SetDepth's, and the pixels are lost with a change of either. The
// windows of the program stay where they are. paramErr for a size that does not fill the window.
OSStatus _HIClassicScreenSetMode(SInt16 width, SInt16 height, SInt16 across, SInt16 down)
{
	CGDirectDisplayID display = CGMainDisplayID();

	if (!g_screen.on || width <= 0 || height <= 0 || across <= 0 || down <= 0 || width * across != (int) g_screen.shown.width ||
		height * down != (int) g_screen.shown.height)
		return paramErr;

	CGSConnectionID cid = CGSMainConnectionID();
	CGRect before = CGDisplayBounds(display);

	if (_CGSDisplaySetScreenWindow(display, cid, g_screen.surface, CGSizeMake(width, height)) != kCGErrorSuccess)
		return paramErr;
	if (_CGSDisplaySetScreenWindowScales(display, (uint32_t) across, (uint32_t) down) != kCGErrorSuccess)
		return paramErr;
	g_across = down >= 2 * across ? 2 : 1;
	g_low = height < 342;
	if (before.size.width != width || before.size.height != height)
		g_screen.base = NULL;   // all of it is painted again
	return noErr;
}

// Whether the desk goes into the corners of the screen. The Window Manager of the Macintosh rounds them (drawScreenCorners); a program
// for another machine with the same managers has the whole screen.
void _HIClassicScreenSetSquareCorners(Boolean square)
{
	g_screen.squareCorners = square;
	if (g_screen.on)
	{
		g_screen.base = NULL;
		_HIClassicScreenCheck();
	}
}

// The height of the title bars of the windows made after it, with the line under them: 19 pixels, or down to 13 for a screen with few
// lines and a low system font. paramErr for another height.
OSStatus _HIClassicScreenSetTitleBarHeight(SInt16 height)
{
	if (height < kLowTitleBar || height > kTitleBar)
		return paramErr;
	g_titleBar = height;
	return noErr;
}

// The same for the menu bar, of 20 pixels or down to 13. To be set before the menu bar is drawn.
OSStatus _HIClassicScreenSetMenuBarHeight(SInt16 height)
{
	if (height < kLowMenuBar || height > kMenuBar)
		return paramErr;
	g_menuBar = height;
	return noErr;
}

SInt16 _HIClassicScreenMenuBarHeight(void)
{
	return g_menuBar;
}

#else

// 64-bit programs have no classic Window Manager
CGPoint _HIClassicHostOffset(void)
{
	return CGPointZero;
}

Boolean _HIClassicScreenOn(void)
{
	return false;
}

SInt16 _HIClassicScreenMenuBarHeight(void)
{
	return 20;
}

void _HIClassicScreenInvalidate(const Rect* global)
{
}

void _HIClassicScreenWindowDrew(WindowRef window, const Rect* global)
{
}

void _HIClassicScreenAcceptBlock(void)
{
}

Boolean _HIClassicScreenRepaintChanged(void)
{
	return false;
}

Boolean _HIClassicScreenCheck(void)
{
	return false;
}

void _HIClassicScreenPoll(void)
{
}

void _HIClassicScreenCloseRequested(void)
{
}

Boolean _HIClassicScreenIsSurface(CGSWindowID window)
{
	return false;
}

void _HIClassicScreenInvert(const Rect* r)
{
}

void _HIClassicScreenSetMenuBar(const void* pixels, size_t width, size_t height, size_t rowBytes)
{
}

void _HIClassicScreenPutImage(const Rect* r, const void* pixels, size_t rowBytes, bool color)
{
}

void* _HIClassicScreenSaveBits(const Rect* r)
{
	return NULL;
}

void _HIClassicScreenRestoreBits(void* saved)
{
}

void _HIClassicScreenGrayOutline(const Rect* r, short titleRow, short scrollColumn, short scrollRow)
{
}

#endif
