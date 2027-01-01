// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK: TETextBox erases its box, all of it and nothing else, in the background color of the port before it draws the text. Expected
// values: Mac OS X 10.14.4 i386. TETextBox is a 32-bit call. No window system.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP carbon_te_text_box_erases (QuickDraw is 32-bit)\n");
	return 77;
}
#else

int main(void)
{
	static const SInt16 justs[] = { teJustLeft, teJustCenter, teJustRight, teForceLeft };
	const RGBColor red = { 0xFFFF, 0, 0 }, green = { 0, 0xFFFF, 0 }, black = { 0, 0, 0 };
	Rect all = { 0, 0, 60, 100 }, box = { 10, 10, 50, 60 };
	GWorldPtr world;
	int failures = 0;

	if (NewGWorld(&world, 32, &all, NULL, NULL, 0) != noErr)
	{
		printf("FAIL: no offscreen world\n");
		return 1;
	}
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	for (unsigned i = 0; i < sizeof(justs) / sizeof(justs[0]); i++)
	{
		int inside = 0, outside = 0, text = 0;

		RGBBackColor(&red);
		EraseRect(&all);
		RGBBackColor(&green);
		RGBForeColor(&black);
		TextSize(9);
		TETextBox("4", 1, &box, justs[i]);
		for (short v = 0; v < all.bottom; v++)
		{
			for (short h = 0; h < all.right; h++)
			{
				Point at = { v, h };
				RGBColor c;

				GetCPixel(h, v, &c);
				if (!PtInRect(at, &box))
					outside += c.red != 0xFFFF || c.green != 0;
				else
				{
					inside += c.red > 0x8000;
					text += c.red < 0x4000 && c.green < 0x4000;
				}
			}
		}
		printf("justification %d: %d pixels of the box not erased, %d pixels outside of it changed, %d of the text\n", justs[i], inside, outside, text);
		failures += inside != 0 || outside != 0 || text == 0;
	}
	printf("%s carbon_te_text_box_erases\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
#endif
