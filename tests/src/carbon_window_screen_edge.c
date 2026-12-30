// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// A Carbon window that only touches the screen, or lies past it, is on no screen: it is made like any other one and keeps
// its place (a program puts palettes beside a small screen and moves them later).
#include <Carbon/Carbon.h>
#include <stdio.h>

int main(void)
{
	CGRect screen = CGDisplayBounds(CGMainDisplayID());
	short right = (short) CGRectGetMaxX(screen), bottom = (short) CGRectGetMaxY(screen);
	Rect rects[] = {
		{ 100, right, 190, right + 150 },        // the left edge on the right edge of the screen
		{ bottom, 100, bottom + 90, 250 },       // the top edge on the bottom edge of the screen
		{ 100, -150, 190, 0 },                   // the right edge on the left edge of the screen
		{ -90, 100, 0, 250 },                    // the bottom edge on the top edge of the screen
		{ 100, right + 100, 190, right + 250 },  // past the screen
	};
	int failures = 0;

	for (int i = 0; i < (int) (sizeof(rects) / sizeof(rects[0])); i++)
	{
		WindowRef window = NULL;
		Rect got = { 0, 0, 0, 0 };
		OSStatus status = CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute, &rects[i], &window);

		if (status != noErr || window == NULL)
		{
			printf("FAIL rect %d: CreateNewWindow %d\n", i, (int) status);
			failures++;
			continue;
		}
		ShowWindow(window);
		if (GetWindowBounds(window, kWindowContentRgn, &got) != noErr || !EqualRect(&got, &rects[i]))
		{
			printf("FAIL rect %d: bounds %d %d %d %d\n", i, got.top, got.left, got.bottom, got.right);
			failures++;
		}
		DisposeWindow(window);
	}
	printf("%s: %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
