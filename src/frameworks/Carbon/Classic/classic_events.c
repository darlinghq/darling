/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Event Manager's low-level calls (see classic_events.h). Sources: Inside Macintosh: Macintosh Toolbox Essentials,
   ch. 2 Event Manager; the choices it leaves open are GUESS.tsv C40, C41 and C150 to C152 and C159. */
#define _POSIX_C_SOURCE 200809L  /* clock_gettime */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "classic_be.h"
#include "classic_events.h"
#include "classic_internal.h"
#include "classic_scrap.h"
#include "emu_m68k.h"

/* The event-only host tests do not link the Device Manager. A full launch supplies these hooks. */
extern int16_t classic_desk_open(const uint8_t *name) __attribute__((weak));
extern void classic_desk_close(int16_t ref_num) __attribute__((weak));
extern uint8_t classic_desk_event(void *event) __attribute__((weak));
extern void classic_desk_click(void *event, void *window) __attribute__((weak));
extern void classic_desk_task(void) __attribute__((weak));
extern void classic_desk_menu(int32_t selection) __attribute__((weak));
extern uint8_t classic_desk_edit(int16_t command) __attribute__((weak));

#ifdef CLASSIC_LATE_BIND
/* LaunchCFMApp links no framework: Darling's functions are found by name when first called (classic_late.h). */
#include "classic_late.h"

CLASSIC_LATE(uint32_t, TickCount, (void), ())
CLASSIC_LATE_VOID(HideMenuBar, (void), ())
CLASSIC_LATE_VOID(ShowMenuBar, (void), ())
CLASSIC_LATE(uint8_t, Button, (void), ())
CLASSIC_LATE(uint8_t, StillDown, (void), ())
CLASSIC_LATE(uint8_t, WaitMouseUp, (void), ())
CLASSIC_LATE_VOID(GetMouse, (void *where), (where))
CLASSIC_LATE_VOID(GetKeys, (uint32_t *keys), (keys))
CLASSIC_LATE(int16_t, PostEvent, (int16_t code, uint32_t message), (code, message))
CLASSIC_LATE(int32_t, _HIPostClassicApplicationEvent, (int16_t code, uint32_t message), (code, message))
CLASSIC_LATE_VOID(FlushEvents, (uint16_t which, uint16_t stop), (which, stop))
CLASSIC_LATE(uint8_t, GetNextEvent, (uint16_t mask, void *event), (mask, event))
CLASSIC_LATE(uint8_t, EventAvail, (uint16_t mask, void *event), (mask, event))
CLASSIC_LATE(int32_t, CFRunLoopRunInMode, (const void *mode, double seconds, uint8_t returnAfterSourceHandled),
	(mode, seconds, returnAfterSourceHandled))

static const void *default_mode(void)
{
	static const void *const *mode;

	if (!mode)
		mode = classic_glue_import_data("kCFRunLoopDefaultMode");
	return mode ? *mode : NULL;
}
#define kCFRunLoopDefaultMode default_mode()
#else
/* Darling's functions (HIToolbox ClassicEvents.c, CarbonCore OSUtils.cpp), declared here as the generated glue declares what it calls. */
extern uint32_t TickCount(void);
extern void HideMenuBar(void) __attribute__((weak));
extern void ShowMenuBar(void) __attribute__((weak));
extern uint8_t Button(void);
extern uint8_t StillDown(void);
extern uint8_t WaitMouseUp(void);
extern void GetMouse(void *where);
extern void GetKeys(uint32_t *keys);
extern int16_t PostEvent(int16_t code, uint32_t message);
extern void FlushEvents(uint16_t which, uint16_t stop);
extern int32_t _HIPostClassicApplicationEvent(int16_t code, uint32_t message);
extern uint8_t GetNextEvent(uint16_t mask, void *event);
extern uint8_t EventAvail(uint16_t mask, void *event);

/* CoreFoundation's, declared without its headers: CFRunLoopRunInMode(CFStringRef, CFTimeInterval, Boolean) and the constant
   CFStringRef kCFRunLoopDefaultMode. The host tests define both. */
extern const void *kCFRunLoopDefaultMode;
extern int32_t CFRunLoopRunInMode(const void *mode, double seconds, uint8_t returnAfterSourceHandled);
#endif

