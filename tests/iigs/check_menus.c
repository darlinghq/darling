// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Menu Manager: menu lists, records, items, bars and templates against plain values, what Darling's menus show, and TaskMaster's choices
#include "classic_desk.h"
#include "iigs_menus.h"

#define TEXT (DATA + 0x400)
#define EVENT (DATA + 0x1200)
#define TEMPLATE (DATA + 0x1400)
#define ACCESSORY (DATA + 0x1600)

static uint32_t text(unsigned offset, const char *bytes, unsigned size)
{
	CHECK(iigs_guest_write(m.memory, TEXT + offset, bytes, size));
	return TEXT + offset;
}
#define TEXT_AT(offset, string) text(offset, string, sizeof(string))

static bool is_string(uint32_t address, const char *want)
{
	return m.memory->ram[address] == strlen(want) && !memcmp(m.memory->ram + address + 1, want, strlen(want));
}

/* The menu at a place in Darling's bar */
static MenuRef shown(unsigned place)
{
	MenuRef menu = NULL, root = AcquireRootMenu();
	if (root) {
		GetMenuItemHierarchicalMenu(root, (MenuItemIndex)place, &menu);
		ReleaseMenu(root);
	}
	return menu;
}

static bool shows(MenuRef menu, unsigned place, const char *want, bool enabled, int mark, int style, int key)
{
	Str255 name;
	CharParameter has_mark = 0, has_key = 0;
	Style has_style = 0;
	const MenuItemIndex item = (MenuItemIndex)place;
	GetMenuItemText(menu, item, name);
	GetItemMark(menu, item, &has_mark);
	GetItemStyle(menu, item, &has_style);
	GetItemCmd(menu, item, &has_key);
	bool same = name[0] == strlen(want) && !memcmp(name + 1, want, name[0]) && IsMenuItemEnabled(menu, item) == enabled && has_mark == mark &&
		has_style == style && has_key == key;
	if (!same)
		fprintf(stderr, "item %u is '%.*s' enabled %d mark %d style %d key %d\n", place, name[0], name + 1, IsMenuItemEnabled(menu, item),
			has_mark, has_style, has_key);
	return same;
}

static uint32_t system_width(const uint8_t *string)
{
	CGrafPtr old, port = CreateNewPort();
	GetPort(&old);
	SetPort(port);
	uint32_t width = (uint32_t)StringWidth(string);
	SetPort(old);
	DisposePort(port);
	return width;
}

extern OSStatus _HIClassicScreenSetMenuBarHeight(SInt16 height);
extern void _HIClassicScreenSetSquareCorners(Boolean square);

static uint32_t apple, file, style;

/* The bar is an outlined rectangle of 13 lines (Toolbox Reference 1, chapter 13), and the titles are whole inside of the outline: 7 lines
 * above the base line, 1 for the descenders, and a free one above the bar's line.
 */
static void bar_text(void)
{
	const short across = (short)(desk_width / 320), width = (short)desk_width;
	const Rect text = ink_bounds((Rect){1, across, 12, (short)(width - across)});
	CHECK(text.top == 3 && text.bottom <= 11 && text.left >= 5 * across && text.right < width / 2);
	for (short h = 0; h < width; ++h)
		CHECK(!pixel_of(h, 0) && !pixel_of(h, 12));
	for (short v = 0; v < 13; ++v)
		CHECK(!pixel_of(across - 1, v) && !pixel_of(width - across, v));
}

/* No spaces can be around the mark that stands for the sign @ (Technical Note 5), so it has the same room on both sides, and a title that
 * begins without a space does not touch it.
 */
static void mark_title(void)
{
	const uint32_t title = get_long(get_long(file) + 16);
	const int start = desk_width / 64, mark = (int)TOOL(0x1e0f, 1), next = start + mark;
	const Rect ink = ink_bounds((Rect){1, (short)start, 12, (short)next});
	CHECK(ink.left - start == next - ink.right && ink.left - start >= 4);
	TOOL(0x210f, TEXT_AT(0x380, "\4File"), 2);
	TOOL(0x2a0f);
	CHECK(ink_bounds((Rect){1, (short)ink.right, 12, (short)(next + 10)}).left == next + 1);
	TOOL(0x210f, title, 2);
	TOOL(0x2a0f);
}

