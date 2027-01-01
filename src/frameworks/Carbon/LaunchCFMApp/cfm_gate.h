/* SPDX-License-Identifier: GPL-3.0-only */
/* How PEF code calls a bridge routine (cfm_bridge.h) when the routine is a function of the same process: the real
   LaunchCFMApp, a PowerPC Mach-O program that holds the PEF fragment in its own address space. A routine's function is not
   a PowerPC procedure (its parameters are the environment, the argument words and the result), so a transition vector
   {function, 0} would run it with the guest's r3 to r5. Instead each routine gets a thunk, written at run time like the
   reverse thunks of cfm_upp.h, and all thunks share one entry:
     thunk: li r11,index; lis r12,hi16(entry); ori r12,r12,lo16(entry); mtctr r12; bctr
     entry: opens a frame, stores r3 to r10 in it as eight words, calls dispatch(r11, that array) and returns its r3.
   Nothing but r3 to r10, the stack and LR is read from the guest: no routine reaches other registers (cfm_bridge.h). The
   thunk and the entry are used like a routine of a Mach-O image: the vector the resolver makes for the import is
   {thunk, 0}, and the Mach-O ABI lets the entry leave r2 as it found it, which is 0. The words are our own
   encodings, checked against the toolchain's assembler by tests/ppc-cfm/check_gate.c. */
#ifndef CFM_GATE_H
#define CFM_GATE_H

#include "cfm_bridge.h"
#include "cfm_codepool.h"

enum { CFM_GATE_ENTRY_WORDS = 21, CFM_GATE_THUNK_WORDS = 5 };

/* The words of the entry that calls the function at guest address dispatch with r3 = r11 and r4 = the array of r3 to r10 as
   they were */
void cfm_gate_entry_words(uint32_t dispatch, uint32_t words[CFM_GATE_ENTRY_WORDS]);

/* The words of the thunk of the routine number index (below 0x8000, the range of li: the table has a few dozen rows) for the entry at guest address entry */
void cfm_gate_thunk_words(uint32_t entry, uint32_t index, uint32_t words[CFM_GATE_THUNK_WORDS]);

struct cfm_gate {
	struct cfm_codepool pool;
	uint32_t dispatch;  /* 0 until cfm_gate_init */
	uint32_t entry;     /* 0 until the first routine is asked for */
};

/* Makes a gate whose thunks call the function at guest address dispatch, which must behave as cfm_gate_dispatch, and
   whose routines run in env (kept: it must outlive the process, because a termination routine can call a routine). host
   needs map, protect and flush, and is kept too. One gate per process, made once: cfm_gate_run reads the environment from
   here, and a second call would replace it. */
void cfm_gate_init(struct cfm_gate *g, const struct cfm_host *host, const struct cfm_bridge_env *env, uint32_t dispatch);

/* Stores in *address the guest address of a thunk for routine, made and flushed now; the entry is made with the first.
   Nonzero on success; 0 if the gate was not initialized, routine is not a row of the table of cfm_bridge.c, or the host cannot
   give memory. Not thread safe: the resolver calls it once per import, before any guest code runs. */
int cfm_gate_routine(struct cfm_gate *g, const struct cfm_bridge_routine *routine, uint32_t *address);

/* Runs routine number index (cfm_bridge_call) with the eight argument words: *result is r3 afterwards. Returns NULL, or the message of the
   routine that cannot go on (an index of no routine, or a call before cfm_gate_init, is one too). Public so that a host that
   is not this process (a test over an emulated guest) can serve the entry's call. */
const char *cfm_gate_run(uint32_t index, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result);

/* What the entry calls in the real process: cfm_gate_run, and if it gives a message, prints "LaunchCFMApp: <message>" on
   stderr and ends the process with status 1 without running termination routines (the fragment is in a state that the
   routine could not serve). Returns r3. */
uint32_t cfm_gate_dispatch(uint32_t index, const uint32_t args[CFM_BRIDGE_ARGS]);

/* The entry through which PEF code calls a function of Darling directly (cfm_gate_frame_words, cfm_gate.c): a frame with a
   whole parameter area between the two. */
#define CFM_GATE_FRAME_STACK_WORDS 64  /* the most parameter words after the eighth that are handed on */
#define CFM_GATE_FRAME_BYTES 320       /* 24 of linkage, 32 + 4 * CFM_GATE_FRAME_STACK_WORDS of parameters, to a multiple of 16 */
#define CFM_GATE_FRAME_WORDS 26

void cfm_gate_frame_words(uint32_t target, uint32_t w[CFM_GATE_FRAME_WORDS]);

#endif
