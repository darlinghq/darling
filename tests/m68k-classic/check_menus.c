/* SPDX-License-Identifier: GPL-3.0-only */
/* The MenuInfo record a 68k application reads through a MenuHandle (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager,
   "Menu Records"): the layout, enableFlags (bit 0 the menu, bit n item n, items beyond 31 always enabled), the traps around
   which the record is synchronised. The record is kept in step with the menu in the guest test tests/m68k-classic/menu1. */
#include "classic_menus_record.h"
#include "classic_test.h"

int main(void)
{
	uint8_t rec[CLASSIC_MENUINFO_SIZE];
	struct classic_menu_state in = { .id = 128, .width = 90, .height = -3, .enable_flags = 0x80000005u }, out;
	bool enabled[32];
	unsigned i;

	CHECK("the record is 14 bytes and the title (256 bytes)", CLASSIC_MENUINFO_SIZE == 14 + 256 && CLASSIC_MENUINFO_DATA == 14);
	CHECK("the fields are at the book's offsets", CLASSIC_MENUINFO_ID == 0 && CLASSIC_MENUINFO_WIDTH == 2 && CLASSIC_MENUINFO_HEIGHT == 4
		&& CLASSIC_MENUINFO_PROC == 6 && CLASSIC_MENUINFO_FLAGS == 10);
	in.title[0] = 4;
	memcpy(in.title + 1, "File", 4);
	memset(rec, 0xEE, sizeof rec);
	classic_menu_record_write(rec, &in);
	CHECK("big-endian fields", rec[0] == 0 && rec[1] == 128 && rec[2] == 0 && rec[3] == 90 && rec[4] == 0xFF && rec[5] == 0xFD
		&& rec[10] == 0x80 && rec[11] == 0 && rec[12] == 0 && rec[13] == 5);
	{
		static const uint8_t text[] = { 3, 'O', 'n', 'e' };
		uint8_t item[16];

		memset(item, 0xEE, sizeof item);
		CHECK("an item of menuData: the text, the icon, the key, the mark and the style", classic_menu_item_write(item, text, 5, 'K', 0x12, 1) == 8
			&& !memcmp(item, "\003One\005K\022\001", 8) && item[8] == 0xEE);
	}
	CHECK("menuData is the title as a Pascal string", rec[14] == 4 && !memcmp(rec + 15, "File", 4));
	CHECK("menuProc is left as it is (the write does not touch it)", rec[6] == 0xEE && rec[9] == 0xEE);
	memset(&out, 0, sizeof out);
	classic_menu_record_read(rec, &out);
	CHECK("read gives what was written", out.id == 128 && out.width == 90 && out.height == -3 && out.enable_flags == 0x80000005u
		&& out.title[0] == 4 && !memcmp(out.title + 1, "File", 4));

	for (i = 0; i < 32; i++)
		enabled[i] = true;
	CHECK("a menu with every item enabled has every bit set", classic_menu_flags(true, enabled, 5) == 0xFFFFFFFFu);
	enabled[2] = false;
	CHECK("a disabled item clears its bit", classic_menu_flags(true, enabled, 5) == 0xFFFFFFFBu);
	CHECK("a disabled menu clears bit 0", classic_menu_flags(false, enabled, 5) == 0xFFFFFFFAu);
	CHECK("an item beyond the count has its bit set (a new item is enabled)", (classic_menu_flags(true, enabled, 1) & (1u << 2)) != 0);
	for (i = 0; i < 32; i++)
		enabled[i] = false;
	CHECK("all items disabled leaves the menu bit and the bits of nonexistent items", classic_menu_flags(true, enabled, 3) == 0xFFFFFFF1u);
	CHECK("40 items (more than 31): only 31 bits", classic_menu_flags(true, enabled, 40) == 0x00000001u);

	CHECK("the Menu Manager's traps", classic_menus_trap(0xA930) && classic_menus_trap(0xA93C) && classic_menus_trap(0xA94D)
		&& classic_menus_trap(0xA95F) && classic_menus_trap(0xAA66));
	CHECK("the menu color table's traps (their table is mirrored in MenuCInfo)", classic_menus_trap(0xAA60) && classic_menus_trap(0xAA61)
		&& classic_menus_trap(0xAA62) && classic_menus_trap(0xAA63) && classic_menus_trap(0xAA64) && classic_menus_trap(0xAA65));
	CHECK("the event calls", classic_menus_trap(0xA860) && classic_menus_trap(0xA970) && classic_menus_trap(0xA971));
	CHECK("not QuickDraw, not the Memory Manager (an OS trap), not the Window Manager", !classic_menus_trap(0xA893) && !classic_menus_trap(0xA122)
		&& !classic_menus_trap(0xA913) && !classic_menus_trap(0xA960));
	CHECK("an OS trap with the number of a Menu Manager trap is not one", !classic_menus_trap(0xA030));
	{
		uint8_t list[CLASSIC_MENULIST_SIZE(2, 1)];
		const uint32_t bar[2] = { 0x11111111, 0x22222222 }, hier[1] = { 0x33333333 };
		const uint8_t titles[2] = { 4, 4 };

		CHECK("a menu list: header, 6 bytes for each menu, lastHMenu, menuTitleSave, 6 bytes for each submenu", sizeof list == 30);
		classic_menu_list_write(list, bar, titles, 2, hier, 1);
		CHECK("lastMenu is the offset of the last pull-down menu", list[0] == 0 && list[1] == 12);
		CHECK("the menus of the bar", list[6] == 0x11 && list[9] == 0x11 && list[12] == 0x22);
		CHECK("menuLeft increases, lastRight is right of the last", list[11] == 10 && list[17] == 51 && list[3] == 92);
		CHECK("lastHMenu and the submenu", list[18] == 0 && list[19] == 6 && list[24] == 0x33 && list[27] == 0x33);
		classic_menu_list_write(list, NULL, NULL, 0, NULL, 0);
		CHECK("an empty list", list[1] == 0 && list[3] == 0 && list[7] == 0);
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