static void lists(void)
{
	uint32_t system = TOOL(0x110f);
	CHECK(system && TOOL(0x0a0f) == system && TOOL(0x1a0f) == (desk_width == 640 ? 10 : 5) && TOOL(0x180f) == 0x0ff0);
	apple = TOOL(0x2d0f, TEXT_AT(0, ">>@\\XN1\r--About this\\N256\r--Help\\N257*?/\r>"));
	/* an ID whose bytes are those of the ends of lines */
	file = TOOL(0x2d0f, TEXT_AT(0x100,
		">>  File  \\N2\r--New\\N260*Nn\r--Open...\\N261*OoV\r--Close\\N255D\r---\\N300D\r--Quit\\H\x00\x0d*Qq\r."));
	style = TOOL(0x2d0f, TEXT_AT(0x200, "$$ Style \\N3\0==Bold\\N301B\0==Checked\\N302C\x12\0==Under\\UIN303X\0$"));
	CHECK(apple && file && style && !tool_error && !TOOL(0x160f, 2));
	/* to the front, after a menu, and a second time, which changes nothing */
	TOOL(0x0d0f, style, 0);
	TOOL(0x0d0f, apple, 0);
	TOOL(0x0d0f, file, 1);
	TOOL(0x0d0f, file, 0);
	const uint32_t bar = get_long(system);
	CHECK(get_long(bar + 40) == apple && get_long(bar + 44) == file && get_long(bar + 48) == style && !get_long(bar + 52));
	CHECK(TOOL(0x160f, 1) == apple && TOOL(0x160f, 2) == file && TOOL(0x160f, 3) == style && !TOOL(0x160f, 9));
	CHECK(TOOL(0x140f, 1) == 2 && TOOL(0x140f, 2) == 5 && TOOL(0x140f, 3) == 3);
	CHECK(TOOL(0x200f, 1) == 0 && TOOL(0x200f, 2) == 0x20);

	CHECK(TOOL(0x130f) == (uint32_t)GetMBarHeight() && get_word(get_long(system) + 12) == GetMBarHeight());
	TOOL(0x2a0f);
	bar_text();
	mark_title();
	const uint32_t record = get_long(file);
	CHECK(get_word(record) == 2 && get_word(record + 2) > 20 && get_word(record + 4) > 40 && get_word(record + 12) == 5);
	CHECK(is_string(TOOL(0x220f, 2), "  File  ") && is_string(TOOL(0x250f, 261), "Open...") && !TOOL(0x250f, 999));
	/* A title is as wide as its text, and nothing is added (Technical Note 5). */
	CHECK(TOOL(0x1e0f, 2) == system_width(m.memory->ram + TEXT + 0x101));

	MenuRef menu = shown(2);
	CHECK(menu && CountMenuItems(menu) == 6);
	CHECK(shows(menu, 1, "New", true, 0, 0, 'N') && shows(menu, 2, "Open...", true, 0, 0, 'O') && shows(menu, 4, "Close", false, 0, 0, 0) &&
		shows(menu, 6, "Quit", true, 0, 0, 'Q') && !IsMenuItemEnabled(menu, 3) && !IsMenuItemEnabled(menu, 5));
	menu = shown(3);
	CHECK(shows(menu, 1, "Bold", true, 0, bold, 0) && shows(menu, 2, "Checked", true, 0x12, 0, 0) &&
		shows(menu, 3, "Under", true, 0, italic | underline, 0));

	/* The same list again, whose lines have their lengths now; one of them is that of a return. */
	uint32_t list = TEXT_AT(0x300, ">>T\\N70\r--Thirteen char\\N701\r--\\N702\r--x\\N703\r.");
	uint32_t first = TOOL(0x2d0f, list), second = TOOL(0x2d0f, list);
	CHECK(first && second && get_word(get_long(first) + 12) == 3 && get_word(get_long(second) + 12) == 3);
	TOOL(0x2e0f, first);
	TOOL(0x2e0f, second);
	/* menus without items */
	const char *const empty[] = {">>Empty\\N71\r\r", ">>Empty\\N71\r>", ">>Empty\\N71\r.\r"};
	for (unsigned i = 0; i < 3; ++i) {
		first = TOOL(0x2d0f, text(0x300, empty[i], 20));
		CHECK(first && get_word(get_long(first) + 12) == 0);
		TOOL(0x2e0f, first);
	}
	/* a list that never ends, nothing at all, and addresses without memory */
	memset(m.memory->ram + TEXT + 0x300, 'a', 0x600);
	CHECK(!TOOL(0x2d0f, TEXT + 0x300) && !TOOL(0x2d0f, 0xfffff0) && !TOOL(0x2d0f, 0xd00000));
	CHECK(!TOOL(0x2d0f, TEXT_AT(0x300, "")));
}

