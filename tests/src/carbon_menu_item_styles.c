// Copyright (C) 2026 Lubos Dolezel
//
// Menu Manager: the items of a menu are drawn in their style (SetItemStyle, AppendMenu's "<B", "<I", "<U"; Inside Macintosh: Macintosh
// Toolbox Essentials, Menu Manager, "Changing the Style of Items"), on the classic screen and in the menus of Mac OS X. i386 only.
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP carbon_menu_item_styles (32-bit API)\n");
	return 77;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kLeft = 200, kTop = 150, kItemHeight = 16, kScan = 100 };

static MenuRef g_menu;
static int g_ink[4], g_run[4], g_right[4], g_black;

static pascal void look(EventLoopTimerRef timer, void* data)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;
	const unsigned char* base = (const unsigned char*) GetPixBaseAddr(map);
	int width = GetMenuWidth(g_menu);

	for (int item = 0; item < 4; item++)
		for (int y = 1 + item * kItemHeight; y < 1 + (item + 1) * kItemHeight; y++)
		{
			const unsigned char* row = base + (long) (kTop + y) * GetPixRowBytes(map) + kLeft;
			int run = 0;

			for (int x = 1; x < width - 3 && x < kScan; x++)
			{
				if (row[x] != g_black)
				{
					run = 0;
					continue;
				}
				g_ink[item]++;
				if (++run > g_run[item])
					g_run[item] = run;
				if (x > g_right[item])
					g_right[item] = x;
			}
		}
	CancelMenuTracking(g_menu, true, 0);
}

static SInt16 widthOf(const char* item)
{
	unsigned char text[64];
	MenuRef menu = NewMenu(100, "\pM");
	SInt16 width;

	text[0] = (unsigned char) strlen(item);
	memcpy(text + 1, item, text[0]);
	AppendMenu(menu, text);
	CalcMenuSize(menu);
	width = GetMenuWidth(menu);
	DisposeMenu(menu);
	return width;
}

static void testPicture(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean) =
		(OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	EventLoopTimerRef timer;
	const RGBColor black = { 0, 0, 0 };

	if (!begin)
	{
		printf("the picture is not checked: no classic screen\n");
		return;
	}
	// the bitmap system font of a classic application, which QuickDraw draws in any style
	{
		FSRef ref;
		ResFileRefNum file;

		CHECK(FSPathMakeRef((const UInt8*) "/System/Library/Frameworks/Carbon.framework/Versions/A/Resources/ClassicSystem.rsrc", &ref, NULL) == noErr
			&& FSOpenResourceFile(&ref, 0, NULL, fsRdPerm, &file) == noErr);
	}
	CHECK(begin(640, 480, 1, "menu item styles", NULL, false) == noErr && SetDepth(GetMainDevice(), 8, 0, 0) == noErr);
	g_black = (int) Color2Index(&black);
	CHECK(widthOf("Wimmimmimmim<B") > widthOf("Wimmimmimmim"));
	g_menu = NewMenu(101, "\pS");
	AppendMenu(g_menu, "\pHill;Hill<B;Hill<I;Hill<U");
	CalcMenuSize(g_menu);
	InsertMenu(g_menu, kInsertHierarchicalMenu);
	InstallEventLoopTimer(GetMainEventLoop(), 1, 0, NewEventLoopTimerUPP(look), NULL, &timer);
	PopUpMenuSelect(g_menu, kTop, kLeft, 0);
	printf("ink %d %d %d %d, longest run %d %d %d %d, right edge %d %d %d %d\n", g_ink[0], g_ink[1], g_ink[2], g_ink[3], g_run[0],
		g_run[1], g_run[2], g_run[3], g_right[0], g_right[1], g_right[2], g_right[3]);
	CHECK(g_ink[0] > 0);
	CHECK(g_ink[1] > g_ink[0] * 5 / 4);         // bold
	CHECK(g_right[2] > g_right[0]);             // the skew of italic
	CHECK(g_run[3] > g_run[0] + 8);             // the line under the text
}

int main(int argc, char** argv)
{
	alarm(60);
	if (argc < 2)
	{
		// the menus of Mac OS X, before the classic screen
		CHECK(widthOf("Wimmimmimmim<B") > widthOf("Wimmimmimmim"));
		if (g_failures == 0)
		{
			execl(argv[0], argv[0], "picture", NULL);
			printf("FAIL: the picture cannot be checked\n");
			g_failures++;
		}
	}
	else
		testPicture();
	printf("%s carbon_menu_item_styles\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
#endif
