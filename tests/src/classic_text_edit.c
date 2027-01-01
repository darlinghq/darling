// Copyright (C) 2026 Lubos Dolezel
//
// The classic TextEdit (32-bit): records, text, lines, the selection, keys, clicks, the edit scrap, alignment,
// scrolling and styles. Contract: TextEdit Reference (Not Recommended); the values that the reference leaves open
// are those of Mojave 10.14.4 i386 (marked QUIRK in the sources). The widths of the characters are those of the
// system, so the tests do not depend on them. Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static WindowRef g_window;

static Boolean textIs(TEHandle h, const char* expected)
{
	CharsHandle text = TEGetText(h);

	return text && (size_t) GetHandleSize(text) == strlen(expected) && memcmp(*text, expected, strlen(expected)) == 0;
}

static TEHandle makeRecord(const char* text, short width)
{
	Rect dest = { 10, 10, 200, 10 + width };
	TEHandle h = TENew(&dest, &dest);

	if (h && text)
		TESetText(text, strlen(text), h);
	return h;
}

static void test_new(void)
{
	Rect dest = { 10, 10, 200, 300 }, view = { 12, 11, 190, 290 };
	TEHandle h = TENew(&dest, &view);

	CHECK(h != NULL);
	if (!h)
		return;

	TERec* t = *h;

	CHECK(EqualRect(&t->destRect, &dest) && EqualRect(&t->viewRect, &view));
	CHECK(t->lineHeight > 0 && t->fontAscent > 0 && t->fontAscent < t->lineHeight);
	CHECK(t->selStart == 0 && t->selEnd == 0 && t->active == 0 && t->just == teJustLeft && t->teLength == 0 && t->nLines == 0 && t->crOnly == 0);
	CHECK(t->txFont == 0 && t->txSize == 12 && t->txFace == 0);
	CHECK(t->inPort == (GrafPtr) GetWindowPort(g_window));
	CHECK(t->hText != NULL && GetHandleSize(t->hText) == 0);
	TEDispose(h);
}

static void test_text_and_lines(void)
{
	TEHandle h = makeRecord("one\rtwo\rthree", 1000);

	CHECK(h != NULL);
	if (!h)
		return;

	TERec* t = *h;

	CHECK(t->teLength == 13 && textIs(h, "one\rtwo\rthree"));
	// The text is set, and the insertion point is after it
	CHECK(t->selStart == 13 && t->selEnd == 13);
	CHECK(t->nLines == 3 && t->lineStarts[0] == 0 && t->lineStarts[1] == 4 && t->lineStarts[2] == 8 && t->lineStarts[3] == 13);
	CHECK(TEGetHeight(3, 0, h) == 3 * t->lineHeight && TEGetHeight(1, 0, h) == t->lineHeight);

	// A text that is longer than the rectangle wraps after a space
	TESetText("aaa bbb ccc ddd eee", 19, h);
	TERec* narrow = *h;
	CHECK(narrow->nLines == 1);
	narrow->destRect.right = narrow->destRect.left + 40;
	TECalText(h);
	narrow = *h;
	CHECK(narrow->nLines >= 2 && narrow->lineStarts[0] == 0 && narrow->lineStarts[narrow->nLines] == 19);
	for (int i = 1; i < narrow->nLines; i++)
		CHECK((*(*h)->hText)[narrow->lineStarts[i] - 1] == ' ');

	// A word that does not fit in a line is cut where the line is full
	TESetText("abcdefghijklmnopqrstuvwxyz", 26, h);
	CHECK((*h)->nLines >= 2 && (*h)->lineStarts[0] == 0 && (*h)->lineStarts[(*h)->nLines] == 26);
	TEDispose(h);
}