static void items(void)
{
	enum { QUIT = 0x0d00 };
	TOOL(0x310f, 260);
	TOOL(0x300f, 255);
	CHECK(TOOL(0x270f, 260) == 0xa0 && TOOL(0x270f, 255) == 0x20 && TOOL(0x270f, 261) == 0x60 && TOOL(0x270f, 303) == 0);
	TOOL(0x260f, 0xffbf, 261);
	TOOL(0x260f, 0x0040, QUIT);
	CHECK(TOOL(0x270f, 261) == 0x20 && TOOL(0x270f, QUIT) == 0x60);
	TOOL(0x320f, 0xffff, 301);
	TOOL(0x320f, 0, 302);
	TOOL(0x330f, 'x', 303);
	CHECK(TOOL(0x340f, 301) == 0x12 && TOOL(0x340f, 302) == 0 && TOOL(0x340f, 303) == 'x');
	TOOL(0x350f, 0x18, 302);
	CHECK(TOOL(0x360f, 302) == 0x18 && TOOL(0x360f, 301) == 1);
	TOOL(0x3a0f, TEXT_AT(0x300, "\4Exit"), QUIT);
	TOOL(0x240f, TEXT_AT(0x320, "--Shut\\N999\r"), 255);
	CHECK(TOOL(0x250f, QUIT) == TEXT + 0x300 && is_string(TOOL(0x250f, 255), "Shut") && !TOOL(0x250f, 999));
	TOOL(0x0f0f, TEXT_AT(0x340, "--First\\N400\r"), 0, 3);
	TOOL(0x0f0f, TEXT_AT(0x360, "--Last\\N401\r"), 0xffff, 3);
	TOOL(0x0f0f, TEXT_AT(0x380, "--Middle\\N402\r"), 301, 3);
	TOOL(0x100f, 302);
	TOOL(0x100f, 302);
	CHECK(TOOL(0x140f, 3) == 5 && get_word(get_long(style) + 12) == 5);
	TOOL(0x380f, 500, 303);
	TOOL(0x2a0f);
	MenuRef menu = shown(3);
	CHECK(CountMenuItems(menu) == 5 && shows(menu, 1, "First", true, 0, 0, 0) && shows(menu, 2, "Bold", true, 0x12, 1, 0) &&
		shows(menu, 3, "Middle", true, 0, 0, 0) && shows(menu, 4, "Under", true, 'x', 6, 0) && shows(menu, 5, "Last", true, 0, 0, 0));
	menu = shown(2);
	CHECK(CountMenuItems(menu) == 5 && shows(menu, 1, "New", false, 0, 0, 'N') && shows(menu, 3, "Shut", true, 0, 0, 0) &&
		shows(menu, 5, "Exit", true, 0, 0, 'Q'));
	/* A text that the program changes in place is seen without a call. */
	m.memory->ram[TEXT + 0x302] = 'X';
	TOOL(0x2a0f);
	CHECK(shows(shown(2), 5, "EXit", true, 0, 0, 'Q'));
	TOOL(0x380f, 266, QUIT);
	/* more items than there is room for at first */
	for (unsigned i = 0; i < 40; ++i)
		TOOL(0x0f0f, TEXT_AT(0x3a0, "--More\\N900\r"), 0xffff, 3);
	CHECK(TOOL(0x140f, 3) == 45);
	for (unsigned i = 0; i < 40; ++i)
		TOOL(0x100f, 900);
	CHECK(TOOL(0x140f, 3) == 5);
}

static uint32_t key(unsigned number, unsigned character, unsigned modifiers)
{
	WORDS(EVENT, 3, character, 0, 0, 0, 0, 0, modifiers);
	TOOL(number, EVENT, 0);
	return get_long(EVENT + 16);
}

static void keys(void)
{
	/* Small letters and capitals; the flag of the Apple key at its own place, or over the key; and without it */
	CHECK(key(0x090f, 'q', 0x100) == 0x2010a && TOOL(0x200f, 2) & 0x40);
	TOOL(0x2c0f, 0, 2);
	CHECK(!(TOOL(0x200f, 2) & 0x40));
	CHECK(key(0x090f, 'Q', 0x100) == 0x2010a && key(0x090f, 0x100 | 'o', 0) == 0x20105 && key(0x090f, '/', 0x100) == 0x10101);
	CHECK(key(0x090f, 'q', 0) == 0 && key(0x090f, 'z', 0x100) == 0 && key(0x090f, 0, 0x100) == 0);
	/* a dimmed item, which the program only hears of when it wants to */
	CHECK(key(0x090f, 'n', 0x100) == 0);
	CHECK(TOOL(0x230f, 1) == 1 && key(0x090f, 'n', 0x100) == 260u << 16);
	CHECK(TOOL(0x230f, 0) == 1 && TOOL(0x230f, 0xfffe) == 0 && key(0x090f, 'n', 0x100) == 0);
	TOOL(0x1f0f, 0x80, 2);
	CHECK(key(0x090f, 'q', 0x100) == 0 && TOOL(0x200f, 2) & 0x80);
	TOOL(0x1f0f, 0xff7f, 2);
	CHECK(!(TOOL(0x200f, 2) & 0x80) && key(0x090f, 'q', 0x100) == 0x2010a);
	TOOL(0x2c0f, 0, 2);
}

