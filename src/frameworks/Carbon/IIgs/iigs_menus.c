// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Menu Manager ($0F; Toolbox Reference 1, chapter 13, and 3, chapter 37). The records of menus and bars are in the program's memory with
// the fields that the manual gives. The items, whose layout it leaves open, are kept here.
#include "iigs_menus.h"
#include "iigs_handlers.h"
#include "iigs_windows.h"

#include <stdlib.h>
#include <string.h>

enum { TYPE_STRING = 0x8006, TYPE_MENU_BAR = 0x8008, TYPE_MENU = 0x8009, TYPE_MENU_ITEM = 0x800a }; /* of resources */
enum { MENU_TEMPLATE = 10, ITEM_TEMPLATE = 14, BAR_TEMPLATE = 4, LONGEST_LINE = 1024, CHECK_MARK = 0x12 };
enum { NO_QUICKDRAW = 0x0403 };

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

#pragma mark Strings

/* A string in a handle has no length byte: the size of the block says it (volume 3, page 37-17). One of a resource has (rPString). */
void iigs_menu_string(struct iigs_managers *managers, const struct iigs_menu_text *text, uint8_t string[256])
{
	uint32_t address, size;
	string[0] = 0;
	if (text->loaded) {
		memcpy(string, text->loaded, text->loaded[0] + 1u);
	} else if (text->kind == IIGS_BY_POINTER && text->reference) {
		uint8_t length;
		if (iigs_guest_read(managers->memory, text->reference & 0xffffff, &length, 1) &&
			iigs_guest_read(managers->memory, (text->reference & 0xffffff) + 1, string + 1, length))
			string[0] = length;
	} else if (text->kind == IIGS_BY_HANDLE && iigs_guest_block(managers->qd, text->reference, &address, &size)) {
		size = size > 255 ? 255 : size;
		if (iigs_guest_read(managers->memory, address, string + 1, size))
			string[0] = (uint8_t)size;
	}
}

static void drop_text(struct iigs_managers *managers, struct iigs_menu_text *text)
{
	free(text->loaded);
	if (text->owned)
		iigs_mm_dispose(managers->mm, text->reference);
	*text = (struct iigs_menu_text){0};
}

/* A routine of the program can run while a resource is loaded, so it is done before anything else of the call. */
static uint16_t new_text(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint32_t reference,
	struct iigs_menu_text *text)
{
	uint32_t address, size;
	*text = (struct iigs_menu_text){.kind = kind, .reference = reference};
	if (kind != IIGS_BY_RESOURCE)
		return 0;
	uint16_t error = iigs_reference(call, managers, kind, TYPE_STRING, reference, &address, &size);
	if (error)
		return error;
	uint8_t length = managers->memory->ram[address];
	if (!(text->loaded = calloc(1, length + 1u)))
		return IIGS_MM_MEMORY;
	if (length < size && iigs_guest_read(managers->memory, address, text->loaded, length + 1u))
		return 0;
	text->loaded[0] = 0;
	return 0;
}

static uint16_t own_text(struct iigs_managers *managers, const uint8_t *bytes, unsigned length, struct iigs_menu_text *text)
{
	uint32_t handle, address, size;
	*text = (struct iigs_menu_text){0};
	uint16_t error = iigs_mm_allocate(managers->mm, length, managers->menus.owner, 0, 0, &handle);
	if (error)
		return error;
	*text = (struct iigs_menu_text){.kind = IIGS_BY_HANDLE, .reference = handle, .owned = true};
	if (length && iigs_guest_block(managers->qd, handle, &address, &size))
		iigs_guest_write(managers->memory, address, bytes, length);
	return 0;
}

#pragma mark Records

uint8_t *iigs_menu_record(struct iigs_managers *managers, uint32_t handle, uint32_t need)
{
	uint32_t address, size;
	return iigs_guest_block(managers->qd, handle, &address, &size) && size >= need ? managers->memory->ram + address : NULL;
}

uint16_t iigs_menu_field(struct iigs_managers *managers, const struct iigs_menu *menu, unsigned field)
{
	const uint8_t *record = iigs_menu_record(managers, menu->handle, MENU_SIZE);
	return record ? (uint16_t)iigs_read(record + field, 2) : 0;
}

static void put_field(struct iigs_managers *managers, const struct iigs_menu *menu, unsigned field, uint32_t value)
{
	uint8_t *record = iigs_menu_record(managers, menu->handle, MENU_SIZE);
	if (record)
		iigs_write(record + field, field == MENU_TITLE ? 4 : 2, value);
}

static uint16_t put_menus(struct iigs_managers *managers, struct iigs_menu_bar *bar)
{
	if (bar->control)
		return 0;
	uint32_t need = BAR_MENUS + 4 * (bar->count + 1);
	uint16_t error = iigs_resize(managers->qd, bar->handle, need);
	uint8_t *record = iigs_menu_record(managers, bar->handle, need);
	if (error || !record)
		return error ? error : IIGS_MM_MEMORY;
	for (unsigned i = 0; i <= bar->count; ++i)
		iigs_write(record + BAR_MENUS + 4 * i, 4, i < bar->count ? bar->menus[i]->handle : 0);
	return 0;
}

static struct iigs_menu *menu_at(struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_menu *menu = managers->menus.list;
	while (menu && menu->handle != handle)
		menu = menu->next;
	return menu;
}

/* The menu of the current bar that has a number; 0 is the first one. */
static struct iigs_menu *menu_of(struct iigs_managers *managers, uint16_t id)
{
	struct iigs_menu_bar *bar = managers->menus.current;
	for (unsigned i = 0; bar && i < bar->count; ++i)
		if (!id || iigs_menu_field(managers, bar->menus[i], MENU_ID) == id)
			return bar->menus[i];
	return NULL;
}