static void test_geometry(void)
{
	TEHandle h = makeRecord("Hello world\rSecond line", 1000);
	TERec* t;
	Point p;

	CHECK(h != NULL);
	if (!h)
		return;
	t = *h;
	// The height of a line below the top of the destination rectangle is the point's vertical position
	p = TEGetPoint(0, h);
	CHECK(p.v == t->destRect.top + t->lineHeight);
	p = TEGetPoint(12, h);
	CHECK(p.v == t->destRect.top + 2 * t->lineHeight);
	// QUIRK (see TEGetPoint): the start of a line is one point to the right of the left of the line
	CHECK(TEGetPoint(0, h).h == t->destRect.left + 1 && TEGetPoint(12, h).h == t->destRect.left + 1);
	CHECK(TEGetPoint(5, h).h > t->destRect.left + 1 && TEGetPoint(11, h).h > TEGetPoint(5, h).h);
	CHECK(TEGetPoint(100, h).v == t->destRect.top + 2 * t->lineHeight);

	// The offset of a point: above and left is 0, beyond the end of a line the end of it (before the return),
	// below the last line the end of the text
	CHECK(TEGetOffset((Point) { 0, 0 }, h) == 0);
	CHECK(TEGetOffset((Point) { t->destRect.top + 2, t->destRect.left }, h) == 0);
	CHECK(TEGetOffset((Point) { t->destRect.top + 2, 900 }, h) == 11);
	CHECK(TEGetOffset((Point) { t->destRect.top + t->lineHeight + 2, 900 }, h) == 23);
	CHECK(TEGetOffset((Point) { 500, 500 }, h) == 23);
	CHECK(TEGetOffset(TEGetPoint(3, h), h) == 3 || TEGetOffset((Point) { TEGetPoint(3, h).v - 2, TEGetPoint(3, h).h }, h) == 3);
	TEDispose(h);
}

static void test_selection_and_keys(void)
{
	TEHandle h = makeRecord("Hello world", 1000);
	TERec* t;

	CHECK(h != NULL);
	if (!h)
		return;
	TESetSelect(2, 5, h);
	t = *h;
	CHECK(t->selStart == 2 && t->selEnd == 5 && t->selRect.top == t->destRect.top && t->selRect.bottom == t->destRect.top + t->lineHeight && t->selRect.right > t->selRect.left + 1);
	TEActivate(h);
	CHECK((*h)->active == 1);

	// A character replaces the selection
	TEKey('x', h);
	CHECK(textIs(h, "Hex world") && (*h)->selStart == 3 && (*h)->selEnd == 3);
	TEKey(8, h);
	CHECK(textIs(h, "He world") && (*h)->selStart == 2);
	TEKey(127, h);
	CHECK(textIs(h, "Heworld") && (*h)->selStart == 2);
	TEKey(0x1C, h);
	CHECK((*h)->selStart == 1 && (*h)->selEnd == 1);
	TEKey(0x1D, h);
	TEKey(0x1D, h);
	CHECK((*h)->selStart == 3);
	TEKey('\r', h);
	CHECK(textIs(h, "Hew\rorld") && (*h)->nLines == 2);
	// Up and down keep the place in the line
	TEKey(0x1F, h);
	CHECK((*h)->selStart > 4);
	TEKey(0x1E, h);
	CHECK((*h)->selStart <= 3);
	// The arrows at the ends stay in the text
	TESetSelect(0, 0, h);
	TEKey(0x1C, h);
	CHECK((*h)->selStart == 0);
	// QUIRK (see TESetSelect): a selection given backwards is swapped, one that is too long is cut
	TESetSelect(8, 2, h);
	CHECK((*h)->selStart == 2 && (*h)->selEnd == 8);
	TESetSelect(4, 1000, h);
	CHECK((*h)->selStart == 4 && (*h)->selEnd == (*h)->teLength);
	TESetSelect(-5, 3, h);
	CHECK((*h)->selStart == 0 && (*h)->selEnd == 3);
	TESetSelect((*h)->teLength, (*h)->teLength, h);
	TEKey(0x1D, h);
	CHECK((*h)->selStart == (*h)->teLength);

	// Insert, delete
	TESetSelect(0, 0, h);
	TEInsert("++", 2, h);
	CHECK(textIs(h, "++Hew\rorld") && (*h)->selStart == 2 && (*h)->selEnd == 2);
	TESetSelect(0, 2, h);
	TEDelete(h);
	CHECK(textIs(h, "Hew\rorld") && (*h)->selStart == 0);
	TESetSelect(0, 0, h);
	TEDelete(h);
	CHECK(textIs(h, "Hew\rorld"));
	TEDispose(h);
}

