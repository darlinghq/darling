// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): unless SetPreserveGlyph is on, the glyphs of a line of text stay between the ascent
// and the descent that GetFontInfo gives, or as far as the font's ASCII letters and signs reach where those go beyond, so
// that they do not reach into the lines above and below. Programs rely on that
// when they draw every character into a cell of its own and copy the cells later. Reference: Inside Macintosh: Text, "Font
// Manager" (SetPreserveGlyph).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_text_glyph_height (no 64-bit API)\n");
	return 0;
}
#else

#define SIDE 48
#define BASE 28

int main(void)
{
	setbuf(stdout, NULL);
	static const int depths[] = {32, 8};
	static const short fonts[] = {0, 1, 3, 4, 20, 21, 22}, sizes[] = {9, 10, 12, 14, 18};
	int failures = 0;
	Rect all = {0, 0, SIDE, SIDE};
	// glyphs without smoothed edges, so that every drawn pixel is either the glyph or not
	SetAntiAliasedTextEnabled(false, 6);
	for (int d = 0; d < 2; d++) {
		GWorldPtr world;
		if (NewGWorld(&world, depths[d], &all, NULL, NULL, 0) != noErr) {
			printf("FAIL: NewGWorld\n");
			return 1;
		}
		PixMapHandle map = GetGWorldPixMap(world);
		LockPixels(map);
		SetGWorld(world, NULL);
		const unsigned char *pixels = (const unsigned char *) GetPixBaseAddr(map);
		long row = GetPixRowBytes(map);
		for (int f = 0; f < 7; f++)
			for (int s = 0; s < 5; s++) {
				TextFont(fonts[f]);
				TextSize(sizes[s]);
				TextMode(srcOr);
				FontInfo info;
				GetFontInfo(&info);
				int outside = 0, inked = 0, first = 0;
				// the rows the text of the font may take; ASCII comes first and widens them where it goes beyond
				int top = BASE - info.ascent, bottom = BASE + info.descent;
				for (int c = 33; c < 256; c++) {
					EraseRect(&all);
					MoveTo(12, BASE);
					DrawChar((char) c);
					for (int y = 0; y < SIDE; y++)
						for (int x = 0; x < SIDE; x++) {
							int ink = depths[d] == 32 ? pixels[y * row + x * 4 + 1] < 128 : pixels[y * row + x] != 0;
							if (!ink)
								continue;
							inked++;
							if (c < 127) {
								if (y < top)
									top = y;
								if (y >= bottom)
									bottom = y + 1;
							} else if (y < top || y >= bottom) {
								if (!outside)
									first = c;
								outside++;
							}
						}
				}
				if (!inked || outside) {
					printf("FAIL: depth %d font %d size %d (ascent %d descent %d): %d pixels drawn, %d outside, first for character %d\n",
							depths[d], fonts[f], sizes[s], info.ascent, info.descent, inked, outside, first);
					failures++;
				}
			}
		DisposeGWorld(world);
	}
	if (failures) {
		printf("FAIL qd_text_glyph_height: %d failure(s)\n", failures);
		return 1;
	}
	printf("PASS qd_text_glyph_height\n");
	return 0;
}
#endif
