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

/* The host address of the low-memory block (MenuFlash is stored there) */
void classic_menus_bind(uint8_t *lowmem);
/* Pushes a changed record to its menu (before the trap), and writes the menu's state to the record (after it) */
void classic_menus_before(void);
void classic_menus_after(void);

#endif
