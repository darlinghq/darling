// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw text (32-bit only): the codes 0 (null) and 13 (return) have no width and draw nothing, and a tab draws nothing, in fonts of
// the system. A program may draw a line of a text together with the return that ends the line before it. Contract: Inside Macintosh volume
// I, Font Manager, "Characters in a Font": these three codes are never missing from a font used for text, usually with zero length. The
// same was observed for six fonts at 9 and 12 points on Mac OS X 10.14.4 (i386).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP qd_text_control_codes (no 64-bit API)\n");
	return 77;
}
#else

static const Rect kBounds = { 0, 0, 40, 200 };
static int failures;
static PixMapHandle map;

static unsigned char picture[2][40][200];

static int draw(const char* text, int count, unsigned char into[40][200])
{
	const unsigned char* base = (const unsigned char*) GetPixBaseAddr(map);
	int ink = 0;

	EraseRect(&kBounds);
	MoveTo(10, 25);
	DrawText(text, 0, (short) count);
	for (int y = 0; y < 40; y++)
	{
		memcpy(into[y], base + y * GetPixRowBytes(map), 200);
		for (int x = 0; x < 200; x++)
			ink += into[y][x] != 0;
	}
	return ink;
}

int main(void)
{
	static const short fonts[] = { 0, 3, 4 }, sizes[] = { 9, 12, 18 };
	GWorldPtr world;

	if (NewGWorld(&world, 8, &kBounds, NULL, NULL, 0) != noErr)
	{
		printf("FAIL: NewGWorld\n");
		return 1;
	}
	map = GetGWorldPixMap(world);
	LockPixels(map);
	SetGWorld(world, NULL);
	for (int i = 0; i < 9; i++)
	{
		short font = fonts[i / 3], size = sizes[i % 3];

		TextFont(font);
		TextSize(size);

		short null = CharWidth(0), ret = CharWidth(13), plain = TextWidth("Lay down", 0, 8), mixed = TextWidth("\rLay\0 down\r", 0, 11);

		if (null != 0 || ret != 0 || plain <= 0 || mixed != plain)
		{
			printf("FAIL: font %d, %d points: null is %d wide, return %d, a text %d and with these codes %d\n", font, size, null, ret, plain,
				mixed);
			failures++;
		}

		int nothing = draw("\0\t\r", 3, picture[0]);
		int ink = draw("Lay down", 8, picture[0]);

		draw("\rLay\0 down\r", 11, picture[1]);
		if (nothing != 0 || ink == 0 || memcmp(picture[0], picture[1], sizeof picture[0]) != 0)
		{
			printf("FAIL: font %d, %d points: %d pixels of the codes alone, %d of the text, which is %s with them\n", font, size, nothing, ink,
				memcmp(picture[0], picture[1], sizeof picture[0]) ? "different" : "the same");
			failures++;
		}
		// extra width goes to each character, and leaves nothing of these to be drawn
		SpaceExtra(2 << 16);
		if (draw("\0\r", 2, picture[0]) != 0)
		{
			printf("FAIL: font %d, %d points: the codes are drawn with SpaceExtra\n", font, size);
			failures++;
		}
		SpaceExtra(0);
	}
	if (!failures)
		printf("PASS qd_text_control_codes\n");
	return failures ? 1 : 0;
}
#endif