static void bars(void)
{
	const uint32_t system = TOOL(0x110f);
	TOOL(0x210f, TEXT_AT(0x3a0, "\4Ed12"), 3);
	TOOL(0x370f, 7, 3);
	CHECK(!TOOL(0x160f, 3) && TOOL(0x160f, 7) == style && TOOL(0x220f, 7) == TEXT + 0x3a0);
	/* FixMenuBar works out a width of 0 only. */
	TOOL(0x1d0f, 0, 7);
	TOOL(0x130f);
	CHECK(TOOL(0x1e0f, 7) && TOOL(0x1e0f, 7) == system_width(m.memory->ram + TEXT + 0x3a0));
	TOOL(0x1d0f, 44, 7);
	TOOL(0x130f);
	CHECK(TOOL(0x1e0f, 7) == 44);
	TOOL(0x1c0f, 0xffff, 77, 7);
	const int width = get_word(get_long(style) + 2);
	CHECK(width > 10 && get_word(get_long(style) + 4) == 77);
	TOOL(0x1c0f, 0xffff, 0xffff, 7);
	CHECK(get_word(get_long(style) + 2) == width && get_word(get_long(style) + 4) == 77);
	TOOL(0x1c0f, 5, 0, 7);
	CHECK(get_word(get_long(style) + 2) == 5 && get_word(get_long(style) + 4) != 77);
	TOOL(0x0e0f, 2);
	CHECK(!TOOL(0x160f, 2));
	TOOL(0x2a0f);
	CHECK(!shown(3));
	TOOL(0x0d0f, file, 1);
	TOOL(0x190f, 20);
	CHECK(TOOL(0x1a0f) == 20 && m.memory->ram[get_long(system) + 17] == 20);
	TOOL(0x170f, 0x34, 0x8000, 0x50);
	CHECK(TOOL(0x180f) == 0x00500f34);

	/* The bar of a window has the mark of one, and it does not become the System bar. SetSysBar does not make a bar the current one. */
	uint32_t second = TOOL(0x150f, 0x123456);
	CHECK(get_long(get_long(second) + 4) == 0x80123456);
	TOOL(0x390f, second);
	CHECK(TOOL(0x0a0f) == second && !TOOL(0x160f, 2) && TOOL(0x110f) == system);
	TOOL(0x390f, 0);
	TOOL(0x120f, second);
	CHECK(TOOL(0x110f) == second && TOOL(0x0a0f) == system && TOOL(0x160f, 2) == file);
	TOOL(0x120f, system);
	CHECK(TOOL(0x110f) == system);
	const uint32_t port = TOOL(0x1b0f);
	CHECK(port && get_long(port + 2) == IIGS_SCREEN);

	/* The desk has the place of the bar while that is hidden. */
	struct iigs_managers *const desk = &managers;
	RgnHandle region = NewRgn();
	const Point corner = {2, 2};
	TOOL(0x450f);
	CHECK(!IsMenuBarVisible() && m.memory->ram[get_long(system) + 16] & 0x80);
	CHECK(iigs_get_region(&qd, desk->windows.desk, region) && PtInRgn(corner, region));
	TOOL(0x2a0f);
	CHECK(!IsMenuBarVisible());
	TOOL(0x460f);
	CHECK(IsMenuBarVisible() && !(m.memory->ram[get_long(system) + 16] & 0x80));
	CHECK(iigs_get_region(&qd, desk->windows.desk, region) && !PtInRgn(corner, region));
	DisposeRgn(region);

	/* what is no menu, no bar or no item */
	TOOL(0x0d0f, 0x123456, 0);
	TOOL(0x2e0f, 0x123456);
	TOOL(0x390f, 0x123456);
	CHECK(TOOL(0x0a0f) == system && TOOL(0x3c0f, 0, 10, 10, 0, 0x123456) == 0);
	TOOL(0x3a0f, 0xfffff0, 266);
	TOOL(0x2a0f);
	TOOL(0x3a0f, TEXT + 0x300, 266);
}

static uint32_t handle_of(const void *bytes, unsigned size)
{
	uint32_t handle;
	struct iigs_mm_block block;
	CHECK(!iigs_mm_allocate(m.mm, size, m.id, 0, 0, &handle) && iigs_mm_info(m.mm, handle, &block));
	CHECK(iigs_guest_write(m.memory, block.address, bytes, size));
	return handle;
}

