// Copyright (C) 2026 fr4nck
//
// QuickDraw text (32-bit only): DrawString draws in the foreground color from the pen location, on the baseline, and
// moves the pen by StringWidth; nothing is drawn outside the text's box; srcCopy fills the box with the background
// color; bold text is wider; TextWidth, CharWidth, GetFontInfo and GetFNum agree. (QuickDraw Text: DrawText,
// TextWidth, GetFontInfo, GetFNum.)
#include <QD/QD.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (QuickDraw text: 32-bit only)\n");
	return 0;
}
#else

// A Pascal string made without the compiler's -fpascal-strings: the length byte, then the characters.
#define PSTR(s) ((ConstStr255Param) &(struct { unsigned char length; char text[sizeof(s)]; }) { sizeof(s) - 1, s })

void SetGWorld(CGrafPtr, GDHandle);
void RGBForeColor(const RGBColor *); void RGBBackColor(const RGBColor *);
void EraseRect(const Rect *); void GetCPixel(short, short, RGBColor *);
void GetGWorld(CGrafPtr *, GDHandle *);
void MoveTo(short, short); void GetPen(Point *);
void TextFont(short); void TextSize(short); void TextFace(short); void TextMode(short);
void MeasureText(short, const void *, void *);
RgnHandle NewRgn(void); void DisposeRgn(RgnHandle); void RectRgn(RgnHandle, const Rect *); void DiffRgn(RgnHandle, RgnHandle, RgnHandle);
void SetClip(RgnHandle); void ClipRect(const Rect *); Boolean PtInRgn(Point, RgnHandle); Boolean PtInRect(Point, const Rect *);

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_failures++; } } while (0)

static const RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0}, red = {0xFFFF, 0, 0};

static int is(RGBColor c, RGBColor w) { return (c.red >> 8) == (w.red >> 8) && (c.green >> 8) == (w.green >> 8) && (c.blue >> 8) == (w.blue >> 8); }

// Pixels that are not white in [left,right) x [top,bottom)
static int inked(short left, short top, short right, short bottom)
{
	int n = 0;
	for (short y = top; y < bottom; y++)
		for (short x = left; x < right; x++) { RGBColor c; GetCPixel(x, y, &c); n += !is(c, white); }
	return n;
}

// With fractional widths off, a character is a whole number of pixels wide (Inside Macintosh: Text, "Font Manager"): the
// width of text is the sum of CharWidth of its characters, MeasureText gives the running sums, and nothing is drawn past
// that width, so a program that breaks lines by character widths keeps its text inside its box.
static void check_whole_pixel_widths(void)
{
	static const char text[] = "To all of you, Wj. AVAVAV fi fl: a longer line of ordinary words to fill a field, 1234567890.";
	static const short sizes[] = { 9, 10, 12, 14, 18 };
	const short length = (short) (sizeof(text) - 1);
	for (int s = 0; s < 5; s++) {
		GWorldPtr world = NULL, old;
		GDHandle device;
		Rect r; SetRect(&r, 0, 0, 1200, 40);
		CHECK(NewGWorld(&world, 32, &r, NULL, NULL, 0) == noErr && world);
		if (!world)
			return;
		GetGWorld(&old, &device);
		SetGWorld(world, NULL);
		RGBBackColor(&white); EraseRect(&r); RGBForeColor(&black);
		TextFont(1); TextSize(sizes[s]); TextMode(1 /* srcOr */);
		short locs[sizeof(text)];
		MeasureText(length, text, locs);
		int sum = 0, differing = 0;
		for (short i = 0; i < length; i++) {
			differing += locs[i] != sum;
			sum += CharWidth((unsigned char) text[i]);
		}
		CHECK(differing == 0);
		CHECK(TextWidth(text, 0, length) == sum && locs[length] == sum);
		MoveTo(10, 28);
		DrawText(text, 0, length);
		CHECK(inked(10, 0, (short) (10 + sum + 1), 40) > 100);
		CHECK(inked((short) (10 + sum + 1), 0, 1200, 40) == 0);
		SetGWorld(old, device);
		DisposeGWorld(world);
	}
}

