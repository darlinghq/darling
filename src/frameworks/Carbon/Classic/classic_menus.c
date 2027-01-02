/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager (the routines and "Menu Records"); Multiversal
   MenuMgr.yaml (MIT) for the trap words and the signatures. */
#include "classic_menus.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "classic_be.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_grafport_internal.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_reshandle.h"

#ifdef CLASSIC_LATE_BIND
/* A MenuRef, the menu of Darling's Menu Manager, is a pointer here */
CLASSIC_LATE(void *, NewMenu, (int16_t id, const uint8_t *title), (id, title))
CLASSIC_LATE_VOID(DisposeMenu, (void *m), (m))
CLASSIC_LATE_VOID(AppendMenu, (void *m, const uint8_t *data), (m, data))
CLASSIC_LATE_VOID(AppendResMenu, (void *m, uint32_t type), (m, type))
CLASSIC_LATE_VOID(InsertResMenu, (void *m, uint32_t type, uint16_t after), (m, type, after))
CLASSIC_LATE_VOID(InsertMenuItem, (void *m, const uint8_t *text, uint16_t after), (m, text, after))
CLASSIC_LATE_VOID(DeleteMenuItem, (void *m, uint16_t item), (m, item))
CLASSIC_LATE_VOID(CalcMenuSize, (void *m), (m))
CLASSIC_LATE_VOID(_HIStandardMenuDrawItems, (const uint8_t *items, size_t length, uint32_t enable_flags, const void *rect),
	(items, length, enable_flags, rect))
CLASSIC_LATE_VOID(_HIStandardMenuInvertItem, (const void *rect, int16_t item), (rect, item))
CLASSIC_LATE_VOID(_HIMenuStandardSize, (void *m, int16_t *width, int16_t *height), (m, width, height))
CLASSIC_LATE_VOID(GetMenuItemText, (void *m, uint16_t item, uint8_t *text), (m, item, text))
CLASSIC_LATE_VOID(SetMenuItemText, (void *m, uint16_t item, const uint8_t *text), (m, item, text))
CLASSIC_LATE_VOID(GetItemCmd, (void *m, uint16_t item, int16_t *cmd), (m, item, cmd))
CLASSIC_LATE_VOID(SetItemCmd, (void *m, uint16_t item, int16_t cmd), (m, item, cmd))
CLASSIC_LATE_VOID(GetItemMark, (void *m, uint16_t item, int16_t *mark), (m, item, mark))
CLASSIC_LATE_VOID(SetItemMark, (void *m, uint16_t item, int16_t mark), (m, item, mark))
CLASSIC_LATE_VOID(GetItemStyle, (void *m, uint16_t item, uint8_t *style), (m, item, style))
CLASSIC_LATE_VOID(SetItemStyle, (void *m, uint16_t item, int16_t style), (m, item, style))
CLASSIC_LATE_VOID(InsertMenu, (void *m, int16_t before), (m, before))
CLASSIC_LATE_VOID(DeleteMenu, (int16_t id), (id))
CLASSIC_LATE(void *, GetMenuHandle, (int16_t id), (id))
CLASSIC_LATE(void *, GetMenu, (int16_t res_id), (res_id))
CLASSIC_LATE(uint32_t, PopUpMenuSelect, (void *m, int16_t top, int16_t left, int16_t item), (m, top, left, item))
CLASSIC_LATE(uint32_t, MenuSelect, (uint32_t start_point), (start_point))
CLASSIC_LATE(uint32_t, MenuKey, (int16_t key), (key))
CLASSIC_LATE_VOID(EnableMenuItem, (void *m, uint16_t item), (m, item))
CLASSIC_LATE_VOID(DisableMenuItem, (void *m, uint16_t item), (m, item))
CLASSIC_LATE(uint8_t, IsMenuItemEnabled, (void *m, uint16_t item), (m, item))
CLASSIC_LATE_VOID(CheckMenuItem, (void *m, uint16_t item, uint8_t checked), (m, item, checked))
CLASSIC_LATE(uint16_t, CountMenuItems, (void *m), (m))
CLASSIC_LATE(int32_t, RetainMenu, (void *m), (m))
CLASSIC_LATE(int32_t, ReleaseMenu, (void *m), (m))
CLASSIC_LATE(int16_t, GetMenuID, (void *m), (m))
CLASSIC_LATE(uint16_t, GetMenuWidth, (void *m), (m))
CLASSIC_LATE(uint16_t, GetMenuHeight, (void *m), (m))
CLASSIC_LATE_VOID(GetMenuTitle, (void *m, uint8_t *title), (m, title))
CLASSIC_LATE_VOID(SetMenuTitle, (void *m, const uint8_t *title), (m, title))
CLASSIC_LATE_VOID(SetMenuID, (void *m, int16_t id), (m, id))
CLASSIC_LATE_VOID(SetMenuWidth, (void *m, int16_t w), (m, w))
CLASSIC_LATE_VOID(SetMenuHeight, (void *m, int16_t h), (m, h))
CLASSIC_LATE(int32_t, SetMenuItemProperty, (void *m, uint16_t item, uint32_t creator, uint32_t tag, uint32_t size, const void *data),
	(m, item, creator, tag, size, data))
CLASSIC_LATE(int32_t, GetMenuItemProperty, (void *m, uint16_t item, uint32_t creator, uint32_t tag, uint32_t size, uint32_t *actual, void *data),
	(m, item, creator, tag, size, actual, data))