static void templates(void)
{
	const uint32_t bar = TEMPLATE, menu = TEMPLATE + 0x20, item = TEMPLATE + 0x40, name = TEXT_AT(0x3c0, "\3New");
	WORDS(bar, 0, 0, menu & 0xffff, menu >> 16, 0, 0);
	WORDS(menu, 0, 20, 0x0080, name & 0xffff, name >> 16, item & 0xffff, item >> 16, 0, 0);
	WORDS(item, 0, 600, 'k' << 8 | 'K', 0x12, 0x0881, name & 0xffff, name >> 16);
	uint32_t made = TOOL(0x430f, 0, bar, 0);
	CHECK(made && made != TOOL(0x110f));
	TOOL(0x390f, made);
	CHECK(TOOL(0x160f, 20) && TOOL(0x200f, 20) == 0x80 && TOOL(0x140f, 20) == 1 && TOOL(0x360f, 600) == 9 && TOOL(0x270f, 600) == 0x80 &&
		TOOL(0x340f, 600) == 0x12 && TOOL(0x250f, 600) == name);
	WORDS(item, 0, 601, 0, 0, 0, name & 0xffff, name >> 16);
	TOOL(0x3f0f, 0, item, 0, 20);
	CHECK(TOOL(0x140f, 20) == 2);
	TOOL(0x410f, 0, item, 600);
	CHECK(!TOOL(0x250f, 600) && TOOL(0x340f, 601) == 0 && TOOL(0x140f, 20) == 2);

	/* The same by handles: a string has no length byte there, and the calls give the handle back. */
	const uint32_t string = handle_of("Opened", 6);
	uint8_t bytes[18] = {0};
	iigs_write(bytes + 2, 2, 700);
	iigs_write(bytes + 8, 2, 0x4000);
	iigs_write(bytes + 10, 4, string);
	const uint32_t item_handle = handle_of(bytes, 14);
	memset(bytes, 0, sizeof(bytes));
	iigs_write(bytes + 2, 2, 21);
	iigs_write(bytes + 4, 2, 0x5000);
	iigs_write(bytes + 6, 4, string);
	iigs_write(bytes + 10, 4, item_handle);
	const uint32_t by_handle = TOOL(0x3e0f, 1, handle_of(bytes, sizeof(bytes)));
	CHECK(by_handle);
	TOOL(0x390f, 0);
	TOOL(0x0d0f, by_handle, 7);
	CHECK(TOOL(0x220f, 21) == string && TOOL(0x250f, 700) == string);
	TOOL(0x130f);
	TOOL(0x2a0f);
	CHECK(shows(shown(4), 1, "Opened", true, 0, 0, 0) && TOOL(0x1e0f, 21) == system_width((const uint8_t *)"\6Opened"));
	TOOL(0x400f, 0, name, 21);
	TOOL(0x420f, 0, name, 700);
	CHECK(TOOL(0x220f, 21) == name && TOOL(0x250f, 700) == name);
	TOOL(0x420f, 1, string, 700);
	CHECK(TOOL(0x250f, 700) == string);
	/* Kinds of references that there are not, a resource without the Resource Manager, and a template that ends too early */
	TOOL(0x420f, 2, 1, 700);
	CHECK(TOOL(0x250f, 700) == string);
	CHECK(!TOOL(0x3e0f, 0, 0xfffff8) && !TOOL(0x3e0f, 2, 1) && !TOOL(0x3e0f, 3, 1) && !TOOL(0x430f, 1, 0x1234, 0) && !TOOL(0x3e0f, 1, string));
	TOOL(0x2e0f, by_handle);
	CHECK(!TOOL(0x160f, 21));
}

static void fonts(void)
{
	TOOL(0x171b, 1000);
	CHECK(tool_error == 0x1b03);
	TOOL(0x021b, m.id, 0x1400);
	CHECK(!tool_error);
	TOOL(0x1b1b, 3);
	CHECK(tool_error == 0x1b0b);
	const uint32_t menu = TOOL(0x2d0f, TEXT_AT(0x500, ">> Font \\N30\r.\r"));
	const unsigned families = TOOL(0x091b, 0);
	TOOL(0x0d0f, menu, 0);
	TOOL(0x151b, 30, 1000, 0);
	CHECK(!tool_error && families && TOOL(0x140f, 30) == families);
	TOOL(0x130f);
	TOOL(0x2a0f);
	Str255 before = {0}, name;
	for (unsigned i = 0; i < families; ++i) {
		const uint32_t family = TOOL(0x171b, 1000 + i);
		CHECK(!tool_error && TOOL(0x1b1b, family) == 1000 + i);
		TOOL(0x0b1b, family, DATA + 0x300);
		GetMenuItemText(shown(1), (MenuItemIndex)(i + 1), name);
		CHECK(is_string(DATA + 0x300, (const char[256]){0}) == (name[0] == 0) && !memcmp(m.memory->ram + DATA + 0x300, name, name[0] + 1u));
		CHECK(RelString(before, name, false, true) < 0);
		memcpy(before, name, sizeof(name));
	}
	TOOL(0x171b, 1000 + families);
	CHECK(tool_error == 0x1b04);
	TOOL(0x1b1b, 0x7777);
	CHECK(tool_error == 0x1b04);
	TOOL(0x2e0f, menu);
	TOOL(0x031b);
}

static uint32_t task(unsigned mask)
{
	put(EVENT + 20, 4, mask);
	return TOOL(0x5f0e, 0xffff, EVENT);
}

static uint32_t key_task(unsigned character, unsigned mask)
{
	memset(m.memory->ram + EVENT, 0, 0x30);
	WORDS(EVENT, 3, character, 0, 0, 0, 0, 0, 0x100);
	return task(mask);
}

/* A click at x and y whose release is at up_x and up_y */
static void click(int x, int y, int up_x, int up_y)
{
	TOOL(0x1506, 0xffff, 0);
	CHECK(!TOOL(0x1406, 2, 0));
	managers.events.queue[0].where = (Point){(short)up_y, (short)up_x};
	memset(m.memory->ram + EVENT, 0, 0x30);
	WORDS(EVENT, 1, 0, 0, 0, 0, y, x, 0);
}