// Text in a map of 1 bit (drawn a mask at a time) follows the clip as drawing does: a rectangle, a region that is not one,
// and the edges of the map. Inside the clip the pixels are those of the unclipped text, outside it they stay white.
static void check_clipped_1bit_text(void)
{
	Rect r; SetRect(&r, 0, 0, 120, 40);
	GWorldPtr world = NULL, old;
	GDHandle device;
	CHECK(NewGWorld(&world, 1, &r, NULL, NULL, 0) == noErr && world);
	if (!world)
		return;
	GetGWorld(&old, &device);
	SetGWorld(world, NULL);
	RGBBackColor(&white); RGBForeColor(&black);
	TextFont(1); TextSize(18); TextMode(1 /* srcOr */);
	static unsigned char plain[40][120];
	RgnHandle shape = NewRgn(), hole = NewRgn(), everything = NewRgn();
	Rect outer = { 8, 10, 30, 90 }, inner = { 16, 30, 22, 60 };
	RectRgn(shape, &outer); RectRgn(hole, &inner); DiffRgn(shape, hole, shape);
	RectRgn(everything, &r);
	for (int pass = 0; pass < 3; pass++) {
		SetClip(everything);
		EraseRect(&r);
		if (pass == 1)
			ClipRect(&outer);
		else if (pass == 2)
			SetClip(shape);
		MoveTo(-6, 28);
		DrawString(PSTR("MMMMMMMMMMMM"));
		int wrong = 0, inkedPixels = 0;
		for (short y = 0; y < 40; y++)
			for (short x = 0; x < 120; x++) {
				RGBColor c; GetCPixel(x, y, &c);
				unsigned char ink = !is(c, white);
				if (pass == 0)
					plain[y][x] = ink;
				else {
					Point pt = { y, x };
					Boolean inside = pass == 1 ? PtInRect(pt, &outer) : PtInRgn(pt, shape);
					wrong += ink != (inside ? plain[y][x] : 0);
				}
				inkedPixels += ink;
			}
		CHECK(inkedPixels > 50);
		CHECK(wrong == 0);
	}
	DisposeRgn(shape); DisposeRgn(hole); DisposeRgn(everything);
	SetGWorld(old, device);
	DisposeGWorld(world);
}

int main(void)
{
	Rect r; SetRect(&r, 0, 0, 200, 60);
	GWorldPtr g = NULL;
	CHECK(NewGWorld(&g, 32, &r, NULL, NULL, 0) == noErr && g);
	if (!g) return 1;
	SetGWorld(g, NULL);
	RGBBackColor(&white); EraseRect(&r);
	TextFont(1); TextSize(12);

	FontInfo fi; GetFontInfo(&fi);
	CHECK(fi.ascent > 0 && fi.descent > 0 && fi.widMax > 0);
	short w = StringWidth(PSTR("Hello"));
	CHECK(w > 0);
	CHECK(TextWidth("Hello", 0, 5) == w);
	CHECK(StringWidth(PSTR("WWWW")) > StringWidth(PSTR("iiii")));
	CHECK(CharWidth('W') > 0);

	// Drawn in the foreground color, from the pen, and the pen moves by the width.
	RGBForeColor(&red);
	MoveTo(10, 30);
	DrawString(PSTR("Hello"));
	Point pen; GetPen(&pen);
	CHECK(pen.h == 10 + w && pen.v == 30);
	int inside = inked(10, (short) (30 - fi.ascent), (short) (10 + w + 1), (short) (30 + fi.descent));
	CHECK(inside > 20);
	CHECK(inked(0, 0, 200, (short) (30 - fi.ascent - 1)) == 0);       // nothing above the line
	CHECK(inked((short) (10 + w + 2), 0, 200, 60) == 0);                // nothing after the text
	int reddish = 0;
	for (short y = (short) (30 - fi.ascent); y < 30 + fi.descent; y++)
		for (short x = 10; x < 10 + w; x++) { RGBColor c; GetCPixel(x, y, &c); reddish += c.red > 0xC000 && c.green < 0x4000 && c.blue < 0x4000; }
	CHECK(reddish > 5);

	// Bold is wider.
	TextFace(1);
	CHECK(StringWidth(PSTR("Hello")) > w);
	TextFace(0);
	check_whole_pixel_widths();
	check_clipped_1bit_text();
	TextFont(1); TextSize(12); RGBForeColor(&white);

	// srcCopy fills the text box with the background color.
	RGBBackColor(&black); RGBForeColor(&white);
	TextMode(0 /* srcCopy */);
	MoveTo(10, 55);
	DrawString(PSTR("ii"));
	RGBColor c; GetCPixel(11, (short) (55 - 1), &c);
	int dark = 0;
	for (short x = 10; x < 10 + StringWidth(PSTR("ii")); x++) { GetCPixel(x, (short) (55 - fi.ascent + 1), &c); dark += is(c, black); }
	CHECK(dark > 0);

	short id = -1;
	// Monaco has the classic number 4 when the system has it (see qd_font_families)
	GetFNum(PSTR("Monaco"), &id); CHECK(id == 0 || id == 4);
	GetFNum(PSTR("Unknown Family"), &id); CHECK(id == 0);

	DisposeGWorld(g);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}

#endif