CLASSIC_LATE(int32_t, SetMenuDefinition, (void *m, const void *spec), (m, spec))
CLASSIC_LATE(void *, GetResource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE(int16_t, CountResources, (uint32_t type), (type))
CLASSIC_LATE(void *, GetIndResource, (uint32_t type, int16_t index), (type, index))
CLASSIC_LATE_VOID(GetResInfo, (void *handle, int16_t *id, uint32_t *type, uint8_t *name), (handle, id, type, name))
CLASSIC_LATE_VOID(HLock, (void *h), (h))
CLASSIC_LATE_VOID(HNoPurge, (void *h), (h))
CLASSIC_LATE_VOID(_HIMenuSetClassicAppleMenu, (uint8_t classic), (classic))
CLASSIC_LATE_VOID(_HIDialogsSetClassicProgram, (uint8_t classic), (classic))
CLASSIC_LATE(uint32_t, _HIMenuColorsSeed, (void), ())
CLASSIC_LATE(size_t, _HIMenuColorsCopy, (void *entries, size_t capacity), (entries, capacity))
CLASSIC_LATE_VOID(_HIMenuColorsReplace, (const void *entries, size_t count), (entries, count))
CLASSIC_LATE_VOID(SetMCEntries, (int16_t count, void *entries), (count, entries))
CLASSIC_LATE(int32_t, MenuChoice, (void), ())
CLASSIC_LATE(unsigned long, _HICopyMenuBarMenus, (void ***menus), (menus))
CLASSIC_LATE(unsigned long, _HICopyHierarchicalMenus, (void ***menus), (menus))
CLASSIC_LATE_VOID(CFRelease, (const void *object), (object))
CLASSIC_LATE(void *, _HINewMenuListHandle, (void **menus, unsigned long count), (menus, count))
CLASSIC_LATE_VOID(_HIResetMenuColors, (void), ())
CLASSIC_LATE_VOID(SetMenuBar, (void *list), (list))
CLASSIC_LATE_VOID(DisposeHandle, (void *h), (h))
CLASSIC_LATE(int32_t, GetHandleSize, (void *h), (h))
#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE(void *, NewHandle, (int32_t size), (size))
CLASSIC_LATE(void *, NewHandleClear, (int32_t size), (size))
CLASSIC_LATE_VOID(SetHandleSize, (void *h, int32_t size), (h, size))
#endif

/* The records are handles of the program's: of the classic layer's heap (classic_mem.h) in a 68k program, of Carbon's Memory Manager
   in a PowerPC program of CFM, which has no such heap. */
static void *menu_new_handle(int32_t size)
{
#ifdef CLASSIC_LATE_BIND
	if (classic_mem_peek() == NULL)
		return NewHandle(size);
#endif
	return classic_NewHandle(size);
}

static void *menu_new_handle_clear(int32_t size)
{
#ifdef CLASSIC_LATE_BIND
	if (classic_mem_peek() == NULL)
		return NewHandleClear(size);
#endif
	return classic_NewHandleClear(size);
}

static void menu_set_handle_size(void *h, int32_t size)
{
#ifdef CLASSIC_LATE_BIND
	if (classic_mem_peek() == NULL) {
		SetHandleSize(h, size);
		return;
	}
#endif
	classic_SetHandleSize(h, size);
}

static void menu_dispose_handle(void *h)
{
#ifdef CLASSIC_LATE_BIND
	if (classic_mem_peek() == NULL) {
		DisposeHandle(h);
		return;
	}
#endif
	classic_DisposeHandle(h);
}
CLASSIC_LATE_VOID(ReleaseResource, (void *h), (h))
#endif

extern int classic_desk_menu_selection(int32_t selection) __attribute__((weak));

/* A host test (no CLASSIC_LATE_BIND) links the record logic and the trap functions' symbols only: a Carbon is not there */
#ifdef CLASSIC_LATE_BIND

struct entry {
	void *menu;           /* the Carbon menu, retained here */
	uint8_t *handle;      /* the master pointer of the MenuHandle: the application's handle */
	struct classic_menu_state last;  /* what the record and the menu agreed on at the last synchronisation */
	uint32_t proc;        /* the record's menuProc that the menu's definition was set from */
	int32_t size;         /* the size of the record's handle */
};

enum { CLASSIC_MENU_ROW = 16 };  /* the height of an item of a standard menu on the classic screen */
enum { MDEF_TYPE = 0x4D444546, MBAR_TYPE = 0x4D424152 };

static struct entry *entries;
static size_t nentries, capentries;
static uint8_t *lowmem;
static const struct classic_glue_env *menus_env;
/* the Menu Manager's property that holds an item's icon number (SetItemIcon); a Carbon menu has no icon of its own to draw */
enum { ICON_CREATOR = 0x636C7363 /* 'clsc' */, ICON_TAG = 0x69636F6E /* 'icon' */ };

static void handle_disposed(void *handle);
static const uint8_t *menu_bytes;  /* menuData as menu_data() made it */

void classic_menus_bind(const struct classic_glue_env *env, uint8_t *low)
{
	menus_env = env;
	classic_mem_set_dispose_notify(handle_disposed);
	lowmem = low;
	/* the Apple menu has the application's own items and the desk accessories AddResMenu puts there, not the items the system adds to the
	   application menu of a Carbon application (Inside Macintosh volume I, Menu Manager) */
	_HIMenuSetClassicAppleMenu(1);
	_HIDialogsSetClassicProgram(1);
}

static uint8_t *record_of(const struct entry *e)
{
	return cg_handle_data(menus_env, e->handle);
}

static void read_menu(void *menu, struct classic_menu_state *s)
{
	bool enabled[32];
	unsigned count = CountMenuItems(menu), i;

	memset(s, 0, sizeof *s);
	s->id = GetMenuID(menu);
	s->width = (int16_t)GetMenuWidth(menu);
	s->height = (int16_t)GetMenuHeight(menu);
	for (i = 1; i <= 31 && i <= count; i++)
		enabled[i] = IsMenuItemEnabled(menu, (uint16_t)i) != 0;
	s->enable_flags = classic_menu_flags(IsMenuItemEnabled(menu, 0) != 0, enabled, count);
	GetMenuTitle(menu, s->title);
}

static struct entry *find_menu(const void *menu)
{
	size_t i;

	for (i = 0; menu != NULL && i < nentries; i++)
		if (entries[i].menu == menu)
			return &entries[i];
	return NULL;
}

static struct entry *find_handle(const void *handle)
{
	size_t i;

	for (i = 0; handle != NULL && i < nentries; i++)
		if ((const void *)entries[i].handle == handle)
			return &entries[i];
	return NULL;
}

/* menuProc of a menu record holds the handle of the menu definition procedure, also for the standard one, which is the 'MDEF' resource with ID 0
   of the System file (Inside Macintosh volume I, Menu Manager, "Menus in Memory"): a program may test the field, keep it and call through it.
   Darling draws its standard menus itself and never calls it. 0 when the resource is not there. */
static uint32_t standard_definition(void)
{
	static uint32_t proc;
	void *h;

	if (proc != 0 || menus_env == NULL)
		return proc;
	/* the handle that GetResource gives the program: with a zone (24-bit addressing, or a 32-bit program that has one) it is a handle of the zone
	   that holds a copy (classic_reshandle.h) */
	if (classic_mem_peek() != NULL && classic_mem_peek()->zone != NULL) {
		if ((h = classic24_GetResource((int32_t)MDEF_TYPE, 0)) == NULL)
			return 0;
	} else {
		if ((h = GetResource(MDEF_TYPE, 0)) == NULL)
			return 0;
		HNoPurge(h);
	}
	proc = cg_guest(menus_env, h);
	return proc;
}

/* The MenuHandle of a Carbon menu: made (and retained) at the first time the application sees the menu */
/* The icon number of an item (SetItemIcon), 0 for none */
static uint8_t item_icon(void *menu, uint16_t item)
{
	uint8_t v = 0;
	uint32_t actual = 0;

	return GetMenuItemProperty(menu, item, ICON_CREATOR, ICON_TAG, 1, &actual, &v) == 0 && actual == 1 ? v : 0;
}

/* The bytes of menuData: the title, the items and the closing zero. A record stays within a handle of 32 KiB. */
static size_t menu_data(void *menu, const uint8_t *title)
{
	static uint8_t data[0x7F00];
	unsigned i, count = CountMenuItems(menu);
	size_t n = (size_t)title[0] + 1u;

	memcpy(data, title, n);
	for (i = 1; i <= count && n + 256u + 5u < sizeof data; i++) {
		uint8_t text[256] = { 0 }, style = 0;
		int16_t cmd = 0, mark = 0;

		GetMenuItemText(menu, (uint16_t)i, text);
		GetItemCmd(menu, (uint16_t)i, &cmd);
		GetItemMark(menu, (uint16_t)i, &mark);
		GetItemStyle(menu, (uint16_t)i, &style);
		n += classic_menu_item_write(data + n, text, item_icon(menu, (uint16_t)i), (uint8_t)cmd, (uint8_t)mark, style);
	}
	data[n++] = 0;
	menu_bytes = data;
	return n;
}

/* Writes the items of the menu into the record of its handle, which takes the size they need */
static void write_items(struct entry *e)
{
	size_t n = menu_data(e->menu, e->last.title);
	int32_t size = (int32_t)(CLASSIC_MENUINFO_DATA + n);

	if (size != e->size) {
		uint32_t at;
		struct classic_error err;

		menu_set_handle_size(e->handle, size);
		/* a failed SetHandleSize leaves MemErr set and the handle as it was: it keeps the record it has */
		if (size > e->size && lowmem != NULL && classic_lowmem_address("MemErr", 2, &at, &err) == CLASSIC_OK && classic_get16(lowmem + at) != 0)
			return;
		e->size = size;
	}
	memcpy(record_of(e) + CLASSIC_MENUINFO_DATA, menu_bytes, n);
}

static void *handle_of(void *menu)
{
	struct entry *e = find_menu(menu);
	uint8_t **h;

	if (menu == NULL)
		return NULL;
	if (e != NULL)
		return e->handle;
	if (nentries == capentries) {
		size_t n = capentries ? capentries * 2 : 16;
		struct entry *grown = realloc(entries, n * sizeof *grown);

		if (grown == NULL)
			return NULL;
		entries = grown;
		capentries = n;
	}
	h = menu_new_handle_clear(CLASSIC_MENUINFO_SIZE);
	if (h == NULL)
		return NULL;
	RetainMenu(menu);
	e = &entries[nentries++];
	e->menu = menu;
	e->handle = (uint8_t *)h;
	e->size = CLASSIC_MENUINFO_SIZE;
	read_menu(menu, &e->last);
	classic_menu_record_write(cg_handle_data(menus_env, h), &e->last);
	write_items(e);
	e->proc = standard_definition();
	classic_put32(record_of(e) + CLASSIC_MENUINFO_PROC, e->proc);
	return h;
}

static void *menu_of(const void *handle)
{
	struct entry *e = find_handle(handle);

	return e ? e->menu : NULL;
}

static void set_definition(struct entry *e, uint32_t proc);

static void push(struct entry *e)
{
	struct classic_menu_state now;
	unsigned i, count = CountMenuItems(e->menu);
	uint32_t proc = classic_get32(record_of(e) + CLASSIC_MENUINFO_PROC);

	/* the program put a menu definition function of its own in menuProc (or took it away) */
	if (proc != e->proc)
		set_definition(e, proc);
	classic_menu_record_read(record_of(e), &now);
	if (now.id != e->last.id)
		SetMenuID(e->menu, now.id);
	if (now.width != e->last.width)
		SetMenuWidth(e->menu, now.width);
	if (now.height != e->last.height)
		SetMenuHeight(e->menu, now.height);
	if (memcmp(now.title, e->last.title, (size_t)now.title[0] + 1) != 0)
		SetMenuTitle(e->menu, now.title);
	for (i = 0; i <= 31; i++) {
		uint32_t bit = CLASSIC_MENU_FLAG(i);

		if ((now.enable_flags & bit) == (e->last.enable_flags & bit) || (i > count && i != 0))
			continue;
		if (now.enable_flags & bit)
			EnableMenuItem(e->menu, (uint16_t)i);
		else
			DisableMenuItem(e->menu, (uint16_t)i);
	}
}

static void pull(struct entry *e)
{
	read_menu(e->menu, &e->last);
	write_items(e);
	classic_menu_record_write(record_of(e), &e->last);
}

/* ---- The menu color information table ----

   An entry is 15 words (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu Color Information Table Record"):
   the menu ID, the item, four RGBColors and a reserved word; the menu ID of the last entry is -99. */
enum { MC_WORDS = 15, MC_ENTRY = 2 * MC_WORDS, MC_MAX = 8192, MC_LAST = -99 };

static uint8_t *mc_handle;   /* the handle in MenuCInfo */
static uint8_t *mc_agreed;   /* the bytes it and the table agreed on at the last synchronisation */
static size_t mc_size;       /* their number */
static uint32_t mc_seed;
static int32_t choice_stored;

/* The bytes of a table of the 68k, the last entry included */
static size_t mc_bytes(const uint8_t *data)
{
	size_t n = 0;

	while (n < MC_MAX - 1 && (int16_t)classic_get16(data + n * MC_ENTRY) != MC_LAST)
		n++;
	return (n + 1) * MC_ENTRY;
}

/* A copy of size bytes of 68k entries in the host's byte order, NULL if there is no memory */
static uint16_t *mc_to_host(const uint8_t *data, size_t size)
{
	uint16_t *words = malloc(size);
	size_t i;

	for (i = 0; words != NULL && i < size / 2; i++)
		words[i] = classic_get16(data + 2 * i);
	return words;
}

static void mc_store_global(const char *name, uint32_t value)
{
	uint32_t at;
	struct classic_error err;

	if (lowmem != NULL && classic_lowmem_address(name, 4, &at, &err) == CLASSIC_OK)
		classic_put32(lowmem + at, value);
}

/* What the program wrote through MenuCInfo goes to the table */
static void mc_push(void)
{
	const uint8_t *data;
	uint16_t *words;
	size_t size;

	if (mc_handle == NULL || (data = cg_handle_data(menus_env, mc_handle)) == NULL)
		return;
	size = mc_bytes(data);
	if (size == mc_size && memcmp(data, mc_agreed, size) == 0)
		return;
	if ((words = mc_to_host(data, size)) != NULL) {
		_HIMenuColorsReplace(words, size / MC_ENTRY - 1);
		free(words);
	}
}

/* The table's state is written to the handle of MenuCInfo, which is made at the first call */
static void mc_pull(void)
{
	uint32_t seed = _HIMenuColorsSeed();
	size_t count, size, i;
	uint16_t *words;
	uint8_t *data, *agreed;

	if (mc_handle != NULL && seed == mc_seed)
		return;
	count = _HIMenuColorsCopy(NULL, 0);
	if (count == 0)
		return;
	size = count * MC_ENTRY;
	words = malloc(size);
	agreed = realloc(mc_agreed, size > mc_size ? size : mc_size);
	if (agreed != NULL)
		mc_agreed = agreed;
	if (words == NULL || agreed == NULL) {
		free(words);
		return;
	}
	_HIMenuColorsCopy(words, count);
	if (mc_handle == NULL)
		mc_handle = menu_new_handle_clear((int32_t)size);
	else if (size != mc_size)
		menu_set_handle_size(mc_handle, (int32_t)size);
	data = mc_handle ? cg_handle_data(menus_env, mc_handle) : NULL;
	if (data != NULL) {
		uint32_t at;
		struct classic_error err;

		/* a failed SetHandleSize leaves MemErr set and the handle as it was */
		if (size > mc_size && lowmem != NULL && classic_lowmem_address("MemErr", 2, &at, &err) == CLASSIC_OK && classic_get16(lowmem + at) != 0) {
			free(words);
			return;
		}
		for (i = 0; i < size / 2; i++)
			classic_put16(data + 2 * i, words[i]);
		memcpy(mc_agreed, data, size);
		mc_size = size;
		mc_seed = seed;
		mc_store_global("MenuCInfo", cg_guest(menus_env, mc_handle));
	}
	free(words);
}

void *classic_menu_GetMCInfo(void)
{
	uint8_t *copy;

	mc_pull();
	if (mc_handle == NULL || (copy = menu_new_handle((int32_t)mc_size)) == NULL)
		return NULL;
	memcpy(cg_handle_data(menus_env, copy), mc_agreed, mc_size);
	return copy;
}

void classic_menu_SetMCInfo(void *table)
{
	const uint8_t *data;
	uint16_t *words;
	size_t size;

	if (table == NULL || (data = cg_handle_data(menus_env, table)) == NULL)
		return;
	size = mc_bytes(data);
	if ((words = mc_to_host(data, size)) != NULL) {
		_HIMenuColorsReplace(words, size / MC_ENTRY - 1);
		free(words);
		mc_pull();
	}
}

void classic_menu_DisposeMCInfo(void *table)
{
	if (table == NULL)
		return;
	/* the program disposed of the handle of MenuCInfo: another one is made */
	if (table == mc_handle) {
		mc_handle = NULL;
		mc_size = 0;
		mc_store_global("MenuCInfo", 0);
	}
	menu_dispose_handle(table);
}

/* A pointer into the table that MenuCInfo holds */
void *classic_menu_GetMCEntry(int16_t id, int16_t item)
{
	uint8_t *data;
	size_t at;

	mc_pull();
	if (mc_handle == NULL || (data = cg_handle_data(menus_env, mc_handle)) == NULL)
		return NULL;
	for (at = 0; at + MC_ENTRY < mc_size; at += MC_ENTRY)
		if ((int16_t)classic_get16(data + at) == id && (int16_t)classic_get16(data + at + 2) == item)
			return data + at;
	return NULL;
}

void classic_menu_SetMCEntries(int16_t count, void *entries)
{
	uint16_t *words;

	if (entries == NULL || count <= 0)
		return;
	if ((words = mc_to_host(entries, (size_t)count * MC_ENTRY)) != NULL) {
		SetMCEntries(count, words);
		free(words);
	}
}

static void *handle_of(void *menu);

static uint8_t *menu_list;  /* the handle in MenuList */
static size_t menu_list_size;

/* The current menu list of the application is made from the menus that are inserted in Darling's Menu Manager */
static void write_menu_list(void)
{
	void **bar = NULL, **hier = NULL;
	unsigned long nbar, nhier, i;
	uint32_t at, *handles;
	uint8_t *titles, *image;
	struct classic_error err;
	size_t size;

	if (menus_env == NULL || classic_lowmem_address("MenuList", 4, &at, &err) != CLASSIC_OK)
		return;
	nbar = _HICopyMenuBarMenus(&bar);
	nhier = _HICopyHierarchicalMenus(&hier);
	size = CLASSIC_MENULIST_SIZE(nbar, nhier);
	handles = calloc(nbar + nhier + 1, sizeof *handles);
	titles = calloc(nbar + 1, 1);
	image = malloc(size);
	if (menu_list == NULL)
		menu_list = menu_new_handle_clear((int32_t)(menu_list_size = CLASSIC_MENULIST_SIZE(0, 0)));
	if (handles != NULL && titles != NULL && image != NULL && menu_list != NULL) {
		for (i = 0; i < nbar + nhier; i++) {
			void *menu = i < nbar ? bar[i] : hier[i - nbar], *h = handle_of(menu);
			struct entry *e = find_menu(menu);

			handles[i] = h ? cg_guest(menus_env, h) : 0;
			if (i < nbar && e != NULL)
				titles[i] = e->last.title[0];
		}
		classic_menu_list_write(image, handles, titles, (unsigned)nbar, handles + nbar, (unsigned)nhier);
		if (menu_list_size != size) {
			menu_set_handle_size(menu_list, (int32_t)size);
			menu_list_size = size;
		}
		if (classic_get32(menu_list) != 0) {
			memcpy(cg_handle_data(menus_env, menu_list), image, size);
			/* a CFM program has no low memory of this layer: it has the list from GetMenuBar */
			if (lowmem != NULL)
				classic_put32(lowmem + at, cg_guest(menus_env, menu_list));
		}
	}
	for (i = 0; i < nbar; i++)
		CFRelease(bar[i]);
	for (i = 0; i < nhier; i++)
		CFRelease(hier[i]);
	free(bar);
	free(hier);
	free(handles);
	free(titles);
	free(image);
}

void classic_menus_before(void)
{
	size_t i;

	mc_push();
	for (i = 0; i < nentries; i++)
		push(&entries[i]);
}

void classic_menus_after(void)
{
	size_t i;

	for (i = 0; i < nentries; i++)
		pull(&entries[i]);
	mc_pull();
	if (MenuChoice() != choice_stored) {
		choice_stored = MenuChoice();
		mc_store_global("MenuDisable", (uint32_t)choice_stored);
	}
	write_menu_list();
}

/* ---- The menu definition functions of the application ----

   The MenuInfo record names the menu's definition function by a handle in menuProc (Inside Macintosh volume I and Macintosh Toolbox
   Essentials, Menu Manager, "Menu Records" and "The Menu Definition Procedure"): GetMenu puts there the 'MDEF' resource whose ID the
   'MENU' resource gives (ID 0 is the System's standard definition), and a program may put a handle of its own there. The Menu Manager
   calls the 68k code in the handle with the messages mDrawMsg, mChooseMsg, mSizeMsg and mPopUpMsg. Darling's Menu Manager has the
   definition as the menu's (SetMenuDefinition), a native function per handle that calls the 68k code with the MenuHandle, and with
   thePort the port HIToolbox gives the definition to draw in. */
enum { MENU_TYPE = 0x4D454E55, MDEF_POOL = 8, MDEF_PROC_INFO = 0xFF80, MENU_PROC_ID = 6 };
/* (the procInfo of a menu definition function, by the rules of Inside Macintosh: PowerPC System Software, Mixed Mode Manager,
   "Procedure Information": Pascal stack, no result, then 2-, 4-, 4-, 4- and 4-byte parameters: the message, the MenuHandle, VAR
   menuRect, hitPt and VAR whichItem) */

struct mdef_point { int16_t v, h; };  /* QuickDraw's Point */
struct mdef_rect { int16_t top, left, bottom, right; };
struct mdef_spec { uint32_t type; void *proc; void *init_event; };  /* Carbon's MenuDefSpec of kind kMenuDefProcPtr (0) */

static uint32_t mdef_handle[MDEF_POOL];  /* the handle of each pool entry's definition function (its menuProc), 0 for unused */

static void mdef_call(unsigned n, int16_t message, void *menu, struct mdef_rect *rect, struct mdef_point hit, int16_t *item)
{
	struct entry *e = find_menu(menu);
	struct classic_grafport *gp;
	struct classic_cb_buf bufs[2];
	uint8_t rect_be[8], item_be[2], *slot = NULL;
	uint32_t args[5], result = 0, code, port_was = 0;
	const char *why;

	if (!menus_env || !menus_env->call68k || e == NULL || mdef_handle[n] == 0)
		return;
	/* the code is where the master pointer says now: the block may have moved since */
	code = classic_get32(cg_ptr(menus_env, mdef_handle[n]));
	if (menus_env->addr_mask)
		code &= menus_env->addr_mask;
	if (code == 0)
		return;
	pull(e);  /* the record says what the menu is */
	classic_put16(rect_be, (uint16_t)rect->top);
	classic_put16(rect_be + 2, (uint16_t)rect->left);
	classic_put16(rect_be + 4, (uint16_t)rect->bottom);
	classic_put16(rect_be + 6, (uint16_t)rect->right);
	classic_put16(item_be, (uint16_t)*item);
	args[0] = (uint32_t)(uint16_t)message;
	args[1] = cg_guest(menus_env, e->handle);
	args[2] = 0;
	args[3] = ((uint32_t)(uint16_t)hit.v << 16) | (uint16_t)hit.h;
	args[4] = 0;
	bufs[0] = (struct classic_cb_buf){ 2, rect_be, sizeof rect_be, 0 };
	bufs[1] = (struct classic_cb_buf){ 4, item_be, sizeof item_be, 0 };
	/* thePort is the port the Menu Manager made current for the definition, and what it was again afterwards */
	gp = classic_grafport_installed();  /* none in a PowerPC program of CFM: its ports are Carbon's */
	slot = gp != NULL ? gp->the_port_slot : NULL;
	if (slot) {
		port_was = classic_get32(slot);
		classic_grafport_update_slot(gp);
	}
	why = menus_env->call68k(menus_env->call_ctx, code, MDEF_PROC_INFO, args, bufs, 2, &result);
	if (slot)
		classic_put32(slot, port_was);
	if (why) {
		fprintf(stderr, "classic: the menu definition function at 0x%08x did not run: %s\n", (unsigned)code, why);
		return;
	}
	rect->top = (int16_t)classic_get16(rect_be);
	rect->left = (int16_t)classic_get16(rect_be + 2);
	rect->bottom = (int16_t)classic_get16(rect_be + 4);
	rect->right = (int16_t)classic_get16(rect_be + 6);
	*item = (int16_t)classic_get16(item_be);
	/* the definition may have disposed of menus, this one too, which moves the entries */
	if ((e = find_menu(menu)) == NULL)
		return;
	/* what the definition wrote in the record (menuWidth and menuHeight for mSizeMsg) goes to the menu */
	push(e);
	pull(e);
}

#define MDEF_THUNK(n) \
	static void mdef_thunk_##n(int16_t message, void *menu, struct mdef_rect *rect, struct mdef_point hit, int16_t *item) \
	{ \
		mdef_call(n, message, menu, rect, hit, item); \
	}
MDEF_THUNK(0) MDEF_THUNK(1) MDEF_THUNK(2) MDEF_THUNK(3) MDEF_THUNK(4) MDEF_THUNK(5) MDEF_THUNK(6) MDEF_THUNK(7)
static void *const mdef_thunks[MDEF_POOL] = { (void *)mdef_thunk_0, (void *)mdef_thunk_1, (void *)mdef_thunk_2, (void *)mdef_thunk_3,
	(void *)mdef_thunk_4, (void *)mdef_thunk_5, (void *)mdef_thunk_6, (void *)mdef_thunk_7 };

/* The menu's definition becomes the function of the handle proc (the record's menuProc), or the standard one for the standard definition's handle
   and for 0 */
static void set_definition(struct entry *e, uint32_t proc)
{
	struct mdef_spec spec = { 0, NULL, NULL };
	unsigned i;

	e->proc = proc;
	if (proc != 0 && proc != standard_definition()) {
		for (i = 0; i < MDEF_POOL && mdef_handle[i] != proc; i++)
			;
		if (i == MDEF_POOL)
			for (i = 0; i < MDEF_POOL && mdef_handle[i] != 0; i++)
				;
		if (i == MDEF_POOL) {
			fprintf(stderr, "classic: more than %d menu definition functions\n", MDEF_POOL);
			return;
		}
		mdef_handle[i] = proc;
		spec.proc = mdef_thunks[i];
	}
	SetMenuDefinition(e->menu, &spec);
}

/* GetMenu: the 'MDEF' resource that the 'MENU' resource names in its menuProc field (a resource ID, 0 for the standard definition) is
   loaded and locked, and its handle is the record's menuProc; the definition then sizes the menu */
static void resource_definition(struct entry *e, int16_t res_id)
{
	void *menu_res = GetResource(MENU_TYPE, res_id), *h;
	const uint8_t *data;
	int16_t id;
	uint32_t proc, checked_code;

	if (menus_env == NULL || menu_res == NULL || (data = *(const uint8_t *const *)menu_res) == NULL)
		return;
	id = (int16_t)classic_get16(data + MENU_PROC_ID);
	if (id == 0)
		return;
	/* a program that keeps its resources packed has the routine in the Resource Manager's check-load vector unpack the code (classic_glue.h); its
	   handle is the record's menuProc */
	if (classic_checked_code(menus_env, MDEF_TYPE, id, &checked_code, &proc))
		goto have_proc;
	/* with 24-bit addressing, or over a base, the copy in the application zone that the 68k code can reach (classic_reshandle.h) */
	if (classic_code_from_zone(menus_env)) {
		if ((h = classic24_GetResource((int32_t)MDEF_TYPE, id)) == NULL)
			return;
		classic24_HLock(h);
	} else {
		if ((h = GetResource(MDEF_TYPE, id)) == NULL)
			return;
		HNoPurge(h);
		HLock(h);
	}
	proc = cg_guest(menus_env, h);
have_proc:
	classic_put32(record_of(e) + CLASSIC_MENUINFO_PROC, proc);
	set_definition(e, proc);
	CalcMenuSize(e->menu);
	pull(e);
}

/* ---- the traps: the translated MenuHandle and the Carbon call ---- */

void *classic_menu_NewMenu(int16_t id, const uint8_t *title) { return handle_of(NewMenu(id, title)); }
void *classic_menu_GetMenuHandle(int16_t id) { return handle_of(GetMenuHandle(id)); }

void *classic_menu_GetMenu(int16_t res_id)
{
	void *h = handle_of(GetMenu(res_id));
	struct entry *e = find_handle(h);

	if (e != NULL)
		resource_definition(e, res_id);
	return h;
}

/* The application's reference to the menu goes, and ours with it (the menu list keeps its own for a menu that is in it) */
static void forget(struct entry *e)
{
	void *menu = e->menu;

	*e = entries[--nentries];
	DisposeMenu(menu);
	ReleaseMenu(menu);
}

/* A program disposes of the menus it has made with DisposeHandle too: the MenuHandle is a handle. The record is gone then, and the address
   may be given to something else, so nothing may be written into it afterwards. */
static void handle_disposed(void *handle)
{
	struct entry *e = find_handle(handle);

	if (e != NULL)
		forget(e);
}

void classic_menu_DisposeMenu(void *handle)
{
	struct entry *e = find_handle(handle);
	void *record;

	if (e == NULL)
		return;
	record = e->handle;
	forget(e);
	menu_dispose_handle(record);
}

/* ---- menu lists: the handles of GetNewMBar, GetMenuBar and SetMenuBar ----

   A program of the classic Mac OS may read a menu list it got from GetNewMBar or GetMenuBar: it is documented (Macintosh Toolbox Essentials,
   Menu Manager, "The Menu List"; classic_menus_record.h), and a program takes the MenuHandle of its first menu from offset 6 to add the desk
   accessories to it. Darling's Menu Manager keeps its own list format, so these three traps translate: the handle the program sees is a new
   handle of its heap in the documented format, with the MenuHandles of the MenuInfo records. */

static void *new_menu_list(const uint32_t *bar, const uint8_t *titles, unsigned nbar, const uint32_t *hier, unsigned nhier)
{
	size_t size = CLASSIC_MENULIST_SIZE(nbar, nhier);
	uint8_t **h = menu_new_handle_clear((int32_t)size);

	if (h != NULL)
		classic_menu_list_write(cg_handle_data(menus_env, h), bar, titles, nbar, hier, nhier);
	return h;
}

void *classic_menu_GetNewMBar(int16_t menu_bar_id)
{
	void *resource = GetResource(MBAR_TYPE, menu_bar_id), *list = NULL;
	const uint8_t *data;
	int32_t size;
	uint32_t *handles;
	uint8_t *titles;
	unsigned count, made = 0, i;

	if (resource == NULL)
		return NULL;
	size = GetHandleSize(resource);
	data = *(const uint8_t **)resource;
	count = size >= 2 && (int16_t)classic_get16(data) > 0 ? classic_get16(data) : 0;
	if (2 + 2 * (int32_t)count > size)
		count = (unsigned)(size - 2) / 2;
	handles = calloc(count + 1, sizeof *handles);
	titles = calloc(count + 1, 1);
	if (handles != NULL && titles != NULL) {
		/* the new menu list comes with a new color table, as in Darling's Menu Manager */
		_HIResetMenuColors();
		for (i = 0; i < count; i++) {
			void *h = classic_menu_GetMenu((int16_t)classic_get16(data + 2 + 2 * i));
			struct entry *e = find_handle(h);

			if (h == NULL)
				continue;
			handles[made] = cg_guest(menus_env, h);
			titles[made++] = e != NULL ? e->last.title[0] : 0;
		}
		list = new_menu_list(handles, titles, made, NULL, 0);
	}
	free(handles);
	free(titles);
	ReleaseResource(resource);
	return list;
}

void *classic_menu_GetMenuBar(void)
{
	void *list;

	write_menu_list();
	if (menu_list == NULL || classic_get32(menu_list) == 0 || (list = menu_new_handle_clear((int32_t)menu_list_size)) == NULL)
		return NULL;
	memcpy(cg_handle_data(menus_env, list), cg_handle_data(menus_env, menu_list), menu_list_size);
	return list;
}

/* The menus of the list's records, in their order: those of the menu bar, then the submenus and pop-up menus (*nbar of them are the bar's). A
   record whose handle is not a MenuHandle of this layer is left out. */
static void **menus_of_list(const uint8_t *list, int32_t size, unsigned *nbar, unsigned *total)
{
	unsigned bar_bytes = size >= 6 ? classic_get16(list) : 0, hier_bytes = 0, n = 0, i;
	uint32_t hier_at;
	void **menus;

	if (CLASSIC_MENULIST_HEADER + bar_bytes > (unsigned)(size > 0 ? size : 0))
		bar_bytes = 0;
	hier_at = CLASSIC_MENULIST_HEADER + bar_bytes;
	if ((int32_t)hier_at + 6 <= size) {
		hier_bytes = classic_get16(list + hier_at);
		if (hier_at + 6 + hier_bytes > (uint32_t)size)
			hier_bytes = 0;
	}
	menus = calloc(bar_bytes / CLASSIC_MENULIST_RECORD + hier_bytes / CLASSIC_MENULIST_RECORD + 1, sizeof *menus);
	*nbar = 0;
	if (menus == NULL)
		return NULL;
	for (i = 0; i < bar_bytes / CLASSIC_MENULIST_RECORD; i++) {
		void *m = menu_of(cg_host(menus_env, classic_get32(list + CLASSIC_MENULIST_HEADER + CLASSIC_MENULIST_RECORD * i)));

		if (m != NULL)
			menus[n++] = m;
	}
	*nbar = n;
	for (i = 0; i < hier_bytes / CLASSIC_MENULIST_RECORD; i++) {
		void *m = menu_of(cg_host(menus_env, classic_get32(list + hier_at + 6 + CLASSIC_MENULIST_RECORD * i)));

		if (m != NULL)
			menus[n++] = m;
	}
	*total = n;
	return menus;
}

void classic_menu_SetMenuBar(void *list)
{
	unsigned nbar, total, i;
	void **menus, *carbon;
	struct classic_mem *heap;
	int32_t size;

	if (list == NULL || classic_get32(list) == 0)
		return;
	/* the program's handle: of the classic layer's zone when the heap is one (classic_mem.h), else of Carbon's Memory Manager */
	heap = classic_mem_peek();
	size = heap != NULL && heap->zone != NULL ? classic24_GetHandleSize(list) : GetHandleSize(list);
	menus = menus_of_list(cg_handle_data(menus_env, list), size, &nbar, &total);
	if (menus == NULL)
		return;
	/* Darling's list does not own the menus (their references would move to it): the records keep theirs, so it is disposed of without a release */
	if ((carbon = _HINewMenuListHandle(menus, nbar)) != NULL) {
		SetMenuBar(carbon);
		DisposeHandle(carbon);
	}
	for (i = nbar; i < total; i++)
		InsertMenu(menus[i], -1);
	free(menus);
}

#define MENU(h) void *m = menu_of(h); if (m == NULL) return
void classic_menu_AppendMenu(void *h, const uint8_t *data) { MENU(h); AppendMenu(m, data); }
/* The desk accessories of the resource chain. Carbon's AppendResMenu lists no 'DRVR' resources (Mac OS X has no desk
   accessories), so the classic environment lists them: in alphabetical order, without the unnamed ones and those whose name
   starts with a period or a percent sign (Inside Macintosh volume I, Menu Manager, AddResMenu), and without the NUL with
   which a desk accessory's name starts (Inside Macintosh volume I, Desk Manager). */
static void insert_driver_names(void *menu, uint16_t after)
{
	enum { MOST = 64 };
	static const uint8_t placeholder[] = { 1, 'x' };
	uint8_t name[MOST][256];
	int16_t total = CountResources(0x44525652u), i;
	unsigned count = 0, k;

	for (i = 1; i <= total && count < MOST; i++) {
		void *resource = GetIndResource(0x44525652u, i);
		uint8_t text[256] = { 0 };
		uint32_t type;
		int16_t id;
		unsigned skip;

		if (resource == NULL)
			continue;
		GetResInfo(resource, &id, &type, text);
		skip = text[0] > 0 && text[1] == 0;
		if (text[0] == skip || text[1 + skip] == '.' || text[1 + skip] == '%')
			continue;
		for (k = count; k > 0; k--) {
			unsigned n = name[k - 1][0] < text[0] - skip ? name[k - 1][0] : text[0] - skip;
			int order = strncasecmp((const char *)name[k - 1] + 1, (const char *)text + 1 + skip, n);

			if (order < 0 || (order == 0 && name[k - 1][0] <= text[0] - skip))
				break;
			memcpy(name[k], name[k - 1], 256);
		}
		name[k][0] = (uint8_t)(text[0] - skip);
		memcpy(name[k] + 1, text + 1 + skip, name[k][0]);
		count++;
	}
	for (k = 0; k < count; k++) {
		InsertMenuItem(menu, placeholder, (uint16_t)(after + k));
		SetMenuItemText(menu, (uint16_t)(after + k + 1), name[k]);
	}
}

void classic_menu_AppendResMenu(void *h, uint32_t type)
{
	MENU(h);
	if (type == 0x44525652u)
		insert_driver_names(m, CountMenuItems(m));
	else
		AppendResMenu(m, type);
}
void classic_menu_InsertResMenu(void *h, uint32_t type, int16_t after)
{
	uint16_t count;

	MENU(h);
	count = CountMenuItems(m);
	if (type == 0x44525652u)
		insert_driver_names(m, after < 0 ? 0 : (uint16_t)after < count ? (uint16_t)after : count);
	else
		InsertResMenu(m, type, (uint16_t)after);
}
void classic_menu_InsertMenuItem(void *h, const uint8_t *text, int16_t after) { MENU(h); InsertMenuItem(m, text, (uint16_t)after); }
void classic_menu_DeleteMenuItem(void *h, int16_t item) { MENU(h); DeleteMenuItem(m, (uint16_t)item); }

/* The block of a handle: with 24-bit addressing the master pointer has flag bytes */
static uint8_t *block_of(const void *h)
{
	uint32_t at = classic_get32(h);

	if (menus_env->addr_mask)
		at &= menus_env->addr_mask;
	return at != 0 ? cg_host(menus_env, at) : NULL;
}

/* CalcMenuSize (Inside Macintosh volume I, Menu Manager) computes menuWidth and menuHeight of the menu record its handle holds. A program may hand it a
   record that no menu of ours stands behind, such as a copy of a 'MENU' resource made with HandToHand: it is sized as a menu with the same title and
   items, and the two fields are written back. A record that names a definition function of the program's own is left alone, unless the
   standard definition is asked for its size (any_definition): that definition may pass the message on. Test: tests/m68k-classic/menusize1. */
static void size_record(void *h, bool any_definition)
{
	const uint8_t *p, *end;
	uint8_t *copy;
	int zone = classic_mem_peek() != NULL && classic_mem_peek()->zone != NULL;
	void *m;
	int32_t size;
	uint32_t proc;
	uint16_t n = 0;

	if (h == NULL || menus_env == NULL || (size = zone ? classic24_GetHandleSize(h) : GetHandleSize(h)) <= CLASSIC_MENUINFO_DATA
		|| block_of(h) == NULL)
		return;
	/* a copy, made first: the calls below load resources and allocate, which may move the program's block or purge it */
	if ((copy = malloc((size_t)size)) == NULL)
		return;
	memcpy(copy, block_of(h), (size_t)size);
	proc = classic_get32(copy + CLASSIC_MENUINFO_PROC);
	if (!any_definition && proc != 0 && proc != standard_definition()) {
		free(copy);
		return;
	}
	end = copy + size;
	p = copy + CLASSIC_MENUINFO_DATA;
	if (p + 1 + p[0] > end || (m = NewMenu((int16_t)classic_get16(copy), p)) == NULL) {
		free(copy);
		return;
	}
	/* menuData: the title, then per item its text, icon number, keyboard equivalent, mark and style, and a zero byte after the last one */
	for (p += 1 + p[0]; p < end && p[0] != 0 && p + 1 + p[0] + 4 <= end; p += 1 + p[0] + 4) {
		const uint8_t *q = p + 1 + p[0];

		AppendMenu(m, (const uint8_t *)"\001x");  /* the text is set afterwards, so that none of it is read as a metacharacter */
		SetMenuItemText(m, ++n, p);
		SetItemCmd(m, n, q[1]);
		SetItemMark(m, n, q[2]);
		SetItemStyle(m, n, q[3]);
	}
	CalcMenuSize(m);
	free(copy);
	if (block_of(h) != NULL) {  /* not purged meanwhile */
		classic_put16(block_of(h) + 2, GetMenuWidth(m));
		classic_put16(block_of(h) + 4, GetMenuHeight(m));
	}
	DisposeMenu(m);
}

void classic_menu_CalcMenuSize(void *h)
{
	void *m = menu_of(h);

	if (m != NULL)
		CalcMenuSize(m);
	else
		size_record(h, false);
}

/* The size message of the standard definition (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu Definition
   Procedure"): menuWidth and menuHeight of the record are computed from the items. This is not CalcMenuSize, which sends the message to the
   menu's own definition: one that passes it on to the standard definition would be called again from inside itself. */
static void standard_size(void *h)
{
	struct entry *e = find_handle(h);
	int16_t width = 0, height = 0;

	if (e == NULL) {
		size_record(h, true);
		return;
	}
	_HIMenuStandardSize(e->menu, &width, &height);
	if (block_of(h) != NULL) {
		classic_put16(block_of(h) + 2, (uint16_t)width);
		classic_put16(block_of(h) + 4, (uint16_t)height);
	}
}
/* The row of the point in a standard menu at rect, 0 when it is outside or the item there cannot be chosen: a separator, a disabled item or
   any item of a disabled menu (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu Definition Procedure") */
static int16_t standard_item_at(const uint8_t *items, size_t length, uint32_t flags, const int16_t r[4], int16_t v, int16_t h)
{
	const uint8_t *p = items, *end = items + length;
	int n, row;

	if (v < r[0] || v >= r[2] || h < r[1] || h >= r[3])
		return 0;
	row = (v - r[0]) / CLASSIC_MENU_ROW + 1;
	for (n = 1; n < row && p < end && p[0] != 0; n++)
		p += 1 + p[0] + 4;
	if (p >= end || p[0] == 0 || p + 1 + p[0] + 4 > end || p[1] == '-' || !(flags & 1) || (row < 32 && !(flags >> row & 1)))
		return 0;
	return (int16_t)row;
}

void classic_standard_mdef(int16_t message, void *menu, void *rect, int16_t v, int16_t h, void *which)
{
	enum { DRAW, CHOOSE, SIZE, POPUP };
	uint8_t *copy, *rec;
	int16_t r[4], item, old;
	int32_t size;
	int i;

	if (message == SIZE) {
		standard_size(menu);
		return;
	}
	if (menu == NULL || rect == NULL || (rec = block_of(menu)) == NULL)
		return;
	size = classic_mem_peek() != NULL && classic_mem_peek()->zone != NULL ? classic24_GetHandleSize(menu) : GetHandleSize(menu);
	if (size <= CLASSIC_MENUINFO_DATA || CLASSIC_MENUINFO_DATA + 1 + rec[CLASSIC_MENUINFO_DATA] > size)
		return;
	if (message == POPUP) {  /* the item `which` of the menu goes to the point: top and left */
		item = which != NULL ? (int16_t)classic_get16(which) : 0;
		r[0] = (int16_t)(v - (item > 1 ? item - 1 : 0) * CLASSIC_MENU_ROW);
		r[1] = h;
		r[2] = (int16_t)(r[0] + classic_get16(rec + 4));
		r[3] = (int16_t)(h + classic_get16(rec + 2));
		for (i = 0; i < 4; i++)
			classic_put16((uint8_t *)rect + 2 * i, (uint16_t)r[i]);
		return;
	}
	for (i = 0; i < 4; i++)
		r[i] = (int16_t)classic_get16((const uint8_t *)rect + 2 * i);
	/* a copy: drawing allocates, which may move the program's block or purge it */
	if ((copy = malloc((size_t)size)) == NULL)
		return;
	memcpy(copy, block_of(menu), (size_t)size);
	const uint8_t *items = copy + CLASSIC_MENUINFO_DATA + 1 + copy[CLASSIC_MENUINFO_DATA];
	size_t length = (size_t)(copy + size - items);
	uint32_t flags = classic_get32(copy + 10);
	int16_t box[4] = { r[0], r[1], r[2], r[3] };  /* a Rect of the host */

	if (message == DRAW) {
		_HIStandardMenuDrawItems(items, length, flags, box);
	} else if (message == CHOOSE && which != NULL) {
		old = (int16_t)classic_get16(which);
		item = standard_item_at(items, length, flags, r, v, h);
		if (item != old) {
			if (old > 0)
				_HIStandardMenuInvertItem(box, old);
			if (item > 0)
				_HIStandardMenuInvertItem(box, item);
			classic_put16(which, (uint16_t)item);
		}
	}
	free(copy);
}

void classic_menu_GetMenuItemText(void *h, int16_t item, uint8_t *text) { MENU(h); GetMenuItemText(m, (uint16_t)item, text); }
void classic_menu_SetMenuItemText(void *h, int16_t item, const uint8_t *text) { MENU(h); SetMenuItemText(m, (uint16_t)item, text); }
/* The VAR results of GetItemCmd, GetItemMark and GetItemStyle are words with the value in the low byte: a Pascal CHAR or Style variable,
   the CharParameter of the C headers (Multiversal declares all three INTEGER*) */
static void put_var_byte(void *to, uint8_t v)
{
	if (to != NULL) {
		((uint8_t *)to)[0] = 0;
		((uint8_t *)to)[1] = v;
	}
}

void classic_menu_GetItemCmd(void *h, int16_t item, void *cmd)
{
	int16_t c = 0;

	MENU(h);
	GetItemCmd(m, (uint16_t)item, &c);
	put_var_byte(cmd, (uint8_t)c);
}
/* A character of the Pascal interface is one byte in memory (a VAR CHAR is the address of a byte) and the low byte of its word as an
   argument; Carbon's CharParameter is a 16-bit integer. */
void classic_menu_SetItemCmd(void *h, int16_t item, int16_t cmd) { MENU(h); SetItemCmd(m, (uint16_t)item, (int16_t)(cmd & 0xFF)); }
void classic_menu_GetItemMark(void *h, int16_t item, void *mark)
{
	int16_t c = 0;

	MENU(h);
	GetItemMark(m, (uint16_t)item, &c);
	put_var_byte(mark, (uint8_t)c);
}
void classic_menu_SetItemMark(void *h, int16_t item, int16_t mark) { MENU(h); SetItemMark(m, (uint16_t)item, (int16_t)(mark & 0xFF)); }
void classic_menu_GetItemStyle(void *h, int16_t item, void *style)
{
	uint8_t v = 0;

	MENU(h);
	GetItemStyle(m, (uint16_t)item, &v);
	put_var_byte(style, v);
}
void classic_menu_SetItemStyle(void *h, int16_t item, int16_t style) { MENU(h); SetItemStyle(m, (uint16_t)item, style); }
void classic_menu_InsertMenu(void *h, int16_t before) { MENU(h); InsertMenu(m, before); }
void classic_menu_EnableItem(void *h, int16_t item) { MENU(h); EnableMenuItem(m, (uint16_t)item); }
void classic_menu_DisableItem(void *h, int16_t item) { MENU(h); DisableMenuItem(m, (uint16_t)item); }
void classic_menu_CheckItem(void *h, int16_t item, uint8_t checked) { MENU(h); CheckMenuItem(m, (uint16_t)item, checked); }

int16_t classic_menu_CountMItems(void *h)
{
	void *m = menu_of(h);

	return m ? (int16_t)CountMenuItems(m) : 0;
}

int32_t classic_menu_PopUpMenuSelect(void *h, int16_t top, int16_t left, int16_t item)
{
	void *m = menu_of(h);

	return m ? (int32_t)PopUpMenuSelect(m, top, left, item) : 0;
}

int32_t classic_menu_MenuSelect(uint32_t start_point)
{
	int32_t selection = (int32_t)MenuSelect(start_point);

	return classic_desk_menu_selection != NULL && classic_desk_menu_selection(selection) ? 0 : selection;
}

int32_t classic_menu_MenuKey(int16_t key)
{
	int32_t selection = (int32_t)MenuKey(key);

	return classic_desk_menu_selection != NULL && classic_desk_menu_selection(selection) ? 0 : selection;
}

/* The icon number of an item (the low byte of the ICON resource's id minus 256): a property of the item, which is not drawn */
void classic_menu_SetItemIcon(void *h, int16_t item, uint8_t icon)
{
	uint8_t v = icon;

	MENU(h);
	SetMenuItemProperty(m, (uint16_t)item, ICON_CREATOR, ICON_TAG, 1, &v);
}

void classic_menu_GetItemIcon(void *h, int16_t item, void *icon)
{
	uint8_t v = 0;
	uint32_t actual = 0;
	void *m = menu_of(h);

	if (m != NULL && icon != NULL) {
		if (GetMenuItemProperty(m, (uint16_t)item, ICON_CREATOR, ICON_TAG, 1, &actual, &v) != 0 || actual != 1)
			v = 0;
		classic_put16((uint8_t *)icon, v);
	}
}

/* SetMenuFlash(count): the number of times a chosen item's menu title flashes; the low-memory global MenuFlash holds it. The
   flashing itself is the window system's (Darling's FlashMenuBar). */
void classic_menu_SetMenuFlash(int16_t count)
{
	uint32_t at;
	struct classic_error err;

	if (lowmem != NULL && classic_lowmem_address("MenuFlash", 2, &at, &err) == CLASSIC_OK)
		classic_put16(lowmem + at, (uint16_t)count);
}

/* ---- PowerPC programs of InterfaceLib ----

   Their MenuHandle is the same MenuInfo record (Macintosh Toolbox Essentials, Menu Manager, "The Menu Record"), so the routines of
   InterfaceLib that take or return one reach the functions above, or Carbon's with the handle translated. Carbon programs, which have
   CarbonLib, keep the opaque MenuRef. The records are brought up to date around each of these calls, as around a 68k trap. */

void classic_menus_bind_cfm(const struct classic_glue_env *env)
{
	if (menus_env != NULL)
		return;  /* a 68k program's own, which loads PowerPC code */
	menus_env = env;
	lowmem = (uint8_t *)(uintptr_t)env->lowmem;  /* 0: no block of its own */
	classic_mem_set_dispose_notify(handle_disposed);
}

/* The routines of the table that a PowerPC program imports (the SYNCED ones, the forwarded ones of CFM_FORWARDS, Get and SetControlData and
   DisposeHandle) take their argument words as pointers and handles: the MenuHandle words are read as host pointers, the out words are written through,
   and Carbon gets the other words cut to 32 bits. That is right only where a guest address is the host's, that is with no guest window. In a
   window a routine does nothing and gives what a failed call gives: paramErr from one that returns an OSStatus or an OSErr, else 0 (NULL, no items,
   FALSE, no selection), which a program cannot take for an address or for success. It says so once on stderr. */
static int refused_in_window(const char *name)
{
	static int said;

	if (menus_env == NULL || menus_env->base == NULL)
		return 0;
	if (!said++)
		fprintf(stderr, "classic: %s is not available over a guest base\n", name);
	return 1;
}

static uint32_t refusal(const char *name)
{
	static const char *const status[] = {
		"ChangeMenuAttributes", "ChangeMenuItemAttributes", "CopyMenuItemTextAsCFString", "CopyMenuTitleAsCFString",
		"GetIndMenuItemWithCommandID", "GetFontFamilyFromMenuSelection", "GetMenuAttributes", "GetMenuDefinition",
		"GetMenuFont", "GetMenuItemAttributes", "GetMenuItemCommandID", "GetMenuItemCommandKey",
		"GetMenuItemFontID", "GetMenuItemHierarchicalID", "GetMenuItemIconHandle", "GetMenuItemIndent",
		"GetMenuItemKeyGlyph", "GetMenuItemModifiers", "GetMenuItemProperty", "GetMenuItemPropertySize",
		"GetMenuItemRefCon", "GetMenuItemTextEncoding", "AppendMenuItemText", "AppendMenuItemTextWithCFString",
		"InsertMenuItemText", "InsertMenuItemTextWithCFString", "ReleaseMenu", "RetainMenu",
		"RemoveMenuItemProperty", "SetMenuFont", "SetMenuItemCommandID", "SetMenuItemCommandKey",
		"SetMenuItemFontID", "SetMenuItemHierarchicalID", "SetMenuItemIconHandle", "SetMenuItemIndent",
		"SetMenuItemKeyGlyph", "SetMenuItemModifiers", "SetMenuItemProperty", "SetMenuItemRefCon",
		"SetMenuItemTextEncoding", "SetMenuItemTextWithCFString", "SetMenuTitleIcon", "SetMenuTitleWithCFString",
		"SetMenuDefinition", "UpdateStandardFontMenu", "SetRootMenu", "ContextualMenuSelect",
		"CreateStandardFontMenu", "HMGetMenuItemHelpContent", "HMSetMenuItemHelpContent", "SetMenuItemHierarchicalMenu",
		"GetMenuItemHierarchicalMenu", "CreateNewMenu", "CreateStandardWindowMenu", "HMGetHelpMenuHandle"
	};
	size_t i;

	for (i = 0; i < sizeof status / sizeof status[0]; i++)
		if (strcmp(status[i], name) == 0)
			return (uint32_t)(int32_t)-50;
	return 0;
}

#define SYNCED(ret, name, params, call) \
	static ret cfm_##name params \
	{ \
		ret r; \
		if (refused_in_window(#name)) \
			return (ret)0; \
		classic_menus_before(); \
		r = classic_menu_##call; \
		classic_menus_after(); \
		return r; \
	}
#define SYNCED_VOID(name, params, call) \
	static void cfm_##name params \
	{ \
		if (refused_in_window(#name)) \
			return; \
		classic_menus_before(); \
		classic_menu_##call; \
		classic_menus_after(); \
	}
SYNCED(void *, NewMenu, (int16_t id, const uint8_t *title), NewMenu(id, title))
SYNCED(void *, GetMenu, (int16_t id), GetMenu(id))
SYNCED(void *, GetMenuHandle, (int16_t id), GetMenuHandle(id))
SYNCED(void *, GetNewMBar, (int16_t id), GetNewMBar(id))
SYNCED(void *, GetMenuBar, (void), GetMenuBar())
SYNCED_VOID(SetMenuBar, (void *list), SetMenuBar(list))
SYNCED_VOID(DisposeMenu, (void *h), DisposeMenu(h))
SYNCED_VOID(AppendMenu, (void *h, const uint8_t *data), AppendMenu(h, data))
SYNCED_VOID(AppendResMenu, (void *h, uint32_t type), AppendResMenu(h, type))
SYNCED_VOID(InsertResMenu, (void *h, uint32_t type, int16_t after), InsertResMenu(h, type, after))
SYNCED_VOID(InsertMenuItem, (void *h, const uint8_t *text, int16_t after), InsertMenuItem(h, text, after))
SYNCED_VOID(DeleteMenuItem, (void *h, int16_t item), DeleteMenuItem(h, item))
SYNCED_VOID(CalcMenuSize, (void *h), CalcMenuSize(h))
SYNCED_VOID(GetMenuItemText, (void *h, int16_t item, uint8_t *text), GetMenuItemText(h, item, text))
SYNCED_VOID(SetMenuItemText, (void *h, int16_t item, const uint8_t *text), SetMenuItemText(h, item, text))
SYNCED_VOID(GetItemCmd, (void *h, int16_t item, void *cmd), GetItemCmd(h, item, cmd))
SYNCED_VOID(SetItemCmd, (void *h, int16_t item, int16_t cmd), SetItemCmd(h, item, cmd))
SYNCED_VOID(GetItemMark, (void *h, int16_t item, void *mark), GetItemMark(h, item, mark))
SYNCED_VOID(SetItemMark, (void *h, int16_t item, int16_t mark), SetItemMark(h, item, mark))
SYNCED_VOID(GetItemStyle, (void *h, int16_t item, void *style), GetItemStyle(h, item, style))
SYNCED_VOID(SetItemStyle, (void *h, int16_t item, int16_t style), SetItemStyle(h, item, style))
SYNCED_VOID(InsertMenu, (void *h, int16_t before), InsertMenu(h, before))
SYNCED_VOID(EnableItem, (void *h, int16_t item), EnableItem(h, item))
SYNCED_VOID(DisableItem, (void *h, int16_t item), DisableItem(h, item))
SYNCED_VOID(CheckItem, (void *h, int16_t item, uint8_t checked), CheckItem(h, item, checked))
SYNCED(int16_t, CountMItems, (void *h), CountMItems(h))
SYNCED(int32_t, PopUpMenuSelect, (void *h, int16_t top, int16_t left, int16_t item), PopUpMenuSelect(h, top, left, item))
SYNCED(int32_t, MenuSelect, (uint32_t point), MenuSelect(point))
SYNCED(int32_t, MenuKey, (int16_t key), MenuKey(key))
SYNCED_VOID(SetItemIcon, (void *h, int16_t item, uint8_t icon), SetItemIcon(h, item, icon))
SYNCED_VOID(GetItemIcon, (void *h, int16_t item, void *icon), GetItemIcon(h, item, icon))
SYNCED_VOID(SetMenuFlash, (int16_t count), SetMenuFlash(count))

/* The routines that Carbon runs as they are, with the MenuHandles among the arguments translated: menus is the mask of the arguments
   that are MenuHandles, out the argument that receives one (-1: none), gives whether the result is one. A handle that is not a menu's
   record reaches Carbon as NULL. Every argument is a word in a register or, from the ninth on, on the stack. */
static uint32_t forward(const char *name, void **fn, unsigned menus, int out, int gives, uint32_t a[10])
{
	uint32_t (*f)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
	uint32_t r;
	int i;

	if (refused_in_window(name))
		return refusal(name);
	if (*fn == NULL)
		*fn = classic_glue_import(name);
	f = (__typeof__(f))*fn;
	classic_menus_before();
	for (i = 0; i < 10; i++)
		if (menus >> i & 1)
			a[i] = (uint32_t)(uintptr_t)menu_of((const void *)(uintptr_t)a[i]);
	r = f(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
	if (out >= 0 && a[out] != 0) {
		void **at = (void **)(uintptr_t)a[out];

		*at = handle_of(*at);
	}
	if (gives)
		r = (uint32_t)(uintptr_t)handle_of((void *)(uintptr_t)r);
	classic_menus_after();
	return r;
}

#define CFM_FORWARDS(X) \
	X(ChangeMenuAttributes, 1, -1, 0) X(ChangeMenuItemAttributes, 1, -1, 0) X(CopyMenuItemTextAsCFString, 1, -1, 0) \
	X(CopyMenuTitleAsCFString, 1, -1, 0) X(CountMenuItemsWithCommandID, 1, -1, 0) X(DisableMenuCommand, 1, -1, 0) \
	X(EnableMenuCommand, 1, -1, 0) X(GetIndMenuItemWithCommandID, 1, -1, 0) X(IsMenuCommandEnabled, 1, -1, 0) \
	X(IsMenuItemEnabled, 1, -1, 0) X(MenuHasEnabledItems, 1, -1, 0) X(GetFontFamilyFromMenuSelection, 1, -1, 0) \
	X(GetMenuAttributes, 1, -1, 0) X(GetMenuDefinition, 1, -1, 0) X(GetMenuFont, 1, -1, 0) X(GetMenuHeight, 1, -1, 0) \
	X(GetMenuID, 1, -1, 0) X(GetMenuItemAttributes, 1, -1, 0) X(GetMenuItemCommandID, 1, -1, 0) \
	X(GetMenuItemCommandKey, 1, -1, 0) X(GetMenuItemFontID, 1, -1, 0) X(GetMenuItemHierarchicalID, 1, -1, 0) \
	X(GetMenuItemIconHandle, 1, -1, 0) X(GetMenuItemIndent, 1, -1, 0) X(GetMenuItemKeyGlyph, 1, -1, 0) \
	X(GetMenuItemModifiers, 1, -1, 0) X(GetMenuItemProperty, 1, -1, 0) X(GetMenuItemPropertySize, 1, -1, 0) \
	X(GetMenuItemRefCon, 1, -1, 0) X(GetMenuItemTextEncoding, 1, -1, 0) X(GetMenuRetainCount, 1, -1, 0) \
	X(GetMenuTitle, 1, -1, 0) X(GetMenuType, 1, -1, 0) X(GetMenuWidth, 1, -1, 0) X(InsertFontResMenu, 1, -1, 0) \
	X(InsertIntlResMenu, 1, -1, 0) X(AppendMenuItemText, 1, -1, 0) X(AppendMenuItemTextWithCFString, 1, -1, 0) \
	X(InsertMenuItemText, 1, -1, 0) X(InsertMenuItemTextWithCFString, 1, -1, 0) X(ReleaseMenu, 1, -1, 0) X(RetainMenu, 1, -1, 0) \
	X(RemoveMenuItemProperty, 1, -1, 0) X(SetMenuFont, 1, -1, 0) X(SetMenuHeight, 1, -1, 0) X(SetMenuID, 1, -1, 0) \
	X(SetMenuItemCommandID, 1, -1, 0) X(SetMenuItemCommandKey, 1, -1, 0) X(SetMenuItemFontID, 1, -1, 0) \
	X(SetMenuItemHierarchicalID, 1, -1, 0) X(SetMenuItemIconHandle, 1, -1, 0) X(SetMenuItemIndent, 1, -1, 0) \
	X(SetMenuItemKeyGlyph, 1, -1, 0) X(SetMenuItemModifiers, 1, -1, 0) X(SetMenuItemProperty, 1, -1, 0) \
	X(SetMenuItemRefCon, 1, -1, 0) X(SetMenuItemTextEncoding, 1, -1, 0) X(SetMenuItemTextWithCFString, 1, -1, 0) \
	X(SetMenuTitle, 1, -1, 0) X(SetMenuTitleIcon, 1, -1, 0) X(SetMenuTitleWithCFString, 1, -1, 0) X(SetMenuWidth, 1, -1, 0) \
	X(SetMenuDefinition, 1, -1, 0) X(EnableMenuItem, 1, -1, 0) X(DisableMenuItem, 1, -1, 0) X(CheckMenuItem, 1, -1, 0) \
	X(CountMenuItems, 1, -1, 0) X(UpdateStandardFontMenu, 1, -1, 0) X(SetRootMenu, 1, -1, 0) \
	X(ContextualMenuSelect, 1, -1, 0) X(CreateStandardFontMenu, 1, -1, 0) X(HMGetMenuItemHelpContent, 1, -1, 0) \
	X(HMSetMenuItemHelpContent, 1, -1, 0) X(SetMenuItemHierarchicalMenu, 5, -1, 0) X(GetMenuItemHierarchicalMenu, 1, 2, 0) \
	X(CreateNewMenu, 0, 2, 0) X(CreateStandardWindowMenu, 0, 1, 0) X(HMGetHelpMenuHandle, 0, 0, 0) \
	X(AcquireRootMenu, 0, -1, 1) X(GetControlPopupMenuHandle, 0, -1, 1) X(SetControlPopupMenuHandle, 2, -1, 0) \
	/* no MenuHandle of their own, but they show or change what the records say */ \
	X(DrawMenuBar, 0, -1, 0) X(InvalMenuBar, 0, -1, 0) X(HiliteMenu, 0, -1, 0) X(FlashMenuBar, 0, -1, 0) \
	X(ClearMenuBar, 0, -1, 0) X(DeleteMenu, 0, -1, 0) X(MenuEvent, 0, -1, 0)

#define FORWARD(name, menus, out, gives) \
	static uint32_t cfm_##name(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, uint32_t a7, \
		uint32_t a8, uint32_t a9) \
	{ \
		static void *fn; \
		uint32_t a[10] = { a0, a1, a2, a3, a4, a5, a6, a7, a8, a9 }; \
		return forward(#name, &fn, menus, out, gives, a); \
	}
CFM_FORWARDS(FORWARD)

/* GetControlData and SetControlData with a tag whose data is a popup control's menu (Appearance Manager: kControlPopupButtonMenuRefTag
   'mref', kControlPopupButtonMenuHandleTag 'mhan'; bevel button: kControlBevelButtonMenuRefTag 'mhnd', the owned one 'omrf') */
static bool menu_tag(uint32_t tag)
{
	return tag == 0x6D726566u || tag == 0x6D68616Eu || tag == 0x6D686E64u || tag == 0x6F6D7266u;
}

static int32_t cfm_SetControlData(void *control, int16_t part, uint32_t tag, int32_t size, const void *data)
{
	if (refused_in_window("SetControlData"))
		return -50;
	static int32_t (*f)(void *, int16_t, uint32_t, int32_t, const void *);
	void *menu;
	int32_t r;

	if (!f)
		f = (__typeof__(f))classic_glue_import("SetControlData");
	classic_menus_before();
	if (menu_tag(tag) && size == (int32_t)sizeof menu && data != NULL) {
		menu = menu_of(*(void *const *)data);
		data = &menu;
	}
	r = f(control, part, tag, size, data);
	classic_menus_after();
	return r;
}

static int32_t cfm_GetControlData(void *control, int16_t part, uint32_t tag, int32_t size, void *data, int32_t *actual)
{
	static int32_t (*f)(void *, int16_t, uint32_t, int32_t, void *, int32_t *);
	int32_t r;

	if (refused_in_window("GetControlData"))
		return -50;
	if (!f)
		f = (__typeof__(f))classic_glue_import("GetControlData");
	r = f(control, part, tag, size, data, actual);
	if (r == 0 && menu_tag(tag) && size == (int32_t)sizeof(void *) && data != NULL) {
		*(void **)data = handle_of(*(void **)data);
		classic_menus_after();
	}
	return r;
}

/* DisposeHandle of a MenuHandle is DisposeMenu; other handles go to the program's Memory Manager */
static void (*next_dispose_handle)(void *);

static void cfm_DisposeHandle(void *h)
{
	if (refused_in_window("DisposeHandle"))
		return;
	if (find_handle(h) != NULL) {
		classic_menu_DisposeMenu(h);
		return;
	}
	if (next_dispose_handle == NULL)
		next_dispose_handle = (void (*)(void *))classic_glue_import("DisposeHandle");
	next_dispose_handle(h);
}

classic_ppcmem_fn classic_menu_cfm_routine(const char *name, classic_ppcmem_fn next)
{
#define ROW(n, f) { #n, (classic_ppcmem_fn)cfm_##f },
#define SAME(n) ROW(n, n)
#define FORWARD_ROW(name, menus, out, gives) SAME(name)
	static const struct { const char *name; classic_ppcmem_fn fn; } rows[] = {
		SAME(NewMenu) SAME(GetMenu) ROW(GetRMenu, GetMenu) SAME(GetMenuHandle) ROW(GetMHandle, GetMenuHandle)
		SAME(GetNewMBar) SAME(GetMenuBar) SAME(SetMenuBar) SAME(DisposeMenu) SAME(AppendMenu) SAME(AppendResMenu)
		ROW(AddResMenu, AppendResMenu) SAME(InsertResMenu) SAME(InsertMenuItem) ROW(InsMenuItem, InsertMenuItem)
		SAME(DeleteMenuItem) ROW(DelMenuItem, DeleteMenuItem) SAME(CalcMenuSize) SAME(GetMenuItemText)
		ROW(GetItem, GetMenuItemText) SAME(SetMenuItemText) ROW(SetItem, SetMenuItemText) SAME(GetItemCmd) SAME(SetItemCmd)
		SAME(GetItemMark) SAME(SetItemMark) SAME(GetItemStyle) SAME(SetItemStyle) SAME(InsertMenu) SAME(EnableItem)
		SAME(DisableItem) SAME(CheckItem) SAME(CountMItems) SAME(PopUpMenuSelect) SAME(MenuSelect) SAME(MenuKey)
		SAME(SetItemIcon) SAME(GetItemIcon) SAME(SetMenuFlash) SAME(SetControlData) SAME(GetControlData)
		CFM_FORWARDS(FORWARD_ROW)
	};
	size_t i;

	if (menus_env == NULL)
		return NULL;
	if (strcmp(name, "DisposeHandle") == 0) {
		next_dispose_handle = (void (*)(void *))next;
		return (classic_ppcmem_fn)cfm_DisposeHandle;
	}
	for (i = 0; i < sizeof rows / sizeof rows[0]; i++)
		if (strcmp(rows[i].name, name) == 0)
			return rows[i].fn;
	return NULL;
#undef ROW
#undef SAME
#undef FORWARD_ROW
}

#else

void classic_menus_bind(const struct classic_glue_env *env, uint8_t *low) { (void)env; (void)low; }
void classic_menus_before(void) {}
void classic_menus_after(void) {}

/* a host test calls none of these: the parameters are unused */
#pragma GCC diagnostic ignored "-Wunused-parameter"
#define STUB_VOID(name, params) void classic_menu_##name params {}
void *classic_menu_NewMenu(int16_t id, const uint8_t *title) { (void)id; (void)title; return NULL; }
void *classic_menu_GetMenuHandle(int16_t id) { (void)id; return NULL; }
void *classic_menu_GetMenu(int16_t res_id) { (void)res_id; return NULL; }
void *classic_menu_GetNewMBar(int16_t menu_bar_id) { (void)menu_bar_id; return NULL; }
void *classic_menu_GetMenuBar(void) { return NULL; }
STUB_VOID(SetMenuBar, (void *list))
STUB_VOID(DisposeMenu, (void *h))
STUB_VOID(AppendMenu, (void *h, const uint8_t *data))
STUB_VOID(AppendResMenu, (void *h, uint32_t type))
STUB_VOID(InsertResMenu, (void *h, uint32_t type, int16_t after))
STUB_VOID(InsertMenuItem, (void *h, const uint8_t *text, int16_t after))
STUB_VOID(DeleteMenuItem, (void *h, int16_t item))
STUB_VOID(CalcMenuSize, (void *h))
STUB_VOID(GetMenuItemText, (void *h, int16_t item, uint8_t *text))
STUB_VOID(SetMenuItemText, (void *h, int16_t item, const uint8_t *text))
STUB_VOID(GetItemCmd, (void *h, int16_t item, void *cmd))
STUB_VOID(SetItemCmd, (void *h, int16_t item, int16_t cmd))
STUB_VOID(GetItemMark, (void *h, int16_t item, void *mark))
STUB_VOID(SetItemMark, (void *h, int16_t item, int16_t mark))
STUB_VOID(GetItemStyle, (void *h, int16_t item, void *style))
STUB_VOID(SetItemStyle, (void *h, int16_t item, int16_t style))
STUB_VOID(InsertMenu, (void *h, int16_t before))
STUB_VOID(EnableItem, (void *h, int16_t item))
STUB_VOID(DisableItem, (void *h, int16_t item))
STUB_VOID(CheckItem, (void *h, int16_t item, uint8_t checked))
STUB_VOID(SetItemIcon, (void *h, int16_t item, uint8_t icon))
STUB_VOID(GetItemIcon, (void *h, int16_t item, void *icon))
STUB_VOID(SetMenuFlash, (int16_t count))
STUB_VOID(SetMCInfo, (void *table))
STUB_VOID(DisposeMCInfo, (void *table))
STUB_VOID(SetMCEntries, (int16_t count, void *entries))
void *classic_menu_GetMCInfo(void) { return NULL; }
void *classic_menu_GetMCEntry(int16_t id, int16_t item) { (void)id; (void)item; return NULL; }
int16_t classic_menu_CountMItems(void *h) { (void)h; return 0; }
int32_t classic_menu_PopUpMenuSelect(void *h, int16_t top, int16_t left, int16_t item) { (void)h; (void)top; (void)left; (void)item; return 0; }
int32_t classic_menu_MenuSelect(uint32_t start_point) { (void)start_point; return 0; }
int32_t classic_menu_MenuKey(int16_t key) { (void)key; return 0; }
void classic_standard_mdef(int16_t message, void *menu, void *rect, int16_t v, int16_t h, void *which) { (void)message; (void)menu; (void)rect; (void)v; (void)h; (void)which; }

#endif
