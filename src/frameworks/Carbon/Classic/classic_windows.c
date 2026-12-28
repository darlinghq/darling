/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Windows in the application's own storage (classic_windows.h): NewWindow and GetNewWindow with a wStorage that is not NIL, and the calls that
   give a window pointer back, and the window definition functions of the application's 'WDEF' resources, for the launcher, which links no
   framework (classic_late.h). */
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "classic_auxwin.h"
#include "classic_be.h"
#include "classic_callback.h"
#define HI_ADOPTED_DIALOG_LATE
#include "../HIToolbox/src/HIAdoptedDialog.h"
#include "classic_events.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_grafport_internal.h"
#include "classic_idle_trace.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_reshandle.h"
#include "classic_windows.h"
#include "classic_zone.h"

extern uint8_t classic_desk_event(void *event) __attribute__((weak));
extern int classic_desk_window(void *window, int16_t *ref_num) __attribute__((weak));

CLASSIC_LATE(void *, NewWindow, (void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away,
	int32_t ref_con), (storage, bounds, title, visible, proc, behind, go_away, ref_con))
CLASSIC_LATE(void *, GetNewWindow, (int16_t id, void *storage, void *behind), (id, storage, behind))
CLASSIC_LATE(void *, NewCWindow, (void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away,
	int32_t ref_con), (storage, bounds, title, visible, proc, behind, go_away, ref_con))
CLASSIC_LATE(void *, GetNewCWindow, (int16_t id, void *storage, void *behind), (id, storage, behind))
CLASSIC_LATE_VOID(DisposeWindow, (void *window), (window))
CLASSIC_LATE_VOID(GetDialogItem, (void *dialog, int16_t item, void *type, void *handle, void *box), (dialog, item, type, handle, box))
CLASSIC_LATE_VOID(UpdateDialog, (void *dialog, void *region), (dialog, region))
CLASSIC_LATE_VOID(DrawDialog, (void *dialog), (dialog))
CLASSIC_LATE(uint8_t, _HIDialogsAdopt, (void *window, const struct _HIAdoptedItem *items, int count, void *text, int16_t edit_field, int16_t default_item),
	(window, items, count, text, edit_field, default_item))
