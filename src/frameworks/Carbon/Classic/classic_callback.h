/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The native side of a 68k procedure pointer: a Toolbox trap that takes a ProcPtr (ModalDialog's filter procedure, TrackControl's action
   procedure, the filters of an alert) hands a Darling function a pointer it can call. The generated glue (tools/classic-gen/glue.py, the
   `procs=` hint of trap-status.tsv) gives each procedure pointer type a small pool of native thunks, one per 68k routine in use. A thunk
   is an ordinary native function with the signature Multiversal gives the pointer type; calling it runs the 68k routine through the
   environment's call68k with the parameters laid out as the type's Mixed Mode procInfo says (Inside Macintosh: PowerPC System
   Software, Mixed Mode Manager, "Procedure Information"; Pascal stack, result space, or the registers of an interrupt-style routine).

   The 68k run loop (classic_run.c) serves the call by running the engine again on a nested register block; a PowerPC application's
   68k code (Mixed Mode) by cfm_mm68k_call_code. A NIL procedure pointer stays NIL and the Control Manager's -1 ("the control's own
   action") stays -1. */
#ifndef CLASSIC_CALLBACK_H
#define CLASSIC_CALLBACK_H

#include <stdint.h>

#include "classic_glue.h"

/* One thunk of a pool: the 68k routine it calls and the environment (the engine, the address translation) of the trap that bound it. */
struct classic_cb_slot {
	uint32_t proc;
	struct classic_glue_env env;
};

/* The thunk of the pool of n for the 68k routine at proc, in the form of a native function pointer: the one already bound to that routine,
   else an unused one, else the one that was bound longest ago (a routine that is not called any more). `thunks` are the n native
   functions, thunks[i] calling slots[i]; `cursor` is the pool's eviction counter. NIL and -1 pass through; a NULL result means there is no engine to call. */
void *classic_cb_bind(struct classic_cb_slot *slots, void *const *thunks, unsigned n, unsigned *cursor, const struct classic_glue_env *env,
	uint32_t proc);

/* The 68k routine behind a procedure pointer that a Darling function returns (GetControlAction): the routine whose thunk it is, else
   (a native routine) its address as the guest sees it. NIL and -1 stay as they are. */
uint32_t classic_cb_unbind(const struct classic_cb_slot *slots, void *const *thunks, unsigned n, const struct classic_glue_env *env, void *thunk);

/* A modal filter procedure (ModalFilterUPP) is handed an event of Darling's Dialog Manager, while the program knows a window that it keeps
   in storage of its own by that storage. When set, rewrites the window that the event names before the procedure sees it
   (classic_dialogs.c). */
extern void (*classic_cb_filter_event)(void *event);

/* Runs the 68k routine of the slot with the parameters args; returns its result (0 when the routine could not run, which is reported on
   stderr: a callback has no way to return an error) */
uint32_t classic_cb_invoke(const struct classic_cb_slot *slot, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs);

#endif
