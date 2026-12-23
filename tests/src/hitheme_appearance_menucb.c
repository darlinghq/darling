/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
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

#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>

#ifndef __LP64__

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Darling's own behaviour where Mac OS X 10.14.4 differs or crashes; the checks run in Darling only
static Boolean underDarling(void)
{
	return access("/Volumes/SystemRoot", F_OK) == 0;
}
#define CHECK_DARLING(cond) do { if (underDarling()) CHECK(cond); } while (0)

static GWorldPtr g_world;
static PixMapHandle g_pix;

// The port is 100 by 100 pixels with its origin at (10, 10): local (x, y) is pixel (x - 10, y - 10)
static UInt32 pixel(int x, int y)
{
	const UInt8 *row = (const UInt8 *) GetPixBaseAddr(g_pix) + (long) (y - 10) * GetPixRowBytes(g_pix);
	return ((const UInt32 *) row)[x - 10] & 0xFFFFFF;
}

static void paintWhite(void)
{
	RGBColor c = { 0xFFFF, 0xFFFF, 0xFFFF };
	RGBColor black = { 0, 0, 0 };
	Rect all = { 10, 10, 110, 110 };
	RGBForeColor(&c);
	PaintRect(&all);
	RGBForeColor(&black);
}

static void openPort(void)
{
	Rect bounds = { 0, 0, 100, 100 };
	if (NewGWorld(&g_world, 32, &bounds, NULL, NULL, 0) != noErr)
		exit(1);
	g_pix = GetGWorldPixMap(g_world);
	LockPixels(g_pix);
	SetGWorld(g_world, NULL);
	SetOrigin(10, 10);
}

static int finish(const char *name)
{
	UnlockPixels(g_pix);
	DisposeGWorld(g_world);
	if (g_failures != 0)
	{
		printf("%s: %d failure(s)\n", name, g_failures);
		return 1;
	}
	printf("PASS %s\n", name);
	return 0;
}

// The menu callbacks of Appearance 1.0.1 (Inside Macintosh: Mac OS 8 Toolbox Reference, Appearance Manager):
// DrawThemeMenuTitle and DrawThemeMenuItem draw the background, then call the program's function with the rectangle it
// draws in, the port's depth, whether it is a color device and the caller's data, with the item's clip held to the item
// and the foreground color the theme's for the state. Hand-run under Darling: no CI builds tests/src.

static int g_calls;
static Rect g_bounds;
static SInt16 g_depth;
static Boolean g_color;
static SInt32 g_data;
static RGBColor g_fore;
static Rect g_everything = { -32000, -32000, 32000, 32000 };

// Records its arguments and the foreground color, then paints everywhere
static void recordAndPaint(const Rect *inBounds, SInt16 inDepth, Boolean inIsColorDevice, SInt32 inUserData)
{
	g_calls++;
	g_bounds = *inBounds;
	g_depth = inDepth;
	g_color = inIsColorDevice;
	g_data = inUserData;
	GetForeColor(&g_fore);
	PaintRect(&g_everything);
}

// A routine given as a token that only the converter knows, as a PEF program's transition vector is: the toolbox must
// ask _MixedModeCallable for the function before it calls (a direct call would jump to the token's bytes)
struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
// Private to Darling: looked up at run time, as macOS has no such function
typedef void (*SetCallableHook)(const struct MixedModeCallableHook *hook);

static char g_token[16];
static int g_conversions;

static void *convert(void *ctx, void *proc)
{
	if (proc != (void *) g_token)
		return proc;
	g_conversions++;
	return ctx;
}

static GWorldPtr g_switchTo;

static void switchPort(const Rect *inBounds, SInt16 inDepth, Boolean inIsColorDevice, SInt32 inUserData)
{
	SetGWorld(g_switchTo, NULL);
}