/* The item of the current bar that has a number */
static struct iigs_menu_item *item_of(struct iigs_managers *managers, uint16_t id, struct iigs_menu **owner)
{
	struct iigs_menu_bar *bar = managers->menus.current;
	for (unsigned i = 0; bar && i < bar->count; ++i)
		for (unsigned k = 0; k < bar->menus[i]->count; ++k)
			if (bar->menus[i]->items[k].id == id) {
				*owner = bar->menus[i];
				return &bar->menus[i]->items[k];
			}
	return NULL;
}

static struct iigs_menu_bar *bar_at(struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_menu_bar *bar = managers->menus.bars;
	if (!handle)
		return managers->menus.system;
	while (bar && bar->handle != handle)
		bar = bar->next;
	return bar;
}

/* The menu owns the item's text after that, also when there is no memory for the item. */
static bool insert_item(struct iigs_managers *managers, struct iigs_menu *menu, unsigned at, struct iigs_menu_item *item)
{
	if (menu->count == menu->capacity) {
		unsigned capacity = menu->capacity ? 2 * menu->capacity : 16;
		struct iigs_menu_item *items = menu->count < ITEMS_MOST ? realloc(menu->items, capacity * sizeof(*items)) : NULL;
		if (!items) {
			drop_text(managers, &item->name);
			return false;
		}
		menu->items = items;
		menu->capacity = capacity;
	}
	memmove(menu->items + at + 1, menu->items + at, (menu->count - at) * sizeof(*item));
	menu->items[at] = *item;
	++menu->count;
	return true;
}

static void remove_item(struct iigs_managers *managers, struct iigs_menu *menu, unsigned at)
{
	drop_text(managers, &menu->items[at].name);
	memmove(menu->items + at, menu->items + at + 1, (--menu->count - at) * sizeof(*menu->items));
}

/* Where an item or a menu goes that is inserted after the one with a number: 0 is the front. GUESS: after one that is not there means at the
 * end, as $FFFF does for an item.
 */
static unsigned after_item(const struct iigs_menu *menu, uint16_t after)
{
	unsigned at = 0;
	while (after && at < menu->count && menu->items[at].id != after)
		++at;
	return after && at < menu->count ? at + 1 : at;
}

static unsigned after_menu(struct iigs_managers *managers, const struct iigs_menu_bar *bar, uint16_t after)
{
	unsigned at = 0;
	while (after && at < bar->count && iigs_menu_field(managers, bar->menus[at], MENU_ID) != after)
		++at;
	return after && at < bar->count ? at + 1 : at;
}

static uint16_t allocate(struct iigs_managers *managers, uint32_t size, uint32_t *handle)
{
	uint16_t error = iigs_mm_allocate(managers->mm, size, managers->menus.owner, IIGS_MM_NO_CROSS, 0, handle);
	uint8_t *record = error ? NULL : iigs_menu_record(managers, *handle, size);
	if (record)
		memset(record, 0, size);
	return error ? error : record ? 0 : IIGS_MM_MEMORY;
}

static void free_menu(struct iigs_managers *managers, struct iigs_menu *menu)
{
	while (menu->count)
		remove_item(managers, menu, menu->count - 1);
	drop_text(managers, &menu->title);
	if (menu->host) {
		DeleteMenu(GetMenuID(menu->host));
		DisposeMenu(menu->host);
	}
	if (menu->handle)
		iigs_mm_dispose(managers->mm, menu->handle);
	free(menu->items);
	free(menu->shown);
	free(menu->places);
	free(menu);
}

static void take_menu(struct iigs_managers *managers, struct iigs_menu_bar *bar, const struct iigs_menu *menu)
{
	for (unsigned i = 0; i < bar->count; ++i)
		if (bar->menus[i] == menu) {
			memmove(bar->menus + i, bar->menus + i + 1, (--bar->count - i) * sizeof(*bar->menus));
			put_menus(managers, bar);
			return;
		}
}

static void drop_menu(struct iigs_managers *managers, struct iigs_menu *menu)
{
	struct iigs_menu **link = &managers->menus.list;
	for (struct iigs_menu_bar *bar = managers->menus.bars; bar; bar = bar->next)
		take_menu(managers, bar, menu);
	while (*link != menu)
		link = &(*link)->next;
	*link = menu->next;
	if (managers->menus.lit == menu)
		managers->menus.lit = NULL;
	free_menu(managers, menu);
}

/* A menu that has its items and its title gets its record and is one of the manager's. It is gone when there is an error. */
static uint16_t add_menu(struct iigs_managers *managers, struct iigs_menu *menu, uint16_t id, uint16_t flag)
{
	uint16_t error = managers->menus.started ? allocate(managers, MENU_SIZE, &menu->handle) : IIGS_MM_MEMORY;
	if (!error && !(menu->host = NewMenu(managers->menus.next_id, (ConstStr255Param)"")))
		error = IIGS_MM_MEMORY;
	if (error) {
		free_menu(managers, menu);
		return error;
	}
	/* Numbers above those that the Macintosh gives to submenus; they come round after thirty thousand. */
	managers->menus.next_id = (short)(managers->menus.next_id == 32000 ? 1000 : managers->menus.next_id + 1);
	put_field(managers, menu, MENU_ID, id);
	put_field(managers, menu, MENU_FLAG, flag);
	put_field(managers, menu, MENU_ITEMS, menu->count);
	put_field(managers, menu, MENU_TITLE, menu->title.reference);
	menu->next = managers->menus.list;
	managers->menus.list = menu;
	return 0;
}

#pragma mark Menu lists

static bool line_end(uint8_t c)
{
	return c == 0 || c == '\r';
}

/* One line of a menu list: a mark, a character that becomes the length of the text, the text, and codes after a backslash. size says how much
 * can be read. Returns the length of the line with its end, or 0 when it has none.
 */
