/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The windows and dialogs that a PowerPC program of InterfaceLib makes in storage of its own (NewWindow's wStorage, NewDialog's dStorage). Such a
   program owns the record: the pointer it gave is the window from then on, it reads the public fields from it (the port, visRgn, nextWindow, refCon)
   and writes some of them (Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record" and "The Dialog Record"). Darling's window is a
   record of its own, and the classic layer keeps the two in step for 68k programs around each trap (Classic/classic_glue.h, classic_alias_before
   and classic_alias_sync, over the table of storages). A PowerPC program enters the Toolbox by imports, so here the same functions run around each
   import that takes or gives a window, a dialog or a port, or that may change one:
     - the program's writes are taken into Darling's window, and a parameter that is a storage becomes Darling's window;
     - after the call, Darling's window in the result, in an output parameter or in the message of an event becomes the storage, and the storages
       are brought up to date.
   A routine of the program that the Toolbox calls (a filter, a user item) gets the reverse. While the program has no window in storage of its
   own, an import costs a load, a test and a jump.

   A program that imports CarbonLib has opaque window references (Carbon's NewWindow does not use the storage) and gets none of this. */
#ifndef CFM_RECORDS_H
#define CFM_RECORDS_H

#include <stdint.h>

#include "cfm_host.h"

/* Whether the program of this process is one of InterfaceLib (it does not import CarbonLib). Said once, before its imports are bound; it holds for
   every fragment that the process loads. */
void cfm_records_set_classic(void *ctx, int classic);

/* The routines that make and dispose of windows and dialogs with the program's storage: the routine that takes the place of InterfaceLib's, or NULL */
cfm_routine cfm_records_routine(const char *name);

/* Stores in *wrapped the address of a thunk that calls the import called name, at target, with the records kept in step. Nonzero on success; 0
   when the import needs no thunk (it has nothing to do with windows) or there can be none. */
int cfm_records_wrap(const struct cfm_host *host, const char *library, const char *name, uint32_t target, uint32_t *wrapped);

/* The code that a reverse thunk (cfm_upp.h) jumps to with the transition vector of the program's routine in r12, or 0 for the vector itself */
uint32_t cfm_records_callback_entry(const struct cfm_host *host);

/* The window as the program knows it: its storage, or the window itself */
uint32_t cfm_records_guest(uint32_t window);

/* What is done for a call: for each parameter w (a window, a dialog or a port, or the portBits of one), W (the address of one), e (an event record)
   or anything else; sync is 0 for a call that leaves every record as it is, whose parameters alone are translated. */
struct cfm_records_signature { char kinds[8]; int sync; };

/* A call by name with the parameters in args, for code that does not come through an import (68K code of the program, CallUniversalProc of a trap):
   before changes args to what the routine takes, after returns the result as the program takes it. */
void cfm_records_before(struct cfm_records_signature *signature, const char *name, uint32_t args[8]);
uint32_t cfm_records_after(const struct cfm_records_signature *signature, const uint32_t args[8], uint32_t result);

/* Around a trap of 68K code that the generated glue serves, which translates its own parameters */
void cfm_records_trap_before(void);
void cfm_records_trap_after(void);

/* What the thunks' shared entry (cfm_records_entry.s) saves, at the offsets it uses */
struct cfm_records_frame {
	uint32_t gpr[8];    /* r3 to r10 */
	uint32_t index;     /* of the import */
	uint32_t vector;    /* of the program's routine for a call into the program, 0 for an import */
	uint64_t fpr[13];   /* f1 to f13 */
	uint32_t result[2]; /* r3 and r4 */
	uint64_t f1;
	uint32_t event;     /* the event record whose message was replaced for the program's routine, else 0 */
	uint32_t spare;
};
uint32_t cfm_records_enter(struct cfm_records_frame *frame);  /* returns the code to call */
void cfm_records_leave(struct cfm_records_frame *frame);

#endif
