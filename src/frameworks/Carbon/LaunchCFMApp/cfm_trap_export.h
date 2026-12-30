/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The classic traps that the classic layer serves for 68K code (the glue of tools/classic-gen: Classic/classic_glue.h), exported by name to
   PowerPC programs: a PowerPC program imports a Toolbox routine of InterfaceLib by its C name and calls it with the PowerPC conventions (the
   arguments in r3 to r10, a short in the low half of a register, a result in r3), where the trap takes the registers and the stack of a 68K
   call (Inside Macintosh: Operating System Utilities, "Trap Manager"; the Pascal stack conventions of volume I). The routine of a name is the
   trap's glue run on a block of 68K registers and a small stack that the arguments are put into, as the trap table (classic_traps.h) says
   they would be, and the result is taken from where the table says the trap leaves it.

   A name is exported only when nothing else of the process has it: the resolver asks the bridge routines and the images of Darling's Carbon
   first (cfm_resolve.c), and the traps are the last resort. */
#ifndef CFM_TRAP_EXPORT_H
#define CFM_TRAP_EXPORT_H

#include <stddef.h>
#include <stdint.h>

#include "cfm_bridge.h"

/* The routine that serves the import called name, or NULL if no trap of that name is served. Valid for the life of the process; the
   index is the routine's place for cfm_bridge_index and cfm_bridge_at. */
const struct cfm_bridge_routine *cfm_trap_export_find(const char *name);

/* The number of exported routines and the routine at an index (NULL past the end), for the gate's table of routines */
unsigned cfm_trap_export_count(void);
const struct cfm_bridge_routine *cfm_trap_export_at(unsigned index);

/* What the list of traps says of the call named name, whose windows the program may keep in storage of its own (cfm_records.h). kinds gets a letter
   for each of the first eight parameters: w for a window, a dialog, a port or a BitMap (the portBits of a port is one), W for the address of one, e for
   an event record and . for anything else; the rest is 0. A program written in C may import a call by its name in lower case, whose parameters
   stand in the same order. */
enum cfm_trap_class {
	CFM_TRAP_NONE,         /* no trap of that name */
	CFM_TRAP_OS,           /* an Operating System trap (memory, files, time): it knows no window */
	CFM_TRAP_ASKS,         /* the call only asks or computes, and has no window among its parameters */
	CFM_TRAP_ASKS_RECORD,  /* it only asks, and takes or gives a window */
	CFM_TRAP_TOOLBOX       /* a Toolbox call, which may change a window's record */
};
enum cfm_trap_class cfm_trap_signature(const char *name, char kinds[8]);

/* Runs an exported routine: the bridge routine's contract (cfm_bridge.h). Returns NULL, or a message that says why the call cannot go on (a
   trap whose parameters have no PowerPC equivalent here). */
const char *cfm_trap_export_call(const struct cfm_bridge_env *env, const struct cfm_bridge_routine *routine,
	const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result);

#endif