/* Event kinds (Toolbox Essentials 2-79) and the result code of PostEvent. */
enum { MOUSE_DOWN = 1, MOUSE_UP = 2, KEY_DOWN = 3, KEY_UP = 4, AUTO_KEY = 5, DISK_EVT = 7,
	APP1_EVT = 12, APP2_EVT = 13, APP3_EVT = 14 };
enum { EVT_NOT_ENB = 1 };
#define KIND_MASK(kind) (1u << (kind))
#define APP_EVENTS_MASK (KIND_MASK(APP1_EVT) | KIND_MASK(APP2_EVT) | KIND_MASK(APP3_EVT))
/* The events the Operating System event queue holds: the low-level ones (Toolbox Essentials 2-94), not update, activate,
   operating-system or high-level events, and the application's own ones (HIToolbox, _HIPostClassicApplicationEvent). */
#define OS_QUEUE_MASK (KIND_MASK(MOUSE_DOWN) | KIND_MASK(MOUSE_UP) | KIND_MASK(KEY_DOWN) | KIND_MASK(KEY_UP) \
	| KIND_MASK(AUTO_KEY) | KIND_MASK(DISK_EVT) | APP_EVENTS_MASK)
#define KEYMAP_SIZE 16u

static struct {
	uint8_t *block;
	uint8_t *keymap;
	uint8_t *sys_evt_mask;
	uint8_t *mbar_height;
	int bar_hidden;    /* by the program's write of 0 to MBarHeight */
} ev;

enum classic_status classic_events_init(uint8_t *lowmem, struct classic_error *err)
{
	uint32_t keymap, mask, mbar;

	if (classic_lowmem_address("KeyMap", KEYMAP_SIZE, &keymap, err) != CLASSIC_OK
		|| classic_lowmem_address("SysEvtMask", 2, &mask, err) != CLASSIC_OK
		|| classic_lowmem_address("MBarHeight", 2, &mbar, err) != CLASSIC_OK)
		return err->status;
	ev.block = lowmem;
	ev.keymap = lowmem + keymap;
	ev.sys_evt_mask = lowmem + mask;
	ev.mbar_height = lowmem + mbar;
	ev.bar_hidden = 0;
	return CLASSIC_OK;
}

static void need_init(void)
{
	if (!ev.block) {
		fputs("classic_events: classic_events_init was not called\n", stderr);
		abort();
	}
}

/* One pass of the main run loop that does not wait: Carbon timers due now fire (T5 runs its deferred tasks from one), and the
   events that arrived since the last call are queued, so that StillDown and its siblings can see them.
   A pass is made at most once a tick (GUESS C159): on a Mac the state these calls read (the mouse location and button, the
   tick count) changes at interrupt time, about sixty times a second, so a program that asks more often learns nothing new
   from another pass, and in an emulated program a pass costs far more than the call that asked for it, while programs poll
   TickCount or Button in loops of their own. */
enum { PASS_INTERVAL_NS = 1000000000 / 60 };
static struct timespec last_pass;
static int passed;

/* A program hides the menu bar by setting the low-memory global MBarHeight to 0 and shows it again by giving it the bar's height back
   ("Menu Bar Hide & Seek", MacTech volume 7 issue 2; GetMBarHeight reads the global: Inside Macintosh: Macintosh Toolbox
   Essentials, Menu Manager). LMSetMBarHeight of a PowerPC application does the same (cfm_classic_calls.c). A 68k program writes the
   global without a call, so the value is looked at when the program next asks for events. */
static void follow_mbar_height(void)
{
	int hidden;

	if (!ev.mbar_height)
		return;
	hidden = classic_get16(ev.mbar_height) == 0;
	if (hidden == ev.bar_hidden)
		return;
	ev.bar_hidden = hidden;
#ifndef CLASSIC_LATE_BIND
	if (!HideMenuBar || !ShowMenuBar)
		return;
#endif
	if (hidden)
		HideMenuBar();
	else
		ShowMenuBar();
}

static void poll(void)
{
	struct timespec now;

	follow_mbar_height();

	if (clock_gettime(CLOCK_MONOTONIC, &now) == 0) {
		int64_t since = (int64_t)(now.tv_sec - last_pass.tv_sec) * 1000000000 + (now.tv_nsec - last_pass.tv_nsec);

		if (passed && since >= 0 && since < PASS_INTERVAL_NS)
			return;
		last_pass = now;
		passed = 1;
	}
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, 1);
}

void classic_events_forget_pass(void)
{
	passed = 0;
}

