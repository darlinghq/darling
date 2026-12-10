/* SPDX-License-Identifier: GPL-3.0-only */
/* Tracing of LaunchCFMApp, chosen with the environment variable DARLING_PPC_TRACE (the variable of mldr's PowerPC layer,
   src/startup/mldr/emu/ppc/emu_ppc_trace.h): a list of options separated by commas or spaces, of which this side reads
     calls    each call that PEF code makes to a routine of the process (a bridge routine, or a function of InterfaceLib's images
              and the other libraries it imports), with the library, the name, the parameter registers r3 to r10 in hexadecimal, the
              result, and the Mixed Mode calls between PowerPC and 68K code
     traps    each trap that 68K code executes and the classic Toolbox serves, with the registers it was made with and D0 afterwards
     pcdump   the sections of PEF fragments are named for mldr's program counter dump
   Unset or empty, the cost of each point is a test of one flag. The lines go to the file DARLING_PPC_TRACE_OUT (appended to) if it
   is set and can be opened, else to the standard error stream; each is written with one write. */
#ifndef CFM_TRACE_H
#define CFM_TRACE_H

#include <stdint.h>

#include "cfm_host.h"

enum { CFM_TRACE_CALLS = 1, CFM_TRACE_TRAPS = 2, CFM_TRACE_PCDUMP = 4 };

/* The options in effect, read from the environment on the first call */
unsigned cfm_trace_flags(void);

/* One line, with a newline added, to the trace output; the thread's number is put in front */
void cfm_trace_log(const char *format, ...) __attribute__((format(printf, 1, 2)));

/* A bridge routine of cfm_bridge.h is called by PEF code with the eight words in args, and returns result (or message, if it cannot go on) */
void cfm_trace_bridge_enter(const char *library, const char *name, const uint32_t args[8]);
void cfm_trace_bridge_leave(const char *library, const char *name, uint32_t result, const char *message);

/* Stores in *wrapped the guest address of a thunk that traces calls of the function at target, an import of PEF code from library
   (the thunk logs the call and its result, and calls target with the registers and the first eight words of the stack parameters it
   was called with). Nonzero on success; 0 where there is no PowerPC to run the thunk, or the host cannot give memory. */
int cfm_trace_wrap(const struct cfm_host *host, const char *library, const char *name, uint32_t target, uint32_t *wrapped);

/* What the thunks' shared entry (cfm_trace_entry.s) calls: the registers r3 to r10 and f1 to f13 of the call, the LR of the caller;
   returns the function to call. And after it returns: the registers r3 and r4 and f1 it returned. */
uint32_t cfm_trace_enter(uint32_t index, const uint32_t gpr[8], const uint64_t fpr[13], uint32_t caller);
void cfm_trace_leave(uint32_t index, const uint32_t result[2], const uint64_t *f1);

/* Names a section of a fragment of PEF code for mldr's program counter dump: `kind` is the PEF section kind. */
void cfm_trace_section(uint32_t index, uint8_t kind, uint32_t address, uint32_t length);

#endif