CLASSIC_LATE_VOID(_HIDialogsRelease, (void *window, int16_t *edit_field), (window, edit_field))
CLASSIC_LATE(uint8_t, IsDialogEvent, (const void *event), (event))
CLASSIC_LATE(uint8_t, DialogSelect, (const void *event, void *dialog, void *hit), (event, dialog, hit))
CLASSIC_LATE(int16_t, FindDialogItem, (void *dialog, uint32_t point), (dialog, point))
CLASSIC_LATE_VOID(SetWindowKind, (void *window, int16_t kind), (window, kind))
CLASSIC_LATE_VOID(SetWRefCon, (void *window, int32_t ref_con), (window, ref_con))
CLASSIC_LATE(uint8_t, GetNextEvent, (int16_t mask, void *event), (mask, event))
CLASSIC_LATE(uint8_t, EventAvail, (int16_t mask, void *event), (mask, event))
CLASSIC_LATE(uint8_t, WaitNextEvent, (int16_t mask, void *event, int32_t sleep, void *mouse_rgn), (mask, event, sleep, mouse_rgn))
CLASSIC_LATE(void *, FrontWindow, (void), ())
CLASSIC_LATE_VOID(GetGWorld, (void *port, void *gdh), (port, gdh))
CLASSIC_LATE_VOID(SizeWindow, (void *window, int16_t w, int16_t h, uint8_t update), (window, w, h, update))
CLASSIC_LATE(int16_t, FindWindow, (uint32_t where, void *window), (where, window))
CLASSIC_LATE(void *, GetResource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE_VOID(HLock, (void *h), (h))
CLASSIC_LATE_VOID(HNoPurge, (void *h), (h))
CLASSIC_LATE_VOID(_HISetClassicWindowDefinitions, (void *resolver), (resolver))
CLASSIC_LATE_VOID(_HISetWindowListObserver, (void *observer), (observer))
CLASSIC_LATE_VOID(_HIWindowGetWMgrPort, (void *port_out), (port_out))
CLASSIC_LATE(void *, GetGrayRgn, (void), ())
/* QuickDraw (QDPorts.c): SetPortBits for a window port; the Rect is top, left, bottom, right */
CLASSIC_LATE(uint8_t, _QDPortSetBitMap, (void *port, char *baseAddr, int16_t rowBytes, const int16_t *bounds), (port, baseAddr, rowBytes, bounds))
/* HIToolbox (MacWindows.c): the program stored a window definition function of its own in windowDefProc */
CLASSIC_LATE_VOID(_HIWindowSetProgramDefinition, (void *window, uint8_t own), (window, own))

/* The classic screen (HIToolbox ClassicScreen.c) and the window ports' buffers (QDDrawing.c) */
CLASSIC_LATE(uint8_t, _HIClassicScreenOn, (void), ())
CLASSIC_LATE(uint8_t, _HIClassicScreenCheck, (void), ())
CLASSIC_LATE(uint8_t, _HIClassicScreenRepaintChanged, (void), ())
CLASSIC_LATE_VOID(_HIClassicScreenAcceptBlock, (void), ())
CLASSIC_LATE(uint8_t, _QDFlushChangedPorts, (void), ())
CLASSIC_LATE(uint8_t, _QDWindowPortsComposeOnScreen, (void), ())
/* HIToolbox (ClassicEvents.c): WaitNextEvent with a time in seconds, and the clock that TickCount counts in microseconds */
CLASSIC_LATE(uint8_t, _HIWaitNextEventFor, (int16_t mask, void *event, double seconds), (mask, event, seconds))
CLASSIC_LATE_VOID(Microseconds, (uint64_t *microseconds), (microseconds))
/* HIToolbox (CarbonEventLoop.c): lets at most that long pass, ending early for a new event, and takes none */
CLASSIC_LATE_VOID(_HIWaitForNewEvent, (double seconds), (seconds))
/* CoreGraphics: the main display's memory, which is qd.screenBits */
CLASSIC_LATE(uint32_t, _CGSDisplayFramebufferGeneration, (void), ())
CLASSIC_LATE(uint64_t, _CGSDisplayFramebufferWrites, (uint32_t display), (display))
CLASSIC_LATE(uint32_t, CGMainDisplayID, (void), ())
CLASSIC_LATE(void *, CGDisplayBaseAddress, (uint32_t display), (display))
CLASSIC_LATE(size_t, CGDisplayBytesPerRow, (uint32_t display), (display))
CLASSIC_LATE(size_t, CGDisplayPixelsHigh, (uint32_t display), (display))

enum { UPDATE_EVT = 6, ACTIVATE_EVT = 8 };

/* On the classic screen the window ports' memory is the screen's (what a window's portBits says), which the Window Manager keeps as a buffer of
   each window and paints into the screen's block: what the 68k wrote into the block since the last call is taken into the windows before the
   call, and what QuickDraw drew is painted into the block after it (and is not the 68k's write), so that the memory the 68k reads and writes is the same through
   portBits and through qd.screenBits at every call (Inside Macintosh: Imaging With QuickDraw, "GrafPort") */
/* A call that Darling makes can call the 68k again (a window definition function that the Window Manager draws with, a control definition), and its
   traps run inside the call: what the Window Manager has drawn so far is not the 68k's write, so the block is taken and painted only around the
   outermost call. */
static int screen_depth;
/* Whether the screen changed since the last poll for events (classic_GetNextEvent), by what the program drew or by what it wrote into it */
static int screen_changed;
enum { SCREEN_CHECKED = 1, SCREEN_FLUSHED = 2 };

static void check_definitions(void);
static void unwatch_definition(void *window);

void classic_screen_before(void)
{
	if (screen_depth == 0)
		check_definitions();
	if (screen_depth++ == 0 && _HIClassicScreenOn() && _HIClassicScreenCheck())
		screen_changed |= SCREEN_CHECKED;
}

void classic_screen_after(void)
{
	if (screen_depth > 0)
		screen_depth--;
	if (screen_depth == 0 && _HIClassicScreenOn()) {
		/* a call that changed the screen's depth (SetDepth) has the screen painted again now, not at the next call, where it would clear
		   what the program wrote into the new screen in between */
		if (_HIClassicScreenRepaintChanged())
			screen_changed |= SCREEN_CHECKED;
		if (_QDFlushChangedPorts())
			screen_changed |= SCREEN_FLUSHED;
		_HIClassicScreenAcceptBlock();
	} else if (screen_depth == 0 && _QDWindowPortsComposeOnScreen()) {
		/* with windows of the window system the windows' pixels are buffers of their own: what QuickDraw drew in them during the call
		   is composed into the screen's memory, which the program reads and writes through portBits and qd.screenBits */
		screen_changed |= SCREEN_FLUSHED;
	}
}

enum { RECORD_PORT_RECT = 16 };

static void *as_storage(void *window)
{
	void *s = classic_alias_storage(window);

	return s ? s : window;
}

void *classic_window_native(const void *window)
{
	void *native = classic_alias_window(window);

	return native ? native : (void *)window;
}

void *classic_window_guest(const void *window)
{
	return as_storage((void *)window);
}

static const struct classic_glue_env *wdef_env;

enum { WDEF_TYPE = 0x57444546 };

static bool set_port_bits(void *window, uint32_t base, uint16_t row_bytes, const int16_t *bounds)
{
	/* the flag bits of the high byte of a 24-bit program's address are not part of it (see cg_ptr) */
	if (wdef_env && wdef_env->addr_mask)
		base &= wdef_env->addr_mask;
	return base != 0 && row_bytes != 0 && (row_bytes & 0xC000u) == 0
		&& _QDPortSetBitMap(window, (char *)(uintptr_t)base, (int16_t)row_bytes, bounds);
}

static void set_own_definition(void *window, bool own)
{
	_HIWindowSetProgramDefinition(window, own ? 1 : 0);
}

/* The storage is the window record (Inside Macintosh: Macintosh Toolbox Essentials, "NewWindow"), and the Window Manager makes a window's
   content region from its port rectangle ("Window Definition Function", wCalcRgns): a program that sets the port rectangle of its window
   in the storage makes the window that size. Darling's window keeps a size of its own, so it is resized to the new rectangle, and the
   port rectangle stays what the program wrote. */
static void port_rect_changed(void *window, const int16_t *was, const int16_t *now)
{
	int32_t w = (int32_t)now[3] - now[1], h = (int32_t)now[2] - now[0];
	uint8_t *rect = (uint8_t *)window + RECORD_PORT_RECT;
	unsigned k;

	if (w <= 0 || h <= 0 || w > INT16_MAX || h > INT16_MAX || (w == (int32_t)was[3] - was[1] && h == (int32_t)was[2] - was[0]))
		return;
	SizeWindow(window, (int16_t)w, (int16_t)h, 0);
	for (k = 0; k < 4; k++)
		classic_put16(rect + 2 * k, (uint16_t)now[k]);
}

static const struct classic_alias_ops ops = { SetWindowKind, SetWRefCon, set_port_bits, set_own_definition, port_rect_changed };

/* ---- The window list ----

   WindowList in low memory names the first window of the list of windows and nextWindow of each window record the one behind it (Inside
   Macintosh: Macintosh Toolbox Essentials, Window Manager, "The Window Record"), and a program walks the list without a call. HIToolbox
   keeps nextWindow of its records and tells an observer when the list changes; here the global is written and a window that the program
   knows by its own storage is named by that storage, in the global and in the records. */
enum { RECORD_NEXT_WINDOW = 144 };

static uint8_t *low_memory;
static void *window_front;

static void publish_window_list(void)
{
	uint8_t *window = window_front;
	uint32_t at;

	if (!wdef_env || !low_memory || classic_lowmem_address("WindowList", 4, &at, &(struct classic_error){ 0 }) != CLASSIC_OK)
		return;
	classic_put32(low_memory + at, window ? cg_guest(wdef_env, as_storage(window)) : 0);
	while (window) {
		uint32_t next = classic_get32(window + RECORD_NEXT_WINDOW);
		uint8_t *behind = next ? cg_ptr(wdef_env, next) : NULL;

		classic_put32(window + RECORD_NEXT_WINDOW, behind ? cg_guest(wdef_env, as_storage(behind)) : 0);
		window = behind;
	}
}

static void window_list_changed(void *front)
{
	window_front = front;
	publish_window_list();
}

static void *register_window(void *storage, void *window)
{
	void *app;

	classic_alias_set_ops(&ops);
	app = classic_alias_add(storage, window);

	if (window && !app) {
		fprintf(stderr, "classic: no memory for the table of windows in the application's storage; the window is not made\n");
		DisposeWindow(window);
	}
	publish_window_list();
	return app;
}

static void forget(void *window)
{
	classic_alias_remove(window);
	unwatch_definition(window);
	publish_window_list();
}

/* The storage of the window that a creator is making: the window's definition function gets its wNew message before the window is in the
   table. NewWindow, GetNewWindow, NewCWindow and GetNewCWindow all make their window through the same resolver and definition function. */
static void *storage_in_making;

static void *making(void *storage)
{
	storage_in_making = storage;
	return storage;
}

/* windowDefProc of the window record holds the handle of the window definition function, the 'WDEF' resource whose ID is the window
   definition ID divided by 16 (Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record" and "Window Definition IDs"). An application
   may keep it, call it for the messages that its own definition leaves to it, and store its own in its place. With 24-bit addressing the
   variation code is in the high byte of the field (Inside Macintosh volume I, "The Window Record"). Darling draws the frame itself and
   never calls through the field. */
enum { RECORD_DEF_PROC = 126, WIND_TYPE = 0x57494E44, WIND_PROC_ID = 8 };

/* The handle that GetResource gives the program: with a zone (24-bit addressing, or a 32-bit program that has one) it is a handle of the
   zone that holds a copy (classic_reshandle.h), else Darling's own */
static struct classic_mem *zone_heap(void)
{
	struct classic_mem *m = classic_mem_peek();

	return m != NULL && m->zone != NULL ? m : NULL;
}

static void *resource_handle(uint32_t type, int16_t id)
{
	return zone_heap() != NULL ? classic24_GetResource((int32_t)type, id) : GetResource(type, id);
}

static void give_definition(void *window, int16_t proc)
{
	uint32_t field;
	void *h;

	if (!window || !wdef_env || (h = resource_handle(WDEF_TYPE, (int16_t)(proc >> 4))) == NULL)
		return;
	if (zone_heap() == NULL)
		HNoPurge(h);
	field = cg_guest(wdef_env, h);
	if (wdef_env->addr_mask)
		field = (field & wdef_env->addr_mask) | (uint32_t)(proc & 15) << 24;
	classic_put32((uint8_t *)window + RECORD_DEF_PROC, field);
}

/* windowDefProc of the windows that the application made without storage of its own: their record is Darling's window, where the
   application stores a definition of its own directly (for a window in its storage classic_alias_before sees the store). `made` is the
   field as the window was made, `seen` as it was last looked at; a different value is the application's store. */
static struct definition { void *window; uint32_t made, seen; } *definitions;
static unsigned definition_count, definition_capacity;
static pthread_mutex_t definition_lock = PTHREAD_MUTEX_INITIALIZER;

static void watch_definition(void *window)
{
	pthread_mutex_lock(&definition_lock);
	if (definition_count == definition_capacity) {
		unsigned capacity = definition_capacity ? definition_capacity * 2 : 8;
		struct definition *grown = realloc(definitions, capacity * sizeof *grown);

		if (!grown) {
			pthread_mutex_unlock(&definition_lock);
			return;
		}
		definitions = grown;
		definition_capacity = capacity;
	}
	definitions[definition_count].window = window;
	definitions[definition_count].made = definitions[definition_count].seen = classic_get32((uint8_t *)window + RECORD_DEF_PROC);
	definition_count++;
	pthread_mutex_unlock(&definition_lock);
}

static void unwatch_definition(void *window)
{
	unsigned i;

	pthread_mutex_lock(&definition_lock);
	for (i = 0; i < definition_count; i++)
		if (definitions[i].window == window) {
			definitions[i] = definitions[--definition_count];
			break;
		}
	pthread_mutex_unlock(&definition_lock);
}

/* before a call: a definition of the application's own is not a document window of the system (MacWindows.c, classicOwnDefinition) */
static void check_definitions(void)
{
	unsigned i;

	if (!definition_count)
		return;
	pthread_mutex_lock(&definition_lock);
	for (i = 0; i < definition_count; i++) {
		struct definition *d = &definitions[i];
		uint32_t now = classic_get32((uint8_t *)d->window + RECORD_DEF_PROC);

		if (now != d->seen) {
			d->seen = now;
			_HIWindowSetProgramDefinition(d->window, now != d->made);
		}
	}
	pthread_mutex_unlock(&definition_lock);
}

/* the window definition ID of a window made from a 'WIND' resource */
static void give_template_definition(void *window, int16_t id)
{
	struct classic_mem *zone;
	uint32_t record;
	void *h;

	if (!window || !wdef_env || (h = resource_handle(WIND_TYPE, id)) == NULL)
		return;
	zone = zone_heap();
	record = zone != NULL ? classic_zone_deref(zone->zone, cg_guest(wdef_env, h)) : classic_get32(h);
	if (record)
		give_definition(window, (int16_t)classic_get16((const uint8_t *)cg_host(wdef_env, record) + WIND_PROC_ID));
}

static void *made(void *storage, void *window)
{
	storage_in_making = NULL;
	if (!storage && window)
		watch_definition(window);
	return register_window(storage, window);
}

void *classic_NewWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con)
{
	void *w = NewWindow(making(storage), bounds, title, visible, proc, behind, go_away, ref_con);

	give_definition(w, proc);
	return made(storage, w);
}

