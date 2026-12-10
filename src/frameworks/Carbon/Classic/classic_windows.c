/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Windows in the application's own storage (classic_windows.h): NewWindow and GetNewWindow with a wStorage that is not NIL, and the calls that
   give a window pointer back, for the launcher, which links no framework (classic_late.h). */
#include <stdint.h>
#include <string.h>

#include "classic_be.h"
#include "classic_glue.h"
#include "classic_late.h"
#include "classic_windows.h"

CLASSIC_LATE(void *, NewWindow, (void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away,
	int32_t ref_con), (storage, bounds, title, visible, proc, behind, go_away, ref_con))
CLASSIC_LATE(void *, GetNewWindow, (int16_t id, void *storage, void *behind), (id, storage, behind))
CLASSIC_LATE_VOID(CloseWindow, (void *window), (window))
CLASSIC_LATE_VOID(DisposeWindow, (void *window), (window))
CLASSIC_LATE(uint8_t, GetNextEvent, (int16_t mask, void *event), (mask, event))
CLASSIC_LATE(uint8_t, WaitNextEvent, (int16_t mask, void *event, int32_t sleep, void *mouse_rgn), (mask, event, sleep, mouse_rgn))
CLASSIC_LATE(void *, FrontWindow, (void), ())
CLASSIC_LATE(int16_t, FindWindow, (uint32_t where, void *window), (where, window))

enum { UPDATE_EVT = 6, ACTIVATE_EVT = 8 };

static void *as_storage(void *window)
{
	void *s = classic_alias_storage(window);

	return s ? s : window;
}

static void *register_window(void *storage, void *window)
{
	return classic_alias_add(storage, window);
}

static void forget(void *window)
{
	classic_alias_remove(window);
}

void *classic_NewWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con)
{
	return register_window(storage, NewWindow(storage, bounds, title, visible, proc, behind, go_away, ref_con));
}

void *classic_GetNewWindow(int16_t id, void *storage, void *behind)
{
	return register_window(storage, GetNewWindow(id, storage, behind));
}

void classic_CloseWindow(void *window)
{
	forget(window);
	CloseWindow(window);
}

void classic_DisposeWindow(void *window)
{
	forget(window);
	DisposeWindow(window);
}

/* an event record: what (2 bytes), message (4 bytes), ...; an update or activate event's message is the window */
static void event_window(uint8_t *event)
{
	uint16_t what = classic_get16(event);
	void *storage;

	if ((what == UPDATE_EVT || what == ACTIVATE_EVT) && (storage = classic_alias_storage((void *)(uintptr_t)classic_get32(event + 2))) != NULL)
		classic_put32(event + 2, (uint32_t)(uintptr_t)storage);
}

uint8_t classic_GetNextEvent(int16_t mask, void *event)
{
	uint8_t got = GetNextEvent(mask, event);

	if (got && event)
		event_window(event);
	return got;
}

uint8_t classic_WaitNextEvent(int16_t mask, void *event, int32_t sleep, void *mouse_rgn)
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

int16_t classic_FindWindow(uint32_t where, void *window)
{
	int16_t part = FindWindow(where, window);

	if (window) {
		uint8_t *slot = window;

		classic_put32(slot, (uint32_t)(uintptr_t)as_storage((void *)(uintptr_t)classic_get32(slot)));
	}
	return part;
}