static uint32_t parse_line(const uint8_t *bytes, uint32_t size, struct iigs_menu_item *item, unsigned *length)
{
	uint32_t i = 2;
	*item = (struct iigs_menu_item){.flag = MENU_XOR};
	while (i < size && !line_end(bytes[i]) && bytes[i] != '\\')
		++i;
	if (i >= size)
		return 0;
	*length = i - 2 > 255 ? 255 : i - 2;
	while (i < size && !line_end(bytes[i])) {
		uint8_t code = bytes[i++];
		if (i >= size)
			return 0;
		switch (code) {
		case '*':
			item->key = line_end(bytes[i]) ? 0 : bytes[i++];
			item->other_key = i >= size || line_end(bytes[i]) ? 0 : bytes[i++];
			break;
		case 'B': item->style |= bold; break;
		case 'I': item->style |= italic; break;
		case 'U': item->style |= underline; break;
		case 'O': item->style |= outline; break;
		case 'S': item->style |= shadow; break;
		case 'C': item->mark = line_end(bytes[i]) ? 0 : bytes[i++]; break;
		case 'D': item->flag |= MENU_DISABLED; break;
		case 'V': item->flag |= ITEM_LINE; break;
		case 'X': item->flag &= (uint16_t)~MENU_XOR; break;
		case 'H':
			/* The two bytes of the number can be those of the end of a line. */
			if (i + 1 >= size)
				return 0;
			item->id = (uint16_t)iigs_read(bytes + i, 2);
			i += 2;
			break;
		case 'N':
			for (item->id = 0; i < size && bytes[i] >= '0' && bytes[i] <= '9'; ++i)
				item->id = (uint16_t)(item->id * 10 + bytes[i] - '0');
			break;
		}
	}
	return i < size ? i + 1 : 0;
}

/* The line at an address. Its second byte becomes the length, so that the text is a Pascal string where it is. */
static uint32_t read_line(struct iigs_managers *managers, uint32_t address, struct iigs_menu_item *item)
{
	uint32_t size = LONGEST_LINE;
	unsigned length;
	address &= 0xffffff;
	while (size > 2 && !iigs_guest_range(managers->memory, address, size, true))
		size /= 2;
	if (!iigs_guest_range(managers->memory, address, size, true))
		return 0;
	uint32_t used = parse_line(managers->memory->ram + address, size, item, &length);
	if (!used)
		return 0;
	const uint8_t byte = (uint8_t)length;
	iigs_guest_write(managers->memory, address + 1, &byte, 1);
	item->name = (struct iigs_menu_text){.kind = IIGS_BY_POINTER, .reference = address + 1};
	return used;
}

/* Whether the list goes on with an item. The items end with a line that begins with another character than the first one's, and there is none at
 * all when that begins with the end of a line (volume 3, page 37-4). GUESS: a character alone in its line ends the list even there. The byte
 * after it is not the end of the line when the list was read before and it is the length of the text.
 */
static bool more_items(struct iigs_managers *managers, uint32_t address, uint8_t *mark)
{
	uint8_t bytes[2];
	struct iigs_menu_item item;
	unsigned length = 0;
	if (!iigs_guest_read(managers->memory, address, bytes, 2) || line_end(bytes[0]) || (*mark && bytes[0] != *mark))
		return false;
	*mark = bytes[0];
	if (!line_end(bytes[1]))
		return true;
	return iigs_guest_range(managers->memory, address, 260, false) && parse_line(managers->memory->ram + address, 260, &item, &length) &&
		length == bytes[1] && (length || managers->memory->ram[address + 2] == '\\');
}

static uint16_t menu_from_list(struct iigs_managers *managers, uint32_t address, struct iigs_menu **made)
{
	struct iigs_menu_item line;
	struct iigs_menu *menu = calloc(1, sizeof(*menu));
	uint8_t mark = 0;
	if (!menu)
		return IIGS_MM_MEMORY;
	address &= 0xffffff;
	uint32_t used = read_line(managers, address, &line);
	if (!used || line_end(managers->memory->ram[address])) {
		free(menu);
		return IIGS_MM_HANDLE;
	}
	const uint16_t id = line.id, flag = line.flag & (MENU_DISABLED | MENU_XOR);
	const uint8_t title_mark = managers->memory->ram[address];
	menu->title = line.name;
	for (address += used; more_items(managers, address, &mark) && mark != title_mark; address += used)
		if (!(used = read_line(managers, address, &line)) || !insert_item(managers, menu, menu->count, &line)) {
			free_menu(managers, menu);
			return IIGS_MM_HANDLE;
		}
	*made = menu;
	return add_menu(managers, menu, id, flag);
}

#pragma mark Templates

/* Copies the start of a template, and says how long it is. */
static uint16_t read_template(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint16_t type, uint32_t reference,
	void *bytes, uint32_t need, uint32_t *address, uint32_t *size)
{
	uint16_t error = iigs_reference(call, managers, kind, type, reference, address, size);
	if (!error && (*size < need || !iigs_guest_read(managers->memory, *address, bytes, need)))
		error = IIGS_MM_HANDLE;
	return error;
}

/* The references after a template, up to a zero. They are copied because the block can move while what they name is loaded. */
static uint32_t *read_list(struct iigs_managers *managers, uint32_t address, uint32_t size, unsigned most, unsigned *count)
{
	uint32_t *list = calloc(most, sizeof(*list));
	for (*count = 0; list && *count < most && 4 * *count + 4 <= size; ++*count) {
		uint8_t bytes[4];
		if (!iigs_guest_read(managers->memory, address + 4 * *count, bytes, 4) || !(list[*count] = iigs_read(bytes, 4)))
			break;
	}
	return list;
}

