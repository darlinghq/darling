// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The menus on the screen. Darling's Menu Manager draws them and follows the mouse: a menu of Darling's stands for each of the program's. It
// is brought in step each time before it is shown or measured, because a program may change a text in its own memory without a call.
#include "iigs_menus.h"

#include <stdlib.h>
#include <string.h>

/* How HIToolbox lets a program on the classic screen place the titles itself */
extern OSStatus _HIClassicScreenSetMenuTitleWidth(MenuRef menu, SInt16 width);
extern OSStatus _HIClassicScreenSetMenuBarStart(SInt16 start);

enum { APPLE_MARK = 0x14 };

#pragma mark Darling's menus

struct shape {
	uint8_t *bytes;
	size_t size, capacity;
	bool failed;
};

static void shape_add(struct shape *shape, const void *bytes, size_t size)
{
	if (shape->failed)
		return;
	if (shape->size + size > shape->capacity) {
		size_t capacity = 2 * shape->capacity + size + 256;
		uint8_t *grown = realloc(shape->bytes, capacity);
		if (!grown) {
			shape->failed = true;
			return;
		}
		shape->bytes = grown;
		shape->capacity = capacity;
	}
	memcpy(shape->bytes + shape->size, bytes, size);
	shape->size += size;
}

static void add_line(MenuRef menu, MenuItemIndex at)
{
	static const uint8_t dash[] = {1, '-'};
	InsertMenuItemText(menu, dash, (MenuItemIndex)(at - 1));
	ChangeMenuItemAttributes(menu, at, kMenuItemAttrSeparator, 0);
	DisableMenuItem(menu, at);
}

static void build(struct iigs_menu *menu, const uint8_t *title, uint8_t (*names)[256], bool enabled)
{
	unsigned places = 0;
	SetMenuTitle(menu->host, title);
	DeleteMenuItems(menu->host, 1, CountMenuItems(menu->host));
	for (unsigned i = 0; i < menu->count; ++i) {
		const struct iigs_menu_item *item = &menu->items[i];
		bool line = names[i][0] == 1 && names[i][1] == '-';
		MenuItemIndex at = (MenuItemIndex)(places + 1);
		if (line) {
			add_line(menu->host, at);
		} else {
			InsertMenuItemText(menu->host, names[i], (MenuItemIndex)places);
			/* The bits of a style are QuickDraw's (volume 1, figure 13-12; volume 3, page 37-5). */
			SetItemStyle(menu->host, at, (StyleParameter)(item->style & 0x1f));
			SetItemMark(menu->host, at, (CharParameter)(item->mark & 0xff));
			if (item->key)
				SetItemCmd(menu->host, at, item->key);
			if (item->flag & MENU_DISABLED)
				DisableMenuItem(menu->host, at);
		}
		menu->places[places++] = (uint16_t)i;
		/* GUESS: the line under an item is a line item of its own here, which takes more room than the manual says. Under the last item it
		 * would only leave an empty row.
		 */
		if ((item->flag & ITEM_LINE) && i + 1 < menu->count) {
			add_line(menu->host, (MenuItemIndex)(places + 1));
			menu->places[places++] = IIGS_MENU_LINE;
		}
	}
	menu->place_count = places;
	if (enabled)
		EnableMenuItem(menu->host, 0);
	else
		DisableMenuItem(menu->host, 0);
}

bool iigs_menu_title(struct iigs_managers *managers, struct iigs_menu *menu, uint8_t title[256])
{
	const uint8_t *record = iigs_menu_record(managers, menu->handle, MENU_SIZE);
	if (!record)
		return false;
	menu->title.reference = iigs_read(record + MENU_TITLE, 4);
	iigs_menu_string(managers, &menu->title, title);
	/* A lone @ stands for the Apple mark. */
	if (title[0] == 1 && title[1] == '@')
		title[1] = APPLE_MARK;
	return true;
}

void iigs_menu_show(struct iigs_managers *managers, struct iigs_menu *menu)
{
	struct shape shape = {0};
	uint8_t title[256], (*names)[256];
	uint16_t *places;
	if (!iigs_menu_title(managers, menu, title) || !(names = calloc(menu->count + 1u, sizeof(*names))))
		return;
	if (!(places = realloc(menu->places, (2 * menu->count + 1u) * sizeof(*places)))) {
		free(names);
		return;
	}
	menu->places = places;
	bool enabled = !(iigs_menu_field(managers, menu, MENU_FLAG) & MENU_DISABLED);
	shape_add(&shape, title, title[0] + 1u);
	shape_add(&shape, &enabled, sizeof(enabled));
	for (unsigned i = 0; i < menu->count; ++i) {
		const struct iigs_menu_item *item = &menu->items[i];
		iigs_menu_string(managers, &item->name, names[i]);
		const uint8_t look[] = {(uint8_t)item->mark, (uint8_t)item->style, item->key, item->flag & (MENU_DISABLED | ITEM_LINE)};
		shape_add(&shape, names[i], names[i][0] + 1u);
		shape_add(&shape, look, sizeof(look));
	}
	if (shape.failed || shape.size != menu->shown_size || memcmp(shape.bytes, menu->shown, shape.size)) {
		build(menu, title, names, enabled);
		free(menu->shown);
		menu->shown = shape.failed ? NULL : shape.bytes;
		menu->shown_size = shape.failed ? 0 : shape.size;
		if (shape.failed)
			free(shape.bytes);
	} else {
		free(shape.bytes);
	}
	free(names);
}

