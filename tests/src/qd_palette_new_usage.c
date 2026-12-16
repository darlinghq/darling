// Copyright (C) 2026 Lubos Dolezel
//
// NewPalette gives every entry the usage and tolerance it was called with, also when it has no color table to take colors from
// (Inside Macintosh: Advanced Color Imaging, "Palette Manager"): such a palette of animated entries is what a program animates
// with AnimatePalette, which changes only the animated entries.
#include <Carbon/Carbon.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the Palette Manager: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	PaletteHandle p = NewPalette(4, NULL, pmAnimated | pmExplicit, 3);
	short usage = 0, tolerance = 0;
	RGBColor c = { 1, 2, 3 };

	CHECK(p != NULL);
	if (p) {
		for (short i = 0; i < 4; i++) {
			usage = tolerance = -1;
			GetEntryUsage(p, i, &usage, &tolerance);
			CHECK(usage == (pmAnimated | pmExplicit) && tolerance == 3);
		}
		GetEntryColor(p, 2, &c);
		CHECK(c.red == 0 && c.green == 0 && c.blue == 0);
		DisposePalette(p);
	}
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
