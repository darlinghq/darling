// Copyright (C) 2026 Lubos Dolezel
//
// The Font Manager's outline font routines and QuickDraw's extra text spacing (32-bit only, as on macOS). What is checked:
//   - a host font is an outline font, and OutlineMetrics gives its advance widths, side bearings and boxes;
//   - CharExtra widens every character but the space, follows the text size and SpaceExtra widens the spaces;
//   - FetchFontInfo gives what GetFontInfo gives for the same font;
//   - the Font Manager's two settings are off at launch and are kept.
// Reference: Inside Macintosh: Text, chapters 3 (CharExtra, SpaceExtra) and 4 (outline font routines).
//
//   qd_font_outline
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_font_outline (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int near(int a, int b)
{
	return abs(a - b) <= 1;
}

int main(void)
{
	CGrafPtr port = CreateNewPort();
	CHECK(port != NULL);
	if (!port)
		return 1;
	SetPort((GrafPtr) port);
	TextFont(GetAppFont());
	TextSize(12);

	const Point one = {1, 1};
	CHECK(!GetOutlinePreferred());
	CHECK(!GetPreserveGlyph());
	CHECK(IsOutline(one, one));
	SetOutlinePreferred(true);
	SetPreserveGlyph(true);
	CHECK(GetOutlinePreferred() && GetPreserveGlyph() && IsOutline(one, one));
	SetOutlinePreferred(false);
	SetPreserveGlyph(false);

	short yMax = 0, yMin = 0;
	Fixed widths[3], bearings[3];
	Rect boxes[3];
	CHECK(OutlineMetrics(3, "Mg ", one, one, &yMax, &yMin, widths, bearings, boxes) == noErr);
	CHECK(widths[0] > 0 && widths[1] > 0 && widths[2] > 0 && widths[0] > widths[2]);
	CHECK(near(widths[0] >> 16, CharWidth('M')));
	CHECK(yMax > 0 && yMin < 0);
	CHECK(boxes[0].top > 0 && boxes[0].right > boxes[0].left);
	CHECK(boxes[1].bottom < 0);
	CHECK(boxes[2].left == 0 && boxes[2].right == 0 && bearings[2] == 0);
	CHECK(OutlineMetrics(1, "M", one, one, NULL, NULL, NULL, NULL, NULL) == noErr);
	const Point two = {2, 2};
	Fixed scaled;
	CHECK(OutlineMetrics(1, "M", two, one, NULL, NULL, &scaled, NULL, NULL) == noErr);
	CHECK(near(scaled >> 16, (2 * widths[0]) >> 16));

	// "mm m": three characters and one space
	const char *text = "mm m";
	short plain = TextWidth(text, 0, 4);
	CharExtra(2 << 16);
	CHECK(near(TextWidth(text, 0, 4), plain + 6));
	short locs[5];
	MeasureText(4, text, locs);
	CHECK(locs[4] == TextWidth(text, 0, 4));
	MoveTo(10, 20);
	DrawText(text, 0, 4);
	Point pen;
	GetPen(&pen);
	CHECK(pen.h == 10 + TextWidth(text, 0, 4));
	// the extra follows the text size: 2 pixels at 12 points are 4 pixels at 24
	TextSize(24);
	short wide = TextWidth(text, 0, 4);
	CharExtra(0);
	CHECK(near(wide - TextWidth(text, 0, 4), 12));
	TextSize(12);

	SpaceExtra(4 << 16);
	CHECK(near(TextWidth(text, 0, 4), plain + 4));
	SpaceExtra(0);
	CHECK(TextWidth(text, 0, 4) == plain);

	FontInfo current, fetched;
	GetFontInfo(&current);
	CHECK(FetchFontInfo(GetAppFont(), 12, 0, &fetched) == noErr);
	CHECK(fetched.ascent == current.ascent && fetched.descent == current.descent && fetched.widMax == current.widMax &&
			fetched.leading == current.leading);

	CHECK(FlushFonts() == noErr);
	CHECK(TextWidth(text, 0, 4) == plain);

	DisposePort(port);
	printf("%s qd_font_outline\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
#endif
