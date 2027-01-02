// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "classic_desk.h"
#include "iigs_lists.h"

#include <dirent.h>
#include <errno.h>
#include <unistd.h>

enum { TEMPLATE = DATA + 0x100, MEMBERS = DATA + 0x200, LABELS = DATA + 0x300, ICON = DATA + 0x500,
	LEGACY = DATA + 0x600, DRAWER = DATA + 0x700, EVENT = DATA + 0x800, LOG = DATA + 0x900, COMPARER = DATA + 0xa00 };

static uint32_t window;

static unsigned window_pixel(int x, int y)
{
	return pixel_of(x - get_word(window + PORT_BOUNDS + 2), y - get_word(window + PORT_BOUNDS));
}

static uint32_t list_template(void)
{
	uint8_t bytes[0x32] = {0};
	iigs_write(bytes, 2, 14);
	iigs_write(bytes + 2, 4, 17);
	iigs_pack_rect(bytes + 6, &(Rect){10, 10, 52, 126});
	iigs_write(bytes + 0x0e, 4, LIST_CONTROL);
	iigs_write(bytes + 0x14, 2, 0x1400);
	iigs_write(bytes + 0x1a, 2, 7);
	iigs_write(bytes + 0x20, 2, 1);
	iigs_write(bytes + 0x26, 2, 10);
	iigs_write(bytes + 0x28, 2, 5);
	iigs_write(bytes + 0x2a, 4, MEMBERS);
	CHECK(iigs_guest_write(m.memory, TEMPLATE, bytes, sizeof(bytes)));
	for (unsigned i = 0; i < 7; ++i) {
		uint8_t entry[5], text[] = {1, (uint8_t)('A' + i)};
		iigs_write(entry, 4, LABELS + 2 * i);
		entry[4] = i == 1 ? IIGS_LIST_DISABLED : 0;
		CHECK(iigs_guest_write(m.memory, LABELS + 2 * i, text, sizeof(text)));
		CHECK(iigs_guest_write(m.memory, MEMBERS + i * 5, entry, sizeof(entry)));
	}
	uint32_t handle = TOOL(0x3110, window, 0, TEMPLATE);
	CHECK(handle && !tool_error);
	uint32_t record = get_long(handle);
	CHECK(get_long(record + CTL_DATA) == (7u << 16 | 4u) && get_long(record + LIST_BAR));
	CHECK(get_long(record + CTL_PROC) == LIST_CONTROL);
	return handle;
}

static uint32_t icon_template(void)
{
	uint8_t bytes[0x2e] = {0}, icon[24];
	iigs_write(icon, 2, 0x8000);
	iigs_write(icon + 2, 2, 8);
	iigs_write(icon + 4, 2, 4);
	iigs_write(icon + 6, 2, 4);
	memset(icon + 8, 0xaa, 8);
	memset(icon + 16, 0xff, 8);
	CHECK(iigs_guest_write(m.memory, ICON, icon, sizeof(icon)));
	iigs_write(bytes, 2, 11);
	iigs_write(bytes + 2, 4, 18);
	iigs_pack_rect(bytes + 6, &(Rect){70, 10, 102, 90});
	iigs_write(bytes + 0x0e, 4, ICON_CONTROL);
	iigs_write(bytes + 0x12, 2, 2); /* square outline */
	iigs_write(bytes + 0x14, 2, 0x1000);
	iigs_write(bytes + 0x1a, 4, ICON);
	bytes[0x28] = 'i';
	bytes[0x29] = 'I';
	CHECK(iigs_guest_write(m.memory, TEMPLATE, bytes, sizeof(bytes)));
	uint32_t template = TOOL(0x0902, sizeof(bytes), m.id, 0, 0);
	CHECK(template && !tool_error && iigs_guest_write(m.memory, get_long(template), bytes, sizeof(bytes)));
	uint32_t handle = TOOL(0x3110, window, 1, template);
	CHECK(handle && !tool_error && get_long(get_long(handle) + ICON_REF) == ICON);
	TOOL(0x1002, template);
	CHECK(!tool_error);
	return handle;
}

