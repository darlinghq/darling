// Copyright (C) 2026 Lubos Dolezel
//
// The text layout calls of QuickDraw and the text utilities of CarbonCore (32-bit only), from their documentation in Inside
// Macintosh: Text: VisibleLength, CharToPixel, PixelToChar, MeasureJustified, DrawJustified, TruncText, TruncString,
// StyledLineBreak (chapter 3 and 5), FindWordBreaks, CompareString, CompareText, DateString and TimeString (chapter 5). The
// measuring calls are checked against TextWidth in an offscreen port, so the font does not matter.
//
//   carbon_text_layout        prints PASS carbon_text_layout, or FAIL lines
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_text_layout (32-bit only)\n");
	return 0;
}
#else

static const Point kOne = { 1, 1 };

static void testMeasuring(void)
{
	char text[] = "Hello big world";
	long len = (long) strlen(text);
	short whole = TextWidth(text, 0, (short) len);
	CHECK(whole > 0);

	// VisibleLength leaves out the trailing white space
	CHECK(VisibleLength("ab  ", 4) == 2);
	CHECK(VisibleLength("ab", 2) == 2);
	CHECK(VisibleLength("   ", 3) == 0);
	CHECK(VisibleLength("ab", 0) == 0);

	// Without slop the positions are the widths of the text before each offset
	CHECK(CharToPixel(text, len, 0, 0, leftCaret, onlyStyleRun, kOne, kOne) == 0);
	CHECK(CharToPixel(text, len, 0, 5, leftCaret, onlyStyleRun, kOne, kOne) == TextWidth(text, 0, 5));
	CHECK(CharToPixel(text, len, 0, len, leftCaret, onlyStyleRun, kOne, kOne) == whole);

	// MeasureJustified gives one position for each offset and one for the end
	short locs[32];
	MeasureJustified(text, len, 0, (Ptr) locs, onlyStyleRun, kOne, kOne);
	CHECK(locs[0] == 0 && locs[len] == whole && locs[5] == TextWidth(text, 0, 5));
	// With slop the end moves by the slop, and only the spaces widen
	MeasureJustified(text, len, Long2Fix(10), (Ptr) locs, onlyStyleRun, kOne, kOne);
	CHECK(locs[len] == whole + 10);
	CHECK(locs[5] == TextWidth(text, 0, 5));        // before the first space
	CHECK(locs[6] == TextWidth(text, 0, 6) + 5);    // after it: half the slop
	CHECK(CharToPixel(text, len, Long2Fix(10), len, leftCaret, onlyStyleRun, kOne, kOne) == whole + 10);

	// PixelToChar: a point in the left half of a glyph is at its leading edge, in the right half at the trailing edge of it
	Boolean leading = false;
	Fixed remaining = 0;
	short wH = TextWidth(text, 0, 1);
	CHECK(PixelToChar(text, len, 0, Long2Fix(1), &leading, &remaining, onlyStyleRun, kOne, kOne) == 0);
	CHECK(leading && remaining == -1);
	CHECK(PixelToChar(text, len, 0, Long2Fix(wH - 1), &leading, &remaining, onlyStyleRun, kOne, kOne) == 1);
	CHECK(!leading);
	// Beyond the end: the offset of the end, and how far the point is beyond it
	CHECK(PixelToChar(text, len, 0, Long2Fix(whole + 7), &leading, &remaining, onlyStyleRun, kOne, kOne) == len);
	CHECK(leading && remaining == Long2Fix(7));
	// Before the start
	CHECK(PixelToChar(text, len, 0, Long2Fix(-3), &leading, &remaining, onlyStyleRun, kOne, kOne) == 0);

	// DrawJustified advances the pen by the width and the slop
	MoveTo(10, 20);
	DrawJustified(text, len, Long2Fix(10), onlyStyleRun, kOne, kOne);
	Point pen;
	GetPen(&pen);
	CHECK(pen.h == 10 + whole + 10 && pen.v == 20);
}

