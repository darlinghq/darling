// HIThemeBeginFocus and HIThemeEndFocus: what is drawn between them gets one focus ring. The expected pixels are those of
// macOS 10.14.4 and 26.7.3.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 60, H = 40 };
static unsigned char pixels[W * H * 4];
static int failures;

static void check(const char *what, int x, int y, unsigned expected)
{
	unsigned char *p = pixels + (y * W + x) * 4;
	unsigned found = (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];

	for (int i = 0; i < 4; i++)
	{
		if (abs(p[i] - (int)(expected >> (24 - 8 * i) & 0xff)) > 3)
		{
			printf("FAIL %s (%d, %d): %08x instead of %08x\n", what, x, y, found, expected);
			failures++;
			return;
		}
	}
}

static CGContextRef newContext(void)
{
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	memset(pixels, 0, sizeof(pixels));
	CGContextRef context = CGBitmapContextCreate(pixels, W, H, 8, W * 4, space, kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	return context;
}

static void drawWithRing(HIThemeFocusRing ring, CGFloat alpha)
{
	CGContextRef context = newContext();

	if (HIThemeBeginFocus(context, ring, NULL) != noErr)
	{
		printf("FAIL HIThemeBeginFocus(%d)\n", (int)ring);
		failures++;
	}
	CGContextSetRGBFillColor(context, 1, 0, 0, alpha);
	CGContextFillRect(context, CGRectMake(12, 12, 18, 16));
	CGContextFillRect(context, CGRectMake(30, 12, 18, 16));
	if (HIThemeEndFocus(context) != noErr)
	{
		printf("FAIL HIThemeEndFocus(%d)\n", (int)ring);
		failures++;
	}
	CGContextRelease(context);
}

static void test_quirk_focus_ring_pixels(void)
{
	drawWithRing(kHIThemeFocusRingOnly, 1);
	check("ring only, far", 9, 20, 0);
	check("ring only, second", 10, 20, 0x1d4b7b7c);
	check("ring only, first", 11, 20, 0x1e4d7e80);
	check("ring only, edge", 12, 20, 0x1e4d7e80);
	check("ring only, inside", 13, 20, 0);
	check("ring only, where the two meet", 29, 20, 0);
	check("ring only, where the two meet", 30, 20, 0);
	check("ring only, corner", 10, 10, 0x03090e0f);
	check("ring only, by the corner", 11, 10, 0x16395d5f);
	drawWithRing(kHIThemeFocusRingOnly, 0.5);
	check("half opaque, second", 10, 20, 0x0e243c3d);
	check("half opaque, first", 11, 20, 0x0f263f40);
	check("half opaque, inside", 14, 20, 0);
	drawWithRing(kHIThemeFocusRingAbove, 1);
	check("above, first", 11, 20, 0x1e4d7e80);
	check("above, edge", 12, 20, 0x9d4d7eff);
	check("above, inside", 13, 20, 0xff0000ff);
	drawWithRing(kHIThemeFocusRingBelow, 1);
	check("below, first", 11, 20, 0x1e4d7e80);
	check("below, edge", 12, 20, 0xff0000ff);
}

// A control that is drawn a second time for its ring only stays as it was drawn first.
static void test_ring_only_keeps_what_is_there(void)
{
	CGContextRef context = newContext();
	CGContextSetRGBFillColor(context, 0, 1, 0, 1);
	CGContextFillRect(context, CGRectMake(12, 12, 36, 16));
	HIThemeBeginFocus(context, kHIThemeFocusRingOnly, NULL);
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(12, 12, 36, 16));
	HIThemeEndFocus(context);
	check("drawn twice, inside", 20, 20, 0x00ff00ff);
	check("drawn twice, first", 11, 20, 0x1e4d7e80);
	CGContextRelease(context);
}

int main(void)
{
	test_quirk_focus_ring_pixels();
	test_ring_only_keeps_what_is_there();
	if (failures == 0)
		printf("PASS hitheme_focus\n");
	return failures != 0;
}