short iigs_menu_title_width(struct iigs_managers *managers, struct iigs_menu *menu)
{
	uint8_t title[256];
	CGrafPtr old, port = CreateNewPort();
	if (!port)
		return 0;
	GetPort(&old);
	SetPort(port);
	/* A new port has the system font, which the bar uses. */
	short width = iigs_menu_title(managers, menu, title) ? StringWidth(title) : 0;
	SetPort(old);
	DisposePort(port);
	return width;
}

/* The text of a title is at its left end, and the next title begins where its width ends (page 13-20). All the room between titles comes
 * from the spaces in them (Technical Note 5), while Darling's bar adds room of its own unless it is told the widths.
 */
static void place_titles(struct iigs_managers *managers, struct iigs_menu_bar *bar)
{
	const uint8_t *record = bar ? iigs_menu_record(managers, bar->handle, BAR_MENUS) : NULL;
	if (!record)
		return;
	_HIClassicScreenSetMenuBarStart(record[BAR_START]);
	for (unsigned i = 0; i < bar->count; ++i) {
		unsigned width = iigs_menu_field(managers, bar->menus[i], MENU_TITLE_WIDTH);
		if (!width)
			width = (unsigned)iigs_menu_title_width(managers, bar->menus[i]);
		_HIClassicScreenSetMenuTitleWidth(bar->menus[i]->host, (SInt16)(width > 640 ? 640 : width));
	}
}

/* Darling's bar has the menus of the System bar in their order. It is made anew only when they are not the ones that are there. */
void iigs_menu_bar_show(struct iigs_managers *managers)
{
	struct iigs_menu_bar *bar = managers->menus.system;
	unsigned count = bar ? bar->count : 0;
	bool same = false;
	MenuRef root = AcquireRootMenu();
	if (root) {
		same = CountMenuItems(root) == count;
		for (unsigned i = 0; same && i < count; ++i) {
			MenuRef there = NULL;
			GetMenuItemHierarchicalMenu(root, (MenuItemIndex)(i + 1), &there);
			same = there == bar->menus[i]->host;
		}
		ReleaseMenu(root);
	}
	if (!same) {
		ClearMenuBar();
		for (unsigned i = 0; i < count; ++i)
			InsertMenu(bar->menus[i]->host, 0);
	}
	for (unsigned i = 0; i < count; ++i)
		iigs_menu_show(managers, bar->menus[i]);
	place_titles(managers, bar);
}

static bool in_system_bar(const struct iigs_managers *managers, const struct iigs_menu *menu)
{
	const struct iigs_menu_bar *bar = managers->menus.system;
	for (unsigned i = 0; bar && i < bar->count; ++i)
		if (bar->menus[i] == menu)
			return true;
	return false;
}

/* HiliteMenu. The title also follows a menu that was disabled or enabled before (Technical Note 60). */
void iigs_menu_light(struct iigs_managers *managers, struct iigs_menu *menu, bool light)
{
	uint8_t *record = iigs_menu_record(managers, menu->handle, MENU_SIZE);
	if (!record)
		return;
	record[MENU_FLAG] = (uint8_t)(light ? record[MENU_FLAG] | MENU_SELECTED : record[MENU_FLAG] & ~MENU_SELECTED);
	if (!in_system_bar(managers, menu) || managers->menus.hidden)
		return;
	iigs_menu_bar_show(managers);
	if (light) {
		HiliteMenu(GetMenuID(menu->host));
		managers->menus.lit = menu;
		return;
	}
	if (managers->menus.lit == menu) {
		HiliteMenu(0);
		managers->menus.lit = NULL;
	}
	DrawMenuBar();
}

#pragma mark Choosing

static uint32_t choice_of(struct iigs_managers *managers, struct iigs_menu *menu, const struct iigs_menu_item *item)
{
	return (uint32_t)iigs_menu_field(managers, menu, MENU_ID) << 16 | item->id;
}