/* TaskMasterDA receives an already decoded press. Put its matching release into the Event Manager queue. */
static uint32_t press(int x, int y, int up_x, int up_y, unsigned modifiers)
{
	TOOL(0x1506, 0xffff, 0);
	CHECK(!TOOL(0x1406, 2, 0));
	int left = -get_word(window + PORT_BOUNDS + 2), top = -get_word(window + PORT_BOUNDS);
	CHECK(managers.events.count);
	managers.events.queue[0].where = (Point){(short)(up_y + top), (short)(up_x + left)};
	uint8_t event[0x30] = {0};
	iigs_event_pack(event, &(struct iigs_event){.what = mouseDown, .where = {(short)(y + top), (short)(x + left)},
		.modifiers = (uint16_t)modifiers});
	iigs_write(event + 0x14, 4, 0x10004);
	CHECK(iigs_guest_write(m.memory, EVENT, event, sizeof(event)));
	return TOOL(0x5f0e, 0xffff, EVENT);
}

static void key(unsigned ch, uint32_t handle)
{
	TOOL(0x1506, 0xffff, 0);
	memset(m.memory->ram + EVENT, 0, 0x30);
	put(EVENT + 0x14, 4, 0x20000);
	CHECK(!TOOL(0x1406, 3, ch));
	/* The window's activate and update events, which no flush takes away, come before the key. */
	uint32_t what;
	do
		what = TOOL(0x1d0e, 0xffff, EVENT);
	while (what == activateEvt || what == updateEvt);
	CHECK(what == 0x21 && get_long(EVENT + 0x1e) == handle);
}

static void controls(uint32_t list, uint32_t icon)
{
	TOOL(0x1010, window);
	unsigned white = desk_width == 640 ? 3 : 15;
	CHECK(window_pixel(10, 10) == 0);
	CHECK(window_pixel(85, 15) == white);
	CHECK(window_pixel(50, 86) == (desk_width == 640 ? 2 : 10));
	CHECK(press(40, 15, 40, 15, 0) == 0x21 && get_long(EVENT + 0x1e) == list);
	CHECK(TOOL(0x121c, 0, list) == 1 && window_pixel(85, 15) == 0);
	CHECK(press(40, 25, 40, 25, cmdKey) == 0x21);
	CHECK(TOOL(0x121c, 1, list) == 2 && window_pixel(85, 25) == white);
	CHECK(press(40, 15, 40, 37, 0) == 0x21);
	CHECK(TOOL(0x121c, 0, list) == 3 && !TOOL(0x121c, 3, list));
	key(0x0a, list);
	CHECK(TOOL(0x121c, 0, list) == 4);
	CHECK(TOOL(0x131c, list) == 4 && !TOOL(0x121c, 0, list));
	CHECK(press(50, 86, 50, 86, 0) == 0x21 && get_long(EVENT + 0x1e) == icon);
	key('i', icon);
	TOOL(0x1110, 2, icon);
	CHECK(window_pixel(50, 86) == 0);
	TOOL(0x1110, 255, icon);
	CHECK(window_pixel(49, 86) != window_pixel(50, 86));
	TOOL(0x1110, 0, icon);
	TOOL(0x141c, 7, list);
	CHECK(!tool_error && TOOL(0x121c, 0, list) == 7);
	uint32_t bar = get_long(get_long(list) + LIST_BAR);
	CHECK(TOOL(0x1a10, bar) == 3);
	TOOL(0x0e10, list);
	CHECK(m.memory->ram[get_long(bar) + CTL_FLAG] & CTL_INVISIBLE);
	TOOL(0x0f10, list);
	CHECK(!(m.memory->ram[get_long(bar) + CTL_FLAG] & CTL_INVISIBLE));
}

static void resize(uint32_t list)
{
	uint32_t record = get_long(list), bar = get_long(record + LIST_BAR);
	Rect rect = iigs_unpack_rect(m.memory->ram + record + CTL_RECT);
	WORDS(record + CTL_RECT, rect.top, rect.left, rect.top + 52, rect.right + 5);
	TOOL(0x2c10, list, MESSAGE_BOUNDS, 0);
	CHECK(!tool_error && get_word(record + CTL_DATA) == 5);
	Rect thumb_area = iigs_unpack_rect(m.memory->ram + get_long(bar) + CTL_RECT);
	CHECK(thumb_area.bottom == rect.top + 52 && thumb_area.left >= rect.right);
	TOOL(0x2510, list);
	CHECK(!tool_error);
}