static uint16_t item_from_template(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint32_t reference,
	struct iigs_menu_item *item)
{
	uint32_t address, size;
	uint8_t bytes[ITEM_TEMPLATE];
	uint16_t error = read_template(call, managers, kind, TYPE_MENU_ITEM, reference, bytes, sizeof(bytes), &address, &size);
	if (error)
		return error;
	uint16_t flag = (uint16_t)iigs_read(bytes + 8, 2);
	*item = (struct iigs_menu_item){.id = (uint16_t)iigs_read(bytes + 2, 2), .key = bytes[4], .other_key = bytes[5],
		.mark = (uint16_t)iigs_read(bytes + 6, 2), .flag = flag & ITEM_FLAGS,
		.style = (uint16_t)((flag & (bold | italic | underline)) | (flag & 0x800 ? outline : 0) | (flag & 0x1000 ? shadow : 0))};
	error = new_text(call, managers, flag >> 14, iigs_read(bytes + 10, 4), &item->name);
	if (error)
		drop_text(managers, &item->name);
	return error;
}

static uint16_t menu_from_template(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint32_t reference,
	struct iigs_menu **made)
{
	uint32_t address, size;
	uint8_t bytes[MENU_TEMPLATE];
	unsigned count;
	uint16_t error = read_template(call, managers, kind, TYPE_MENU, reference, bytes, sizeof(bytes), &address, &size);
	if (error)
		return error;
	uint32_t *items = read_list(managers, address + MENU_TEMPLATE, size - MENU_TEMPLATE, ITEMS_MOST, &count);
	struct iigs_menu *menu = calloc(1, sizeof(*menu));
	if (!items || !menu) {
		free(items);
		free(menu);
		return IIGS_MM_MEMORY;
	}
	const uint16_t flag = (uint16_t)iigs_read(bytes + 4, 2);
	error = new_text(call, managers, flag >> 14, iigs_read(bytes + 6, 4), &menu->title);
	for (unsigned i = 0; !error && i < count; ++i) {
		struct iigs_menu_item item;
		error = item_from_template(call, managers, flag >> 12 & 3, items[i], &item);
		if (!error && !insert_item(managers, menu, menu->count, &item))
			error = IIGS_MM_MEMORY;
	}
	free(items);
	if (error) {
		free_menu(managers, menu);
		return error;
	}
	*made = menu;
	return add_menu(managers, menu, (uint16_t)iigs_read(bytes + 2, 2), flag);
}

#pragma mark Bars

static uint16_t new_bar(struct iigs_managers *managers, uint32_t window, struct iigs_menu_bar **made)
{
	struct iigs_menu_bar *bar = calloc(1, sizeof(*bar));
	if (!bar)
		return IIGS_MM_MEMORY;
	uint16_t error = allocate(managers, BAR_MENUS + 4, &bar->handle);
	if (error) {
		free(bar);
		return error;
	}
	bool wide = (managers->qd->master_scb & IIGS_SCB_640) != 0;
	uint8_t *record = iigs_menu_record(managers, bar->handle, BAR_MENUS + 4);
	const Rect rect = {0, 0, BAR_HEIGHT, wide ? 640 : 320};
	/* Bit 31 marks the bar of a window (volume 3, page 37-4), where the place of the first title is too. */
	iigs_write(record + BAR_OWNER, 4, window ? window | 0x80000000u : 0);
	iigs_pack_rect(record + BAR_RECT, &rect);
	record[BAR_START] = wide ? 10 : 5;
	iigs_write(record + BAR_PROC, 4, 0x0a000000);
	iigs_write(record + BAR_COLOR, 4, managers->menus.colors);
	bar->next = managers->menus.bars;
	managers->menus.bars = bar;
	*made = bar;
	return 0;
}

static uint16_t insert_menu(struct iigs_managers *managers, struct iigs_menu_bar *bar, struct iigs_menu *menu, unsigned at)
{
	for (unsigned i = 0; i < bar->count; ++i)
		if (bar->menus[i] == menu)
			return 0;
	/* The record of a control has no room for a second menu. */
	if (bar->count == MENUS_MOST || bar->control)
		return IIGS_MM_MEMORY;
	memmove(bar->menus + at + 1, bar->menus + at, (bar->count - at) * sizeof(*bar->menus));
	bar->menus[at] = menu;
	++bar->count;
	return put_menus(managers, bar);
}

/* NewMenuBar2. A menu that cannot be made is left out. */
static uint16_t bar_from_template(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu_bar *bar;
	uint32_t address, size;
	uint8_t bytes[BAR_TEMPLATE];
	unsigned count;
	if (!managers->menus.started || read_template(call, managers, (uint16_t)call->arguments[0], TYPE_MENU_BAR, call->arguments[1], bytes,
		sizeof(bytes), &address, &size))
		return 0;
	uint32_t *menus = read_list(managers, address + BAR_TEMPLATE, size - BAR_TEMPLATE, MENUS_MOST, &count);
	/* They are kept by their handles: the program can dispose of one while the next is loaded. */
	for (unsigned i = 0; menus && i < count; ++i) {
		struct iigs_menu *menu;
		menus[i] = menu_from_template(call, managers, (unsigned)iigs_read(bytes + 2, 2) >> 14, menus[i], &menu) ? 0 : menu->handle;
	}
	if (menus && managers->menus.started && !new_bar(managers, call->arguments[2], &bar)) {
		for (unsigned i = 0; i < count; ++i) {
			struct iigs_menu *menu = menus[i] ? menu_at(managers, menus[i]) : NULL;
			if (menu)
				insert_menu(managers, bar, menu, bar->count);
		}
		call->value = bar->handle;
	}
	free(menus);
	return 0;
}

struct iigs_menu *iigs_menu_of_control(struct iigs_managers *managers, uint32_t control)
{
	const struct iigs_menu_bar *bar = control ? bar_at(managers, control) : NULL;
	return bar && bar->control && bar->count ? bar->menus[0] : NULL;
}

