/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* Dialog records that a program makes itself (a window in its own storage, with the fields of a DialogRecord filled by the program:
   Inside Macintosh volume I, Dialog Manager, "The DialogRecord Data Type"). The classic layer reads and checks the record and hands
   the Dialog Manager what it holds, before each call that names the window as a dialog. Private to Darling. */
#ifndef HI_ADOPTED_DIALOG_H
#define HI_ADOPTED_DIALOG_H

#include <stdint.h>

/* Plain types: the classic layer includes no framework header */

struct _HIAdoptedItem {
	void *handle;           /* the program's handle: the text of static and edit text, the control of control items, else NULL */
	int16_t top, left, bottom, right;
	uint8_t type;           /* with itemDisable */
	int16_t resourceID;     /* pictures, icons and 'CNTL' controls */
	void *proc;             /* user items: a UserItemUPP */
};

/* The classic layer binds the two functions at run time (classic_late.h) and defines HI_ADOPTED_DIALOG_LATE */
#ifndef HI_ADOPTED_DIALOG_LATE

/* Makes the dialog object over a window that is not a dialog of the Dialog Manager's making, or brings it up to date, for the length
   of one call: each _HIDialogsAdopt that returns true is matched by a _HIDialogsRelease, and the object goes with the last one. The
   handles and the record textH stay the program's: they are read and never disposed. editField is the record's (the item less one,
   -1 for none). */
uint8_t _HIDialogsAdopt(void *window, const struct _HIAdoptedItem *items, int count, void *textH, int16_t editField, int16_t aDefItem);
/* Ends the call: stores the record's editField, which the call may have moved to another item */
void _HIDialogsRelease(void *window, int16_t *editField);

#endif

#endif