void *classic_GetNewWindow(int16_t id, void *storage, void *behind)
{
	void *w = GetNewWindow(id, making(storage), behind);

	give_template_definition(w, id);
	return made(storage, w);
}

void *classic_NewCWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con)
{
	void *w = NewCWindow(making(storage), bounds, title, visible, proc, behind, go_away, ref_con);

	give_definition(w, proc);
	return made(storage, w);
}

void *classic_GetNewCWindow(int16_t id, void *storage, void *behind)
{
	void *w = GetNewCWindow(id, making(storage), behind);

	give_template_definition(w, id);
	return made(storage, w);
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
	MAX_DIALOG_ITEMS = 256, EVENT_SIZE = 16 };
/* The procedure info of a user item procedure: PROCEDURE (theWindow: WindowPtr; itemNo: INTEGER) */
enum { USER_ITEM_PROC_INFO = 0x000002C0 };

/* A handle of the zone whose master pointer is the block's address (Darling's code reads through it): the block's size, else -1 */
static int32_t program_handle_size(struct classic_mem *zone, uint32_t handle)
{
	int32_t size = handle != 0 ? classic_zone_handle_size(zone->zone, handle) : -1;

	if (size < 0 || classic_get32(cg_host(wdef_env, handle)) != classic_zone_deref(zone->zone, handle))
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

	if (zone == NULL || wdef_env == NULL)
		return -1;
	/* a window record alone (156 bytes) has nothing of a dialog after it */
	block = classic_zone_ptr_size(zone->zone, cg_guest(wdef_env, storage));
	if (block >= 0 && block < DIALOG_RECORD_SIZE)
		return -1;
	items_handle = classic_get32(record + DIALOG_ITEMS);
	size = program_handle_size(zone, items_handle);
	if (size < 2)
		return -1;
	list = cg_host(wdef_env, classic_zone_deref(zone->zone, items_handle));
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
			item->handle = handle != 0 ? cg_host(wdef_env, handle) : NULL;
			break;
		case ITEM_BUTTON:
		case ITEM_CHECKBOX:
		case ITEM_RADIO:
		case ITEM_CONTROL:
			if (handle != 0 && program_handle_size(zone, handle) < 0)
				return -1;
			item->handle = handle != 0 ? cg_host(wdef_env, handle) : NULL;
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
	slot.env = *wdef_env;
	args[0] = cg_guest(wdef_env, storage);
	args[1] = (uint32_t)number;
	classic_cb_invoke(&slot, USER_ITEM_PROC_INFO, args, NULL, 0);
}