uint16_t iigs_menu_of_control_new(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t control, unsigned kind, bool text,
	uint32_t reference)
{
	struct iigs_menu *menu;
	uint16_t error = text ? menu_from_list(managers, reference, &menu) : menu_from_template(call, managers, kind, reference, &menu);
	if (error)
		return error;
	struct iigs_menu_bar *bar = calloc(1, sizeof(*bar));
	if (!bar) {
		drop_menu(managers, menu);
		return IIGS_MM_MEMORY;
	}
	*bar = (struct iigs_menu_bar){.next = managers->menus.bars, .handle = control, .menus = {menu}, .count = 1, .control = true};
	managers->menus.bars = bar;
	return 0;
}

void iigs_menu_of_control_close(struct iigs_managers *managers, uint32_t control)
{
	struct iigs_menu_bar **link = &managers->menus.bars;
	while (*link && ((*link)->handle != control || !(*link)->control))
		link = &(*link)->next;
	struct iigs_menu_bar *bar = *link;
	if (!bar)
		return;
	if (bar->count)
		drop_menu(managers, bar->menus[0]);
	if (managers->menus.current == bar)
		managers->menus.current = managers->menus.system;
	*link = bar->next;
	free(bar);
}

static uint16_t change_bar(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu_bar *bar = managers->menus.current;
	struct iigs_menu *menu;
	if (!bar)
		return 0;
	switch (function(call)) {
	case 0x0d: /* InsertMenu */
		menu = menu_at(managers, call->arguments[0]);
		return menu ? insert_menu(managers, bar, menu, after_menu(managers, bar, (uint16_t)call->arguments[1])) : 0;
	case 0x0e: /* DeleteMenu */
		if ((menu = menu_of(managers, (uint16_t)call->arguments[0])))
			take_menu(managers, bar, menu);
		return 0;
	default: /* DisposeMenu */
		if ((menu = menu_at(managers, call->arguments[0])))
			drop_menu(managers, menu);
		return 0;
	}
}

/* 0 works a size out, $FFFF only when there is none yet (volume 3, page 37-3). */
static void menu_size(struct iigs_managers *managers, struct iigs_menu *menu, uint16_t width, uint16_t height)
{
	if (width == 0xffff)
		width = iigs_menu_field(managers, menu, MENU_WIDTH);
	if (height == 0xffff)
		height = iigs_menu_field(managers, menu, MENU_HEIGHT);
	if (!width || !height) {
		iigs_menu_show(managers, menu);
		CalcMenuSize(menu->host);
	}
	put_field(managers, menu, MENU_WIDTH, width ? width : (uint16_t)GetMenuWidth(menu->host));
	put_field(managers, menu, MENU_HEIGHT, height ? height : (uint16_t)GetMenuHeight(menu->host));
}

/* FixMenuBar */
static uint16_t fix_bar(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu_bar *bar = managers->menus.current;
	if (!bar)
		return 0;
	/* GUESS: the height is the one that Darling's bar has, whatever the font, because the program puts its windows under it. */
	short height = bar == managers->menus.system ? GetMBarHeight() : 0;
	call->value = height > 0 ? (uint16_t)height : BAR_HEIGHT;
	for (unsigned i = 0; i < bar->count; ++i) {
		menu_size(managers, bar->menus[i], 0xffff, 0xffff);
		if (!iigs_menu_field(managers, bar->menus[i], MENU_TITLE_WIDTH))
			put_field(managers, bar->menus[i], MENU_TITLE_WIDTH, (uint16_t)iigs_menu_title_width(managers, bar->menus[i]));
	}
	uint8_t *record = bar->control ? NULL : iigs_menu_record(managers, bar->handle, BAR_MENUS);
	if (record)
		iigs_write(record + BAR_RECT + 4, 2, iigs_read(record + BAR_RECT, 2) + call->value);
	return 0;
}

/* The calls that draw. Only the System bar is on the screen. */
static uint16_t draw_bar(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu_bar *bar = managers->menus.system;
	uint8_t *record = bar ? iigs_menu_record(managers, bar->handle, BAR_MENUS) : NULL;
	if (!record)
		return 0;
	switch (function(call)) {
	case 0x0c: /* FlashMenuBar */
		if (!managers->menus.hidden && bar == managers->menus.current)
			FlashMenuBar(0);
		return 0;
	case 0x45: /* HideMenuBar */
		if (managers->menus.hidden)
			return 0;
		record[BAR_FLAG] |= BAR_INVISIBLE;
		iigs_windows_menu_bar(managers, false);
		managers->menus.hidden = true;
		HideMenuBar();
		return 0;
	case 0x46: /* ShowMenuBar */
		record[BAR_FLAG] &= (uint8_t)~BAR_INVISIBLE;
		if (managers->menus.hidden) {
			ShowMenuBar();
			iigs_windows_menu_bar(managers, true);
			managers->menus.hidden = false;
		}
		break;
	default: /* DrawMenuBar, and MenuNewRes, which draws the System bar whatever bar is the current one */
		if (managers->menus.hidden || (function(call) == 0x2a && bar != managers->menus.current))
			return 0;
	}
	iigs_menu_bar_show(managers);
	DrawMenuBar();
	return 0;
}

