/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Event Manager's low-level calls for 68k code (plan task T7), on top of Darling's Carbon: the keyboard and
   mouse polls, the Operating System event queue, and the Desk Manager's hooks of a system with no desk accessories.

   The functions below are the ones the generated glue calls (trap-status.tsv, `fn=`), so their types are the glue's.
   Darling serves each of these calls itself (HIToolbox ClassicEvents.c, CarbonCore OSUtils.cpp) for a Carbon program; what is added
   here is what a classic program expects on top: the zero-timeout run-loop pass a polling call needs (a call such as
   StillDown runs no event loop of its own, so without a pass no timer, and no mouse event, would ever arrive), the
   KeyMap global in low memory, and Inside Macintosh's result codes and system event mask.

   Sources: Inside Macintosh: Macintosh Toolbox Essentials, ch. 2 Event Manager (GetOSEvent, OSEventAvail, SetEventMask,
   PostEvent, FlushEvents, SystemClick, GetKeys; the trap macros and registers on 2-130). Every choice that book leaves
   open is a row of GUESS.tsv (C40 and up). */
#ifndef CLASSIC_EVENTS_H
#define CLASSIC_EVENTS_H

#include <stdint.h>

#include "classic_image.h"

/* Binds the low-memory globals this file reads and writes (KeyMap, SysEvtMask and the engine's Ticks offset) in the 64 KiB
   block at lowmem, checked against the generated list. Until it succeeds, the calls that use them (TickCount, GetKeys,
   classic_events_refresh_keymap, PostEvent, GetOSEvent, OSEventAvail) abort. */
enum classic_status classic_events_init(uint8_t *lowmem, struct classic_error *err);

/* Writes Darling's key state into the KeyMap global at 0x174, for 68k code that reads it by address. The run loop calls it
   at POLL; GetKeys does it as well. */
void classic_events_refresh_keymap(void);

/* The polling calls: each runs one zero-timeout pass of the main run loop first (so Carbon timers, which run T5's deferred
   tasks, and the mouse events that end a click, are handled), then asks Darling; TickCount adds the engine's Ticks offset.
   The pass is made at most once a tick, whichever of these calls asks for it (GUESS C159). */
uint32_t ClassicTickCount(void);
/* The engine's Ticks offset that TickCount and Delay add to Darling's clock; aborts before classic_events_init */
uint32_t classic_events_ticks_offset(void);
/* The next polling call makes its pass, however soon it comes */
void classic_events_forget_pass(void);
uint8_t ClassicButton(void);
uint8_t ClassicStillDown(void);
uint8_t ClassicWaitMouseUp(void);
void ClassicGetMouse(void *where);

void ClassicGetKeys(void *keys);

/* Desk Manager: no desk accessories. SystemTask is the pass alone, SystemClick does nothing, SystemEdit answers FALSE
   (no accessory took the edit command) and OpenDeskAcc answers 0 (the accessory could not be opened). */
void ClassicSystemTask(void);
void ClassicSystemClick(void *event, void *window);
uint8_t ClassicSystemEdit(int16_t command);
int16_t ClassicOpenDeskAcc(const void *name);

/* The Operating System event queue. */
int16_t ClassicPostEvent(int16_t code, int32_t message);
uint8_t ClassicGetOSEvent(int16_t mask, void *event);
uint8_t ClassicOSEventAvail(int16_t mask, void *event);
void ClassicFlushEvents(int16_t which, int16_t stop);

#endif