static int title_at(uint16_t id)
{
	int x = (int)TOOL(0x1a0f);
	const uint32_t bar = get_long(TOOL(0x110f));
	for (uint32_t at = bar + 40; get_long(at) && get_word(get_long(get_long(at))) != id; at += 4)
		x += get_word(get_long(get_long(at)) + 14);
	return x + 4;
}

static void mouse(void)
{
	TOOL(0x190f, 10);
	TOOL(0x1c0f, 0, 0, 2);
	TOOL(0x130f);
	TOOL(0x2a0f);
	const int x = title_at(2), bar = GetMBarHeight(), row = get_word(get_long(file) + 4) / 5;
	/* The second item of five; the first is dimmed. */
	click(x, 5, x + 6, bar + row + row / 2);
	TOOL(0x2b0f, EVENT, 0);
	CHECK(get_long(EVENT + 16) == 0x20105 && TOOL(0x200f, 2) & 0x40);
	TOOL(0x2c0f, 0, 2);
	click(x, 5, x + 6, 190);
	TOOL(0x2b0f, EVENT, 0);
	CHECK(!get_long(EVENT + 16) && !(TOOL(0x200f, 2) & 0x40));
	click(x, 5, x + 6, bar + row / 2);
	TOOL(0x2b0f, EVENT, 0);
	CHECK(!get_long(EVENT + 16));
	TOOL(0x230f, 1);
	click(x, 5, x + 6, bar + row / 2);
	TOOL(0x2b0f, EVENT, 0);
	CHECK(get_long(EVENT + 16) == 260u << 16);
	/* the same through TaskMaster */
	click(x, 5, x + 6, bar + row / 2);
	CHECK(task(0x400c) == 0x1c && get_long(EVENT + 16) == 260u << 16);
	click(x, 5, x + 6, bar + row / 2);
	CHECK(task(0x000c) == 0 && get_word(EVENT + 16) == 0x11);
	TOOL(0x230f, 0xfffe);
	click(x, 5, x + 6, bar + row + row / 2);
	CHECK(task(0x000c) == 0x11 && get_long(EVENT + 16) == 0x20105);
	TOOL(0x2c0f, 0, 2);
	click(x, 5, x + 6, bar + row + row / 2);
	CHECK(task(0x0004) == 0x11 && get_word(EVENT + 16) == 0);
	TOOL(0x1506, 0xffff, 0);
}

static unsigned dark(Rect rect)
{
	unsigned count = 0;
	for (int y = rect.top; y < rect.bottom; ++y)
		for (int x = rect.left; x < rect.right; ++x)
			count += !pixel_of(x, y);
	return count;
}