static void test_caret(void)
{
	TEHandle h = makeRecord("abc", 1000);

	CHECK(h != NULL);
	if (!h)
		return;
	TESetSelect(1, 1, h);
	TEActivate(h);
	CHECK((*h)->active == 1);
	// The caret blinks at idle time, and is on after it was typed; neither happens in a record that is not active
	TEIdle(h);
	CHECK((*h)->caretState != 0);
	TEDeactivate(h);
	CHECK((*h)->active == 0 && (*h)->caretState == 0);
	TEIdle(h);
	CHECK((*h)->caretState == 0);
	TEActivate(h);
	TEKey('d', h);
	CHECK((*h)->caretState != 0);
	TEDispose(h);
}

static void test_hilite(void)
{
	TEHandle h = makeRecord("Hello world\rSecond line", 1000);
	RgnHandle region = NewRgn();
	Rect r;
	short height = (*h)->lineHeight;

	TESetSelect(2, 2, h);
	CHECK(TEGetHiliteRgn(region, h) == noErr && EmptyRgn(region));
	TESetSelect(0, 5, h);
	CHECK(TEGetHiliteRgn(region, h) == noErr && IsRegionRectangular(region));
	GetRegionBounds(region, &r);
	CHECK(r.top == 10 && r.bottom == 10 + height && r.left == 10 && r.right > 10);
	TESetSelect(6, 15, h);
	CHECK(TEGetHiliteRgn(region, h) == noErr && !IsRegionRectangular(region));
	GetRegionBounds(region, &r);
	CHECK(r.top == 10 && r.bottom == 10 + 2 * height);
	CHECK(TEGetHiliteRgn(NULL, h) == paramErr && TEGetHiliteRgn(region, NULL) == paramErr);
	DisposeRgn(region);
	TEDispose(h);
}

// The pixels of the record's view that are not white
static int inkOf(TEHandle h)
{
	Rect view = (*h)->viewRect;
	int count = 0;

	for (short v = view.top; v < view.bottom; v++)
		for (short x = view.left; x < view.right; x++)
		{
			RGBColor color;

			GetCPixel(x, v, &color);
			count += color.red != 0xFFFF || color.green != 0xFFFF || color.blue != 0xFFFF;
		}
	return count;
}

// An inactive selection looks like the other text unless the program sets teFOutlineHilite, which is off in a new record
static void test_inactive_selection(void)
{
	GWorldPtr world = NULL;
	Rect all = { 0, 0, 60, 220 }, dest = { 10, 10, 40, 210 };
	CGrafPtr port;
	GDHandle device;

	CHECK(NewGWorld(&world, 32, &all, NULL, NULL, 0) == noErr);
	if (!world)
		return;
	GetGWorld(&port, &device);
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	EraseRect(&all);

	TEHandle h = TENew(&dest, &dest);

	TESetText("Some words", 10, h);
	TEUpdate(&dest, h);

	int plain = inkOf(h);

	CHECK(plain > 0 && TEFeatureFlag(teFOutlineHilite, teBitTest, h) == 0);
	TESetSelect(0, 4, h);
	CHECK(inkOf(h) == plain);
	TEActivate(h);
	CHECK(inkOf(h) > plain);
	TEDeactivate(h);
	CHECK(inkOf(h) == plain);
	TEUpdate(&dest, h);
	CHECK(inkOf(h) == plain);
	TEDispose(h);
	SetGWorld(port, device);
	DisposeGWorld(world);
}