static uint16_t bars(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu_bar *bar = managers->menus.current;
	uint8_t *record = bar && !bar->control ? iigs_menu_record(managers, bar->handle, BAR_MENUS) : NULL;
	uint8_t *colors = managers->memory->ram + managers->menus.colors;
	if (!managers->menus.started)
		return 0;
	switch (function(call)) {
	case 0x0a: /* GetMenuBar */
		call->value = bar ? bar->handle : 0;
		break;
	case 0x0b: /* MenuRefresh: Darling puts back what was under a menu. */
	case 0x2f: /* InitPalette: the logo is not drawn with the colors of its own lines. */
		break;
	case 0x11: /* GetSysBar */
		call->value = managers->menus.system ? managers->menus.system->handle : 0;
		break;
	case 0x12: /* SetSysBar. It does not make the bar the current one (volume 3, page 37-2). */
		bar = bar_at(managers, call->arguments[0]);
		if (bar && !bar->control)
			managers->menus.system = bar;
		break;
	case 0x15: /* NewMenuBar */
		call->value = new_bar(managers, call->arguments[0], &bar) ? 0 : bar->handle;
		break;
	case 0x17: /* SetBarColors. A negative value leaves its color. */
		for (unsigned i = 0; i < 3; ++i)
			if (!(call->arguments[i] & 0x8000))
				iigs_write(colors + 2 * i, 2, call->arguments[i]);
		break;
	case 0x18: /* GetBarColors */
		call->value = colors[0] | (uint32_t)colors[2] << 8 | (uint32_t)(colors[4] & 0xf0) << 16;
		break;
	case 0x19: /* SetMTitleStart */
		if (record)
			record[BAR_START] = (uint8_t)(call->arguments[0] & 0x7f);
		break;
	case 0x1a: /* GetMTitleStart */
		call->value = record ? record[BAR_START] : 0;
		break;
	case 0x1b: /* GetMenuMgrPort */
		call->value = managers->menus.port;
		break;
	case 0x23: /* MenuGlobal */
		if (call->arguments[0] & 0x8000)
			managers->menus.global &= (uint16_t)call->arguments[0];
		else
			managers->menus.global |= (uint16_t)call->arguments[0];
		call->value = managers->menus.global;
		break;
	case 0x28: /* SetMItemBlink. GUESS: no more than the three times that the Macintosh's Control Panel offers. */
		SetMenuFlashCount((short)(call->arguments[0] > 3 ? 3 : call->arguments[0]));
		break;
	case 0x39: /* SetMenuBar */
		if ((bar = bar_at(managers, call->arguments[0])))
			managers->menus.current = bar;
		break;
	}
	return 0;
}

#pragma mark Menus and items

static uint16_t make_menu(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu *menu;
	if (!managers->menus.started)
		return 0;
	uint16_t error = function(call) == 0x2d ? menu_from_list(managers, call->arguments[0], &menu)
		: menu_from_template(call, managers, (uint16_t)call->arguments[0], call->arguments[1], &menu);
	/* The manual has no error for it: the handle is 0 then. */
	call->value = error ? 0 : menu->handle;
	return 0;
}

/* The values that take bits away have all others set, so they are masks; the rest sets bits (tables 13-8 and 13-9). */
static uint16_t new_flag(uint16_t flag, uint16_t value)
{
	return value & 0xff00 ? flag & value : flag | value;
}

static uint16_t menu_values(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	const unsigned number = function(call);
	/* The number of the menu is the last parameter of all of these. */
	const uint16_t id = (uint16_t)call->arguments[call->report->call->parameter_count - 1], value = (uint16_t)call->arguments[0];
	struct iigs_menu_text title = {0};
	if (number == 0x21 || number == 0x40) {
		if (new_text(call, managers, number == 0x40 ? value : IIGS_BY_POINTER, call->arguments[number == 0x40], &title)) {
			drop_text(managers, &title);
			return 0;
		}
	}
	struct iigs_menu *menu = menu_of(managers, id);
	if (!menu) {
		drop_text(managers, &title);
		return 0;
	}
	switch (number) {
	case 0x14: call->value = menu->count; break;                                       /* CountMItems */
	case 0x16: call->value = menu->handle; break;                                      /* GetMHandle */
	case 0x1c: menu_size(managers, menu, value, (uint16_t)call->arguments[1]); break;  /* CalcMenuSize */
	case 0x1d: put_field(managers, menu, MENU_TITLE_WIDTH, value); break;              /* SetMTitleWidth */
	case 0x1e: call->value = iigs_menu_field(managers, menu, MENU_TITLE_WIDTH); break; /* GetMTitleWidth */
	case 0x1f: /* SetMenuFlag */
		put_field(managers, menu, MENU_FLAG, new_flag(iigs_menu_field(managers, menu, MENU_FLAG), value));
		break;
	case 0x20: call->value = iigs_menu_field(managers, menu, MENU_FLAG); break; /* GetMenuFlag */
	case 0x21: /* SetMenuTitle */
	case 0x40: /* SetMenuTitle2 */
		drop_text(managers, &menu->title);
		menu->title = title;
		put_field(managers, menu, MENU_TITLE, title.reference);
		break;
	case 0x22: { /* GetMenuTitle */
		const uint8_t *record = iigs_menu_record(managers, menu->handle, MENU_SIZE);
		call->value = record ? iigs_read(record + MENU_TITLE, 4) : 0;
		break;
	}
	case 0x2c: iigs_menu_light(managers, menu, value != 0); break; /* HiliteMenu */
	case 0x37: put_field(managers, menu, MENU_ID, value); break;   /* SetMenuID */
	}
	return 0;
}

/* InsertMItem and InsertMItem2 */
static uint16_t add_item(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	const bool template = function(call) == 0x3f;
	const uint32_t reference = call->arguments[template];
	struct iigs_menu_item item;
	if (!managers->menus.started || (template ? item_from_template(call, managers, (uint16_t)call->arguments[0], reference, &item) != 0
		: !read_line(managers, reference, &item)))
		return 0;
	struct iigs_menu *menu = menu_of(managers, (uint16_t)call->arguments[2 + template]);
	if (!menu) {
		drop_text(managers, &item.name);
		return 0;
	}
	uint16_t error = insert_item(managers, menu, after_item(menu, (uint16_t)call->arguments[1 + template]), &item) ? 0 : IIGS_MM_MEMORY;
	put_field(managers, menu, MENU_ITEMS, menu->count);
	return error;
}

