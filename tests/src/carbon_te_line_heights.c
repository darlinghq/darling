// Copyright (C) 2026 Lubos Dolezel
//
// TextEdit: each line of a record with styles is as high as its tallest text (Inside Macintosh: Text, TextEdit, "The Line Height
// Table"), and the heights, points, offsets and drawing agree with that. The relations were observed on macOS 10.14.4, i386, too:
// Geneva 10 and 24 gave lines of 13 and 32 points.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;

#define CHECK(what, value, expected) do { long v_ = (value), e_ = (expected); \
	if (v_ != e_) { printf("FAIL %s: %ld, expected %ld\n", what, v_, e_); failures++; } } while (0)

static short heightOfFont(short size)
{
	FontInfo info;

	TextSize(size);
	GetFontInfo(&info);
	return info.ascent + info.descent + info.leading;
}

static void setSize(TEHandle te, long from, long to, short size)
{
	TextStyle style;

	memset(&style, 0, sizeof(style));
	style.tsSize = size;
	TESetSelect(from, to, te);
	TESetStyle(doSize, &style, false, te);
	TECalText(te);
}

static Boolean inkInRow(short y)
{
	for (short x = 10; x < 120; x++)
	{
		RGBColor c;

		GetCPixel(x, y, &c);
		if (c.red < 30000)
			return true;
	}
	return false;
}

// A return at the end does not add a line to nLines, but what comes after it is a line further down
static void test_last_return(Boolean styled)
{
	static const struct { const char* text; short lines, endLine; } cases[] = {
		{ "a", 1, 1 }, { "a\r", 1, 2 }, { "a\r\r", 2, 3 }, { "\r", 1, 2 }, { "a\rb", 2, 2 },
	};
	Rect box = { 10, 10, 290, 390 };

	TextSize(10);
	for (int i = 0; i < 5; i++)
	{
		TEHandle te = styled ? TEStyleNew(&box, &box) : TENew(&box, &box);
		short length = (short) strlen(cases[i].text), height;

		TESetText(cases[i].text, length, te);
		height = TEGetHeight(1, 1, te);
		CHECK("nLines with a last return", (*te)->nLines, cases[i].lines);
		CHECK("bottom of the end of the text", TEGetPoint(length, te).v, box.top + cases[i].endLine * height);
		TEDispose(te);
	}
}

int main(void)
{
	static const char text[] = "Big\rsmall\r\rsmMIXsm\rlast\r";
	Rect bounds = { 0, 0, 300, 400 }, box = { 10, 10, 290, 390 };
	GWorldPtr world;
	short lineOf[] = { 0, 4, 10, 11, 19 }, height[5], top = box.top;

	if (NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	EraseRect(&bounds);
	TextFont(3 /* Geneva */);

	short small = heightOfFont(10), middle = heightOfFont(18), big = heightOfFont(24);

	TextSize(10);

	TEHandle te = TEStyleNew(&box, &box);

	TESetText(text, strlen(text), te);
	setSize(te, 0, 4, 24);
	setSize(te, 13, 16, 18);
	CHECK("lineHeight", (*te)->lineHeight, -1);
	CHECK("nLines", (*te)->nLines, 5);

	height[0] = big;
	height[1] = height[2] = height[4] = small;
	height[3] = middle;
	for (int i = 0; i < 5; i++)
	{
		CHECK("height of a line", TEGetHeight(i + 1, i + 1, te), height[i]);

		Point p = TEGetPoint(lineOf[i], te);
		CHECK("bottom of a line", p.v, top + height[i]);
		p.v = top + height[i] / 2;
		p.h = box.left;
		CHECK("offset in a line", TEGetOffset(p, te), lineOf[i]);
		top += height[i];
	}
	CHECK("height of all lines", TEGetHeight(99, 0, te), top - box.top);

	// The empty third line has no ink, and the text of the second is directly below the first
	TEUpdate(&box, te);

	short second = box.top + big, third = second + small;
	Boolean ink = false;

	for (short y = second; y < third; y++)
		ink |= inkInRow(y);
	CHECK("ink in the second line", ink, true);
	ink = false;
	for (short y = third; y < third + small; y++)
		ink |= inkInRow(y);
	CHECK("ink in the third line", ink, false);

	// The return alone makes its line higher
	setSize(te, 10, 11, 24);
	CHECK("height of the empty line", TEGetHeight(3, 3, te), big);
	CHECK("height of the line after it", TEGetHeight(4, 4, te), middle);

	// One height for all lines, set by the program
	(*te)->lineHeight = 40;
	CHECK("height set by the program", TEGetHeight(5, 1, te), 200);
	CHECK("bottom of the second line", TEGetPoint(4, te).v, box.top + 80);

	TEDispose(te);
	test_last_return(false);
	test_last_return(true);
	if (!failures)
		printf("PASS\n");
	return failures != 0;
}