/* Darling's TickCount equals the engine's unoffset 60 Hz clock; adding M68K_LM_TICKS_OFFSET agrees with 68k writes to Ticks. */
uint32_t classic_events_ticks_offset(void)
{
	need_init();
	return classic_get32(ev.block + M68K_LM_TICKS_OFFSET);
}

uint32_t ClassicTickCount(void)
{
	need_init();
	poll();
	return TickCount() + classic_events_ticks_offset();
}

uint8_t ClassicButton(void)
{
	poll();
	return Button();
}

uint8_t ClassicStillDown(void)
{
	poll();
	return StillDown();
}

uint8_t ClassicWaitMouseUp(void)
{
	poll();
	return WaitMouseUp();
}

void ClassicGetMouse(void *where)
{
	poll();
	GetMouse(where);
}

/* Darling's key state, which is also what the KeyMap global holds from now on. */
static void read_keys(uint32_t *map)
{
	need_init();
	GetKeys(map);
	memcpy(ev.keymap, map, KEYMAP_SIZE);
}

void classic_events_refresh_keymap(void)
{
	uint32_t map[KEYMAP_SIZE / 4];

	follow_mbar_height();
	read_keys(map);
}

void ClassicGetKeys(void *keys)
{
	uint32_t map[KEYMAP_SIZE / 4];

	read_keys(map);
	if (keys)
		memcpy(keys, map, KEYMAP_SIZE);
}

/* The event-only host tests have no Scrap Manager. */
extern void classic_scrap_refresh(int point) __attribute__((weak));

void ClassicSystemTask(void)
{
	poll();
	if (classic_scrap_refresh != NULL)
		classic_scrap_refresh(CLASSIC_SCRAP_POLL);
	if (classic_desk_task != NULL)
		classic_desk_task();
}

void ClassicSystemClick(void *event, void *window)
{
	if (classic_desk_click != NULL)
		classic_desk_click(event, window);
}

uint8_t ClassicSystemEdit(int16_t command)
{
	if (classic_scrap_refresh != NULL)
		classic_scrap_refresh(CLASSIC_SCRAP_INPUT);
	return classic_desk_edit != NULL ? classic_desk_edit(command) : 0;
}

/* Inside Macintosh Volume I, Desk Manager: OpenDeskAcc answers the reference number of the accessory's driver, or 0 when it cannot open. */
int16_t ClassicOpenDeskAcc(const void *name)
{
	return classic_desk_open != NULL ? classic_desk_open(name) : 0;
}

void ClassicCloseDeskAcc(int16_t ref_num)
{
	if (classic_desk_close != NULL)
		classic_desk_close(ref_num);
}

uint8_t ClassicSystemEvent(void *event)
{
	return classic_desk_event != NULL ? classic_desk_event(event) : 0;
}

void ClassicSystemMenu(int32_t selection)
{
	if (classic_desk_menu != NULL)
		classic_desk_menu(selection);
}

/* Toolbox Essentials 2-103 to 2-105: only the kinds of the Operating System queue can be posted, and only those the system event
   mask enables; anything else is evtNotEnb and nothing is posted. Darling's PostEvent is Carbon's, so the application's own
   kinds go to the function of its classic Event Manager. */
int16_t ClassicPostEvent(int16_t code, int32_t message)
{
	uint32_t bit = code >= 0 && code < 16 ? KIND_MASK(code) : 0;

	need_init();
	if (!(bit & OS_QUEUE_MASK & classic_get16(ev.sys_evt_mask)))
		return EVT_NOT_ENB;
	if (bit & APP_EVENTS_MASK)
		return (int16_t)_HIPostClassicApplicationEvent(code, (uint32_t)message);
	return PostEvent(code, (uint32_t)message);
}

/* The events the system event mask does not enable never reach the Operating System queue (Toolbox Essentials 2-99), so they
   are not returned however the caller's mask is set. */
static uint16_t os_queue_mask(int16_t mask)
{
	need_init();
	return (uint16_t)((uint16_t)mask & OS_QUEUE_MASK & classic_get16(ev.sys_evt_mask));
}

uint8_t ClassicGetOSEvent(int16_t mask, void *event)
{
	return GetNextEvent(os_queue_mask(mask), event);
}

uint8_t ClassicOSEventAvail(int16_t mask, void *event)
{
	return EventAvail(os_queue_mask(mask), event);
}

void ClassicFlushEvents(int16_t which, int16_t stop)
{
	FlushEvents((uint16_t)which, (uint16_t)stop);
}