/* The calls that give an item another text, or make it another item altogether */
static uint16_t rename_item(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	const unsigned number = function(call);
	const uint16_t kind = (uint16_t)call->arguments[0];
	struct iigs_menu_item changed = {0};
	struct iigs_menu *menu;
	bool good;
	switch (number) {
	case 0x24: good = read_line(managers, call->arguments[0], &changed) != 0; break;                                /* SetMItem */
	case 0x3a: good = !new_text(call, managers, IIGS_BY_POINTER, call->arguments[0], &changed.name); break;         /* SetMItemName */
	case 0x41: good = !item_from_template(call, managers, kind, call->arguments[1], &changed); break;               /* SetMItem2 */
	default: good = !new_text(call, managers, kind, call->arguments[1], &changed.name);                             /* SetMItemName2 */
	}
	struct iigs_menu_item *item = item_of(managers, (uint16_t)call->arguments[call->report->call->parameter_count - 1], &menu);
	if (!good || !item) {
		drop_text(managers, &changed.name);
		return 0;
	}
	drop_text(managers, &item->name);
	if (number == 0x41)
		*item = changed;
	else
		item->name = changed.name;
	return 0;
}

static uint16_t item_values(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu *menu;
	struct iigs_menu_item *item = item_of(managers, (uint16_t)call->arguments[call->report->call->parameter_count - 1], &menu);
	const uint16_t value = (uint16_t)call->arguments[0];
	if (!item)
		return 0;
	switch (function(call)) {
	case 0x10: /* DeleteMItem */
		remove_item(managers, menu, (unsigned)(item - menu->items));
		put_field(managers, menu, MENU_ITEMS, menu->count);
		break;
	case 0x25: call->value = item->name.reference; break;                     /* GetMItem */
	case 0x26: item->flag = new_flag(item->flag, value) & ITEM_FLAGS; break;  /* SetMItemFlag */
	case 0x27: call->value = item->flag; break;                               /* GetMItemFlag */
	case 0x30: item->flag &= (uint16_t)~MENU_DISABLED; break;                 /* EnableMItem */
	case 0x31: item->flag |= MENU_DISABLED; break;                            /* DisableMItem */
	case 0x32: item->mark = value ? CHECK_MARK : 0; break;                    /* CheckMItem */
	case 0x33: item->mark = value; break;                                     /* SetMItemMark */
	case 0x34: call->value = item->mark; break;                               /* GetMItemMark */
	case 0x35: item->style = value; break;                                    /* SetMItemStyle */
	case 0x36: call->value = item->style; break;                              /* GetMItemStyle */
	case 0x38: item->id = value; break;                                       /* SetMItemID */
	}
	return 0;
}

bool iigs_menu_append(struct iigs_managers *managers, uint16_t id, const uint8_t *name, uint16_t item_id, uint16_t *error)
{
	struct iigs_menu *menu = menu_of(managers, id);
	struct iigs_menu_item item = {.id = item_id, .flag = MENU_XOR};
	*error = 0;
	if (!menu)
		return false;
	*error = own_text(managers, name + 1, name[0], &item.name);
	if (!*error && !insert_item(managers, menu, menu->count, &item))
		*error = IIGS_MM_MEMORY;
	put_field(managers, menu, MENU_ITEMS, menu->count);
	return !*error;
}

uint16_t iigs_managers_desk_menu(struct iigs_managers *managers, uint16_t id, const struct iigs_desk_menu_entry *entries, size_t count)
{
	struct iigs_menu *menu = menu_of(managers, id);
	uint16_t error = 0;
	if (!menu)
		return 0;
	for (unsigned i = menu->count; i-- > 0; )
		if (menu->items[i].accessory)
			remove_item(managers, menu, i);
	for (size_t i = 0; !error && i < count; ++i) {
		struct iigs_menu_item item;
		unsigned length;
		/* The stars after \H in the line stand for the number (Toolbox Reference 1, chapter 5). */
		if (!parse_line(entries[i].title, (uint32_t)strlen((const char *)entries[i].title) + 1, &item, &length))
			continue;
		item.id = entries[i].id;
		item.accessory = true;
		error = own_text(managers, entries[i].title + 2, length, &item.name);
		if (!error && !insert_item(managers, menu, menu->count, &item))
			error = IIGS_MM_MEMORY;
	}
	put_field(managers, menu, MENU_ITEMS, menu->count);
	return error;
}

#pragma mark Choosing