static int same(RGBColor a, RGBColor b)
{
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

int main(void)
{
	openPort();
	const UInt32 white = 0xFFFFFF;
	RGBColor black = { 0, 0, 0 }, whiteColor = { 0xFFFF, 0xFFFF, 0xFFFF };

	// The rectangles are in the port's coordinates. The content is the title less 8 on each side: {30, 48, 52, 82}
	Rect bar = { 30, 30, 52, 110 }, title = { 30, 40, 52, 90 };
	paintWhite();
	RGBForeColor(&black);
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 0, NULL, 0) == noErr);
	// QUIRK (observed on Mac OS X 10.14.4): only the title rectangle is drawn, the rest of the bar stays as it is
	UInt32 titlePixel = pixel(60, 40);
	CHECK(titlePixel != white && pixel(35, 40) == white && pixel(100, 40) == white && g_calls == 0);

	paintWhite();
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 0, recordAndPaint, 1234) == noErr);
	CHECK(g_calls == 1 && g_color && g_data == 1234);
	// Mac OS X 10.14.4 passes a depth of -1 here
	CHECK_DARLING(g_depth == 32);
	CHECK(g_bounds.top == 30 && g_bounds.left == 48 && g_bounds.bottom == 52 && g_bounds.right == 82);
	// The color at the call is the theme's, not black, and the call's changes are undone
	// The color of an active title or item is black on Mac OS X 10.14.4, a translucent black over white in Darling
	CHECK_DARLING(!same(g_fore, black));
	RGBColor after;
	GetForeColor(&after);
	CHECK(same(after, black));
	// The function's painting is not held to the title (observed on Mac OS X 10.14.4)
	CHECK(pixel(60, 40) != titlePixel && pixel(35, 40) != white && pixel(100, 40) != white);

	// The state sets the color: selected is white text, disabled is not the active color
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuSelected, 0, recordAndPaint, 0) == noErr && same(g_fore, whiteColor));
	RGBColor active = { 0, 0, 0 };
	DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 0, recordAndPaint, 0);
	active = g_fore;
	CHECK_DARLING(DrawThemeMenuTitle(&bar, &title, 2, 0, recordAndPaint, 0) == noErr && !same(g_fore, active));
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuDisabled, 0, recordAndPaint, 0) == noErr && !same(g_fore, active));

	// Attribute bit 0 asks for the squished padding of 5 (observed on Mac OS X 10.14.4); 4 and up are refused
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 1, recordAndPaint, 0) == noErr && g_bounds.left == 45
		&& g_bounds.right == 85);

	// Bad arguments call nothing
	g_calls = 0;
	Rect shifted = { 31, 40, 52, 90 };
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 4, recordAndPaint, 0) == paramErr);
	CHECK(DrawThemeMenuTitle(&bar, &title, 4, 0, recordAndPaint, 0) == paramErr);
	// The page says the title's top and bottom are the bar's; macOS does not check it
	CHECK_DARLING(DrawThemeMenuTitle(&bar, &shifted, kThemeMenuActive, 0, recordAndPaint, 0) == paramErr);
	CHECK_DARLING(DrawThemeMenuTitle(NULL, &title, kThemeMenuActive, 0, recordAndPaint, 0) == paramErr);
	CHECK_DARLING(DrawThemeMenuTitle(&bar, NULL, kThemeMenuActive, 0, recordAndPaint, 0) == paramErr);
	CHECK(g_calls == 0);

	// An item: the content is the item less the padding (2 high, none wide for a plain item, 39 wide for a hierarchical
	// one), called with the data, the color of the item text for the state, and clipped to it
	Rect menu = { 20, 20, 120, 100 }, item = { 40, 20, 56, 100 };
	paintWhite();
	g_calls = 0;
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, NULL, 0) == noErr && g_calls == 0);
	UInt32 itemPixel = pixel(30, 48), outsidePixel = pixel(30, 39);
	paintWhite();
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, recordAndPaint, 77) == noErr);
	CHECK(g_calls == 1 && g_color && g_data == 77);
	CHECK_DARLING(g_depth == 32);
	// QUIRK (observed on Mac OS X 10.14.4): the content starts at the item's top and ends 2 above its bottom
	CHECK(g_bounds.top == 40 && g_bounds.left == 20 && g_bounds.bottom == 54 && g_bounds.right == 100);
	// The color of an active title or item is black on Mac OS X 10.14.4, a translucent black over white in Darling
	CHECK_DARLING(!same(g_fore, black));
	GetForeColor(&after);
	CHECK(same(after, black));
	// The paint stays in the item rectangle, the rows below the content included
	CHECK(pixel(30, 39) == outsidePixel && pixel(30, 56) == outsidePixel && pixel(30, 40) != itemPixel
		&& pixel(30, 48) != itemPixel && pixel(30, 55) != itemPixel);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuSelected, kThemeMenuItemPlain, recordAndPaint, 0) == noErr && same(g_fore, whiteColor));
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemHierarchical, recordAndPaint, 0) == noErr && g_bounds.right == 61);

	// QUIRK (observed on Mac OS X 10.14.4): an item with an icon starts 1 down and ends 2 above the bottom, 3 when it is
	// higher than 20; a type is judged by its low byte; a scroll arrow calls the function too
	Rect tall = { 40, 20, 74, 100 }, twenty = { 40, 20, 60, 100 };
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemHasIcon, recordAndPaint, 0) == noErr
		&& g_bounds.top == 41 && g_bounds.bottom == 54);
	CHECK(DrawThemeMenuItem(&menu, &twenty, 20, 120, kThemeMenuActive, kThemeMenuItemHasIcon, recordAndPaint, 0) == noErr
		&& g_bounds.top == 41 && g_bounds.bottom == 58);
	CHECK(DrawThemeMenuItem(&menu, &tall, 20, 120, kThemeMenuActive, kThemeMenuItemHasIcon, recordAndPaint, 0) == noErr
		&& g_bounds.top == 41 && g_bounds.bottom == 71);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemAtTop | kThemeMenuItemHierarchical,
		recordAndPaint, 0) == noErr && g_bounds.right == 61);
	g_calls = 0;
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemScrollUpArrow, recordAndPaint, 0) == noErr && g_calls == 1);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemScrollDownArrow, recordAndPaint, 0) == noErr && g_calls == 2);

	// Bad arguments call nothing
	g_calls = 0;
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, 4, kThemeMenuItemPlain, recordAndPaint, 0) == paramErr);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, 4, recordAndPaint, 0) == paramErr);
	CHECK_DARLING(DrawThemeMenuItem(NULL, &item, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, recordAndPaint, 0) == paramErr);
	CHECK_DARLING(DrawThemeMenuItem(&menu, NULL, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, recordAndPaint, 0) == paramErr);
	CHECK(g_calls == 0);

	// An offscreen world of 8 bits draws as a window does: the program's function is called with the depth and the call
	// succeeds. One of 4 bits has no Quartz context: paramErr, and the function is not called (observed on Mac OS X 10.14.4)
	GWorldPtr lowWorld = NULL;
	Rect lowBounds = { 0, 0, 100, 100 };
	CHECK(NewGWorld(&lowWorld, 8, &lowBounds, NULL, NULL, 0) == noErr);
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(lowWorld, NULL);
	g_calls = 0;
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 0, recordAndPaint, 3) == noErr && g_calls == 1 && g_data == 3);
	CHECK_DARLING(g_depth == 8);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, recordAndPaint, 4) == noErr && g_calls == 2 && g_data == 4);
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 4, recordAndPaint, 0) == paramErr && g_calls == 2);
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(lowWorld);
	CHECK(NewGWorld(&lowWorld, 4, &lowBounds, NULL, NULL, 0) == noErr);
	SetGWorld(lowWorld, NULL);
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 0, recordAndPaint, 3) == paramErr && g_calls == 2);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, recordAndPaint, 4) == paramErr && g_calls == 2);
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(lowWorld);

	// Through the converter: a token is turned into the function, for the title and for the item, and NIL stays NIL
	SetCallableHook setHook = (SetCallableHook) dlsym(RTLD_DEFAULT, "_MixedModeSetCallableHook");
	CHECK_DARLING(setHook != NULL);
	if (setHook != NULL)
	{
	struct MixedModeCallableHook hook = { (void *) recordAndPaint, convert };
	setHook(&hook);
	g_calls = 0;
	paintWhite();
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 0, (MenuTitleDrawingUPP) (void *) g_token, 5) == noErr);
	CHECK(g_conversions == 1 && g_calls == 1 && g_data == 5);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, (MenuItemDrawingUPP) (void *) g_token, 6) == noErr);
	CHECK(g_conversions == 2 && g_calls == 2 && g_data == 6);
	CHECK(DrawThemeMenuItem(&menu, &item, 20, 120, kThemeMenuActive, kThemeMenuItemPlain, NULL, 0) == noErr && g_calls == 2);
	setHook(NULL);
	}

	// The callback may change the port; the call puts it back
	GWorldPtr other = NULL;
	Rect otherBounds = { 0, 0, 10, 10 };
	CHECK(NewGWorld(&other, 32, &otherBounds, NULL, NULL, 0) == noErr);
	g_switchTo = other;
	CGrafPtr before;
	GetPort((GrafPtr *) &before);
	CHECK(DrawThemeMenuTitle(&bar, &title, kThemeMenuActive, 0, switchPort, 0) == noErr);
	CGrafPtr afterPort;
	GetPort((GrafPtr *) &afterPort);
	CHECK_DARLING(afterPort == before);
	DisposeGWorld(other);

	return finish("hitheme_appearance_menucb");
}

#else

int main(void)
{
	printf("PASS hitheme_appearance_menucb\n");
	return 0;
}

#endif
