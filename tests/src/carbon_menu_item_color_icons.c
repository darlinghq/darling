// Copyright (C) 2026 Lubos Dolezel
//
// Menu Manager: color icons ('cicn'), icon suites, IconRefs and images of menu items. An item with an icon number takes the 'cicn' with
// that number plus 256 before an 'ICON' (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "Icons in Menu Items");
// SetMenuItemIconHandle gives an item the others. The sizes and the ownership are those observed on macOS 10.14.4 (i386) with
// CalcMenuSize, GetIconRefOwners and CFGetRetainCount: the menu is the icon and 4 points wider, the item 4 points higher than the icon
// (21 points for 16), a suite and an IconRef are 16 points, an item owns its IconRef or image. The pictures are checked on the classic
// screen. i386 only. Needs a window system.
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
	printf("SKIP carbon_menu_item_color_icons (32-bit API)\n");
	return 77;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kLeft = 200, kTop = 150, kIconLeft = 14 };

static unsigned char g_file[16384];
static size_t g_length;

static void put(unsigned value, int bytes)
{
	while (bytes-- > 0)
		g_file[g_length++] = (unsigned char) (value >> (8 * bytes));
}

// A color icon of one color, red, with a full mask
static size_t putColorIcon(int side)
{
	size_t start = g_length;
	int row = (side + 31) / 32 * 4;

	put(0, 4); put(0x8000 | side, 2); put(0, 4); put(side, 2); put(side, 2);     // the pixel map: 8 bits, a pixel per byte
	put(0, 2); put(0, 2); put(0, 4); put(0x480000, 4); put(0x480000, 4);
	put(0, 2); put(8, 2); put(1, 2); put(8, 2); put(0, 4); put(0, 4); put(0, 4);
	for (int i = 0; i < 2; i++)
	{
		put(0, 4); put((unsigned) row, 2); put(0, 4); put(side, 2); put(side, 2);     // the mask and the bitmap
	}
	put(0, 4);
	for (int i = 0; i < 2 * row * side; i++)
		put(0xff, 1);
	put(0, 4); put(0, 2); put(0, 2); put(0, 2); put(0xffff, 2); put(0, 2); put(0, 2);     // one color
	for (int i = 0; i < side * side; i++)
		put(0, 1);
	return g_length - start;
}

// 'cicn' 257 (32 pixels), 258 (16), 259 (48) and 261 (12), 'ICON' 257, 'SICN' 258, and MENU 200: "A" with icon number 2
static OSStatus openResources(void)
{
	static const struct { OSType type; short id; int side; } kResources[] = { { 'cicn', 257, 32 }, { 'cicn', 258, 16 }, { 'cicn', 259, 48 },
		{ 'cicn', 261, 12 }, { 'ICON', 257, 128 }, { 'SICN', 258, 32 }, { 'MENU', 200, 0 } };
	static const unsigned char kMenu[] = { 0, 200, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 1, 'M', 1, 'A', 2, 0, 0, 0, 0 };
	enum { kCount = 7, kTypes = 4 };
	unsigned offsets[kCount];
	char path[] = "/tmp/menu-item-color-icons.XXXXXX";
	FSRef ref;
	ResFileRefNum file;

	g_length = 256;
	for (int i = 0; i < kCount; i++)
	{
		size_t at = g_length, size;

		offsets[i] = (unsigned) (at - 256);
		g_length += 4;
		if (kResources[i].type == 'cicn')
			size = putColorIcon(kResources[i].side);
		else if (kResources[i].type == 'MENU')
		{
			memcpy(g_file + g_length, kMenu, sizeof(kMenu));
			size = sizeof(kMenu);
			g_length += size;
		}
		else
		{
			size = (size_t) kResources[i].side;
			memset(g_file + g_length, 0xff, size);
			g_length += size;
		}

		size_t end = g_length;

		g_length = at;
		put((unsigned) size, 4);
		g_length = end;
	}

	size_t map = g_length;
	unsigned data = (unsigned) (map - 256);

	g_length += 24;
	put(28, 2);
	put(28 + 2 + kTypes * 8 + kCount * 12, 2);
	put(kTypes - 1, 2);
	for (int i = 0, first = 0; i < kCount; )
	{
		int n = 1;

		while (i + n < kCount && kResources[i + n].type == kResources[i].type)
			n++;
		put(kResources[i].type, 4);
		put((unsigned) (n - 1), 2);
		put((unsigned) (2 + kTypes * 8 + first * 12), 2);
		i += n;
		first += n;
	}
	for (int i = 0; i < kCount; i++)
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

static int g_width;

// The item is as wide as the icon and 4 points, and of the height that goes with it
static void checkSize(int line, MenuRef menu, int side, int height)
{
	CalcMenuSize(menu);
	if (GetMenuWidth(menu) != g_width + side + 4 || GetMenuHeight(menu) != height)
	{
		printf("FAIL line %d: width +%d height %d, wanted +%d %d\n", line, GetMenuWidth(menu) - g_width, GetMenuHeight(menu), side + 4, height);
		g_failures++;
	}
	DisposeMenu(menu);
}

static MenuRef menuWithIcon(UInt8 type, const void* icon)
{
	MenuRef menu = menuWith("Sample item");

	CHECK(SetMenuItemIconHandle(menu, 1, type, (Handle) icon) == noErr);
	return menu;
}

static CGImageRef newImage(int side)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, side, side, 8, side * 4, space, kCGImageAlphaPremultipliedLast);

	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, side, side));

	CGImageRef image = CGBitmapContextCreateImage(context);

	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return image;
}

