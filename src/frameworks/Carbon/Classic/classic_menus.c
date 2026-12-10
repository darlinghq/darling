/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager (the routines and "Menu Records"); Multiversal
   MenuMgr.yaml (MIT) for the trap words and the signatures. */
#include "classic_menus.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"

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
#endif

/* A host test (no CLASSIC_LATE_BIND) links the record logic and the trap functions' symbols only: a Carbon is not there */
#ifdef CLASSIC_LATE_BIND

struct entry {
	void *menu;           /* the Carbon menu, retained here */
	uint8_t *handle;      /* the master pointer of the MenuHandle: the application's handle */
	struct classic_menu_state last;  /* what the record and the menu agreed on at the last synchronisation */
};

static struct entry *entries;
static size_t nentries, capentries;
static uint8_t *lowmem;
/* the Menu Manager's property that holds an item's icon number (SetItemIcon); a Carbon menu has no icon of its own to draw */
enum { ICON_CREATOR = 0x636C7363 /* 'clsc' */, ICON_TAG = 0x69636F6E /* 'icon' */ };

void classic_menus_bind(uint8_t *low)
{
	lowmem = low;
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

/* The MenuHandle of a Carbon menu: made (and retained) at the first time the application sees the menu */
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
	read_menu(menu, &e->last);
	classic_menu_record_write(*h, &e->last);
	return h;
}

static void *menu_of(const void *handle)
{
	struct entry *e = find_handle(handle);

	return e ? e->menu : NULL;
}

static void push(struct entry *e)
{
	struct classic_menu_state now;
	unsigned i, count = CountMenuItems(e->menu);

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
	classic_menu_record_write(record_of(e), &e->last);
}

void classic_menus_before(void)
{
	size_t i;

	for (i = 0; i < nentries; i++)
		push(&entries[i]);
}

void classic_menus_after(void)
{
	size_t i;

	for (i = 0; i < nentries; i++)
		pull(&entries[i]);
}

/* ---- the traps: the translated MenuHandle and the Carbon call ---- */

void *classic_menu_NewMenu(int16_t id, const uint8_t *title) { return handle_of(NewMenu(id, title)); }
void *classic_menu_GetMenuHandle(int16_t id) { return handle_of(GetMenuHandle(id)); }
void *classic_menu_GetMenu(int16_t res_id) { return handle_of(GetMenu(res_id)); }

void classic_menu_DisposeMenu(void *handle)
{
	struct entry *e = find_handle(handle);

	if (e == NULL)
		return;
	DisposeMenu(e->menu);
	ReleaseMenu(e->menu);
	classic_DisposeHandle(e->handle);
	*e = entries[--nentries];
}

#define MENU(h) void *m = menu_of(h); if (m == NULL) return
void classic_menu_AppendMenu(void *h, const uint8_t *data) { MENU(h); AppendMenu(m, data); }
void classic_menu_AppendResMenu(void *h, uint32_t type) { MENU(h); AppendResMenu(m, type); }
void classic_menu_InsertResMenu(void *h, uint32_t type, int16_t after) { MENU(h); InsertResMenu(m, type, (uint16_t)after); }
void classic_menu_InsertMenuItem(void *h, const uint8_t *text, int16_t after) { MENU(h); InsertMenuItem(m, text, (uint16_t)after); }
void classic_menu_DeleteMenuItem(void *h, int16_t item) { MENU(h); DeleteMenuItem(m, (uint16_t)item); }
void classic_menu_CalcMenuSize(void *h) { MENU(h); CalcMenuSize(m); }
void classic_menu_GetMenuItemText(void *h, int16_t item, uint8_t *text) { MENU(h); GetMenuItemText(m, (uint16_t)item, text); }
void classic_menu_SetMenuItemText(void *h, int16_t item, const uint8_t *text) { MENU(h); SetMenuItemText(m, (uint16_t)item, text); }
/* A character of the Pascal interface is one byte in memory (a VAR CHAR is the address of a byte) and the low byte of its word as an
   argument; Carbon's CharParameter is a 16-bit integer. */
void classic_menu_GetItemCmd(void *h, int16_t item, void *cmd)
{
	int16_t c = 0;

	MENU(h);
	GetItemCmd(m, (uint16_t)item, &c);
	if (cmd != NULL)
		*(uint8_t *)cmd = (uint8_t)c;
}
void classic_menu_SetItemCmd(void *h, int16_t item, int16_t cmd) { MENU(h); SetItemCmd(m, (uint16_t)item, (int16_t)(cmd & 0xFF)); }
void classic_menu_GetItemMark(void *h, int16_t item, void *mark)
{
	int16_t c = 0;

	MENU(h);
	GetItemMark(m, (uint16_t)item, &c);
	if (mark != NULL)
		*(uint8_t *)mark = (uint8_t)c;
}
void classic_menu_SetItemMark(void *h, int16_t item, int16_t mark) { MENU(h); SetItemMark(m, (uint16_t)item, (int16_t)(mark & 0xFF)); }
void classic_menu_GetItemStyle(void *h, int16_t item, void *style) { MENU(h); GetItemStyle(m, (uint16_t)item, style); }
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

void classic_menus_bind(uint8_t *low) { (void)low; }
void classic_menus_before(void) {}
void classic_menus_after(void) {}

/* a host test calls none of these: the parameters are unused */
#pragma GCC diagnostic ignored "-Wunused-parameter"
#define STUB_VOID(name, params) void classic_menu_##name params {}
void *classic_menu_NewMenu(int16_t id, const uint8_t *title) { (void)id; (void)title; return NULL; }
void *classic_menu_GetMenuHandle(int16_t id) { (void)id; return NULL; }
void *classic_menu_GetMenu(int16_t res_id) { (void)res_id; return NULL; }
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
int16_t classic_menu_CountMItems(void *h) { (void)h; return 0; }
int32_t classic_menu_PopUpMenuSelect(void *h, int16_t top, int16_t left, int16_t item) { (void)h; (void)top; (void)left; (void)item; return 0; }

#endif