/* Before a Dialog Manager call that was handed `window` as a dialog; true if its record is one of the program's own making, and then
   release_dialog(window) follows the call */
static bool adopt_dialog(void *window, uint32_t *handles)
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
	for (i = 0; i < count; i++)
		if ((items[i].type & 0x7F) == ITEM_USER && handles[i] != 0)
			items[i].proc = (void *)adopted_user_item;
	text = classic_get32((const uint8_t *)storage + DIALOG_TEXT_H);
	if (text != 0 && program_handle_size(zone_heap(), text) < 0)
		text = 0;
	return _HIDialogsAdopt(window, items, count, text != 0 ? cg_host(wdef_env, text) : NULL,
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
	window = classic_window_native(cg_host(wdef_env, classic_get32(copy + 2)));
	classic_put32(copy + 2, (uint32_t)(uintptr_t)window);
	return window;
}

uint8_t classic_IsDialogEvent(const void *event)
{
	uint8_t copy[EVENT_SIZE], res;
	void *window;

	if (event == NULL || wdef_env == NULL)
		return IsDialogEvent(event);
	window = event_dialog(event, copy);
	if (!adopt_dialog(window, NULL))
		return IsDialogEvent(event);
	res = IsDialogEvent(copy);
	release_dialog(window);
	return res;
}

uint8_t classic_DialogSelect(const void *event, void *dialog, void *hit)
{
	uint8_t copy[EVENT_SIZE], res;
	void *window;

	if (event == NULL || wdef_env == NULL)
		return DialogSelect(event, dialog, hit);
	window = event_dialog(event, copy);
	if (!adopt_dialog(window, NULL))
		return DialogSelect(event, dialog, hit);
	res = DialogSelect(copy, dialog, hit);
	release_dialog(window);
	if (res && dialog != NULL)
		classic_put32(dialog, cg_guest(wdef_env, classic_alias_storage(window)));
	return res;
}

int16_t classic_FindDialogItem(void *dialog, uint32_t point)
{
	bool adopted = adopt_dialog(dialog, NULL);
	int16_t res = FindDialogItem(dialog, point);

	if (adopted)
		release_dialog(dialog);
	return res;
}

void classic_GetDialogItem(void *dialog, int16_t number, void *type, void *item, void *box)
{
	uint32_t handles[MAX_DIALOG_ITEMS];
	bool adopted = adopt_dialog(dialog, handles);

	GetDialogItem(dialog, number, type, item, box);
	/* the item of a user item is the program's procedure, not what Darling calls for it */
	if (adopted && item != NULL && type != NULL && number >= 1 && (classic_get16(type) & 0x7F) == ITEM_USER)
		classic_put32(item, handles[number - 1]);
	if (adopted)
		release_dialog(dialog);
}

void classic_UpdateDialog(void *dialog, void *region)
{
	bool adopted = adopt_dialog(dialog, NULL);

	UpdateDialog(dialog, region);
	if (adopted)
		release_dialog(dialog);
}

void classic_DrawDialog(void *dialog)
{
	bool adopted = adopt_dialog(dialog, NULL);

	DrawDialog(dialog);
	if (adopted)
		release_dialog(dialog);
}

/* The window's definition function gets its wDispose message inside Darling's DisposeWindow and knows the window by its storage, so the
   entry goes after the disposal. */
static void dispose_and_forget(void *window)
{
	DisposeWindow(window);
	forget(window);
}

/* Darling has no CloseWindow: its window is one record that the window system owns, so closing it is disposing of it, and the application's
   own storage, which Darling never owned, is left as the application had it: readable, and no longer a window. */
void classic_CloseWindow(void *window)
{
	dispose_and_forget(window);
}

void classic_DisposeWindow(void *window)
{
	dispose_and_forget(window);
}

/* an event record: what (2 bytes), message (4 bytes), ...; an update or activate event's message is the window */
static void event_window(uint8_t *event)
{
	uint16_t what = classic_get16(event);
	void *storage;

	if ((what == UPDATE_EVT || what == ACTIVATE_EVT) && (storage = classic_alias_storage((void *)(uintptr_t)classic_get32(event + 2))) != NULL)
		classic_put32(event + 2, (uint32_t)(uintptr_t)storage);
}

/* A program that waits for something to happen asks GetNextEvent again and again (Inside Macintosh volume I, Event Manager: "the program
   polls"), and on a Mac of the time that cost nothing but the processor's idle time. Here the polling is as much work as the program
   itself (the 68k code runs in an interpreter, each call crosses into the host), so a program that is only polling would use a whole
   processor. A program is taken to be waiting when its last calls to GetNextEvent found no event and between them it drew nothing and
   wrote nothing into the screen: 8 calls less than 20 ms apart on the classic screen, 100 ms of them with windows of the window system,
   where a program may also write into the screen's memory with no trap. The call then waits for an event, but only up to the next tick,
   which a program that paces by ticks sees. It does not wait when the program worked itself since the last call returned: 50,000 instructions
   or more, or 1 ms of CPU time when it also ran a trap that is not just a question, which instructions do not measure; nor before
   its thread, the calls included, has used a quarter as much processor time since the last wait as that wait lasted, so that a program
   which computes between its polls keeps at least a fifth of its speed.
   Button and its siblings wait in the same way, on either screen only after 100 ms in which also no trap ran that is not just a question
   (a loop that measures a tick must not wait), and only if the answer is the one given last: they read first, so that a change is given at
   once, wait, and read again. EventAvail, GetOSEvent, OSEventAvail and WaitNextEvent with no sleep wait only when they found nothing,
   and then ask again. A loop that makes several of these calls waits once a round: a call waits only if it was already made since
   the last wait. TickCount never waits, since programs time the machine with it. */
