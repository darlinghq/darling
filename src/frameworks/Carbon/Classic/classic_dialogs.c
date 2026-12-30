/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Dialog Manager calls on a dialog record that the program makes itself (classic_windows.h), for the launcher, which links no
   framework (classic_late.h). */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "classic_be.h"
#include "classic_callback.h"
#include "classic_glue.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_windows.h"
#include "classic_zone.h"

#define HI_ADOPTED_DIALOG_LATE
#include "../HIToolbox/src/HIAdoptedDialog.h"

CLASSIC_LATE(void *, FrontWindow, (void), ())
CLASSIC_LATE_VOID(GetDialogItem, (void *dialog, int16_t item, void *type, void *handle, void *box), (dialog, item, type, handle, box))
CLASSIC_LATE_VOID(UpdateDialog, (void *dialog, void *region), (dialog, region))
CLASSIC_LATE_VOID(DrawDialog, (void *dialog), (dialog))
CLASSIC_LATE_VOID(SetDialogItem, (void *dialog, int16_t number, int16_t type, void *item, void *box), (dialog, number, type, item, box))
CLASSIC_LATE_VOID(HideDialogItem, (void *dialog, int16_t number), (dialog, number))
CLASSIC_LATE_VOID(ShowDialogItem, (void *dialog, int16_t number), (dialog, number))
CLASSIC_LATE_VOID(SelectDialogItemText, (void *dialog, int16_t number, int16_t start, int16_t end), (dialog, number, start, end))
CLASSIC_LATE(uint8_t, _HIDialogsAdopt, (void *window, const struct _HIAdoptedItem *items, int count, void *text, int16_t edit_field, int16_t default_item),
	(window, items, count, text, edit_field, default_item))
CLASSIC_LATE_VOID(_HIDialogsRelease, (void *window, int16_t *edit_field), (window, edit_field))
CLASSIC_LATE(uint8_t, IsDialogEvent, (const void *event), (event))
CLASSIC_LATE(uint8_t, DialogSelect, (const void *event, void *dialog, void *hit), (event, dialog, hit))
CLASSIC_LATE(int16_t, FindDialogItem, (void *dialog, uint32_t point), (dialog, point))
CLASSIC_LATE(uint8_t, StdFilterProc, (void *dialog, void *event, void *hit), (dialog, event, hit))

enum { PARAM_ERR = -50 };

static uint32_t std_filter_stub;

/* The window of an update or activate event is, to the program, the address of the window's record, which for a dialog in the program's
   own storage is not the window that Darling's Dialog Manager names; a filter procedure compares it with its dialog */
static void filter_event(void *event)
{
	uint16_t what = classic_get16(event);
	uint8_t *message = (uint8_t *)event + 2;

	if (what == 6 /* updateEvt */ || what == 8 /* activateEvt */)
		classic_put32(message, (uint32_t)(uintptr_t)classic_window_guest((void *)(uintptr_t)classic_get32(message)));
}

void classic_dialogs_set_std_filter(uint32_t address)
{
	classic_cb_filter_event = filter_event;
	std_filter_stub = address;
}

/* Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager, GetStdFilterProc: the standard filter procedure, for a filter procedure that
   leaves the events it does not handle itself to it */
int16_t classic_GetStdFilterProc(void *proc)
{
	if (proc == NULL || std_filter_stub == 0)
		return PARAM_ERR;
	classic_put32(proc, std_filter_stub);
	return 0;
}

uint8_t classic_StdFilterProc(void *dialog, void *event, void *hit)
{
	return StdFilterProc(dialog, event, hit);
}

/* an event record: what (2 bytes), message (4 bytes), ... */
enum { UPDATE_EVT = 6, ACTIVATE_EVT = 8 };

static struct classic_mem *zone_heap(void)
{
	struct classic_mem *m = classic_mem_peek();

	return m != NULL && m->zone != NULL ? m : NULL;
}

/* ---- Dialog records of the program's own making ----

   A program may make a window in its own storage, fill the fields of a DialogRecord after the WindowRecord itself (Inside Macintosh
   volume I, Dialog Manager, "The DialogRecord Data Type") and hand the window to the Dialog Manager. The record is read at each such
   call: the fields are the program's and may change in between. Nothing is taken from storage that cannot hold a DialogRecord, or from
   an items handle that is not a handle of the program's zone holding exactly an item list. */
