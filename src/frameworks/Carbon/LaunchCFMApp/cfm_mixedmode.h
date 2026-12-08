/* SPDX-License-Identifier: GPL-3.0-only */
/* The Mixed Mode Manager of a PowerPC-only LaunchCFMApp: NewRoutineDescriptor, DisposeRoutineDescriptor and
   CallUniversalProc as "Inside Macintosh: PowerPC System Software", chapter 2 (Mixed Mode Manager), specifies their
   contract. There is no 68K emulator, so a 68K routine, or a universal procedure pointer that is not a descriptor made
   here (which on a real system means 68K code), fails with a status and a message instead of running.

   A routine descriptor here is the reverse thunk of cfm_upp.h: a Mach-O caller (Carbon, or CallUniversalProc below)
   can jump to it, and the PEF procedure behind it returns to that caller. The RoutineDescriptor record of
   MixedMode.h is not built, so an application that reads its fields or passes a static one made by
   BUILD_ROUTINE_DESCRIPTOR is not served (it fails in CallUniversalProc as "not a routine descriptor"). */
#ifndef CFM_MIXEDMODE_H
#define CFM_MIXEDMODE_H

#include "cfm_upp.h"

enum { CFM_ISA_M68K = 0, CFM_ISA_POWERPC = 1 };  /* kM68kISA, kPowerPCISA */
enum { CFM_MM_MAX_PARAMS = 13 };                  /* the parameters a ProcInfoType can describe */
enum { CFM_MM_REG_PARAMS = 6 };                   /* those CallUniversalProc takes: the ones in r5 to r10 (GUESS M4) */
enum { CFM_INVOKE_ARGS = 8 };                     /* the registers of a Mach-O call, r3 to r10: what a cfm_invoke passes */

enum cfm_mm_status {
	CFM_MM_OK,
	CFM_MM_ERR_M68K,            /* the ISA is 68K: nothing here can run it */
	CFM_MM_ERR_ISA,             /* an ISA that is neither */
	CFM_MM_ERR_CONVENTION,      /* a calling convention that is not stack based */
	CFM_MM_ERR_STACK_PARAMS,    /* CallUniversalProc with more than CFM_MM_REG_PARAMS parameters */
	CFM_MM_ERR_NOT_DESCRIPTOR,  /* CallUniversalProc of a pointer that cfm_new_routine_descriptor did not return */
	CFM_MM_ERR_MEMORY,          /* no memory for the thunk */
};

/* A ProcInfoType, decoded (Figure 2-6 and "Procedure Information"): the 4 low bits are the calling convention, the
   next 2 the result size, then up to 13 parameters of 2 bits each, 0 meaning no parameter. Sizes are in bytes. */
struct cfm_procinfo {
	unsigned result_size;                 /* 0, 1, 2 or 4 */
	unsigned count;                       /* parameters before the first with size 0 */
	uint8_t size[CFM_MM_MAX_PARAMS];
};

/* Decodes procInfo. Only the stack-based conventions (Pascal 0, C 1, Think C 5) describe a PowerPC routine; any other
   is CFM_MM_ERR_CONVENTION (register-based and dispatched routines describe 68K registers, GUESS M2). */
enum cfm_mm_status cfm_procinfo_decode(uint32_t proc_info, struct cfm_procinfo *out);

/* A one-line description of a failure, for the launcher to print before it exits */
const char *cfm_mm_message(enum cfm_mm_status status);

/* NewRoutineDescriptor(proc, procInfo, isa): a NULL proc gives NULL (before anything else is checked, as the book orders it). Otherwise stores the descriptor, a reverse thunk
   for the transition vector at proc, in *descriptor; one per vector, so nothing is allocated twice and
   DisposeRoutineDescriptor has nothing to free. A procInfo that does not decode is refused here, not at the first
   call. */
enum cfm_mm_status cfm_new_routine_descriptor(struct cfm_upp *u, uint32_t proc, uint32_t proc_info, uint32_t isa,
	uint32_t *descriptor);

/* Runs the code at code with args as the parameters of a Mach-O call (r3 to r10) and returns r3. The launcher
   casts and calls; a test records. Every slot is passed, the unused ones 0. */
typedef uint32_t (*cfm_invoke)(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS]);

/* CallUniversalProc(proc, procInfo, ...), with the parameters r5 to r10 held (args, CFM_MM_REG_PARAMS of them). proc must
   be a descriptor of u, and proc_info must describe at most CFM_MM_REG_PARAMS parameters: a bridge routine sees r3 to
   r10 only, so a call with more fails with CFM_MM_ERR_STACK_PARAMS rather than reading the stack. *result is the routine's r3 narrowed to the result size (0 for none),
   zero-extended (GUESS M3). */
enum cfm_mm_status cfm_call_universal(struct cfm_upp *u, cfm_invoke invoke, void *ctx, uint32_t proc,
	uint32_t proc_info, const uint32_t *args, uint32_t *result);

#endif
