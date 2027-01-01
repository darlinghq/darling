// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The menus of the Menu Manager ($0F), for its two files: iigs_menus.c has the records and the calls, iigs_menu_bar.c has Darling's menus.
#ifndef IIGS_MENUS_H
#define IIGS_MENUS_H

#include "iigs_managers.h"

/* Menu record (Toolbox Reference 1, figure 13-8, and 3, figure 37-2) */
enum { MENU_ID = 0, MENU_WIDTH = 2, MENU_HEIGHT = 4, MENU_FLAG = 10, MENU_ITEMS = 12, MENU_TITLE_WIDTH = 14, MENU_TITLE = 16,
	MENU_SIZE = 24 };
/* Menu bar record: the head of a control record, then the handles of its menus up to a zero. The corrections of volume 3 say that the
 * byte after the flags is the place of the first title.
 */
enum { BAR_OWNER = 4, BAR_RECT = 8, BAR_FLAG = 16, BAR_START = 17, BAR_PROC = 20, BAR_COLOR = 36, BAR_MENUS = 40 };
enum { BAR_INVISIBLE = 0x80 };
/* menuFlag; an item's flag has the first, the third, and in place of the second the line under the item. */
enum { MENU_DISABLED = 0x80, MENU_SELECTED = 0x40, MENU_XOR = 0x20, ITEM_LINE = 0x40, ITEM_FLAGS = MENU_DISABLED | ITEM_LINE | MENU_XOR };
enum { BAR_HEIGHT = 13, MENUS_MOST = 200, ITEMS_MOST = 1000 };

/* A string of the program. Darling sees a change of it in memory when the menu is shown the next time. That of a resource is loaded once. */
struct iigs_menu_text {
	unsigned kind;
	uint32_t reference;
	uint8_t *loaded;
	bool owned;     /* The reference is a handle made here. */
};

struct iigs_menu_item {
	uint16_t id, mark, style, flag;
	uint8_t key, other_key;
	bool accessory; /* of the Desk Manager */
	struct iigs_menu_text name;
};

struct iigs_menu {
	struct iigs_menu *next;
	uint32_t handle;
	struct iigs_menu_text title; /* The reference is in the record. */
	struct iigs_menu_item *items;
	unsigned count, capacity;
	/* Darling's menu, and what it was made of */
	MenuRef host;
	uint8_t *shown;
	size_t shown_size;
	uint16_t *places;            /* the index of the item for each place in it, or IIGS_MENU_LINE for a line under an item */
	unsigned place_count;
};
enum { IIGS_MENU_LINE = 0xffff };

struct iigs_menu_bar {
	struct iigs_menu_bar *next;
	uint32_t handle;
	struct iigs_menu *menus[MENUS_MOST];
	unsigned count;
	bool control; /* It is the control of a pop-up menu, whose record belongs to the Control Manager. */
};

/* The record of a menu or a bar, or NULL when the program has made its block smaller than need */
uint8_t *iigs_menu_record(struct iigs_managers *managers, uint32_t handle, uint32_t need);
uint16_t iigs_menu_field(struct iigs_managers *managers, const struct iigs_menu *menu, unsigned field);
/* The menu of a pop-up control, which goes with the control. The record of the control is that of a bar with this menu. */
uint16_t iigs_menu_of_control_new(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t control, unsigned kind, bool text,
	uint32_t reference);
void iigs_menu_of_control_close(struct iigs_managers *managers, uint32_t control);
struct iigs_menu *iigs_menu_of_control(struct iigs_managers *managers, uint32_t control);
void iigs_menu_string(struct iigs_managers *managers, const struct iigs_menu_text *text, uint8_t string[256]);

/* Darling's menu, or its bar, becomes what the program's is. */
void iigs_menu_show(struct iigs_managers *managers, struct iigs_menu *menu);
void iigs_menu_bar_show(struct iigs_managers *managers);
bool iigs_menu_title(struct iigs_managers *managers, struct iigs_menu *menu, uint8_t title[256]);
short iigs_menu_title_width(struct iigs_managers *managers, struct iigs_menu *menu);
void iigs_menu_light(struct iigs_managers *managers, struct iigs_menu *menu, bool light);
/* The menu with an item at a place of the screen. iigs_event_before_tracking comes before it. */
uint16_t iigs_menu_pop_up(struct iigs_managers *managers, struct iigs_menu *menu, Point where, uint16_t selection);

/* What MenuSelect and MenuKey leave in TaskData: the ID of the item and above it that of the menu; or 0 and, when the program wants to
 * hear of it, the ID of a dimmed item. The bar becomes the current one.
 */
uint32_t iigs_menu_select(struct iigs_managers *managers, struct iigs_menu_bar *bar, Point where);
/* The item that can be chosen with a key */
const struct iigs_menu_item *iigs_menu_item_of_key(struct iigs_managers *managers, const struct iigs_menu *menu, const struct iigs_event *event);
uint32_t iigs_menu_key(struct iigs_managers *managers, struct iigs_menu_bar *bar, const struct iigs_event *event);

#endif