/* A pop-up menu in a window: the control's record, its choice by mouse, key and call, and its menu as the current one of the Menu Manager */
static void pop_ups(void)
{
	enum { LIST = TEMPLATE, CONTROL = TEMPLATE + 0x80 };
	memset(m.memory->ram + LIST, 0, 78);
	WORDS(LIST, 78, 0x20a0);
	WORDS(LIST + 62, 50, 20, 190, 300, -1, -1);
	const uint32_t window = TOOL(0x090e, LIST), menu = TEXT_AT(0x600, "$$Speed:\\N40\0--300\\N259*Gg\0--1200\\N260B\0--2400\\N261D*Hh\0.");
	TOOL(0x110e, window);
	WORDS(CONTROL, 9, 77, 0, 10, 20, 26, 200, 0, 0x8700, 0, 0x3004, 1, 2, 90, menu & 0xffff, menu >> 16, 260);
	const uint32_t control = TOOL(0x3110, window, 0, CONTROL);
	CHECK(control && !tool_error);
	uint32_t record = get_long(control);
	const int across = desk_width / 320;
	CHECK(get_word(record + 0x12) == 260 && get_long(record + 0x14) == 0x87000000 && !get_long(record + 0x1c) && get_long(record + 0x20) == 0x20001);
	CHECK(get_long(record + 0x28) == menu && !get_long(record + 0x2c) && get_long(record + 0x38) == 77 && get_word(record + 0x40) == 90);
	CHECK(get_word(record + 0x30) == 10 && get_word(record + 0x32) == 110 && get_word(record + 0x34) == 25 && get_word(record + 0x36) == 200 - across);
	TOOL(0x1010, window);

	/* The chosen item is in the box, and dimmed while the control is not active. */
	const Rect inside = {(short)(12 - get_word(window + PORT_BOUNDS)), (short)(114 - get_word(window + PORT_BOUNDS + 2)),
		(short)(23 - get_word(window + PORT_BOUNDS)), (short)(190 - get_word(window + PORT_BOUNDS + 2))};
	const unsigned black = dark(inside);
	TOOL(0x1110, 255, control);
	CHECK(black > 20 && dark(inside) > 5 && dark(inside) < black * 3 / 4);
	TOOL(0x1110, 0, control);
	CHECK(dark(inside) == black);

	/* A release on the item under the arrow chooses it again, one on the item above the first, and a dimmed one or none nothing. */
	const int x = 120 - get_word(window + PORT_BOUNDS + 2), y = 16 - get_word(window + PORT_BOUNDS);
	click(x, y, x, y);
	CHECK(task(0x1fffff) == 0x21 && get_word(EVENT + 0x1e) == (control & 0xffff) && get_word(EVENT + 0x24) && get_long(EVENT + 0x26) == 77);
	CHECK(get_word(record + 0x12) == 260);
	click(x, y, x, y - 14);
	CHECK(TOOL(0x1510, x, y, 0, control) && get_word(get_long(control) + 0x12) == 259 && !m.memory->ram[get_long(control) + 0x11]);
	click(x, y, x + 300, y);
	CHECK(!TOOL(0x1510, x, y, 0, control) && get_word(get_long(control) + 0x12) == 259);
	TOOL(0x1910, 260, control);
	CHECK(TOOL(0x1a10, control) == 260);

	/* keys, which the menu bar gets first; that of a dimmed item is nobody's */
	CHECK(key_task('g', 0x1fffff) == 0x21 && get_word(EVENT + 0x1e) == (control & 0xffff) && TOOL(0x1a10, control) == 259);
	CHECK(key_task('h', 0x1fffff) == 3 && TOOL(0x1a10, control) == 259);

	TOOL(0x390f, control);
	CHECK(TOOL(0x0a0f) == control && TOOL(0x140f, 40) == 3 && is_string(TOOL(0x250f, 261), "2400"));
	TOOL(0x300f, 261);
	TOOL(0x0f0f, TEXT_AT(0x680, "--9600\\N262\r"), 0xffff, 40);
	TOOL(0x190f, 99);
	TOOL(0x130f);
	TOOL(0x0d0f, file, 0); /* A control has one menu only. */
	TOOL(0x120f, control);
	record = get_long(control);
	CHECK(TOOL(0x140f, 40) == 4 && !TOOL(0x160f, 2) && TOOL(0x110f) != control && !m.memory->ram[record + 0x11] && get_word(record + 12) == 26);
	TOOL(0x390f, 0);
	CHECK(key_task('h', 0x1fffff) == 0x21 && TOOL(0x1a10, control) == 261);

	/* It moves with its box; the rectangle is worked out; a title at the right leaves no room before it. */
	TOOL(0x1610, 30, 40, control);
	record = get_long(control);
	CHECK(get_word(record + 0x30) == 40 && get_word(record + 0x32) == 120);
	WORDS(CONTROL + 6, 60, 20, 0, 0, 0, 0x8700, 2, 0x1004);
	WORDS(CONTROL + 0x20, 999);
	const uint32_t second = TOOL(0x3110, window, 0, CONTROL);
	record = get_long(second);
	const uint32_t title = system_width((const uint8_t *)"\6Speed:");
	CHECK(second && get_word(record + 0x40) == title && get_word(record + 10) == 20 + 90 - title && get_word(record + 0x32) == 110);
	CHECK(get_word(record + 12) >= 72 && get_word(record + 14) > 110 + system_width((const uint8_t *)"\0042400"));
	WORDS(CONTROL + 0x1a, 0);
	WORDS(CONTROL + 0x12, 0x10);
	const uint32_t third = TOOL(0x3110, window, 0, CONTROL);
	CHECK(third && !get_word(get_long(third) + 0x40) && get_word(get_long(third) + 0x32) == 20);

	/* The menu goes with its control, and the bar is the System bar again. A list that is none makes no control. */
	TOOL(0x390f, second);
	TOOL(0x0a10, second);
	CHECK(TOOL(0x0a0f) == TOOL(0x110f) && TOOL(0x160f, 2) == file);
	WORDS(CONTROL + 0x1c, 0, 0xd0);
	CHECK(!TOOL(0x3110, window, 0, CONTROL) && tool_error && TOOL(0x3010, window, 77) == third);
	/* A menu that the program disposes of leaves an empty box. */
	TOOL(0x390f, third);
	TOOL(0x2e0f, TOOL(0x160f, 40));
	TOOL(0x390f, 0);
	TOOL(0x1010, window);
	click(x, y + 46, x, y + 46);
	CHECK(!TOOL(0x1510, x, y + 46, 0, third));
	TOOL(0x0b0e, window);
	CHECK(!managers.menus.bars->control);
}

