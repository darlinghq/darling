// Copyright (C) 2026 Lubos Dolezel
//
// A menu that a menu definition function draws is opaque, whatever is in the byte of a 32-bit pixel that no color component uses: Color
// QuickDraw "sets them to 0 in any image it creates" and CopyBits passes them on (Inside Macintosh volume VI, 17-5). A definition that
// copies an image whose bytes are 0 covers what is behind the menu on the classic screen. Contract of the definition: Inside Macintosh:
// Macintosh Toolbox Essentials, Menu Manager, "The Menu Definition Procedure". i386 only (the classic screen is 32-bit). Needs a window
// system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_menu_definition_pixels (the classic screen is 32-bit)\n");
	return 77;
}
#else

enum { kSize = 40, kLeft = 200, kTop = 150 };

static MenuRef g_menu;
static GWorldPtr g_image;
static int g_drawn, g_red = -1, g_behind = -1;

static pascal void definition(short message, MenuRef menu, Rect* rect, Point hit, short* item)
{
	Rect all = { 0, 0, kSize, kSize };

	switch (message)
	{
		case kMenuSizeMsg:
			SetMenuWidth(menu, kSize);
			SetMenuHeight(menu, kSize);
			break;
		case kMenuDrawMsg:
		{
			CGrafPtr port;
			GDHandle device;

			GetGWorld(&port, &device);
			LockPixels(GetGWorldPixMap(g_image));
			CopyBits((const BitMap*) *GetGWorldPixMap(g_image), GetPortBitMapForCopyBits(port), &all, rect, srcCopy, NULL);
			UnlockPixels(GetGWorldPixMap(g_image));
			g_drawn++;
			break;
		}
		case kMenuPopUpMsg:
			SetRect(rect, hit.h, hit.v, hit.h + kSize, hit.v + kSize);
			break;
		case kMenuChooseMsg:
			*item = 0;
			break;
	}
}

static int screenPixel(short x, short y)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;

	return ((const unsigned char*) GetPixBaseAddr(map))[(long) y * GetPixRowBytes(map) + x];
}

static pascal void look(EventLoopTimerRef timer, void* data)
{
	g_red = screenPixel(kLeft + kSize / 2, kTop + kSize / 2);
	CancelMenuTracking(g_menu, true, 0);
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean) =
		(OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	const RGBColor red = { 0xffff, 0, 0 };
	Rect all = { 0, 0, kSize, kSize };
	MenuDefSpec spec = { .defType = kMenuDefProcPtr, .u.defProc = NewMenuDefUPP(definition) };

	alarm(60);
	if (!begin || begin(640, 480, 1, "menu definition", NULL, false) != noErr || SetDepth(GetMainDevice(), 8, 0, 0) != noErr)
	{
		printf("FAIL: no classic screen of 8 bits\n");
		return 1;
	}
	if (NewGWorld(&g_image, 32, &all, NULL, NULL, 0) != noErr || !LockPixels(GetGWorldPixMap(g_image)))
	{
		printf("FAIL: no 32-bit image\n");
		return 1;
	}
	// red pixels with 0 in the unused byte
	for (int y = 0; y < kSize; y++)
	{
		UInt32* row = (UInt32*) (GetPixBaseAddr(GetGWorldPixMap(g_image)) + y * GetPixRowBytes(GetGWorldPixMap(g_image)));

		for (int x = 0; x < kSize; x++)
			row[x] = EndianU32_NtoB(0x00ff0000);
	}
	UnlockPixels(GetGWorldPixMap(g_image));

	if (CreateCustomMenu(&spec, 200, 0, &g_menu) != noErr)
	{
		printf("FAIL: no menu with a definition function\n");
		return 1;
	}
	InsertMenu(g_menu, kInsertHierarchicalMenu);
	g_behind = screenPixel(kLeft + kSize / 2, kTop + kSize / 2);
	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetMainEventLoop(), 1, 0, NewEventLoopTimerUPP(look), NULL, &timer);
	PopUpMenuSelect(g_menu, kTop, kLeft, 1);

	int expected = (int) Color2Index(&red);

	if (g_drawn == 0 || g_red != expected || g_behind == expected)
	{
		printf("FAIL: the menu was drawn %d times; pixel %d behind it, %d in it, red is %d\n", g_drawn, g_behind, g_red, expected);
		return 1;
	}
	printf("PASS classic_screen_menu_definition_pixels\n");
	return 0;
}
#endif