/* The item at a place in one of Darling's menus */
static const struct iigs_menu_item *item_at(const struct iigs_menu *menu, unsigned place)
{
	return place && place <= menu->place_count && menu->places[place - 1] != IIGS_MENU_LINE ? &menu->items[menu->places[place - 1]] : NULL;
}

uint32_t iigs_menu_select(struct iigs_managers *managers, struct iigs_menu_bar *bar, Point where)
{
	managers->menus.current = bar;
	/* GUESS: the bar of a window is not on the screen, so there is nothing to choose from it. */
	if (bar != managers->menus.system || managers->menus.hidden)
		return 0;
	iigs_menu_bar_show(managers);
	iigs_event_before_tracking(managers, where);
	uint32_t choice = (uint32_t)MenuSelect(where);
	bool dimmed = !(choice >> 16) && managers->menus.global & 1;
	if (dimmed)
		choice = (uint32_t)MenuChoice();
	for (unsigned i = 0; choice && i < bar->count; ++i) {
		struct iigs_menu *menu = bar->menus[i];
		const struct iigs_menu_item *item = item_at(menu, choice & 0xffff);
		if (GetMenuID(menu->host) != (short)(choice >> 16) || !item)
			continue;
		if (dimmed)
			return (uint32_t)item->id << 16;
		iigs_menu_light(managers, menu, true);
		return choice_of(managers, menu, item);
	}
	return 0;
}

/* MenuKey makes a small letter a capital before it compares (page 13-62). The template has both keys, so they are compared as they are too. */
static bool has_key(const struct iigs_menu_item *item, uint8_t key)
{
	uint8_t capital = key >= 'a' && key <= 'z' ? (uint8_t)(key - 'a' + 'A') : key;
	return (item->key && (item->key == key || item->key == capital)) ||
		(item->other_key && (item->other_key == key || item->other_key == capital));
}

/* GUESS: the program may put the flags of the event over the key, as the manual advises, or leave them where GetNextEvent has put them, as its
 * example does. The Apple key has the same bit in both.
 */
static bool is_menu_key(const struct iigs_event *event)
{
	return (uint8_t)event->message && (event->message | event->modifiers) & cmdKey;
}

/* The first item that has a key and can be chosen or not, as wanted */
static const struct iigs_menu_item *find_key(struct iigs_managers *managers, const struct iigs_menu *menu, uint8_t key, bool enabled)
{
	const bool disabled = (iigs_menu_field(managers, menu, MENU_FLAG) & MENU_DISABLED) != 0;
	for (unsigned i = 0; i < menu->count; ++i)
		if (has_key(&menu->items[i], key) && (!disabled && !(menu->items[i].flag & MENU_DISABLED)) == enabled)
			return &menu->items[i];
	return NULL;
}

const struct iigs_menu_item *iigs_menu_item_of_key(struct iigs_managers *managers, const struct iigs_menu *menu, const struct iigs_event *event)
{
	return is_menu_key(event) ? find_key(managers, menu, (uint8_t)event->message, true) : NULL;
}

uint32_t iigs_menu_key(struct iigs_managers *managers, struct iigs_menu_bar *bar, const struct iigs_event *event)
{
	managers->menus.current = bar;
	if (!is_menu_key(event))
		return 0;
	for (unsigned i = 0; i < bar->count; ++i) {
		struct iigs_menu *menu = bar->menus[i];
		const struct iigs_menu_item *item = iigs_menu_item_of_key(managers, menu, event);
		if (item) {
			iigs_menu_light(managers, menu, true);
			return choice_of(managers, menu, item);
		}
	}
	for (unsigned i = 0; i < bar->count && managers->menus.global & 1; ++i) {
		const struct iigs_menu_item *item = find_key(managers, bar->menus[i], (uint8_t)event->message, false);
		if (item)
			return (uint32_t)item->id << 16;
	}
	return 0;
}

uint16_t iigs_menu_pop_up(struct iigs_managers *managers, struct iigs_menu *menu, Point where, uint16_t selection)
{
	unsigned place = 0;
	iigs_menu_show(managers, menu);
	for (unsigned i = 1; i <= menu->place_count; ++i) {
		const struct iigs_menu_item *item = item_at(menu, i);
		if (item && item->id == selection)
			place = i;
	}
	bool there = GetMenuHandle(GetMenuID(menu->host)) == menu->host;
	if (!there)
		InsertMenu(menu->host, kInsertHierarchicalMenu);
	uint32_t choice = (uint32_t)PopUpMenuSelect(menu->host, where.v, where.h, (MenuItemIndex)place);
	if (!there)
		DeleteMenu(GetMenuID(menu->host));
	const struct iigs_menu_item *item = choice >> 16 ? item_at(menu, choice & 0xffff) : NULL;
	return item ? item->id : 0;
}
