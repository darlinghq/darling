// Copyright (C) 2026 Lubos Dolezel
//
// Menu Manager: the icons of menu items. An item has an icon number; the icon is the resource with that number plus 256: an 'ICON', with
// $1D in the place of the command key the same reduced, with $1E an 'SICN'. $1C to $1F are no command keys (Inside Macintosh:
// Macintosh Toolbox Essentials, Menu Manager, "Icons in Menu Items", SetItemIcon, SetItemCmd). The sizes are those observed on
// macOS 10.14.4 (i386) with CalcMenuSize: the menu is 36 points wider with an icon and 20 with a reduced or small one, and the item is 36
// or 21 points high, also when there is no such resource (QUIRK, see itemHeightWithIcon() in MenuTracking.m). The picture is checked on
// the classic screen. i386 only. Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wfour-char-constants"

#ifdef __LP64__
int main(void)
{
	printf("SKIP carbon_menu_item_icons (32-bit API)\n");
	return 77;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kLeft = 200, kTop = 150, kIconLeft = 14 };

static unsigned char g_file[4096];
static size_t g_length;

static void put(unsigned value, int bytes)
{
	while (bytes-- > 0)
		g_file[g_length++] = (unsigned char) (value >> (8 * bytes));
}

// A resource file with ICON 257 and SICN 257, all pixels set, and MENU 200: "A" with icon number 1 and $1E, "B" with icon number 1
static OSStatus openResources(void)
{
	static const struct { OSType type; short id; int size; } kResources[] = { { 'ICON', 257, 128 }, { 'SICN', 257, 32 }, { 'MENU', 200, 31 } };
	static const unsigned char kMenu[] = { 0, 200, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 1, 'M', 1, 'A', 1, 0x1E, 0, 0, 1, 'B', 1, 0,
		0, 0, 0, 0, 0 };
	unsigned offsets[3], data = 0;
	char path[] = "/tmp/menu-item-icons.XXXXXX";
	FSRef ref;
	ResFileRefNum file;

	g_length = 256;
	for (int i = 0; i < 3; i++)
	{
		offsets[i] = data;
		put((unsigned) kResources[i].size, 4);
		if (i == 2)
			memcpy(g_file + g_length, kMenu, sizeof(kMenu));
		else
			memset(g_file + g_length, 0xff, (size_t) kResources[i].size);
		g_length += (size_t) kResources[i].size;
		data += 4 + (unsigned) kResources[i].size;
	}

	size_t map = g_length;

	g_length += 24;
	put(28, 2);
	put(28 + 2 + 3 * 8 + 3 * 12, 2);
	put(2, 2);
	for (int i = 0; i < 3; i++)
	{
		put(kResources[i].type, 4);
		put(0, 2);
		put((unsigned) (2 + 3 * 8 + i * 12), 2);
	}
	for (int i = 0; i < 3; i++)
	{
		put((unsigned) kResources[i].id, 2);
		put(0xffff, 2);
		put(offsets[i], 4);
		put(0, 4);
	}

	size_t end = g_length;

	g_length = 0;
	put(256, 4);
	put((unsigned) map, 4);
	put(data, 4);
	put((unsigned) (end - map), 4);

	int fd = mkstemp(path);

	if (fd < 0 || write(fd, g_file, end) != (ssize_t) end)
		return ioErr;
	close(fd);

	OSStatus status = FSPathMakeRef((const UInt8*) path, &ref, NULL);

	if (status == noErr)
		status = FSOpenResourceFile(&ref, 0, NULL, fsRdPerm, &file);
	unlink(path);
	return status;
}

static MenuRef menuWith(const char* item)
{
	unsigned char text[64];
	MenuRef menu = NewMenu(100, "\pM");

	text[0] = (unsigned char) strlen(item);
	memcpy(text + 1, item, text[0]);
	AppendMenu(menu, text);
	CalcMenuSize(menu);
	return menu;
}

static void checkItem(MenuRef menu, short icon, UInt16 form)
{
	short number = -1;
	CharParameter key = 77;
	UInt16 command = 77;

	GetItemIcon(menu, 1, &number);
	GetItemCmd(menu, 1, &key);
	GetMenuItemCommandKey(menu, 1, false, &command);
	CHECK(number == icon);
	CHECK(key == form);
	CHECK(command == 0);
}

