// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// Covers a quirk (see fixed_advance() in QDText.c): the characters of 9 point Monaco are 6 pixels wide. The values are those
// of Mac OS X 10.14.4.
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

#define EXPECT(expression, value) \
	do { \
		int got = (expression); \
		if (got != (value)) { printf("FAIL line %d: %s is %d, not %d\n", __LINE__, #expression, got, (value)); failures++; } \
	} while (0)

int main(void)
{
	static const char text[] = "abcdefghij";
	Rect bounds = { 0, 0, 30, 200 };
	GWorldPtr world = NULL;

	if (NewGWorld(&world, 8, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	SetGWorld(world, NULL);
	TextFont(4);
	TextSize(9);
	for (int c = 32; c < 127; c++)
		EXPECT(CharWidth(c), 6);
	EXPECT(TextWidth(text, 0, 10), 60);

	Point pen;
	MoveTo(2, 20);
	DrawText(text, 0, 10);
	GetPen(&pen);
	EXPECT(pen.h, 62);
	MoveTo(2, 20);
	for (int i = 0; i < 10; i++)
		DrawChar(text[i]);
	GetPen(&pen);
	EXPECT(pen.h, 62);

	FontInfo info;
	GetFontInfo(&info);
	EXPECT(info.widMax, 6);

	SetFractEnable(true);
	EXPECT(TextWidth(text, 0, 10), 60);
	SetFractEnable(false);

	// the sizes next to it follow the outlines
	TextSize(10);
	EXPECT(CharWidth('M'), 6);
	TextSize(12);
	EXPECT(CharWidth('M'), 7);

	printf("%s: %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