/* The item types (Inside Macintosh volume I, Dialog Manager), without the itemDisable bit */
enum { ITEM_USER = 0, ITEM_BUTTON = 4, ITEM_CHECKBOX = 5, ITEM_RADIO = 6, ITEM_CONTROL = 7, ITEM_STATIC_TEXT = 8,
	ITEM_EDIT_TEXT = 16, ITEM_ICON = 32, ITEM_PICTURE = 64 };
enum { DIALOG_ITEMS = 156, DIALOG_TEXT_H = 160, DIALOG_EDIT_FIELD = 164, DIALOG_DEFAULT_ITEM = 168, DIALOG_RECORD_SIZE = 170,
	MAX_DIALOG_ITEMS = 256, EVENT_SIZE = 16, HIDDEN_OFFSET = 16384, HIDDEN_FROM = 8192 };
/* The procedure info of a user item procedure: PROCEDURE (theWindow: WindowPtr; itemNo: INTEGER) */
enum { USER_ITEM_PROC_INFO = 0x000002C0 };

/* A handle of the zone whose master pointer is the block's address (Darling's code reads through it): the block's size, else -1 */
static int32_t program_handle_size(struct classic_mem *zone, uint32_t handle)
{
	CLASSIC_ZONE_LOCKED(zone->zone);
	int32_t size = handle != 0 ? classic_zone_handle_size(zone->zone, handle) : -1;

	if (size < 0 || classic_get32(cg_host(classic_windows_env(), handle)) != classic_zone_deref(zone->zone, handle))
		return -1;
	return size;
}

/* The item list of the record in `storage`: the number of items, their fields in `items` and the value of each item's handle field in
   `handles`, or -1 if the record holds no item list */
static int dialog_items(void *storage, struct _HIAdoptedItem *items, uint32_t *handles)
{
	struct classic_mem *zone = zone_heap();
	const uint8_t *record = storage, *list;
	uint32_t items_handle;
	int32_t block, size, at = 2;
	int count, i;

	if (zone == NULL || classic_windows_env() == NULL)
		return -1;
	/* a window record alone (156 bytes) has nothing of a dialog after it */
	block = classic_zone_ptr_size(zone->zone, cg_guest(classic_windows_env(), storage));
	if (block >= 0 && block < DIALOG_RECORD_SIZE)
		return -1;
	items_handle = classic_get32(record + DIALOG_ITEMS);
	size = program_handle_size(zone, items_handle);
	if (size < 2)
		return -1;
	list = cg_host(classic_windows_env(), classic_zone_deref(zone->zone, items_handle));
	count = (int16_t)classic_get16(list) + 1;
	if (count < 0 || count > MAX_DIALOG_ITEMS)
		return -1;
	for (i = 0; i < count; i++) {
		struct _HIAdoptedItem *item = &items[i];
		const uint8_t *p = list + at;
		uint32_t handle;
		unsigned length, kind;

		if (size - at < 14 || (length = p[13]) > (unsigned)(size - at - 14))
			return -1;
		handle = classic_get32(p);
		kind = p[12] & 0x7F;
		memset(item, 0, sizeof *item);
		item->top = (int16_t)classic_get16(p + 4);
		item->left = (int16_t)classic_get16(p + 6);
		item->bottom = (int16_t)classic_get16(p + 8);
		item->right = (int16_t)classic_get16(p + 10);
		item->type = p[12];
		handles[i] = handle;
		switch (kind) {
		case ITEM_STATIC_TEXT:
		case ITEM_EDIT_TEXT:
			if (handle != 0 && program_handle_size(zone, handle) < 0)
				return -1;
			item->handle = handle != 0 ? cg_host(classic_windows_env(), handle) : NULL;
			break;
		case ITEM_BUTTON:
		case ITEM_CHECKBOX:
		case ITEM_RADIO:
		case ITEM_CONTROL:
			/* a ControlHandle is Darling's control, not a handle of the zone: _HIDialogsAdopt knows the window's */
			item->handle = handle != 0 ? cg_host(classic_windows_env(), handle) : NULL;
			break;
		case ITEM_USER:
		case ITEM_ICON:
		case ITEM_PICTURE:
			break;
		default:
			return -1;
		}
		if ((kind == ITEM_PICTURE || kind == ITEM_ICON || kind == ITEM_CONTROL) && length >= 2)
			item->resourceID = (int16_t)classic_get16(p + 14);
		at += 14 + (int32_t)length + (int32_t)(length & 1);
	}
	/* nothing after the last item but its pad byte, which may be missing */
	return at == size || (at == size + 1 && (size & 1)) || (count == 0 && size == 2) ? count : -1;
}