static void test_clicks(void)
{
	TEHandle h = makeRecord("Hello world and more", 1000);
	TERec* t;

	CHECK(h != NULL);
	if (!h)
		return;
	TEActivate(h);
	t = *h;

	Point start = { t->destRect.top + 2, t->destRect.left }, at8 = TEGetPoint(8, h), end = { t->destRect.top + 2, 900 };

	at8.v -= 2;
	TEClick(start, false, h);
	CHECK((*h)->selStart == 0 && (*h)->selEnd == 0);
	TEClick(at8, false, h);
	CHECK((*h)->selStart == 8 && (*h)->selEnd == 8);
	// Shift extends the selection from where the click was
	TEClick(end, true, h);
	CHECK((*h)->selStart == 8 && (*h)->selEnd == 20);
	// ... at the end of the selection that is nearer to the click
	TEClick(start, true, h);
	CHECK((*h)->selStart == 0 && (*h)->selEnd == 20);
	TEDispose(h);
}

static void test_scrap(void)
{
	TEHandle h = makeRecord("Hello world", 1000);
	ScrapRef scrap = NULL;
	Size size = 0;
	char data[16];

	CHECK(h != NULL);
	if (!h)
		return;
	// QUIRK (see TECopy): a copy is on the clipboard at once
	TESetSelect(0, 5, h);
	TECopy(h);
	CHECK(TEGetScrapLength() == 5 && textIs(h, "Hello world"));
	CHECK(GetCurrentScrap(&scrap) == noErr && GetScrapFlavorSize(scrap, 'TEXT', &size) == noErr && size == 5);
	CHECK(GetScrapFlavorData(scrap, 'TEXT', &size, data) == noErr && memcmp(data, "Hello", 5) == 0);
	TESetSelect(6, 11, h);
	TECut(h);
	CHECK(textIs(h, "Hello ") && TEGetScrapLength() == 5 && (*h)->selStart == 6);
	TEPaste(h);
	CHECK(textIs(h, "Hello world") && (*h)->selStart == 11);

	// QUIRK (see putScrap): a copy of nothing empties the scrap
	TESetSelect(1, 1, h);
	TECopy(h);
	CHECK(TEGetScrapLength() == 0);
	TEPaste(h);
	CHECK(textIs(h, "Hello world"));

	// What is on the clipboard is the edit scrap after TEFromScrap()
	{
		ScrapRef again = NULL;

		CHECK(ClearCurrentScrap() == noErr && GetCurrentScrap(&again) == noErr);
		CHECK(PutScrapFlavor(again, 'TEXT', kScrapFlavorMaskNone, 3, "abc") == noErr);
		CHECK(TEFromScrap() == noErr && TEGetScrapLength() == 3);
		TESetSelect(0, 0, h);
		TEPaste(h);
		CHECK(textIs(h, "abcHello world") && (*h)->selStart == 3);
	}
	CHECK(TEToScrap() == noErr);
	TEDispose(h);
}

static void test_alignment_and_scroll(void)
{
	TEHandle h = makeRecord("Hello", 1000);

	CHECK(h != NULL);
	if (!h)
		return;
	TESetAlignment(teJustCenter, h);
	CHECK((*h)->just == teJustCenter);
	TESetAlignment(teJustRight, h);
	CHECK((*h)->just == teJustRight);
	TESetAlignment(teJustLeft, h);
	CHECK((*h)->just == teJustLeft);

	Rect dest = (*h)->destRect;

	// The destination rectangle moves by the scroll
	TEScroll(0, -10, h);
	CHECK((*h)->destRect.top == dest.top - 10 && (*h)->destRect.bottom == dest.bottom - 10 && (*h)->destRect.left == dest.left);
	TEScroll(4, 10, h);
	CHECK(EqualRect(&(*h)->destRect, &(Rect) { dest.top, dest.left + 4, dest.bottom, dest.right + 4 }));
	TEAutoView(true, h);
	TEDispose(h);
}