static void callbacks(uint32_t list)
{
	/* Compare the member pointers as unsigned words. The data and both members share a bank. */
	const uint8_t compare[] = {
		0xa3, 4, 0x85, 0, 0xa3, 6, 0x85, 2, 0xa3, 8, 0x85, 4, 0xa3, 10, 0x85, 6,
		0xa7, 0, 0xc7, 4,
		0xa3, 2, 0x83, 10, 0xa3, 1, 0x83, 9, 0x68, 0x68, 0x68, 0x68, 0x6b
	};
	/* Store the low words of all three arguments. Return with the twelve argument bytes removed. */
	const uint8_t draw[] = {
		0xa3, 4, 0x8f, LOG & 255, LOG >> 8 & 255, LOG >> 16,
		0xa3, 8, 0x8f, (LOG + 2) & 255, LOG >> 8 & 255, LOG >> 16,
		0xa3, 12, 0x8f, (LOG + 4) & 255, LOG >> 8 & 255, LOG >> 16,
		0xa3, 2, 0x83, 14, 0xa3, 1, 0x83, 13, 0x68, 0x68, 0x68, 0x68, 0x68, 0x68, 0x6b
	};
	CHECK(iigs_guest_write(m.memory, COMPARER, compare, sizeof(compare)) && iigs_guest_write(m.memory, DRAWER, draw, sizeof(draw)));
	TOOL(0x161c, DRAWER, 1, UINT32_MAX, 0xffff, 0xffff, list);
	CHECK(!tool_error);
	TOOL(0x111c, 1, list);
	CHECK(!tool_error && (uint16_t)get_word(LOG) == (uint16_t)list && (uint16_t)get_word(LOG + 2) == (uint16_t)MEMBERS &&
		get_word(LOG + 4));
	put(MEMBERS, 4, LABELS + 12);
	put(MEMBERS + 30, 4, LABELS);
	TOOL(0x151c, COMPARER, list);
	CHECK(!tool_error && get_long(MEMBERS) == LABELS && get_long(MEMBERS + 30) == LABELS + 12);
	TOOL(0x161c, 0, 1, UINT32_MAX, 0xffff, 0xffff, list);
	CHECK(!tool_error);
}

static void legacy(void)
{
	memset(m.memory->ram + LEGACY, 0, 0x28);
	WORDS(LEGACY, 10, 153, 52, 230, 7, 4, 2, 1);
	WORDS(LEGACY + 24, 10, 5);
	put(LEGACY + 28, 4, MEMBERS);
	uint32_t procedure = TOOL(0x0e1c);
	uint32_t handle = TOOL(0x091c, window, LEGACY);
	CHECK(handle && !tool_error && get_long(LEGACY + 16) == handle);
	CHECK(get_long(get_long(handle) + CTL_PROC) == procedure);
	TOOL(0x0d1c, MEMBERS + 10, LEGACY);
	CHECK(!tool_error && TOOL(0x0b1c, 0, LEGACY) == MEMBERS + 10 && TOOL(0x0f1c, LEGACY) == MEMBERS + 10);
	TOOL(0x101c, MEMBERS + 5, LEGACY);
	CHECK(!tool_error && TOOL(0x0b1c, 0, LEGACY) == MEMBERS + 5);
	TOOL(0x0a10, handle);
	CHECK(!tool_error);
}

static void add_resource(uint16_t type, uint32_t id, const uint8_t *bytes, uint32_t size)
{
	uint32_t handle = TOOL(0x0902, size, m.id, 0, 0);
	CHECK(handle && !tool_error && iigs_guest_write(m.memory, get_long(handle), bytes, size));
	TOOL(0x0c1e, handle, 0, type, id);
	CHECK(!tool_error);
}