/* What Darling's Dialog Manager calls for a user item of such a record: the program's procedure, whose address the item list holds */
static void adopted_user_item(void *dialog, int16_t number)
{
	struct _HIAdoptedItem items[MAX_DIALOG_ITEMS];
	uint32_t handles[MAX_DIALOG_ITEMS], args[2];
	void *storage = classic_alias_storage(dialog);
	struct classic_cb_slot slot;

	if (storage == NULL || number < 1 || number > dialog_items(storage, items, handles) || handles[number - 1] == 0)
		return;
	slot.proc = handles[number - 1];
	slot.env = *classic_windows_env();
	args[0] = cg_guest(classic_windows_env(), storage);
	args[1] = (uint32_t)number;
	classic_cb_invoke(&slot, USER_ITEM_PROC_INFO, args, NULL, 0);
}

/* Before a Dialog Manager call that was handed `window` as a dialog; true if its record is one of the program's own making, and then
   release_dialog(window) follows the call */
static bool adopt_dialog(void *window, uint32_t *handles, int *counted)
{
	struct _HIAdoptedItem items[MAX_DIALOG_ITEMS];
	uint32_t own[MAX_DIALOG_ITEMS];
	void *storage = window != NULL ? classic_alias_storage(window) : NULL;
	uint32_t text;
	int count, i;

	if (storage == NULL)
		return false;
	if (handles == NULL)
		handles = own;
	count = dialog_items(storage, items, handles);
	if (count < 0)
		return false;
	if (counted != NULL)
		*counted = count;
	for (i = 0; i < count; i++)
		if ((items[i].type & 0x7F) == ITEM_USER && handles[i] != 0)
			items[i].proc = (void *)adopted_user_item;
	text = classic_get32((const uint8_t *)storage + DIALOG_TEXT_H);
	if (text != 0 && program_handle_size(zone_heap(), text) < 0)
		text = 0;
	return _HIDialogsAdopt(window, items, count, text != 0 ? cg_host(classic_windows_env(), text) : NULL,
		(int16_t)classic_get16((const uint8_t *)storage + DIALOG_EDIT_FIELD),
		(int16_t)classic_get16((const uint8_t *)storage + DIALOG_DEFAULT_ITEM));
}

static void release_dialog(void *window)
{
	int16_t edit_field = -1;
	uint8_t *storage;

	_HIDialogsRelease(window, &edit_field);
	storage = classic_alias_storage(window);
	if (storage != NULL)
		classic_put16(storage + DIALOG_EDIT_FIELD, (uint16_t)edit_field);
}

/* The window that a dialog event belongs to (Inside Macintosh volume I, Dialog Manager, IsDialogEvent), and the event as Darling's
   Dialog Manager takes it: the message of an update or activate event naming its window */
static void *event_dialog(const void *event, uint8_t *copy)
{
	uint16_t what = classic_get16(event);
	void *window;

	memcpy(copy, event, EVENT_SIZE);
	if (what != UPDATE_EVT && what != ACTIVATE_EVT)
		return FrontWindow();
	window = classic_window_native(cg_host(classic_windows_env(), classic_get32(copy + 2)));
	classic_put32(copy + 2, (uint32_t)(uintptr_t)window);
	return window;
}

uint8_t classic_IsDialogEvent(const void *event)
{
	uint8_t copy[EVENT_SIZE], res;
	void *window;

	if (event == NULL || classic_windows_env() == NULL)
		return IsDialogEvent(event);
	window = event_dialog(event, copy);
	if (!adopt_dialog(window, NULL, NULL))
		return IsDialogEvent(copy);  /* a dialog of Darling's, perhaps in the program's storage */
	res = IsDialogEvent(copy);
	release_dialog(window);
	return res;
}

uint8_t classic_DialogSelect(const void *event, void *dialog, void *hit)
{
	uint8_t copy[EVENT_SIZE], res;
	void *window;
	bool adopted;

	if (event == NULL || classic_windows_env() == NULL)
		return DialogSelect(event, dialog, hit);
	window = event_dialog(event, copy);
	adopted = adopt_dialog(window, NULL, NULL);
	res = DialogSelect(copy, dialog, hit);
	if (adopted)
		release_dialog(window);
	/* the dialog as the program knows it */
	if (res && dialog != NULL && (window = (void *)(uintptr_t)classic_get32(dialog)) != NULL)
		classic_put32(dialog, cg_guest(classic_windows_env(), classic_window_guest(window)));
	return res;
}

int16_t classic_FindDialogItem(void *dialog, uint32_t point)
{
	bool adopted = adopt_dialog(dialog, NULL, NULL);
	int16_t res = FindDialogItem(dialog, point);

	if (adopted)
		release_dialog(dialog);
	return res;
}