static void test_style(void)
{
	Rect dest = { 10, 10, 200, 1000 };
	TEHandle h = TEStyleNew(&dest, &dest);

	CHECK(h != NULL);
	if (!h)
		return;
	// QUIRK (see layout): a record with styles has -1 for the line height and the ascent while it is empty
	CHECK((*h)->lineHeight == -1 && (*h)->fontAscent == -1 && (*h)->nLines == 0);
	TESetText("plain bold", 10, h);
	TESetSelect(6, 10, h);

	TextStyle boldStyle = { 0, bold, 24, { 0, 0, 0 } };

	TESetStyle(doFace | doSize, &boldStyle, true, h);

	TextStyle got;
	short lineHeight = 0, ascent = 0;

	TEGetStyle(0, &got, &lineHeight, &ascent, h);
	CHECK(got.tsSize == 12 && got.tsFace == 0 && lineHeight > 0 && ascent > 0);
	TEGetStyle(7, &got, &lineHeight, &ascent, h);
	CHECK(got.tsSize == 24 && (got.tsFace & bold));
	CHECK(TENumStyles(0, 10, h) == 2 && TENumStyles(0, 5, h) == 1);

	// The selection is of one style, or not
	short mode = doAll;

	CHECK(!TEContinuousStyle(&mode, &got, h) || (mode & doSize));
	TESetSelect(0, 10, h);
	mode = doSize | doFace;
	CHECK(!TEContinuousStyle(&mode, &got, h));
	CHECK(!(mode & doSize) && !(mode & doFace));
	TESetSelect(7, 9, h);
	mode = doSize;
	CHECK(TEContinuousStyle(&mode, &got, h) && got.tsSize == 24);

	// The text is still the same, with lines that are as tall as the biggest style
	CHECK(textIs(h, "plain bold") && (*h)->nLines == 1);
	TEDispose(h);
}

// A record without styles keeps a line height and an ascent that the program set: TextEdit sets them only in TENew
// (TextEdit Reference: a program that changes txFont, txFace or txSize changes lineHeight and fontAscent too)
static void test_program_line_height(void)
{
	TEHandle h = makeRecord(NULL, 1000);

	CHECK(h != NULL);
	if (!h)
		return;

	short height = (*h)->lineHeight + 7, ascent = (*h)->fontAscent + 3;

	(*h)->lineHeight = height;
	(*h)->fontAscent = ascent;
	TESetText("one\rtwo\rthree", 13, h);
	TEKey('x', h);
	TEInsert("yz", 2, h);
	TECalText(h);

	TERec* t = *h;

	CHECK(t->lineHeight == height && t->fontAscent == ascent);
	CHECK(t->nLines == 3 && TEGetHeight(3, 0, h) == 3 * height);
	// The second line starts at offset 4: its bottom is two line heights below the top of the destination rectangle
	CHECK(TEGetPoint(5, h).v == t->destRect.top + 2 * height);
	TEDispose(h);
}

static void test_textbox(void)
{
	// The text is drawn in the box; the record it makes is gone
	TETextBox("Hello", 5, &(Rect) { 250, 10, 290, 200 }, teJustLeft);
	TETextBox("Hello", 5, &(Rect) { 250, 10, 290, 200 }, teJustCenter);
	TETextBox("", 0, &(Rect) { 250, 10, 290, 200 }, teJustRight);
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	g_window = NewWindow(NULL, &(Rect) { 100, 100, 400, 600 }, (ConstStr255Param) "\2TE", true, noGrowDocProc, (WindowRef) -1, false, 0);
	if (!g_window) {
		printf("FAIL: no window\n");
		return 1;
	}
	SetPortWindowPort(g_window);
	TextFont(0);
	TextSize(12);
	test_new();
	test_text_and_lines();
	test_geometry();
	test_selection_and_keys();
	test_caret();
	test_hilite();
	test_inactive_selection();
	test_clicks();
	test_scrap();
	test_alignment_and_scroll();
	test_style();
	test_program_line_height();
	test_textbox();
	DisposeWindow(g_window);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