static void testSizes(void)
{
	MenuRef plain = menuWith("Sample item"), large = menuWith("Sample item^1"), missing = menuWith("Sample item^9");
	int width = GetMenuWidth(plain);

	checkItem(plain, 0, 0);
	checkItem(large, 1, 0);
	CHECK(GetMenuWidth(large) == width + 36 && GetMenuHeight(large) == 36);
	CHECK(GetMenuWidth(missing) == width + 36 && GetMenuHeight(missing) == 36);
	for (UInt16 form = 0x1C; form <= 0x1F; form++)
	{
		char item[] = "Sample item^1/x";

		item[14] = (char) form;

		MenuRef menu = menuWith(item);
		bool small = form == 0x1D || form == 0x1E;

		checkItem(menu, 1, form);
		if (form != 0x1C)
			CHECK(GetMenuWidth(menu) == width + (small ? 20 : 36) && GetMenuHeight(menu) == (small ? 21 : 36));
		else
			CHECK(GetMenuWidth(menu) == width && GetMenuHeight(menu) == GetMenuHeight(plain));
		// It is no key equivalent of the item either
		InsertMenu(menu, 0);
		CHECK(MenuKey((CharParameter) form) == 0);
		DeleteMenu(100);
		DisposeMenu(menu);
	}
	DisposeMenu(plain);
	DisposeMenu(large);
	DisposeMenu(missing);
}

static MenuRef g_menu;
static int g_pixels[5];

static int screenPixel(short x, short y)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;

	return ((const unsigned char*) GetPixBaseAddr(map))[(long) (kTop + y) * GetPixRowBytes(map) + kLeft + x];
}

static pascal void look(EventLoopTimerRef timer, void* data)
{
	g_pixels[0] = screenPixel(kIconLeft - 1, 1 + 8);        // left of the small icon
	g_pixels[1] = screenPixel(kIconLeft + 8, 1 + 8);        // in it
	g_pixels[2] = screenPixel(kIconLeft + 17, 1 + 8);       // right of it
	g_pixels[3] = screenPixel(kIconLeft + 16, 17 + 18);     // in the large icon of the second item
	g_pixels[4] = screenPixel(kIconLeft + 33, 17 + 18);     // right of it
	CancelMenuTracking(g_menu, true, 0);
}

static void testPicture(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean) =
		(OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	EventLoopTimerRef timer;

	if (!begin)
	{
		printf("the picture is not checked: no classic screen\n");
		return;
	}
	CHECK(begin(640, 480, 1, "menu item icons", NULL, false) == noErr && SetDepth(GetMainDevice(), 8, 0, 0) == noErr);
	g_menu = GetMenu(200);
	CHECK(g_menu != NULL);
	if (!g_menu)
		return;
	checkItem(g_menu, 1, 0x1E);
	InsertMenu(g_menu, kInsertHierarchicalMenu);
	InstallEventLoopTimer(GetMainEventLoop(), 1, 0, NewEventLoopTimerUPP(look), NULL, &timer);
	PopUpMenuSelect(g_menu, kTop, kLeft, 0);

	const RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
	int ink = (int) Color2Index(&black), paper = (int) Color2Index(&white);

	if (g_pixels[0] != paper || g_pixels[1] != ink || g_pixels[2] != paper || g_pixels[3] != ink || g_pixels[4] != paper)
	{
		printf("FAIL: pixels %d %d %d %d %d, black is %d, white %d\n", g_pixels[0], g_pixels[1], g_pixels[2], g_pixels[3], g_pixels[4], ink, paper);
		g_failures++;
	}
}

int main(int argc, char** argv)
{
	OSStatus status = openResources();

	alarm(60);
	if (status != noErr)
	{
		printf("FAIL: no resource file, %d\n", (int) status);
		return 1;
	}
	if (argc < 2)
	{
		// The sizes are those of a program without the classic screen, which has to begin before anything else draws
		testSizes();
		if (g_failures == 0)
		{
			execl(argv[0], argv[0], "picture", NULL);
			printf("FAIL: the picture cannot be checked\n");
			g_failures++;
		}
	}
	else
		testPicture();
	printf("%s carbon_menu_item_icons\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
#endif
