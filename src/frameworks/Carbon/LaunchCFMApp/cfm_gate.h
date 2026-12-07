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

#endif