/* MenuSelect and MenuKey. The choice goes to the TaskData field behind the event record (volume 3, page 37-2). */
static uint16_t choose(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu_bar *bar = bar_at(managers, call->arguments[1]);
	const uint32_t record = call->arguments[0] & 0xffffff;
	uint32_t choice = 0;
	uint8_t bytes[IIGS_EVENT_SIZE];
	struct iigs_event event;
	if (!iigs_guest_range(managers->memory, record, IIGS_EVENT_SIZE + 4, true) ||
		!iigs_guest_read(managers->memory, record, bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	iigs_event_unpack(bytes, &event);
	if (bar)
		choice = function(call) == 0x2b ? iigs_menu_select(managers, bar, event.where) : iigs_menu_key(managers, bar, &event);
	iigs_write(bytes, 4, choice);
	iigs_guest_write(managers->memory, record + IIGS_EVENT_SIZE, bytes, 4);
	return 0;
}

uint32_t iigs_menu_task(struct iigs_managers *managers, const struct iigs_event *event)
{
	struct iigs_menu_bar *bar = managers->menus.system;
	return !bar ? 0 : event->what == mouseDown ? iigs_menu_select(managers, bar, event->where) : iigs_menu_key(managers, bar, event);
}

void iigs_menu_unlight(struct iigs_managers *managers, uint16_t id)
{
	struct iigs_menu *menu = menu_of(managers, id);
	if (menu)
		iigs_menu_light(managers, menu, false);
}

/* PopUpMenuSelect. The flag that adds white space to a menu which has to scroll is not looked at. */
static uint16_t pop_up(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_menu *menu = menu_at(managers, call->arguments[4]);
	const Point where = {(short)call->arguments[2], (short)call->arguments[1]};
	Point mouse;
	if (!menu)
		return 0;
	GetMouse(&mouse);
	LocalToGlobal(&mouse);
	iigs_event_before_tracking(managers, mouse);
	call->value = iigs_menu_pop_up(managers, menu, where, (uint16_t)call->arguments[0]);
	return 0;
}

#pragma mark Starting and stopping

void iigs_menus_close(struct iigs_managers *managers)
{
	while (managers->menus.list)
		drop_menu(managers, managers->menus.list);
	while (managers->menus.bars) {
		struct iigs_menu_bar *next = managers->menus.bars->next;
		if (!managers->menus.bars->control)
			iigs_mm_dispose(managers->mm, managers->menus.bars->handle);
		free(managers->menus.bars);
		managers->menus.bars = next;
	}
	if (managers->menus.port) {
		uint8_t regions[8];
		if (iigs_guest_read(managers->memory, managers->menus.port + PORT_CLIP, regions, 8)) {
			iigs_mm_dispose(managers->mm, iigs_read(regions, 4));
			iigs_mm_dispose(managers->mm, iigs_read(regions + 4, 4));
		}
		if (managers->qd->port == managers->menus.port)
			managers->qd->port = managers->qd->standard_port;
	}
	for (unsigned i = 0; i < 2; ++i)
		if (managers->menus.handles[i])
			iigs_mm_dispose(managers->mm, managers->menus.handles[i]);
	memset(&managers->menus, 0, sizeof(managers->menus));
}

static uint16_t start_up(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t address[2] = {0, 0}, size;
	uint16_t error = 0;
	if (managers->menus.started)
		return 0;
	if (!managers->qd->started)
		return NO_QUICKDRAW;
	memset(&managers->menus, 0, sizeof(managers->menus));
	managers->menus.owner = (uint16_t)call->arguments[0];
	managers->menus.next_id = 1000;
	for (unsigned i = 0; !error && i < 2; ++i) {
		error = iigs_mm_allocate(managers->mm, i ? 6 : PORT_SIZE, managers->menus.owner, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_NO_CROSS,
			0, &managers->menus.handles[i]);
		if (!error && !iigs_guest_block(managers->qd, managers->menus.handles[i], &address[i], &size))
			error = IIGS_MM_MEMORY;
	}
	if (!error) {
		/* Black on white, white on black when selected, a black outline */
		static const uint8_t colors[6] = {0xf0, 0, 0x0f, 0, 0, 0};
		managers->menus.colors = address[1];
		iigs_guest_write(managers->memory, address[1], colors, sizeof(colors));
		memset(managers->memory->ram + address[0], 0, PORT_SIZE);
		managers->menus.port = address[0];
		error = iigs_open_port(managers->qd, address[0]);
	}
	if (!error)
		error = new_bar(managers, 0, &managers->menus.system);
	if (error) {
		iigs_menus_close(managers);
		return error;
	}
	managers->menus.current = managers->menus.system;
	managers->menus.started = true;
	iigs_menu_bar_show(managers);
	ShowMenuBar();
	DrawMenuBar();
	return 0;
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	if (!managers->menus.started)
		return 0;
	iigs_menus_close(managers);
	ClearMenuBar();
	HideMenuBar();
	return 0;
}

/* MenuBootInit, MenuReset and MenuStatus */
static uint16_t housekeeping(struct iigs_invocation *call)
{
	const struct iigs_managers *managers = call->context;
	if (function(call) == 6)
		call->value = managers->menus.started ? 0xffff : 0;
	return 0;
}

static const iigs_handler handlers[] = {
	[0x01] = housekeeping, [0x02] = start_up, [0x03] = shut_down, [0x05] = housekeeping, [0x06] = housekeeping, [0x09] = choose, [0x0a] = bars,
	[0x0b] = bars, [0x0c] = draw_bar, [0x0d] = change_bar, [0x0e] = change_bar, [0x0f] = add_item, [0x10] = item_values, [0x11] = bars,
	[0x12] = bars, [0x13] = fix_bar, [0x14] = menu_values, [0x15] = bars, [0x16] = menu_values, [0x17] = bars, [0x18] = bars, [0x19] = bars,
	[0x1a] = bars, [0x1b] = bars, [0x1c] = menu_values, [0x1d] = menu_values, [0x1e] = menu_values, [0x1f] = menu_values, [0x20] = menu_values,
	[0x21] = menu_values, [0x22] = menu_values, [0x23] = bars, [0x24] = rename_item, [0x25] = item_values, [0x26] = item_values,
	[0x27] = item_values, [0x28] = bars, [0x29] = draw_bar, [0x2a] = draw_bar, [0x2b] = choose, [0x2c] = menu_values, [0x2d] = make_menu,
	[0x2e] = change_bar, [0x2f] = bars, [0x30] = item_values, [0x31] = item_values, [0x32] = item_values, [0x33] = item_values,
	[0x34] = item_values, [0x35] = item_values, [0x36] = item_values, [0x37] = menu_values, [0x38] = item_values, [0x39] = bars,
	[0x3a] = rename_item, [0x3c] = pop_up, [0x3e] = make_menu, [0x3f] = add_item, [0x40] = menu_values, [0x41] = rename_item,
	[0x42] = rename_item, [0x43] = bar_from_template, [0x45] = draw_bar, [0x46] = draw_bar,
};
const struct iigs_handler_table iigs_menu_handlers = IIGS_HANDLER_TABLE(handlers);
