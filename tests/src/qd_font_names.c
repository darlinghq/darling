// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw font family names (32-bit only, as in macOS): GetFontName gives the name of a font family number as a
// Pascal string, the inverse of GetFNum for the families of the system; a number that is no family has the empty
// name. (Inside Macintosh: Text, "Font Manager".)
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_font_names (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int is(ConstStr255Param string, const char *text)
{
	return string[0] == strlen(text) && memcmp(string + 1, text, string[0]) == 0;
}

int main(void)
{
	Str255 name;
	short id = -1;
	// every family of the Font Manager has a name that GetFNum turns back into its number (the font families depend
	// on the system, see qd_font_families for the iterator)
	Str255 iterated, inverse;
	SInt16 family;
	FMFontFamilyIterator it;
	int count = 0;
	CHECK(FMCreateFontFamilyIterator(NULL, NULL, 0, &it) == noErr);
	while (FMGetNextFontFamily(&it, &family) == noErr && count < 20) {
		FMGetFontFamilyName(family, iterated);
		GetFNum(iterated, &id);
		CHECK(id == family);
		GetFontName(id, inverse);
		CHECK(is(inverse, "") == 0 && inverse[0] == iterated[0] && memcmp(inverse + 1, iterated + 1, iterated[0]) == 0);
		count++;
	}
	FMDisposeFontFamilyIterator(&it);
	CHECK(count > 0);
	// the system font family is number 0
	GetFontName(0, name);
	CHECK(name[0] > 0);
	// a family that does not exist has no name; the buffer is not left as it was
	memset(name, 0x55, sizeof(name));
	GetFontName(32767, name);
	CHECK(name[0] == 0);
	GetFontName(21, NULL);
	printf(g_failures ? "FAIL qd_font_names\n" : "PASS qd_font_names\n");
	return g_failures != 0;
}
#endif