enum { IDLE_POLLS = 8, IDLE_POLL_BUSY_NS = 20000000 };
enum { IDLE_QUIET_NS = 100000000, IDLE_OWN_WORK_NS = 1000000, IDLE_OWN_WORK_INSNS = 50000, IDLE_RUN_SHARE = 4 };
static unsigned idle_polls;
static uint64_t last_poll_ns, quiet_since, last_look, last_worked;
/* the polling calls, and those made since the last wait */
enum { ASKS_GNE, ASKS_BUTTON, ASKS_STILL_DOWN, ASKS_WAIT_MOUSE_UP, ASKS_MOUSE, ASKS_KEYS, ASKS_EVENT_AVAIL, ASKS_GET_OS_EVENT, ASKS_OS_EVENT_AVAIL, ASKS_WNE };
static unsigned asked;
/* the thread's CPU time when the last poll returned and when the last wait ended, and how long that wait was */
static uint64_t poll_returned_cpu, wait_ended_cpu, last_wait_ns;
/* what the program ran since the last poll returned (classic_windows.h); an engine that does not count instructions reports none */
static uint64_t program_insns;
static int program_worked, engine_counts;

void classic_program_ran(uint32_t instructions)
{
	program_insns += instructions;
	engine_counts |= instructions != 0;
}

void classic_program_worked(void)
{
	program_worked = 1;
}

static unsigned program_depth;
static pthread_t program_thread;
static int program_thread_known;

void classic_program_enter(void)
{
	if (program_depth++ == 0) {
		program_thread = pthread_self();
		program_thread_known = 1;
	}
}

void classic_program_leave(void)
{
	program_depth--;
}

/* A routine called back in the middle of a call, or one that another thread runs: it is not the application's own loop */
static int in_callback(void)
{
	return program_depth > 1 || (program_thread_known && !pthread_equal(pthread_self(), program_thread));
}

static uint64_t monotonic_ns(void)
{
	struct timeval tv;

	gettimeofday(&tv, NULL);
	return (uint64_t)tv.tv_sec * 1000000000u + (uint64_t)tv.tv_usec * 1000u;
}

