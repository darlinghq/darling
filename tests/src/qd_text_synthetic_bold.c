// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Lubos Dolezel
//
// Bold text in a family without a bold face is made by QuickDraw itself: every character is one pixel wider and each glyph is
// drawn again one pixel to the right (Inside Macintosh: Text, "Font Manager"). The numbers are those of Mac OS X 10.14.4,
// where Geneva and Monaco have no bold face (test_quirk_geneva_and_monaco).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define EXPECT(expression, value) \
	do { \
		int got = (expression), want = (value); \
		if (got != want) { printf("FAIL line %d (family %d size %d): %s is %d, not %d\n", __LINE__, family, size, #expression, got, want); failures++; } \
	} while (0)

static GWorldPtr world;
static const Rect bounds = { 0, 0, 80, 400 };

// the leftmost and rightmost column with ink after drawing the string at the pen location 20, 50
static void ink(const char* text, int* left, int* right, int* count)
{
	PixMapHandle pixels = GetGWorldPixMap(world);
	Rect all = bounds;

	EraseRect(&all);
	MoveTo(20, 50);
	DrawText(text, 0, (short) strlen(text));
	*left = 1000;
	*right = -1;
	*count = 0;
	for (int y = 0; y < 80; y++)
	{
		const unsigned char* row = (const unsigned char*) GetPixBaseAddr(pixels) + y * (GetPixRowBytes(pixels) & 0x3fff);
		for (int x = 0; x < 400; x++)
			if (row[x] != 0)
			{
				if (x < *left)
					*left = x;
				if (x > *right)
					*right = x;
				(*count)++;
			}
	}
}

static void test_quirk_geneva_and_monaco(void)
{
	static const short families[] = { 3, 4 }, sizes[] = { 9, 12, 24 };
	static const char text[] = "Hello World";
	const short length = sizeof(text) - 1;

	for (int f = 0; f < 2; f++)
		for (int s = 0; s < 3; s++)
		{
			const int family = families[f], size = sizes[s];
			FontInfo plain, bold;
			FMInput input;
			int left, right, count, boldLeft, boldRight, boldCount;

			TextFont(family);
			TextSize(size);
			TextFace(normal);
			GetFontInfo(&plain);
			const short width = TextWidth(text, 0, length), one = CharWidth('l'), space = CharWidth(' ');
			ink("l", &left, &right, &count);

			TextFace(0x01);
			GetFontInfo(&bold);
			EXPECT(TextWidth(text, 0, length), width + length);
			EXPECT(CharWidth('l'), one + 1);
			EXPECT(CharWidth(' '), space + 1);
			EXPECT(bold.widMax, plain.widMax + 1);
			EXPECT(bold.ascent, plain.ascent);

			ink("l", &boldLeft, &boldRight, &boldCount);
			EXPECT(boldLeft, left);
			EXPECT(boldRight, right + 1);
			EXPECT(boldCount > count, 1);

			// the pen moves by the width
			Point pen;
			MoveTo(20, 50);
			DrawText(text, 0, length);
			GetPen(&pen);
			EXPECT(pen.h, 20 + width + length);

			SetFractEnable(true);
			TextFace(normal);
			const short fractional = TextWidth(text, 0, length);
			TextFace(0x01);
			EXPECT(TextWidth(text, 0, length), fractional + length);
			SetFractEnable(false);

			memset(&input, 0, sizeof(input));
			input.family = family;
			input.size = size;
			input.face = 0x01;
			input.numer.h = input.numer.v = input.denom.h = input.denom.v = 1;
			const FMOutput* out = FMSwapFont(&input);
			EXPECT(out->boldPixels, 1);
			EXPECT(out->extra, 1);
			EXPECT(out->curStyle, 0x01);
		}
}

int main(void)
{
	if (NewGWorld(&world, 8, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	test_quirk_geneva_and_monaco();
	printf("%s qd_text_synthetic_bold\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
