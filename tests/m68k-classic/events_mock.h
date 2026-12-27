/* SPDX-License-Identifier: GPL-3.0-only */
/* The mocks of everything the classic Event Manager layer (classic_events.c) and the generated glue of its traps call: Darling's
   functions and the one CoreFoundation call. A test that links the generated glue includes this to get the symbols; a test
   of the events layer reads and sets `ev` to see what was called, in what order, and with what. Plain C11. */
#ifndef EVENTS_MOCK_H
#define EVENTS_MOCK_H

#include <stdint.h>
#include <string.h>

#include "classic_be.h"

enum ev_call { EV_POLL = 1, EV_BUTTON, EV_STILLDOWN, EV_WAITMOUSEUP, EV_GETMOUSE, EV_TICKCOUNT, EV_GETKEYS, EV_POSTEVENT, EV_FLUSH,
	EV_GETNEXT, EV_EVENTAVAIL, EV_KEYTRANSLATE, EV_DELAY };

struct ev_mock {
	enum ev_call log[64];
	unsigned n;                  /* calls logged */
	unsigned bad_polls;          /* polls that were not (default mode, 0 seconds, return after a source) */
	/* what the mocks return */
	uint8_t button, still_down, wait_up, get_next, event_avail;
	uint32_t ticks;
	int16_t mouse_v, mouse_h;
	uint8_t keys_down[128];      /* key codes that are down */
	int16_t post_result;
	uint32_t key_translate;
	/* what they were given */
	int16_t post_code;
	uint32_t post_message;
	uint16_t flush_which, flush_stop, next_mask, avail_mask;
	void *next_event, *avail_event, *mouse_dest;
	void *kt_data, *kt_state;
	uint16_t kt_code;
	/* Delay (plan task T5c): what it was given, and the count it stores (an unsigned long, 64 bits on the host) */
	unsigned long delay_n, delay_final;
	void *delay_ftp;
	/* a master pointer whose first byte GetKeys reads while it runs (what Darling's code sees of a handle of a 24-bit application) */
	const uint8_t *probe_master;
	uint8_t probe_byte;
	unsigned probe_set;
	void (*keys_hook)(void);     /* called by GetKeys, which the run loop calls at each poll of the host, on the engine's thread */
};
static struct ev_mock ev;

static const char ev_mode_marker;
const void *kCFRunLoopDefaultMode = &ev_mode_marker;

static inline void ev_log(enum ev_call c) { if (ev.n < sizeof ev.log / sizeof ev.log[0]) ev.log[ev.n] = c; ev.n++; }

int32_t CFRunLoopRunInMode(const void *mode, double seconds, uint8_t returnAfterSourceHandled)
{
	ev_log(EV_POLL);
	if (mode != &ev_mode_marker || seconds != 0.0 || returnAfterSourceHandled != 1)
		ev.bad_polls++;
	return 0;
}

uint32_t TickCount(void) { ev_log(EV_TICKCOUNT); return ev.ticks; }
uint8_t Button(void) { ev_log(EV_BUTTON); return ev.button; }
uint8_t StillDown(void) { ev_log(EV_STILLDOWN); return ev.still_down; }
uint8_t WaitMouseUp(void) { ev_log(EV_WAITMOUSEUP); return ev.wait_up; }

void GetMouse(void *where)
{
	ev_log(EV_GETMOUSE);
	ev.mouse_dest = where;
	if (where) {
		classic_put16((uint8_t *)where, (uint16_t)ev.mouse_v);
		classic_put16((uint8_t *)where + 2, (uint16_t)ev.mouse_h);
	}
}

/* Darling's GetKeys writes the 16 bytes of the KeyMap: key code k is bit k & 7 of byte k >> 3 (ClassicEvents.c) */
void GetKeys(uint32_t *keys)
{
	uint8_t *b = (uint8_t *)keys;
	unsigned k;

	ev_log(EV_GETKEYS);
	if (ev.keys_hook)
		ev.keys_hook();
	if (ev.probe_master) {
		ev.probe_byte = ev.probe_master[0];
		ev.probe_set++;
	}
	memset(b, 0, 16);
	for (k = 0; k < 128; k++)
		if (ev.keys_down[k])
			b[k >> 3] |= (uint8_t)(1u << (k & 7));
}

int16_t PostEvent(int16_t code, uint32_t message)
{
	ev_log(EV_POSTEVENT);
	ev.post_code = code;
	ev.post_message = message;
	return ev.post_result;
}

int32_t _HIPostClassicApplicationEvent(int16_t code, uint32_t message)
{
	ev_log(EV_POSTEVENT);
	ev.post_code = code;
	ev.post_message = message;
	return ev.post_result;
}

void FlushEvents(uint16_t which, uint16_t stop)
{
	ev_log(EV_FLUSH);
	ev.flush_which = which;
	ev.flush_stop = stop;
}

uint8_t GetNextEvent(uint16_t mask, void *event)
{
	ev_log(EV_GETNEXT);
	ev.next_mask = mask;
	ev.next_event = event;
	return ev.get_next;
}

uint8_t EventAvail(uint16_t mask, void *event)
{
	ev_log(EV_EVENTAVAIL);
	ev.avail_mask = mask;
	ev.avail_event = event;
	return ev.event_avail;
}

static unsigned shown_before_delay;  /* the drawing was shown, and no Delay had run yet */

void _HIClassicShowDrawing(void)
{
	shown_before_delay += ev.delay_ftp == NULL;
}

void Delay(unsigned long numTicks, unsigned long *finalTicks)
{
	ev_log(EV_DELAY);
	ev.delay_n = numTicks;
	ev.delay_ftp = finalTicks;
	if (finalTicks)
		*finalTicks = ev.delay_final;
}

uint32_t KeyTranslate(void *data, uint16_t code, void *state)
{
	ev_log(EV_KEYTRANSLATE);
	ev.kt_data = data;
	ev.kt_code = code;
	ev.kt_state = state;
	return ev.key_translate;
}

#endif