static void resources(void)
{
	char root[] = "iigs-lists-XXXXXX";
	CHECK(mkdtemp(root));
	dispatch.os = iigs_os_create();
	CHECK(dispatch.os && !iigs_os_register_volume(dispatch.os, "Lists", root, false));
	static const char path[] = ":Lists:Controls";
	put(LOG, 2, sizeof(path) - 1);
	CHECK(iigs_guest_write(m.memory, LOG + 2, path, sizeof(path) - 1));
	TOOL(0x021e, m.id);
	CHECK(!tool_error);
	TOOL(0x091e, 0, 6, 0xc3, LOG);
	CHECK(!tool_error);
	uint32_t file = TOOL(0x0a1e, 3, 0, LOG);
	CHECK(file && !tool_error);
	const uint8_t label[] = {1, 'Z'};
	add_resource(RESOURCE_PSTRING, 10, label, sizeof(label));
	uint8_t entries[20] = {0};
	iigs_write(entries, 4, 10);
	add_resource(RESOURCE_LIST, 11, entries, sizeof(entries));
	uint8_t list[0x32] = {0}, colors[10] = {0};
	iigs_write(colors + 6, 2, 0xaaaa);
	add_resource(RESOURCE_CTL_COLOR, 12, colors, sizeof(colors));
	iigs_write(list, 2, 15);
	iigs_pack_rect(list + 6, &(Rect){10, 153, 52, 230});
	iigs_write(list + 14, 4, LIST_CONTROL);
	iigs_write(list + 20, 2, 0x140a);
	iigs_write(list + 26, 2, 1);
	iigs_write(list + 32, 2, 1);
	iigs_write(list + 38, 2, 10);
	iigs_write(list + 40, 2, 20);
	iigs_write(list + 42, 4, 11);
	iigs_write(list + 46, 4, 12);
	add_resource(0x8004, 13, list, sizeof(list));
	uint32_t handle = TOOL(0x3110, window, 2, 13);
	CHECK(handle && !tool_error);
	TOOL(0x111c, 0, handle);
	CHECK(!tool_error && window_pixel(205, 15) == (desk_width == 640 ? 2 : 10));
	TOOL(0x141c, 1, handle);
	CHECK(!tool_error && TOOL(0x121c, 0, handle) == 1);
	uint32_t data = TOOL(0x0e1e, RESOURCE_LIST, 11);
	CHECK(data && !tool_error);
	TOOL(0x1902, 4, data);
	CHECK(!tool_error);
	TOOL(0x111c, 0, handle);
	CHECK(tool_error == IIGS_MM_HANDLE);
	TOOL(0x0a10, handle);
	CHECK(!tool_error);

	add_resource(RESOURCE_ICON, 14, m.memory->ram + ICON, 24);
	uint8_t button[0x2e] = {0};
	iigs_write(button, 2, 8);
	iigs_pack_rect(button + 6, &(Rect){70, 153, 102, 233});
	iigs_write(button + 14, 4, ICON_CONTROL);
	iigs_write(button + 20, 2, 0x1022);
	iigs_write(button + 26, 4, 14);
	iigs_write(button + 30, 4, 10);
	add_resource(0x8004, 15, button, 0x22);
	handle = TOOL(0x3110, window, 2, 15);
	CHECK(handle && !tool_error);
	TOOL(0x2510, handle);
	CHECK(!tool_error && get_long(get_long(handle) + CTL_DATA) == 10);
	TOOL(0x0a10, handle);
	TOOL(0x0b1e, file);
	CHECK(!tool_error);
	TOOL(0x031e);
	iigs_os_destroy(dispatch.os);
	dispatch.os = NULL;
	DIR *dir = opendir(root);
	CHECK(dir);
	for (const struct dirent *entry; (entry = readdir(dir)); )
		if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, ".."))
			CHECK(!unlinkat(dirfd(dir), entry->d_name, 0) || errno == ENOENT); /* a sidecar goes with its file */
	CHECK(!closedir(dir) && !rmdir(root));
}

int main(int argc, char **argv)
{
	open_desk(argc > 1 && atoi(argv[1]) == 640);
	TOOL(0x0206, 0x1100, 0, 0, (uint32_t)desk_width, 0, 200, m.id);
	TOOL(0x020e, m.id);
	TOOL(0x0210, m.id, 0x1200);
	TOOL(0x0212);
	TOOL(0x021c);
	CHECK(!tool_error && TOOL(0x061c) == 0xffff && TOOL(0x041c) == 0x0302);
	check_rows(0x1c, 20);
	memset(m.memory->ram + DATA, 0, 78);
	WORDS(DATA, 78, 0x80a0);
	WORDS(DATA + 62, 40, 20, 183, 290, -1, -1);
	window = TOOL(0x090e, DATA);
	CHECK(window && !tool_error);
	TOOL(0x110e, window);
	TOOL(0x1b04, window);
	uint32_t list = list_template(), icon = icon_template();
	controls(list, icon);
	resize(list);
	callbacks(list);
	legacy();
	resources();
	TOOL(0x031c);
	CHECK(!tool_error && !TOOL(0x061c));
	TOOL(0x0312);
	TOOL(0x0310);
	TOOL(0x030e);
	TOOL(0x0306);
	close_desk();
	return 0;
}
