// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw text measured and drawn over and over (QuickDraw Text: TextWidth, DrawText; TextEdit: TEUpdate). The width of text
// depends only on its characters, font, size and style: the same text gives the same width every time, other characters in the
// same buffer give their own width, and a change of size or style changes it. Text drawn in one color and then in another is
// drawn in each. A TextEdit record redrawn many times draws the same pixels each time. Measuring the same ten lines a thousand
// times, as TextEdit does on every update, takes a fraction of a second (a few microseconds a measurement). 32-bit only.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("PASSED (QuickDraw text: 32-bit only)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_failures++; } } while (0)

static const RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, red = {0xFFFF, 0, 0}, blue = {0, 0, 0xFFFF};

static double now(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1e6;
}

// Pixels in [left,right) x [top,bottom) that are mostly the given primary (red or blue)
static int count_color(short left, short top, short right, short bottom, int wantRed)
{
	int n = 0;
	for (short y = top; y < bottom; y++)
		for (short x = left; x < right; x++) {
			RGBColor c;
			GetCPixel(x, y, &c);
			int r = c.red >> 8, b = c.blue >> 8, g = c.green >> 8;
			if (wantRed ? (r > 128 && b < 96 && g < 96) : (b > 128 && r < 96 && g < 96))
				n++;
		}
	return n;
}

// A checksum of the pixels in a rectangle
static unsigned long checksum(const Rect *r)
{
	unsigned long sum = 0;
	for (short y = r->top; y < r->bottom; y++)
		for (short x = r->left; x < r->right; x++) {
			RGBColor c;
			GetCPixel(x, y, &c);
			sum = sum * 31 + (c.red >> 8) * 65536 + (c.green >> 8) * 256 + (c.blue >> 8);
		}
	return sum;
}

int main(void)
{
	Rect bounds;
	SetRect(&bounds, 0, 0, 400, 300);
	GWorldPtr world = NULL;
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr && world);
	if (!world)
		return 1;
	SetGWorld(world, NULL);
	RGBBackColor(&white);
	EraseRect(&bounds);
	TextFont(1);
	TextSize(12);
	TextFace(0);

	// the same characters, the same width; other characters in the same buffer, their own width
	char buffer[16];
	strcpy(buffer, "iiiii");
	short narrow = TextWidth(buffer, 0, 5);
	CHECK(narrow > 0);
	CHECK(TextWidth(buffer, 0, 5) == narrow);
	strcpy(buffer, "WWWWW");
	short wide = TextWidth(buffer, 0, 5);
	CHECK(wide > narrow);
	strcpy(buffer, "iiiii");
	CHECK(TextWidth(buffer, 0, 5) == narrow);
	// a part of the buffer is measured by itself
	strcpy(buffer, "WWiii");
	CHECK(TextWidth(buffer, 2, 3) < TextWidth(buffer, 0, 3));

	// size and style are part of the width
	TextSize(24);
	short big = TextWidth("WWWWW", 0, 5);
	CHECK(big > wide);
	TextSize(12);
	CHECK(TextWidth("WWWWW", 0, 5) == wide);
	TextFace(bold);
	CHECK(TextWidth("WWWWW", 0, 5) >= wide);
	TextFace(0);
	CHECK(TextWidth("WWWWW", 0, 5) == wide);

	// the same text in red, then in blue, then in red again: each drawing has its color
	TextSize(24);
	RGBForeColor(&red);
	MoveTo(10, 40);
	DrawText("HHHH", 0, 4);
	RGBForeColor(&blue);
	MoveTo(10, 80);
	DrawText("HHHH", 0, 4);
	RGBForeColor(&red);
	MoveTo(10, 120);
	DrawText("HHHH", 0, 4);
	CHECK(count_color(5, 15, 150, 45, 1) > 20 && count_color(5, 15, 150, 45, 0) == 0);
	CHECK(count_color(5, 55, 150, 85, 0) > 20 && count_color(5, 55, 150, 85, 1) == 0);
	CHECK(count_color(5, 95, 150, 125, 1) > 20 && count_color(5, 95, 150, 125, 0) == 0);
	RGBForeColor(&(RGBColor){0, 0, 0});
	TextSize(12);

	// a TextEdit record draws the same pixels on every update
	Rect dest;
	SetRect(&dest, 200, 10, 390, 290);
	TEHandle te = TENew(&dest, &dest);
	CHECK(te != NULL);
	if (te) {
		static const char text[] = "Monday\rTuesday 9:00 dentist\rWednesday\rThursday 14:30 meeting with the "
				"team about the plans for next year\rFriday\rSaturday\rSunday";
		TESetText(text, (long) strlen(text), te);
		EraseRect(&dest);
		TEUpdate(&dest, te);
		unsigned long first = checksum(&dest);
		for (int i = 0; i < 5; i++) {
			EraseRect(&dest);
			TEUpdate(&dest, te);
		}
		CHECK(checksum(&dest) == first);
		CHECK((*te)->nLines >= 7);
		TEDispose(te);
	}

	// many measurements of the same lines
	static const char *lines[] = { "Monday", "Tuesday 9:00 dentist", "Wednesday", "Thursday 14:30 meeting",
			"Friday", "Saturday", "Sunday", "January", "February", "March" };
	enum { kLines = sizeof(lines) / sizeof(lines[0]), kRounds = 1000 };
	short expected[kLines];
	for (int i = 0; i < kLines; i++)
		expected[i] = TextWidth(lines[i], 0, (short) strlen(lines[i]));
	double t0 = now();
	int mismatches = 0;
	for (int round = 0; round < kRounds; round++)
		for (int i = 0; i < kLines; i++)
			mismatches += TextWidth(lines[i], 0, (short) strlen(lines[i])) != expected[i];
	double elapsed = now() - t0;
	printf("%d measurements in %.3f s\n", kRounds * kLines, elapsed);
	CHECK(mismatches == 0);
	CHECK(elapsed < 0.25);

	DisposeGWorld(world);
	if (g_failures) {
		printf("FAILED (%d)\n", g_failures);
		return 1;
	}
	printf("PASSED\n");
	return 0;
}
#endif
