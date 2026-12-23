/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The MenuInfo record a 68k application reads through a MenuHandle (Inside Macintosh: Macintosh Toolbox Essentials, Menu
   Manager, "Menu Records"): menuID, menuWidth and menuHeight (INTEGER), menuProc (the handle of the menu definition
   function), enableFlags (LONGINT: bit 0 enables the menu, bit n item n, up to item 31; items beyond 31 are always
   enabled) and menuData: the title as a Pascal string, then for each item its text as a Pascal string and a byte each for the
   icon number, the keyboard equivalent, the marking character and the style, then a zero byte (Inside Macintosh volume I, Menu
   Manager, "Defining Your Own Menus").

   The record is kept in step with the menu of Darling's Menu Manager (classic_menus.c): this file is the layout, the
   flag arithmetic and the choice of traps around which the record is synchronised, which need no Darling. Offsets of the
   fields and the sizes are Multiversal's MenuMgr.yaml (MIT) and the book's. The items of menuData are for reading: what a
   program writes into them does not reach the menu. */
#ifndef CLASSIC_MENUS_RECORD_H
#define CLASSIC_MENUS_RECORD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CLASSIC_MENUINFO_ID 0u
#define CLASSIC_MENUINFO_WIDTH 2u
#define CLASSIC_MENUINFO_HEIGHT 4u
#define CLASSIC_MENUINFO_PROC 6u
#define CLASSIC_MENUINFO_FLAGS 10u
#define CLASSIC_MENUINFO_DATA 14u
#define CLASSIC_MENUINFO_SIZE (CLASSIC_MENUINFO_DATA + 256u)

struct classic_menu_state {
	int16_t id, width, height;
	uint32_t enable_flags;
	uint8_t title[256];  /* a Pascal string */
};

/* The current menu list, the handle in the low-memory global MenuList (Macintosh Toolbox Essentials, Menu Manager, "The Menu List"):
   lastMenu (the offset of the record of the last pull-down menu), lastRight (the right edge of the rightmost title), mbResID; a record
   (MenuHandle, menuLeft) for each menu of the menu bar, the first at offset 6; lastHMenu (the offset from lastHMenu to the record of the
   last submenu or pop-up menu), menuTitleSave; and a record (MenuHandle, reserved) for each submenu and pop-up menu (GUESS M2). */
#define CLASSIC_MENULIST_HEADER 6u
#define CLASSIC_MENULIST_RECORD 6u
#define CLASSIC_MENULIST_SIZE(bar, hier) (CLASSIC_MENULIST_HEADER + CLASSIC_MENULIST_RECORD * (bar) + 6u + CLASSIC_MENULIST_RECORD * (hier))
/* Writes CLASSIC_MENULIST_SIZE(nbar, nhier) bytes; bar and hier hold the MenuHandles (guest addresses), titles the length of each
   title of the menu bar */
void classic_menu_list_write(uint8_t *list, const uint32_t *bar, const uint8_t *titles, unsigned nbar, const uint32_t *hier, unsigned nhier);

/* The bit of enableFlags for the menu (item 0) or item n (1 to 31): an item beyond the 31st has none and is always enabled */
#define CLASSIC_MENU_FLAG(n) (1u << (n))
/* The flags of a menu whose items (1 to count) are enabled where enabled[i] is true: item bits beyond the count are set (a
   new item is enabled), so is the bit of an item beyond the 31st by not having one */
uint32_t classic_menu_flags(bool menu_enabled, const bool *item_enabled, unsigned count);

/* Writes one item of menuData at `at` (text is a Pascal string) and returns the number of bytes, text[0] + 5 */
size_t classic_menu_item_write(uint8_t *at, const uint8_t *text, uint8_t icon, uint8_t cmd, uint8_t mark, uint8_t style);

/* The record in guest memory (big-endian) */
void classic_menu_record_write(uint8_t *record, const struct classic_menu_state *s);
void classic_menu_record_read(const uint8_t *record, struct classic_menu_state *s);

/* Whether the trap (a Toolbox trap word) is one around which menu records are brought up to date: the Menu Manager's traps
   (numbers 0x130 to 0x15F, and 0x260 to 0x266: the menu color table and MenuChoice) and the event calls (WaitNextEvent, GetNextEvent, EventAvail), since the
   user's choice and a program's own writes to enableFlags take effect there */
bool classic_menus_trap(uint16_t trap_word);

#endif