static void testTruncation(void)
{
	char text[64];
	short length;

	// Text that fits is not changed
	strcpy(text, "short");
	length = 5;
	CHECK(TruncText(1000, text, &length, truncEnd) == smNotTruncated);
	CHECK(length == 5 && memcmp(text, "short", 5) == 0);

	// Text that does not fit ends with the ellipsis and fits
	strcpy(text, "A much longer piece of text");
	length = (short) strlen(text);
	short limit = TextWidth(text, 0, 10);
	CHECK(TruncText(limit, text, &length, truncEnd) == smTruncated);
	CHECK(length > 1 && length < 27 && (unsigned char) text[length - 1] == 0xC9);
	CHECK(TextWidth(text, 0, length) <= limit);
	CHECK(memcmp(text, "A much", length - 1 < 6 ? length - 1 : 6) == 0);

	// In the middle: the start and the end stay
	strcpy(text, "abcdefghijklmnopqrstuvwxyz");
	length = 26;
	limit = TextWidth(text, 0, 12);
	CHECK(TruncText(limit, text, &length, truncMiddle) == smTruncated);
	CHECK(text[0] == 'a' && text[length - 1] == 'z' && TextWidth(text, 0, length) <= limit);
	int ellipses = 0;
	for (int i = 0; i < length; i++)
		ellipses += (unsigned char) text[i] == 0xC9;
	CHECK(ellipses == 1);

	// Not even the ellipsis fits
	strcpy(text, "abcdef");
	length = 6;
	CHECK(TruncText(0, text, &length, truncEnd) == smTruncErr);

	// TruncString on a Pascal string
	Str255 s;
	memcpy(s, "\031A string that is too long", 26);
	short limit2 = TextWidth(s + 1, 0, 8);
	CHECK(TruncString(limit2, s, smTruncEnd) == smTruncated);
	CHECK(s[0] > 0 && s[s[0]] == 0xC9 && TextWidth(s + 1, 0, s[0]) <= limit2);
	memcpy(s, "\004fits", 5);
	CHECK(TruncString(1000, s, smTruncEnd) == smNotTruncated && s[0] == 4);
}

static void testLineBreaks(void)
{
	char text[] = "one two three four";
	long len = (long) strlen(text);
	long offset;
	Fixed width;

	// A run that fits: smBreakOverflow, the offset at the end of the run, and the width less the run's
	offset = 1;
	width = Long2Fix(1000);
	CHECK(StyledLineBreak(text, len, 0, len, 0, &width, &offset) == smBreakOverflow);
	CHECK(offset == len && width == Long2Fix(1000 - TextWidth(text, 0, (short) len)));

	// A run that does not fit breaks after a word, with the space on the line
	offset = 1;
	width = Long2Fix(TextWidth(text, 0, 9));    // "one two t"
	CHECK(StyledLineBreak(text, len, 0, len, 0, &width, &offset) == smBreakWord);
	CHECK(offset == 8);                          // after "one two "

	// One word wider than the line, in the first run of the line: broken between characters
	char word[] = "abcdefghijkl";
	offset = 1;
	width = Long2Fix(TextWidth(word, 0, 4));
	CHECK(StyledLineBreak(word, 12, 0, 12, 0, &width, &offset) == smBreakChar);
	CHECK(offset >= 1 && offset <= 4);
}

static void testWordBreaks(void)
{
	char text[] = "Hello, big world";
	OffsetTable offsets;

	FindWordBreaks(text, (short) strlen(text), 1, true, NULL, offsets, smSystemScript);
	CHECK(offsets[0].offFirst == 0 && offsets[0].offSecond == 5);
	// The comma is a word of its own, and the space is another
	FindWordBreaks(text, (short) strlen(text), 5, true, NULL, offsets, smSystemScript);
	CHECK(offsets[0].offFirst == 5 && offsets[0].offSecond == 6);
	FindWordBreaks(text, (short) strlen(text), 6, true, NULL, offsets, smSystemScript);
	CHECK(offsets[0].offFirst == 6 && offsets[0].offSecond == 7);
	// The character before the offset when leadingEdge is false
	FindWordBreaks(text, (short) strlen(text), 10, false, NULL, offsets, smSystemScript);
	CHECK(offsets[0].offFirst == 7 && offsets[0].offSecond == 10);
	// No character: an empty word at the offset
	FindWordBreaks(text, (short) strlen(text), 0, false, NULL, offsets, smSystemScript);
	CHECK(offsets[0].offFirst == 0 && offsets[0].offSecond == 0);
	FindWordBreaks(text, (short) strlen(text), 16, true, NULL, offsets, smSystemScript);
	CHECK(offsets[0].offFirst == 16 && offsets[0].offSecond == 16);
	CHECK(offsets[1].offFirst == 0 && offsets[2].offSecond == 0);
	// Line breaks: a word takes the spaces after it
	FindWordBreaks(text, (short) strlen(text), 2, true, (BreakTablePtr) -1, offsets, smSystemScript);
	CHECK(offsets[0].offFirst == 0 && offsets[0].offSecond == 7);
}

