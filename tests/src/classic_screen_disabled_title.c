// Copyright (C) 2026 Lubos Dolezel
//
// The title of a disabled menu is dimmed in the menu bar of the classic screen: about half of its black pixels are left, and all come back
// when the menu is enabled again. Contract: Inside Macintosh volume I, Menu Manager (DisableItem with item 0 disables the menu, whose
// title is dimmed when DrawMenuBar draws it). i386 only (the classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_disabled_title (the classic screen is 32-bit)\n");
	return 77;
}
#else

// The black pixels of the menu bar right of its rounded corner, without the line below it
static int blackPixels(void)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;
	const unsigned char* base = (const unsigned char*) GetPixBaseAddr(map);
	int black = 0;

	DrawMenuBar();
	for (int i = 0; i < 10; i++)
	{
		EventRecord e;

		WaitNextEvent(everyEvent, &e, 2, NULL);
	}
	for (int y = 1; y < GetMBarHeight() - 1; y++)
		for (int x = 8; x < 320; x++)
			black += base[(long) y * GetPixRowBytes(map) + x] == 255;
	return black;
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean) =
		(OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");

	if (!begin || begin(640, 480, 1, "disabled title", NULL, false) != noErr || SetDepth(GetMainDevice(), 8, 0, 0) != noErr)
	{
		printf("FAIL: no classic screen of 8 bits\n");
		return 1;
	}

	int empty = blackPixels();
	MenuRef menu = NewMenu(200, "\pMeasurement");

	AppendMenu(menu, "\pItem");
	InsertMenu(menu, 0);

	int enabled = blackPixels() - empty;

	DisableMenuItem(menu, 0);

	int disabled = blackPixels() - empty;

	EnableMenuItem(menu, 0);

	int again = blackPixels() - empty;

	if (enabled < 50 || disabled < enabled / 4 || disabled > enabled * 3 / 4 || again != enabled)
	{
		printf("FAIL: black pixels of the title: %d enabled, %d disabled, %d enabled again\n", enabled, disabled, again);
		return 1;
	}
	printf("PASS classic_screen_disabled_title\n");
	return 0;
}
#endif
