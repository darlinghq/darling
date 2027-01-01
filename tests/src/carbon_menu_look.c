// Copyright (C) 2026 Lubos Dolezel
//
// The look of Carbon menus drawn by HITheme, as measured on macOS 10.14.4 (light appearance, blue accent): a menu
// is the sRGB grey 246 with no frame line, the highlighted item and menu bar title are the flat sRGB 0, 86, 217, the
// menu bar is sRGB 251, 252, 251, a separator is a hairline of black at 13.8%, and the metrics the Theme Manager
// reports are a 12 point separator, 39 points of room for a submenu arrow and 18 points of title padding (10 squished).
//
// The bitmap context holds 8 bits per component, RGBA with the alpha last, so a pixel is the bytes R, G, B, A in
// memory on either byte order. The origin is at the bottom left, so the pixel rows are counted from the top.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
#define CHECK(cond, ...) do { \
		if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); g_failures++; } \
	} while (0)

enum { W = 100, H = 60 };

static CGContextRef makeContext(unsigned char* pixels)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef c = CGBitmapContextCreate(pixels, W, H, 8, W * 4, space, kCGImageAlphaPremultipliedLast);

	CGColorSpaceRelease(space);
	return c;
}

static const unsigned char* pixelAt(const unsigned char* pixels, int x, int y)
{
	return pixels + (y * W + x) * 4;
}

static int near(const unsigned char* p, int r, int g, int b, int tolerance)
{
	return abs(p[0] - r) <= tolerance && abs(p[1] - g) <= tolerance && abs(p[2] - b) <= tolerance;
}

int main(void)
{
	SInt16 height = 0, extraH = 0, extraW = 0, title = 0;

	CHECK(GetThemeMenuSeparatorHeight(&height) == noErr && height == 12, "separator height %d, expected 12", height);
	CHECK(GetThemeMenuItemExtra(kThemeMenuItemHierarchical, &extraH, &extraW) == noErr && extraW == 39,
		"hierarchical item extra width %d, expected 39", extraW);
	CHECK(GetThemeMenuTitleExtra(&title, false) == noErr && title == 18, "title padding %d, expected 18", title);
	CHECK(GetThemeMenuTitleExtra(&title, true) == noErr && title == 10, "squished title padding %d, expected 10", title);

	unsigned char* pixels = calloc(W * 4, H);
	CGContextRef ctx = makeContext(pixels);
	HIThemeMenuDrawInfo menuInfo = { kHIThemeMenuDrawInfoVersionZero, kThemeMenuTypePullDown, 0, 0, 0, 0, 0 };
	HIRect menu = CGRectMake(0, 4, W, 52);
	HIThemeMenuItemDrawInfo itemInfo = { 0, kThemeMenuItemPlain, kThemeMenuActive };

	// the background covers the menu rectangle and 4 points above and below it
	CHECK(HIThemeDrawMenuBackground(&menu, &menuInfo, ctx, kHIThemeOrientationNormal) == noErr, "menu background");
	CHECK(near(pixelAt(pixels, 0, 0), 246, 246, 246, 2), "top-left pixel %d %d %d, expected 246 (no frame line)",
		pixelAt(pixels, 0, 0)[0], pixelAt(pixels, 0, 0)[1], pixelAt(pixels, 0, 0)[2]);
	CHECK(near(pixelAt(pixels, 50, 30), 246, 246, 246, 2), "background %d %d %d, expected 246",
		pixelAt(pixels, 50, 30)[0], pixelAt(pixels, 50, 30)[1], pixelAt(pixels, 50, 30)[2]);
	CHECK(pixelAt(pixels, 50, 30)[3] == 255, "background alpha %d, expected opaque", pixelAt(pixels, 50, 30)[3]);

	// a highlighted item is flat
	HIRect row = CGRectMake(0, 10, W, 19);
	itemInfo.state = kThemeMenuSelected;
	CHECK(HIThemeDrawMenuItem(&menu, &row, &itemInfo, ctx, kHIThemeOrientationNormal, NULL) == noErr, "highlighted item");
	const unsigned char* top = pixelAt(pixels, 40, H - 1 - 11);
	const unsigned char* bottom = pixelAt(pixels, 40, H - 1 - 27);
	CHECK(near(top, 0, 86, 217, 3), "highlight (top) %d %d %d, expected 0 86 217", top[0], top[1], top[2]);
	CHECK(near(bottom, 0, 86, 217, 3), "highlight (bottom) %d %d %d, expected 0 86 217", bottom[0], bottom[1], bottom[2]);

	// a menu bar title, highlighted, and the bar
	memset(pixels, 0, W * 4 * H);
	HIRect bar = CGRectMake(0, 0, W, 22);
	HIThemeMenuBarDrawInfo barInfo = { 0, kThemeMenuBarNormal, 0 };
	CHECK(HIThemeDrawMenuBarBackground(&bar, &barInfo, ctx, kHIThemeOrientationNormal) == noErr, "menu bar");
	const unsigned char* barPixel = pixelAt(pixels, 70, H - 1 - 11);
	CHECK(near(barPixel, 251, 252, 251, 2), "menu bar %d %d %d, expected 251 252 251", barPixel[0], barPixel[1], barPixel[2]);
	HIRect titleRect = CGRectMake(10, 0, 40, 22);
	HIThemeMenuTitleDrawInfo titleInfo = { 0, kThemeMenuSelected, 0, 0 };
	CHECK(HIThemeDrawMenuTitle(&bar, &titleRect, &titleInfo, ctx, kHIThemeOrientationNormal, NULL) == noErr, "menu title");
	const unsigned char* titlePixel = pixelAt(pixels, 30, H - 1 - 2);
	CHECK(near(titlePixel, 0, 86, 217, 3), "highlighted title %d %d %d, expected 0 86 217", titlePixel[0], titlePixel[1], titlePixel[2]);

	// a separator is a hairline over the menu: the rows around the middle of the 12 point item are darker than the menu
	memset(pixels, 0, W * 4 * H);
	CHECK(HIThemeDrawMenuBackground(&menu, &menuInfo, ctx, kHIThemeOrientationNormal) == noErr, "menu background");
	HIRect sep = CGRectMake(0, 20, W, 12);
	itemInfo.state = kThemeMenuActive;
	CHECK(HIThemeDrawMenuSeparator(&menu, &sep, &itemInfo, ctx, kHIThemeOrientationNormal) == noErr, "separator");
	int darker = 0, lines = 0;
	for (int y = 0; y < H; y++)
	{
		const unsigned char* p = pixelAt(pixels, 50, y);
		if (p[0] < 244)
		{
			darker++;
			lines++;
			CHECK(p[0] >= 205, "separator pixel %d is too dark (%d)", y, p[0]);
		}
	}
	CHECK(darker >= 1 && darker <= 2, "separator covers %d pixel rows, expected 1 or 2", darker);
	(void) lines;

	CGContextRelease(ctx);
	free(pixels);
	printf(g_failures ? "FAIL carbon_menu_look\n" : "PASS carbon_menu_look\n");
	return g_failures ? 1 : 0;
}