static IconSuiteRef newSuite(void)
{
	IconSuiteRef suite = NULL;
	Handle data = NewHandle(64);

	memset(*data, 0xff, 64);
	CHECK(NewIconSuite(&suite) == noErr && AddIconToSuite(data, suite, 'ics#') == noErr);
	return suite;
}

static void testSizes(void)
{
	MenuRef plain = menuWith("Sample item");

	g_width = GetMenuWidth(plain);
	checkSize(__LINE__, menuWith("Sample item^1"), 32, 36);
	checkSize(__LINE__, menuWith("Sample item^2"), 16, 21);
	checkSize(__LINE__, menuWith("Sample item^3"), 48, 52);
	checkSize(__LINE__, menuWith("Sample item^5"), 12, GetMenuHeight(plain));
	// reduced to half, also when there is an 'SICN' with the number
	checkSize(__LINE__, menuWith("Sample item^1/\x1D"), 16, 21);
	checkSize(__LINE__, menuWith("Sample item^2/\x1E"), 8, GetMenuHeight(plain));
	checkSize(__LINE__, menuWith("Sample item^3/\x1D"), 24, 28);

	CIconHandle color = GetCIcon(259);
	IconSuiteRef suite = newSuite();
	IconRef icon = NULL;

	CHECK(color != NULL);
	checkSize(__LINE__, menuWithIcon(kMenuColorIconType, color), 48, 52);
	checkSize(__LINE__, menuWithIcon(kMenuIconSuiteType, suite), 16, 21);
	CHECK(GetIconRef(kOnSystemDisk, 'macs', 'fold', &icon) == noErr);
	checkSize(__LINE__, menuWithIcon(kMenuIconRefType, icon), 16, 21);
	for (int side = 16; side <= 64; side *= 2)
	{
		CGImageRef image = newImage(side);

		checkSize(__LINE__, menuWithIcon(kMenuCGImageRefType, image), side, side == 16 ? 21 : side + 4);
		CGImageRelease(image);
	}

	UInt16 before = 0, owners = 0;
	CGImageRef image = newImage(16);
	CFIndex count = CFGetRetainCount(image);
	MenuRef menu = menuWithIcon(kMenuIconRefType, NULL);
	MenuRef copy = NULL;

	GetIconRefOwners(icon, &before);
	SetMenuItemIconHandle(menu, 1, kMenuIconRefType, (Handle) icon);
	GetIconRefOwners(icon, &owners);
	CHECK(owners == before + 1);
	CHECK(DuplicateMenu(menu, &copy) == noErr);
	GetIconRefOwners(icon, &owners);
	CHECK(owners == before + 2);
	DisposeMenu(copy);
	SetMenuItemIconHandle(menu, 1, kMenuCGImageRefType, (Handle) image);
	GetIconRefOwners(icon, &owners);
	CHECK(owners == before && CFGetRetainCount(image) == count + 1);
	DeleteMenuItem(menu, 1);
	CHECK(CFGetRetainCount(image) == count);
	DisposeMenu(menu);
	CGImageRelease(image);
	ReleaseIconRef(icon);
	DisposeIconSuite(suite, true);
	DisposeCIcon(color);
	DisposeMenu(plain);
}

static MenuRef g_menu;
static int g_pixels[6];

static int screenPixel(short x, short y)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;

	return ((const unsigned char*) GetPixBaseAddr(map))[(long) (kTop + y) * GetPixRowBytes(map) + kLeft + x];
}

static pascal void look(EventLoopTimerRef timer, void* data)
{
	// items of 16, 36 and 36 points: the color icon of the number, the color icon handle, the image
	g_pixels[0] = screenPixel(kIconLeft - 1, 1 + 8);
	g_pixels[1] = screenPixel(kIconLeft + 8, 1 + 8);
	g_pixels[2] = screenPixel(kIconLeft + 17, 1 + 8);
	g_pixels[3] = screenPixel(kIconLeft + 16, 17 + 18);
	g_pixels[4] = screenPixel(kIconLeft + 16, 53 + 18);
	g_pixels[5] = screenPixel(kIconLeft + 33, 53 + 18);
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
	CHECK(begin(640, 480, 1, "menu item color icons", NULL, false) == noErr && SetDepth(GetMainDevice(), 8, 0, 0) == noErr);
	g_menu = GetMenu(200);
	CHECK(g_menu != NULL);
	if (!g_menu)
		return;
	AppendMenu(g_menu, "\pB");
	AppendMenu(g_menu, "\pC");

	CIconHandle color = GetCIcon(257);

	SetMenuItemIconHandle(g_menu, 2, kMenuColorIconType, (Handle) color);
	SetMenuItemIconHandle(g_menu, 3, kMenuCGImageRefType, (Handle) newImage(32));
	InsertMenu(g_menu, kInsertHierarchicalMenu);
	InstallEventLoopTimer(GetMainEventLoop(), 1, 0, NewEventLoopTimerUPP(look), NULL, &timer);
	PopUpMenuSelect(g_menu, kTop, kLeft, 0);

	const RGBColor red = { 0xffff, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
	int ink = (int) Color2Index(&red), paper = (int) Color2Index(&white);
	const int wanted[6] = { paper, ink, paper, ink, ink, paper };

	if (memcmp(g_pixels, wanted, sizeof(wanted)) != 0)
	{
		printf("FAIL: pixels %d %d %d %d %d %d, red is %d, white %d\n", g_pixels[0], g_pixels[1], g_pixels[2], g_pixels[3], g_pixels[4],
			g_pixels[5], ink, paper);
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
	printf("%s carbon_menu_item_color_icons\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
#endif
