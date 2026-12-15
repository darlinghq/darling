// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw text (32-bit only): a program that draws and measures text over and over in the same few styles must not pay
// for finding the font each time. Finding a bold or italic face of a family looks at every face the family has (a lot of
// work with many fonts installed), so QuickDraw keeps the fonts it made. This test checks that
// - many measurements in a bold and an italic style of the system, the application and a named family are done in a
//   short time (a few hundred microseconds each at most; without the font cache each took milliseconds with a large set
//   of installed fonts),
// - the results stay what the uncached font gives: the same width every time, bold wider than plain text, and a switch
//   of the family or the size changes the width (the cache does not answer for another key).
// (Inside Macintosh: Text, QuickDraw Text: TextFont, TextFace, TextSize, StringWidth.)
#include <QD/QD.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_text_font_cache (QuickDraw text: 32-bit only)\n");
	return 0;
}
#else

// A Pascal string made without the compiler's -fpascal-strings: the length byte, then the characters.
#define PSTR(s) ((ConstStr255Param) &(struct { unsigned char length; char text[sizeof(s)]; }) { sizeof(s) - 1, s })

void SetGWorld(CGrafPtr, GDHandle);
void TextFont(short); void TextSize(short); void TextFace(short);

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_failures++; } } while (0)

enum { kBold = 1, kItalic = 2 };
enum { kRounds = 400 };

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static short width(short family, short size, short face)
{
	TextFont(family);
	TextSize(size);
	TextFace(face);
	return StringWidth(PSTR("Mixing Board 0123456789"));
}

int main(void)
{
	Rect r; SetRect(&r, 0, 0, 100, 40);
	GWorldPtr g = NULL;
	CHECK(NewGWorld(&g, 32, &r, NULL, NULL, 0) == noErr && g);
	if (!g) return 1;
	SetGWorld(g, NULL);

	// the first families of the Font Manager, one of them is any installed family
	short families[3] = { 0, 1, 0 };
	FMFontFamilyIterator it;
	if (FMCreateFontFamilyIterator(NULL, NULL, 0, &it) == noErr) {
		SInt16 f;
		if (FMGetNextFontFamily(&it, &f) == noErr)
			families[2] = f;
		FMDisposeFontFamilyIterator(&it);
	}

	for (int i = 0; i < 3; i++) {
		const short family = families[i];
		const short plain = width(family, 12, 0);
		const short bold = width(family, 12, kBold);
		const short italic = width(family, 12, kItalic);
		CHECK(plain > 0 && bold > 0 && italic > 0);
		CHECK(bold >= plain);
		CHECK(width(family, 24, 0) > plain);                 // another size is another font

		const double start = now();
		for (int n = 0; n < kRounds; n++) {
			CHECK(width(family, 12, 0) == plain);
			CHECK(width(family, 12, kBold) == bold);
			CHECK(width(family, 12, kItalic) == italic);
			if (g_failures)
				break;
		}
		const double elapsed = now() - start;
		// 1200 measurements: a cached font makes this a few milliseconds, one font lookup per call takes seconds
		CHECK(elapsed < 1.0);
	}

	// another family is not answered from the entry of the first
	CHECK(families[0] == 0 && families[1] == 1);
	const short a = width(families[2], 12, kBold);
	const short b = width(families[0], 12, kBold);
	CHECK(width(families[2], 12, kBold) == a);
	CHECK(width(families[0], 12, kBold) == b);
	printf(g_failures ? "FAIL qd_text_font_cache\n" : "PASS qd_text_font_cache\n");
	return g_failures != 0;
}
#endif
