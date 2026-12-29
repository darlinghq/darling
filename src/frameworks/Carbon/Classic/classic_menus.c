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
	return (uint8_t *)(uintptr_t)classic_get32(e->handle);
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

		classic_SetHandleSize(e->handle, size);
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
	h = classic_NewHandleClear(CLASSIC_MENUINFO_SIZE);
	if (h == NULL)
		return NULL;
	RetainMenu(menu);
	e = &entries[nentries++];
	e->menu = menu;
	e->handle = (uint8_t *)h;
	e->size = CLASSIC_MENUINFO_SIZE;
	read_menu(menu, &e->last);
	classic_menu_record_write(*h, &e->last);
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

	if (mc_handle == NULL || (data = (const uint8_t *)(uintptr_t)classic_get32(mc_handle)) == NULL)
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
		mc_handle = classic_NewHandleClear((int32_t)size);
	else if (size != mc_size)
		classic_SetHandleSize(mc_handle, (int32_t)size);
	data = mc_handle ? (uint8_t *)(uintptr_t)classic_get32(mc_handle) : NULL;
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
		if (menus_env != NULL)
			mc_store_global("MenuCInfo", cg_guest(menus_env, mc_handle));
	}
	free(words);
}

void *classic_menu_GetMCInfo(void)
{
	uint8_t *copy;

	mc_pull();
	if (mc_handle == NULL || (copy = classic_NewHandle((int32_t)mc_size)) == NULL)
		return NULL;
	memcpy((uint8_t *)(uintptr_t)classic_get32(copy), mc_agreed, mc_size);
	return copy;
}

void classic_menu_SetMCInfo(void *table)
{
	const uint8_t *data;
	uint16_t *words;
	size_t size;

	if (table == NULL || (data = (const uint8_t *)(uintptr_t)classic_get32(table)) == NULL)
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
	classic_DisposeHandle(table);
}

/* A pointer into the table that MenuCInfo holds */
void *classic_menu_GetMCEntry(int16_t id, int16_t item)
{
	uint8_t *data;
	size_t at;

	mc_pull();
	if (mc_handle == NULL || (data = (uint8_t *)(uintptr_t)classic_get32(mc_handle)) == NULL)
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

	if (menus_env == NULL || lowmem == NULL || classic_lowmem_address("MenuList", 4, &at, &err) != CLASSIC_OK)
		return;
	nbar = _HICopyMenuBarMenus(&bar);
	nhier = _HICopyHierarchicalMenus(&hier);
	size = CLASSIC_MENULIST_SIZE(nbar, nhier);
	handles = calloc(nbar + nhier + 1, sizeof *handles);
	titles = calloc(nbar + 1, 1);
	image = malloc(size);
	if (menu_list == NULL)
		menu_list = classic_NewHandleClear((int32_t)(menu_list_size = CLASSIC_MENULIST_SIZE(0, 0)));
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
			classic_SetHandleSize(menu_list, (int32_t)size);
			menu_list_size = size;
		}
		if (classic_get32(menu_list) != 0) {
			memcpy((void *)(uintptr_t)classic_get32(menu_list), image, size);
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
	gp = classic_grafport_active();
	slot = gp->the_port_slot;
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

	if (menus_env == NULL || menu_res == NULL || (data = (const uint8_t *)(uintptr_t)classic_get32(menu_res)) == NULL)
		return;
	id = (int16_t)classic_get16(data + MENU_PROC_ID);
	if (id == 0)
		return;
	/* a program that keeps its resources packed has the routine in the Resource Manager's check-load vector unpack the code (classic_glue.h); its
	   handle is the record's menuProc */
	if (classic_checked_code(menus_env, MDEF_TYPE, id, &checked_code, &proc))
		goto have_proc;
	/* with 24-bit addressing the copy in the application zone that the 68k code can reach (classic_reshandle.h) */
	if (menus_env->addr_mask) {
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
	classic_DisposeHandle(record);
}

/* ---- menu lists: the handles of GetNewMBar, GetMenuBar and SetMenuBar ----

   A program of the classic Mac OS may read a menu list it got from GetNewMBar or GetMenuBar: it is documented (Macintosh Toolbox Essentials,
   Menu Manager, "The Menu List"; classic_menus_record.h), and a program takes the MenuHandle of its first menu from offset 6 to add the desk
   accessories to it. Darling's Menu Manager keeps its own list format, so these three traps translate: the handle the program sees is a new
   handle of its heap in the documented format, with the MenuHandles of the MenuInfo records. */

static void *new_menu_list(const uint32_t *bar, const uint8_t *titles, unsigned nbar, const uint32_t *hier, unsigned nhier)
{
	size_t size = CLASSIC_MENULIST_SIZE(nbar, nhier);
	uint8_t **h = classic_NewHandleClear((int32_t)size);

	if (h != NULL)
		classic_menu_list_write(*h, bar, titles, nbar, hier, nhier);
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
	if (menu_list == NULL || classic_get32(menu_list) == 0 || (list = classic_NewHandleClear((int32_t)menu_list_size)) == NULL)
		return NULL;
	memcpy(*(uint8_t **)list, (const void *)(uintptr_t)classic_get32(menu_list), menu_list_size);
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
	menus = menus_of_list((const uint8_t *)(uintptr_t)classic_get32(list), size, &nbar, &total);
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
   items, and the two fields are written back. A record that names a definition function of the program's own is left alone.
   Test: tests/m68k-classic/menusize1. */
static void size_record(void *h)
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
	if (proc != 0 && proc != standard_definition()) {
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
		size_record(h);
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
		classic_menu_CalcMenuSize(menu);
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
