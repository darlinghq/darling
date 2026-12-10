/* SPDX-License-Identifier: GPL-3.0-only */
/* A Toolbox or Operating System trap that 68K code executes, served by the routine of the same name in the PowerPC process: the trap's
   registers and stack parameters become the arguments of a PowerPC call, and the result goes back where the trap's convention puts it.
   This is the PowerPC process's way to serve traps (the classic 68k launch serves them with the generated glue over its own Memory
   Manager, classic_glue.h): the Memory Manager, the Resource Manager and the Event Manager that 68K code reaches are then the ones the
   PowerPC code uses, so a handle or a resource is one object whichever CPU holds it.

   Sources: "Inside Macintosh: Operating System Utilities", Trap Manager (trap words, flag bits); "Inside Macintosh" volume I, the
   Pascal stack conventions (the slots of byte, word, long, pointer and Boolean parameters, the result slot above the parameters) and the
   register conventions of each trap, as the generated table of the traps (tools/classic-gen: classic_traps.h) records them. */
#ifndef CLASSIC_TRAPCALL_H
#define CLASSIC_TRAPCALL_H

#include <stddef.h>
#include <stdint.h>

/* What a trap call needs from the process. Addresses are guest addresses: 68K memory, big-endian. */
struct classic_trapcall_env {
	void *ctx;
	/* The host address of the length bytes at a guest address, or NULL if they are not accessible */
	uint8_t *(*guest)(void *ctx, uint32_t address, uint32_t length);
	/* Calls the PowerPC routine called name (its C name) with the words args (r3 to r10) and stores r3 in *r3. Returns 0 if the process
	   has no routine of that name, and then nothing was called. */
	int (*call)(void *ctx, const char *name, const uint32_t args[8], uint32_t *r3);
	/* Like call, for a routine whose result is a structure of four bytes (NumVersion, Point): args[0] is the guest address where the
	   caller wants the structure and the parameters follow in args[1] on; the structure is stored there, big-endian, by the time this
	   returns 1. A routine of the PowerPC process that follows the Darwin ABI takes the address as its hidden first parameter, while a
	   routine of the Mixed Mode Manager's interface (a PEF import) returns the four bytes in r3, so the environment says which it
	   has. Optional: when it is NULL, call is used with the hidden parameter. */
	int (*call_struct)(void *ctx, const char *name, const uint32_t args[8]);
};

/* Serves the trap with the word `word` for the 68K registers d and a (the results are stored in them) and the Pascal parameters that
   start at args_at, the lowest byte of the last parameter: the stack above the trap's return address. *popped is the number of bytes
   of parameters that the trap removes from the stack, whose result slot, if it has one, is then at the top of it. Returns 1, or 0
   after writing a sentence to why (at most cap bytes): no such trap on the system the classic layer reports, a trap that has no
   routine here, a signature it cannot map (a selector-dispatched trap, a parameter passed as a floating-point value). Nothing was
   changed when it returns 0 for the first reasons; a trap that failed halfway is not repaired. */
int classic_trapcall(const struct classic_trapcall_env *env, uint16_t word, uint32_t d[8], uint32_t a[8], uint32_t args_at,
	uint32_t *popped, char *why, size_t cap);

/* The name of the routine that the trap word calls for these registers (see classic_trapcall), or NULL: for naming a trap in a trace. A
   selector-dispatched trap is named by its selector when that is in a register (D0). */
const char *classic_trapcall_name(uint16_t word, const uint32_t d[8]);

#endif