static void testCompare(void)
{
	CHECK(CompareString((ConstStr255Param) "\003abc", (ConstStr255Param) "\003abd", NULL) == -1);
	CHECK(CompareString((ConstStr255Param) "\003abd", (ConstStr255Param) "\003abc", NULL) == 1);
	CHECK(CompareString((ConstStr255Param) "\003abc", (ConstStr255Param) "\003abc", NULL) == 0);
	CHECK(CompareString((ConstStr255Param) "\002ab", (ConstStr255Param) "\003abc", NULL) == -1);
	// Case is a secondary difference: it orders, but only texts that are otherwise equal
	CHECK(CompareString((ConstStr255Param) "\003ABC", (ConstStr255Param) "\003abc", NULL) == -1);
	CHECK(CompareString((ConstStr255Param) "\003abc", (ConstStr255Param) "\003ABD", NULL) == -1);
	CHECK(CompareText("abc", "ABD", 3, 3, NULL) == -1);
	CHECK(CompareText("abc", "abc", 3, 3, NULL) == 0);
}

static void testDates(void)
{
	// 31 January 1992 13:05:09 (a Friday), as seconds since 1904
	DateTimeRec d = { 1992, 1, 31, 13, 5, 9, 0 };
	unsigned long secs;
	DateToSeconds(&d, &secs);
	Str255 s;

	// The formats of the United States when no resource is given and the system has none
	Handle itl0 = GetResource('itl0', 0), itl1 = GetResource('itl1', 0);
	if (!itl0 && !itl1)
	{
		DateString((long) secs, shortDate, s, NULL);
		CHECK(s[0] == 7 && memcmp(s + 1, "1/31/92", 7) == 0);
		DateString((long) secs, longDate, s, NULL);
		CHECK(s[0] == 24 && memcmp(s + 1, "Friday, January 31, 1992", 24) == 0);
		DateString((long) secs, abbrevDate, s, NULL);
		CHECK(s[0] == 17 && memcmp(s + 1, "Fri, Jan 31, 1992", 17) == 0);
		TimeString((long) secs, true, s, NULL);
		CHECK(s[0] == 10 && memcmp(s + 1, "1:05:09 PM", 10) == 0);
		TimeString((long) secs, false, s, NULL);
		CHECK(s[0] == 7 && memcmp(s + 1, "1:05 PM", 7) == 0);
	}

	// A numeric-format record of the caller: day.month.year with leading zeros and the century, a 24-hour clock
	Handle h = NewHandleClear(32);
	unsigned char* r = (unsigned char*) *h;
	r[7] = 1;                    // day, month, year
	r[8] = 32 | 64 | 128;        // leading zeros, century
	r[9] = '.';
	r[10] = 0;                   // 24 hours
	r[11] = 32 | 64 | 128;
	r[20] = ':';
	DateString((long) secs, shortDate, s, h);
	CHECK(s[0] == 10 && memcmp(s + 1, "31.01.1992", 10) == 0);
	TimeString((long) secs, false, s, h);
	CHECK(s[0] == 5 && memcmp(s + 1, "13:05", 5) == 0);
	// A record too short to be one gives an empty string
	SetHandleSize(h, 8);
	DateString((long) secs, shortDate, s, h);
	CHECK(s[0] == 0);
	DisposeHandle(h);

	LongDateTime ldt = (LongDateTime) secs;
	LongTimeString(&ldt, false, s, NULL);
	CHECK(s[0] > 0);
}

int main(void)
{
	Rect bounds = { 0, 0, 100, 400 };
	GWorldPtr world = NULL;
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	if (world)
		SetGWorld(world, NULL);

	testMeasuring();
	testTruncation();
	testLineBreaks();
	testWordBreaks();
	testCompare();
	testDates();

	if (world)
		DisposeGWorld(world);
	if (g_failures == 0)
		printf("PASS carbon_text_layout\n");
	return g_failures != 0;
}
#endif