/* CPU time of the calling thread: one system call. It stays 0 if that fails, and then only one wait is ever taken. */
static uint64_t thread_cpu_ns(void)
{
	struct timespec ts = { 0, 0 };

	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
	return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

/* Whether HIToolbox has _HIWaitNextEventFor: with an older one, which has not, no call waits */
static int has_timed_wait(void)
{
	static int has = -1;

	if (has < 0)
		has = classic_glue_import_data("_HIWaitNextEventFor") != NULL;
	return has;
}

/* Whether the screen's memory is as it was at the last look: CoreGraphics' count of the writes, or a copy where it cannot count. */
static int screen_memory_unchanged(void)
{
	static uint32_t seen_generation;
	static uint64_t seen_writes;
	static uint8_t *copy;
	static size_t copy_size;
	static int known;
	uint32_t display = CGMainDisplayID(), generation = _CGSDisplayFramebufferGeneration();
	uint64_t writes = _CGSDisplayFramebufferWrites(display);
	int unchanged = known && generation == seen_generation;

	known = 0;
	if (writes != 0) {
		unchanged = unchanged && writes == seen_writes;
		seen_writes = writes;
		free(copy);
		copy = NULL;
	} else {
		const uint8_t *base = CGDisplayBaseAddress(display);
		size_t size = CGDisplayBytesPerRow(display) * CGDisplayPixelsHigh(display);

		/* the size is the block's only if the display did not change while they were asked for */
		if (base == NULL || size == 0 || _CGSDisplayFramebufferGeneration() != generation)
			return 0;
		unchanged = unchanged && copy != NULL && copy_size == size && memcmp(copy, base, size) == 0;
		if (!unchanged) {
			if (copy == NULL || copy_size != size) {
				free(copy);
				if ((copy = malloc(size)) == NULL)
					return 0;
				copy_size = size;
			}
			memcpy(copy, base, size);
		}
		seen_writes = 0;
	}
	seen_generation = generation;
	known = 1;
	return unchanged;
}

/* What every polling call notes first: whether something happened since the one before */
static void note_asking(uint64_t now)
{
	if (screen_changed || now - last_poll_ns >= IDLE_POLL_BUSY_NS) {
		idle_polls = 0;
		quiet_since = now;
	}
	if (program_worked)
		last_worked = now;
	screen_changed = 0;
	last_poll_ns = now;
}

/* Whether this call may be the one that waits in this round of the program's loop */
static int asked_before(unsigned call)
{
	int before = (asked & 1u << call) != 0;

	asked |= 1u << call;
	return before;
}

/* Whether the program worked itself since its last polling call returned, or has not run long enough since its last wait */
static int program_runs(uint64_t cpu)
{
	uint64_t own = cpu - poll_returned_cpu;

	if (program_insns >= IDLE_OWN_WORK_INSNS || (own >= IDLE_OWN_WORK_NS && (program_worked || !engine_counts))) {
		if (classic_idle_traced)
			classic_idle_trace_count(CLASSIC_IDLE_OWN_WORK);
		return 1;
	}
	if (cpu - wait_ended_cpu < last_wait_ns / IDLE_RUN_SHARE) {
		if (classic_idle_traced)
			classic_idle_trace_count(CLASSIC_IDLE_AFTER_WAIT);
		return 1;
	}
	return 0;
}

/* With windows of the window system a program may write into the screen's memory with no trap: it is looked at 10 times a second at most */
static int memory_written(uint64_t now)
{
	if (last_look > quiet_since && now - last_look < IDLE_QUIET_NS)
		return 0;
	last_look = now;
	if (screen_memory_unchanged())
		return 0;
	quiet_since = now;
	if (classic_idle_traced)
		classic_idle_trace_count(CLASSIC_IDLE_DIRECT_WRITE);
	return 1;
}

static int program_is_waiting(void)
{
	int on = _HIClassicScreenOn(), before;
	uint64_t now = monotonic_ns(), cpu = thread_cpu_ns();

	if (classic_idle_traced) {
		classic_idle_trace_own(cpu - poll_returned_cpu);
		if (screen_changed & SCREEN_CHECKED)
			classic_idle_trace_count(CLASSIC_IDLE_SCREEN_CHECK);
		if (screen_changed & SCREEN_FLUSHED)
			classic_idle_trace_count(CLASSIC_IDLE_PORT_FLUSH);
		if (now - last_poll_ns >= IDLE_POLL_BUSY_NS)
			classic_idle_trace_count(CLASSIC_IDLE_BETWEEN_POLLS);
	}

	int busy = screen_changed || now - last_poll_ns >= IDLE_POLL_BUSY_NS;

	note_asking(now);
	before = asked_before(ASKS_GNE);
	idle_polls = busy ? 0 : idle_polls + 1;
	if (on ? idle_polls < IDLE_POLLS : now - quiet_since < IDLE_QUIET_NS) {
		if (classic_idle_traced && !busy)
			classic_idle_trace_count(CLASSIC_IDLE_STREAK);
		return 0;
	}
	if (!has_timed_wait() || !before || program_runs(cpu))
		return 0;
	return on || !memory_written(now);
}

/* The same for Button and its siblings, whose glue does not look at the classic screen: it is looked at here before a wait */
static int may_wait_asking(unsigned call)
{
	int on = _HIClassicScreenOn(), before;
	uint64_t now = monotonic_ns(), cpu = thread_cpu_ns();

	note_asking(now);
	before = asked_before(call);
	if (now - quiet_since < IDLE_QUIET_NS || now - last_worked < IDLE_QUIET_NS || !before
		|| classic_glue_import_data("_HIWaitForNewEvent") == NULL || program_runs(cpu))
		return 0;
	if (on) {
		classic_screen_before();
		classic_screen_after();
		return !screen_changed;
	}
	return !memory_written(now);
}

/* An event ends the quiet */
static void event_came(void)
{
	idle_polls = 0;
	quiet_since = monotonic_ns();
}

/* The time to the next change of TickCount (OSUtils.cpp counts it from Microseconds) */
static double to_next_tick(void)
{
	uint64_t now, edge;

	Microseconds(&now);
	edge = ((now * 60 / 1000000 + 1) * 1000000 + 59) / 60;
	return (double)(edge - now) / 1e6;
}

static void waited(unsigned call, uint64_t start)
{
	last_poll_ns = monotonic_ns();
	last_wait_ns = last_poll_ns - start;
	wait_ended_cpu = thread_cpu_ns();
	asked = 1u << call;
	if (classic_idle_traced)
		classic_idle_trace_count(CLASSIC_IDLE_WAITED);
}

/* What the program does from here to its next polling call is its own */
static void asking_done(void)
{
	poll_returned_cpu = thread_cpu_ns();
	program_insns = 0;
	program_worked = 0;
}

static void wait_asking(unsigned call)
{
	uint64_t start = monotonic_ns();

	_HIWaitForNewEvent(to_next_tick());
	waited(call, start);
}

/* A call that looks for an event, after it has looked once: with nothing there, whether it waited and is to look again */
static int waited_for_event(unsigned call, uint8_t got)
{
	if (got || !may_wait_asking(call))
		return 0;
	wait_asking(call);
	return 1;
}

static uint8_t event_asked(uint8_t got)
{
	asking_done();
	if (got)
		event_came();
	return got;
}

static uint8_t ask_event(unsigned call, uint8_t (*look)(int16_t mask, void *event), int16_t mask, void *event)
{
	if (in_callback())
		return look(mask, event);

	uint8_t got = look(mask, event);

	if (waited_for_event(call, got))
		got = look(mask, event);
	return event_asked(got);
}

uint8_t classic_EventAvail(int16_t mask, void *event)
{
	uint8_t got = ask_event(ASKS_EVENT_AVAIL, EventAvail, mask, event);

	if (got && event)
		event_window(event);
	return got;
}

uint8_t classic_GetOSEvent(int16_t mask, void *event)
{
	return ask_event(ASKS_GET_OS_EVENT, ClassicGetOSEvent, mask, event);
}

uint8_t classic_OSEventAvail(int16_t mask, void *event)
{
	return ask_event(ASKS_OS_EVENT_AVAIL, ClassicOSEventAvail, mask, event);
}

/* Reads the state that a call asks for, into answer; an answer like the last one given waits, and is read again */
static void ask_state(unsigned call, void (*read)(void *answer), void *out, void *last, size_t size)
{
	uint32_t answer[4];  /* room for the largest, a KeyMap */

	if (in_callback()) {
		read(out);
		return;
	}
	read(answer);
	if (may_wait_asking(call) && memcmp(answer, last, size) == 0) {
		wait_asking(call);
		read(answer);
	}
	if (memcmp(answer, last, size) != 0)
		event_came();
	memcpy(last, answer, size);
	if (out != NULL)
		memcpy(out, answer, size);
	asking_done();
}

static void read_button(void *answer) { *(uint8_t *)answer = ClassicButton(); }
static void read_still_down(void *answer) { *(uint8_t *)answer = ClassicStillDown(); }
static void read_wait_mouse_up(void *answer) { *(uint8_t *)answer = ClassicWaitMouseUp(); }

uint8_t classic_Button(void)
{
	static uint8_t last;
	uint8_t down;

	ask_state(ASKS_BUTTON, read_button, &down, &last, 1);
	return down;
}

uint8_t classic_StillDown(void)
{
	static uint8_t last;
	uint8_t down;

	ask_state(ASKS_STILL_DOWN, read_still_down, &down, &last, 1);
	return down;
}

uint8_t classic_WaitMouseUp(void)
{
	static uint8_t last;
	uint8_t down;

	ask_state(ASKS_WAIT_MOUSE_UP, read_wait_mouse_up, &down, &last, 1);
	return down;
}

/* a Point and a KeyMap, as the calls write them */
void classic_GetMouse(void *where)
{
	static uint8_t last[4];

	ask_state(ASKS_MOUSE, ClassicGetMouse, where, last, sizeof last);
}

void classic_GetKeys(void *keys)
{
	static uint8_t last[16];

	ask_state(ASKS_KEYS, ClassicGetKeys, keys, last, sizeof last);
}

static uint8_t polled_next_event(int16_t mask, void *event)
{
	uint8_t got;

	if (program_is_waiting()) {
		uint64_t start = monotonic_ns();

		got = _HIWaitNextEventFor(mask, event, to_next_tick());
		waited(ASKS_GNE, start);
	} else {
		got = GetNextEvent(mask, event);
	}
	event_asked(got);
	return got;
}

uint8_t classic_GetNextEvent(int16_t mask, void *event)
{
	/* a callback's poll leaves what the waits go by alone */
	uint8_t got = in_callback() ? GetNextEvent(mask, event) : polled_next_event(mask, event);

	if (got && classic_idle_traced)
		classic_idle_trace_count(CLASSIC_IDLE_EVENT);
	if (got && event)
		event_window(event);
	if (got && event && classic_desk_event != NULL && classic_desk_event(event))
		return 0;
	return got;
}

uint8_t classic_WaitNextEvent(int16_t mask, void *event, int32_t sleep, void *mouse_rgn)
{
	uint8_t got;

	if (classic_idle_traced)
		classic_idle_trace_wne(sleep);
	got = classic_WaitNextEventRaw(mask, event, sleep, mouse_rgn);
	/* before the desk layer takes the event: one that it handles is no reason to wait */
	if (in_callback()) {
		/* a callback's call leaves what the waits go by alone */
	} else if (sleep == 0) {
		if (waited_for_event(ASKS_WNE, got))
			got = classic_WaitNextEventRaw(mask, event, sleep, mouse_rgn);
		event_asked(got);
	} else if (got) {
		event_came();
	}

	if (got && event && classic_desk_event != NULL && classic_desk_event(event))
		return 0;
	return got;
}

uint8_t classic_WaitNextEventRaw(int16_t mask, void *event, int32_t sleep, void *mouse_rgn)
{
	uint8_t got = WaitNextEvent(mask, event, sleep, mouse_rgn);

	if (got && event)
		event_window(event);
	return got;
}

void *classic_FrontWindow(void)
{
	return as_storage(FrontWindow());
}

/* The current port as GetPort gives it (classic_grafport.c): a window in the program's storage is that storage */
void classic_GetGWorld(void *port, void *gdh)
{
	GetGWorld(port, gdh);
	if (port)
		classic_put32(port, (uint32_t)(uintptr_t)as_storage((void *)(uintptr_t)classic_get32(port)));
}

int16_t classic_FindWindow(uint32_t where, void *window)
{
	int16_t part = FindWindow(where, window);
	void *found = window != NULL ? (void *)(uintptr_t)classic_get32(window) : NULL;

	/* A click anywhere in an accessory's window is SystemClick's. The menu bar stays the program's, also where it is
	   inside the accessory's window (inMenuBar, 1). */
	if (part != 1 && found != NULL && classic_desk_window != NULL && classic_desk_window(found, NULL))
		part = 2;  /* inSysWindow */

	if (window) {
		uint8_t *slot = window;

		classic_put32(slot, (uint32_t)(uintptr_t)as_storage((void *)(uintptr_t)classic_get32(slot)));
	}
	return part;
}

/* ---- The application's window definition functions ----

   A window definition ID (NewWindow's procID) is 16 times the ID of the 'WDEF' resource that holds the definition function, plus a
   variation code (Inside Macintosh volume I and Macintosh Toolbox Essentials, Window Manager, "Window Definition IDs"). The System has WDEF
   0 (the document windows and the dialog boxes) and WDEF 1 (rDocProc, the rounded-corner windows); any other ID names a definition of the
   application's resource chain, whose 68k code the Window Manager calls with the messages of "Defining Your Own Windows" (wDraw, wHit,
   wCalcRgns, wNew, wDispose, wGrow, wDrawGIcon). HIToolbox has the System's definitions (MacWindows.c); for the others it asks the resolver
   below (_HISetClassicWindowDefinitions), which loads the resource and gives a native function that calls the 68k code. Such a window is a
   document window of the window system, which frames it itself (the definition draws no frame there); on the classic screen the Window Manager
   calls the definition to calculate the window's regions (wCalcRgns), draw its frame (wDraw) and say what part a point is in (wHit). */
enum { WDEF_POOL = 8, WDEF_PROC_INFO = 0x3BB0 };
/* (the procInfo of a window definition function, by the rules of Inside Macintosh: PowerPC System Software, Mixed Mode Manager,
   "Procedure Information": Pascal stack, a 4-byte result, then 2-, 4-, 2- and 4-byte parameters) */

static uint32_t wdef_code[WDEF_POOL];  /* the 68k address of each pool entry's definition function, 0 for unused */

static int32_t wdef_call(unsigned n, int16_t var_code, void *window, int16_t message, int32_t param)
{
	uint32_t args[4], result = 0, port_was = 0;
	const char *why;
	void *storage;
	struct classic_grafport *gp;
	uint8_t *slot;

	if (!wdef_env || !wdef_env->call68k)
		return 0;
	args[0] = (uint32_t)(uint16_t)var_code;
	/* the application knows its window by its storage */
	storage = as_storage(window);
	if (storage == window && storage_in_making)
		storage = storage_in_making;
	args[1] = cg_guest(wdef_env, storage);
	args[2] = (uint32_t)(uint16_t)message;
	args[3] = (uint32_t)param;
	/* thePort is the port the Window Manager made current for the definition (the Window Manager port when it draws the frame, the
	   window's own for its regions and size box), and what it was again afterwards; a PowerPC application's 68K routines have no shadow
	   ports to keep (its ports are Carbon's) */
	gp = classic_grafport_installed();
	slot = gp ? gp->the_port_slot : NULL;
	if (slot) {
		port_was = classic_get32(slot);
		classic_grafport_update_slot(gp);
	}
	why = wdef_env->call68k(wdef_env->call_ctx, wdef_code[n], WDEF_PROC_INFO, args, NULL, 0, &result);
	if (slot)
		classic_put32(slot, port_was);
	if (why)
		fprintf(stderr, "classic: the window definition function at 0x%08x did not run: %s\n", (unsigned)wdef_code[n], why);
	return (int32_t)result;
}

#define WDEF_THUNK(n) \
	static int32_t wdef_thunk_##n(int16_t var_code, void *window, int16_t message, int32_t param) \
	{ \
		return wdef_call(n, var_code, window, message, param); \
	}
WDEF_THUNK(0) WDEF_THUNK(1) WDEF_THUNK(2) WDEF_THUNK(3) WDEF_THUNK(4) WDEF_THUNK(5) WDEF_THUNK(6) WDEF_THUNK(7)
static void *const wdef_thunks[WDEF_POOL] = { (void *)wdef_thunk_0, (void *)wdef_thunk_1, (void *)wdef_thunk_2, (void *)wdef_thunk_3,
	(void *)wdef_thunk_4, (void *)wdef_thunk_5, (void *)wdef_thunk_6, (void *)wdef_thunk_7 };

/* kDocumentWindowClass of Carbon's MacWindows.h */
enum { DOCUMENT_WINDOW_CLASS = 6 };

static uint8_t wdef_resolve(int16_t proc_id, void **proc, uint32_t *cls, uint32_t *attributes)
{
	int16_t id = (int16_t)(proc_id >> 4);
	void *h;
	uint32_t code, checked_handle;
	unsigned i;

	*proc = NULL;
	*cls = DOCUMENT_WINDOW_CLASS;
	*attributes = 0;
	if (id == 1)  /* rDocProc: the rounded-corner document window of the System, which the window system frames as a document window */
		return 1;
	if (id == 0 || !wdef_env)
		return 0;
	/* a program that keeps its resources packed has the routine in the Resource Manager's check-load vector unpack the code (classic_glue.h) */
	if (!classic_checked_code(wdef_env, WDEF_TYPE, id, &code, &checked_handle)) {
		/* the code stays where it is while windows use it (a locked block is neither moved nor purged). With 24-bit addressing it is the
		   copy in the application zone that the 68k code can reach (classic_reshandle.h). */
		if (wdef_env->addr_mask) {
			if ((h = classic24_GetResource((int32_t)WDEF_TYPE, id)) == NULL)
				return 0;
			classic24_HLock(h);
		} else {
			if ((h = GetResource(WDEF_TYPE, id)) == NULL)
				return 0;
			HNoPurge(h);
			HLock(h);
		}
		code = classic_get32(h);  /* the master pointer, as the 68k code sees it */
		if (wdef_env->addr_mask)
			code &= wdef_env->addr_mask;
	}
	if (code == 0)
		return 0;
	for (i = 0; i < WDEF_POOL && wdef_code[i] != code; i++)
		;
	if (i == WDEF_POOL)
		for (i = 0; i < WDEF_POOL && wdef_code[i] != 0; i++)
			;
	if (i == WDEF_POOL)  /* more different definition functions than the pool has thunks */
		return 0;
	wdef_code[i] = code;
	*proc = wdef_thunks[i];
	return 1;
}

/* ---- The Window Manager port and the desktop ---- */

static void put_global(const char *name, void *value)
{
	uint32_t at;

	if (low_memory && classic_lowmem_address(name, 4, &at, &(struct classic_error){ 0 }) == CLASSIC_OK)
		classic_put32(low_memory + at, (uint32_t)(uintptr_t)value);
}

/* InitWindows: creates the Window Manager port and sets the global GrayRgn, the desktop region (Inside Macintosh: Macintosh
   Toolbox Essentials, Window Manager, "Initializing the Window Manager"; MacWindows.c). The port takes memory of the
   application's heap, so it is made here, during the application's initial heap setup. */
void classic_windows_init(void)
{
	void *port = NULL;

	_HIWindowGetWMgrPort(&port);
	put_global("WMgrPort", port);
	put_global("WMgrCPort", port);
	put_global("GrayRgn", GetGrayRgn());
	/* The Window Manager creates its port through QuickDraw port initialization, which makes the new port current. */
	classic_SetPort(port);
}

void classic_GetWMgrPort(void *port_out)
{
	void *port = NULL;

	_HIWindowGetWMgrPort(&port);
	put_global("WMgrPort", port);
	put_global("GrayRgn", GetGrayRgn());
	if (port_out)
		classic_put32(port_out, (uint32_t)(uintptr_t)port);
}

/* GetCWMgrPort(*wPort): the Window Manager's colour port (Macintosh Toolbox Essentials, Window Manager, "GetCWMgrPort"). Every window port of
   Darling is a CGrafPort, the Window Manager's too, so it is the port that GetWMgrPort gives; the global WMgrCPort names it as well. */
void classic_GetCWMgrPort(void *port_out)
{
	void *port = NULL;

	_HIWindowGetWMgrPort(&port);
	put_global("WMgrPort", port);
	put_global("WMgrCPort", port);
	put_global("GrayRgn", GetGrayRgn());
	if (port_out)
		classic_put32(port_out, (uint32_t)(uintptr_t)port);
}

/* SetWinColor (Inside Macintosh: Imaging With QuickDraw, Color Window Manager): the window color table of a window. The windows here keep no color
   table and the Window Manager draws them in the standard colors, so the table is accepted and has no effect, as for a PowerPC application
   (LaunchCFMApp's cfm_tb_set_win_color). */
void classic_SetWinColor(void *window, void *color_table)
{
	(void)window;
	(void)color_table;
}

/* GetAuxWin(theWindow, VAR awHndl): Boolean (Imaging With QuickDraw, "Color Window Manager"). A window has an auxiliary window record only
   when a window color table was attached to it; for any other window the answer is FALSE and awHndl is the handle of the default auxiliary
   window record, the Window Manager's record for the windows with no color table of their own. SetWinColor here keeps no table (above), so
   every window is one without, and the record answered is the default one: a record of the 28 bytes of AuxWinRec, no owner, the next
   record NIL, and the default window color table (wctb 0: five entries, content, frame, text, highlight and title bar part codes 0 to 4).
   GUESS WC1: the colors of the default table (content and title bar white, frame, text and highlight black), which the book does not
   give as numbers. The record and its table are made when first asked for and are the same handles from then on. */
static void *default_aux_win;

static void *make_default_aux_win(void)
{
	uint8_t **table_handle = classic_NewHandleClear(CLASSIC_WCTB_SIZE), **aux_handle;

	if (!table_handle)
		return NULL;
	aux_handle = classic_NewHandleClear(CLASSIC_AUXWIN_SIZE);
	if (!aux_handle) {
		classic_DisposeHandle(table_handle);
		return NULL;
	}
	classic_wctb_fill(*table_handle);
	classic_auxwin_fill(*aux_handle, (uint32_t)(uintptr_t)table_handle);
	return aux_handle;
}

uint8_t classic_GetAuxWin(void *window, void *handle_out)
{
	(void)window;
	if (!default_aux_win)
		default_aux_win = make_default_aux_win();
	if (handle_out)
		classic_put32(handle_out, (uint32_t)(uintptr_t)default_aux_win);
	return 0;
}

void classic_windows_bind(const struct classic_glue_env *env, uint8_t *low)
{
	wdef_env = env;
	low_memory = low;
	_HISetClassicWindowDefinitions((void *)wdef_resolve);
	_HISetWindowListObserver((void *)window_list_changed);
}