void classic_GetDialogItem(void *dialog, int16_t number, void *type, void *item, void *box)
{
	uint32_t handles[MAX_DIALOG_ITEMS];
	int count = 0;
	bool adopted = adopt_dialog(dialog, handles, &count);

	GetDialogItem(dialog, number, type, item, box);
	/* the item of a user item is the program's procedure, not what Darling calls for it */
	if (adopted && item != NULL && type != NULL && number >= 1 && number <= count && (classic_get16(type) & 0x7F) == ITEM_USER)
		classic_put32(item, handles[number - 1]);
	if (adopted)
		release_dialog(dialog);
}

/* The item `number` in the list of a record that adopt_dialog accepted, to write into: the Dialog Manager keeps what SetDialogItem,
   HideDialogItem and ShowDialogItem change in the item list (Macintosh Toolbox Essentials, "Dialog Manager"), and the list is the program's */
static uint8_t *list_item(void *dialog, int16_t number)
{
	struct _HIAdoptedItem items[MAX_DIALOG_ITEMS];
	uint32_t handles[MAX_DIALOG_ITEMS], items_handle;
	const uint8_t *storage = classic_alias_storage(dialog);
	struct classic_mem *zone = zone_heap();
	uint8_t *p;
	int count, i;

	if (storage == NULL || (count = dialog_items((void *)storage, items, handles)) < 0 || number < 1 || number > count)
		return NULL;
	items_handle = classic_get32(storage + DIALOG_ITEMS);
	p = (uint8_t *)cg_host(classic_windows_env(), classic_zone_deref(zone->zone, items_handle)) + 2;
	for (i = 1; i < number; i++)
		p += 14 + p[13] + (p[13] & 1);
	return p;
}

void classic_SetDialogItem(void *dialog, int16_t number, int16_t type, void *item, void *box, uint32_t raw_item)
{
	bool adopted = adopt_dialog(dialog, NULL, NULL);
	uint8_t *p;

	SetDialogItem(dialog, number, type, item, box);
	if (!adopted)
		return;
	release_dialog(dialog);
	p = list_item(dialog, number);
	if (p == NULL)
		return;
	/* type, handle and rectangle, also for an item of another kind (the next call reads the list again, and takes a button only
	   when its handle is a control of the window); a user item's handle field is the routine itself */
	p[12] = (uint8_t)type;
	if ((type & 0x7F) == ITEM_USER)
		classic_put32(p, raw_item);
	else
		classic_put32(p, item != NULL ? cg_guest(classic_windows_env(), item) : 0);
	if (box != NULL)
		memcpy(p + 4, box, 8);
}

/* A hidden item has 16384 added to the left and right of its rectangle (Macintosh Toolbox Essentials, "HideDialogItem") */
static void set_hidden(void *dialog, int16_t number, bool hidden)
{
	bool adopted = adopt_dialog(dialog, NULL, NULL);
	uint8_t *p;

	if (hidden)
		HideDialogItem(dialog, number);
	else
		ShowDialogItem(dialog, number);
	if (!adopted)
		return;
	release_dialog(dialog);
	p = list_item(dialog, number);
	if (p != NULL && ((int16_t)classic_get16(p + 6) >= HIDDEN_FROM) != hidden) {
		const int by = hidden ? HIDDEN_OFFSET : -HIDDEN_OFFSET;

		classic_put16(p + 6, (uint16_t)((int16_t)classic_get16(p + 6) + by));
		classic_put16(p + 10, (uint16_t)((int16_t)classic_get16(p + 10) + by));
	}
}

void classic_HideDialogItem(void *dialog, int16_t number)
{
	set_hidden(dialog, number, true);
}

void classic_ShowDialogItem(void *dialog, int16_t number)
{
	set_hidden(dialog, number, false);
}

void classic_SelectDialogItemText(void *dialog, int16_t number, int16_t start, int16_t end)
{
	bool adopted = adopt_dialog(dialog, NULL, NULL);

	SelectDialogItemText(dialog, number, start, end);
	if (adopted)
		release_dialog(dialog);
}

void classic_UpdateDialog(void *dialog, void *region)
{
	bool adopted = adopt_dialog(dialog, NULL, NULL);

	UpdateDialog(dialog, region);
	if (adopted)
		release_dialog(dialog);
}

void classic_DrawDialog(void *dialog)
{
	bool adopted = adopt_dialog(dialog, NULL, NULL);

	DrawDialog(dialog);
	if (adopted)
		release_dialog(dialog);
}
