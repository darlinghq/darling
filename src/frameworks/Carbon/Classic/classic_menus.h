/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Menu Manager traps of a 68k application, on the menus of Darling's Menu Manager (HIToolbox). A MenuHandle of the 68k side
   is a Memory Manager handle to a MenuInfo record (classic_menus_record.h) that the application may read and write through
   (menuID, menuWidth, menuHeight, enableFlags, the title in menuData); the menu itself is Carbon's MenuRef, which the record
   follows: before and after a Menu Manager or event trap (classic_menus_trap) a record the application changed is pushed to the
   menu and the menu's state is written to the record. The MenuHandle of the trap's argument or result is translated, so the
   rows are the classic layer's own (trap-status.tsv, fn=classic_menu_*).

   Layering: the Carbon menu stays the one object (a Carbon menu bar, the Window menu, a PowerPC caller see the same menu); the
   record is a view for the programs that dereference a handle. */
#ifndef CLASSIC_MENUS_H
#define CLASSIC_MENUS_H

#include <stdint.h>

#include "classic_menus_record.h"
#include "classic_ppcmem.h"

struct classic_glue_env;

/* The environment that calls the 68k code of the menu definition functions, and the host address of the low-memory block (MenuFlash is
   stored there); also tells Darling's Menu Manager that the Apple menu is the classic application's own */
void classic_menus_bind(const struct classic_glue_env *env, uint8_t *lowmem);
/* Pushes a changed record to its menu (before the trap), and writes the menu's state to the record (after it) */
void classic_menus_before(void);
void classic_menus_after(void);

/* The menu color information table is Darling's Menu Manager's. The low-memory global MenuCInfo holds a handle of the 68k's heap with a
   copy of it in the 68k's byte order, which follows the table around the same traps (and what the program writes through it goes to the
   table), and MenuDisable holds what MenuChoice returns. */

/* The Menu Manager traps trap-status.tsv serves with fn=classic_menu_*. A MenuHandle is the Memory Manager handle of the MenuInfo
   record; the prototypes are visible to the ppc check of the generated glue, which compares them with the traps' result types. */
void *classic_menu_NewMenu(int16_t id, const uint8_t *title);
void *classic_menu_GetMenuHandle(int16_t id);
void *classic_menu_GetMenu(int16_t res_id);
/* A menu list handle of these three is in the documented format (classic_menus_record.h), with the MenuHandles of the records */
void *classic_menu_GetNewMBar(int16_t menu_bar_id);
void *classic_menu_GetMenuBar(void);
void classic_menu_SetMenuBar(void *list);
void classic_menu_DisposeMenu(void *handle);
void classic_menu_AppendMenu(void *h, const uint8_t *data);
void classic_menu_AppendResMenu(void *h, uint32_t type);
void classic_menu_InsertResMenu(void *h, uint32_t type, int16_t after);
void classic_menu_InsertMenuItem(void *h, const uint8_t *text, int16_t after);
void classic_menu_DeleteMenuItem(void *h, int16_t item);
void classic_menu_CalcMenuSize(void *h);
void classic_menu_GetMenuItemText(void *h, int16_t item, uint8_t *text);
void classic_menu_SetMenuItemText(void *h, int16_t item, const uint8_t *text);
void classic_menu_GetItemCmd(void *h, int16_t item, void *cmd);
void classic_menu_SetItemCmd(void *h, int16_t item, int16_t cmd);
void classic_menu_GetItemMark(void *h, int16_t item, void *mark);
void classic_menu_SetItemMark(void *h, int16_t item, int16_t mark);
void classic_menu_GetItemStyle(void *h, int16_t item, void *style);
void classic_menu_SetItemStyle(void *h, int16_t item, int16_t style);
void classic_menu_InsertMenu(void *h, int16_t before);
void classic_menu_EnableItem(void *h, int16_t item);
void classic_menu_DisableItem(void *h, int16_t item);
void classic_menu_CheckItem(void *h, int16_t item, uint8_t checked);
int16_t classic_menu_CountMItems(void *h);
int32_t classic_menu_PopUpMenuSelect(void *h, int16_t top, int16_t left, int16_t item);
int32_t classic_menu_MenuSelect(uint32_t start_point);
int32_t classic_menu_MenuKey(int16_t key);
void classic_menu_SetItemIcon(void *h, int16_t item, uint8_t icon);
void classic_menu_GetItemIcon(void *h, int16_t item, void *icon);
void classic_menu_SetMenuFlash(int16_t count);
void *classic_menu_GetMCInfo(void);
void classic_menu_SetMCInfo(void *table);
void classic_menu_DisposeMCInfo(void *table);
void *classic_menu_GetMCEntry(int16_t id, int16_t item);
void classic_menu_SetMCEntries(int16_t count, void *entries);

/* The standard menu definition (the System's 'MDEF' 0): Darling's, for the stub that the resource holds (classic_run.c, serve_standard_mdef).
   rect (top, left, bottom, right) and which are big-endian in the program's memory; v and h are the point hitPt. */
void classic_standard_mdef(int16_t message, void *menu, void *rect, int16_t v, int16_t h, void *which);

/* For PowerPC programs of InterfaceLib (classic_menus.c): the routine that takes the place of InterfaceLib's routine name, NULL when
   there is none. next is what would serve name otherwise (the program's Memory Manager for DisposeHandle), or NULL. */
void classic_menus_bind_cfm(const struct classic_glue_env *env);
classic_ppcmem_fn classic_menu_cfm_routine(const char *name, classic_ppcmem_fn next);

#endif