/* A desk accessory with a window, and TaskMaster's calls of the Desk Manager for the items that have reserved numbers */
static void accessories(void)
{
	enum { OPEN = ACCESSORY, CLOSE = ACCESSORY + 0x20, ACTION = ACCESSORY + 0x40, OF_WINDOW = ACCESSORY + 0x80, LAST = ACCESSORY + 0x84,
		LIST = ACCESSORY + 0x100 };
	const uint8_t at = OF_WINDOW >> 16;
	const uint8_t open[] = {0xaf, OF_WINDOW & 0xff, OF_WINDOW >> 8 & 0xff, at, 0x83, 4, 0xaf, (OF_WINDOW + 2) & 0xff, (OF_WINDOW + 2) >> 8 & 0xff, at,
		0x83, 6, 0x6b};
	const uint8_t action[] = {0x8f, LAST & 0xff, LAST >> 8 & 0xff, at, 0xa9, 1, 0, 0x6b}, rtl[] = {0x6b};
	uint8_t header[32] = {0};
	iigs_write(header, 4, OPEN);
	iigs_write(header + 4, 4, CLOSE);
	iigs_write(header + 8, 4, ACTION);
	iigs_write(header + 12, 4, CLOSE);
	iigs_write(header + 16, 2, 0xffff);
	iigs_write(header + 18, 2, 0x2a);
	memcpy(header + 20, "  Test \\H**", 12);
	iigs_guest_write(m.memory, OPEN, open, sizeof(open));
	iigs_guest_write(m.memory, ACTION, action, sizeof(action));
	iigs_guest_write(m.memory, CLOSE, rtl, 1);
	TOOL(0x0e05, handle_of(header, sizeof(header)));
	TOOL(0x0205);
	/* FixAppleMenu, twice: the items are replaced. */
	TOOL(0x1e05, 1);
	TOOL(0x1e05, 1);
	CHECK(!tool_error && TOOL(0x140f, 1) == 3);
	TOOL(0x2a0f);
	CHECK(shows(shown(1), 3, "Test ", true, 0, 0, 0) && TOOL(0x250f, 1));

	memset(m.memory->ram + LIST, 0, 78);
	WORDS(LIST, 78, 0x80a0);
	WORDS(LIST + 62, 60, 20, 130, 180, -1, -1);
	const uint32_t window = TOOL(0x090e, LIST);
	TOOL(0x4b0e, window);
	put(OF_WINDOW, 4, window);
	TOOL(0x3a0f, TEXT_AT(0x560, "\4Edit"), 401);
	TOOL(0x0f0f, TEXT_AT(0x540, "--Copy\\N252*Cc\r"), 0, 7);
	TOOL(0x0f0f, TEXT_AT(0x580, "--Shut\\N255*Ww\r"), 0, 7);
	TOOL(0x0f0f, TEXT_AT(0x5a0, "--Test\\N1*Tt\r"), 0, 7);
	TOOL(0x100f, 255); /* the item of the file menu, which comes first */
	TOOL(0x0f0f, TEXT_AT(0x5c0, "--Shut\\N255*Ww\r"), 0, 7);
	TOOL(0x110e, window);
	/* each item without the bit of the mask and with it */
	CHECK(key_task('t', 1) == 0x1a && get_word(EVENT + 16) == 1);
	CHECK(key_task('t', 0x11) == 0 && get_word(EVENT + 16) == 0x1a && !(TOOL(0x200f, 7) & 0x40));
	CHECK(key_task('c', 1) == 0x19 && get_long(EVENT + 16) == (7u << 16 | 252));
	put(LAST, 2, 0);
	CHECK(key_task('c', 0x1001) == 0 && get_word(EVENT + 16) == 0x1e && get_word(LAST) == 7 && !(TOOL(0x200f, 7) & 0x40));
	CHECK(key_task('w', 0x1001) == 0 && get_word(EVENT + 16) == 0x1d && !(TOOL(0x200f, 7) & 0x40));
	TOOL(0x0b0e, window);
	/* They are the program's while its own window is in front. */
	const uint32_t own = TOOL(0x090e, LIST);
	CHECK(key_task('c', 0x1001) == 0x19 && get_word(EVENT + 16) == 252);
	CHECK(key_task('q', 1) == 0x11 && get_long(EVENT + 16) == 0x2010a);
	CHECK(key_task('q', 0) == 3 && key_task('z', 1) == 3);
	TOOL(0x0b0e, own);
	TOOL(0x0305);
}

int main(int count, char **names)
{
	CHECK(_HIClassicScreenSetMenuBarHeight(13) == noErr);
	_HIClassicScreenSetSquareCorners(true);
	open_desk(count > 1 && atoi(names[1]) == 640);
	check_rows(0x0f, 65);
	CHECK(TOOL(0x060f) == 0 && TOOL(0x040f) == 0x0302 && TOOL(0x110f) == 0 && TOOL(0x2d0f, TEXT) == 0);
	TOOL(0x030f);
	CHECK(!tool_error);
	TOOL(0x0206, 0x1100, 0, 0, (uint32_t)desk_width, 0, 200, m.id);
	TOOL(0x020e, m.id);
	TOOL(0x020f, 0, 0x1200);
	CHECK(tool_error && TOOL(0x060f) == 0);
	TOOL(0x020f, m.id, 0x1200);
	CHECK(!tool_error && TOOL(0x060f) == 0xffff);
	lists();
	items();
	keys();
	bars();
	templates();
	fonts();
	mouse();
	TOOL(0x0210, m.id, 0x1700);
	CHECK(!tool_error);
	pop_ups();
	accessories();
	TOOL(0x2e0f, file);
	TOOL(0x030f);
	CHECK(!tool_error && TOOL(0x060f) == 0 && !managers.menus.list && !managers.menus.bars);
	TOOL(0x030e);
	TOOL(0x0306);
	close_desk();
	return 0;
}
