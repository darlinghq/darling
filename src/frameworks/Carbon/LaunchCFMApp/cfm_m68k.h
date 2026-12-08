/* SPDX-License-Identifier: GPL-3.0-only */
/* Calling a CFM-68K routine from the host seam of LaunchCFMApp on the 68k engine (libdarling-m68k.so, emu_m68k.h).
   A routine is reached through its transition vector {code, A5} (Mac OS Runtime Architectures, pp. 9-7, 9-12) and takes
   the C convention of pp. 5-4 to 5-7 (condensed in src/libpef/CFM68K.md section 3). Plain C on uint32 guest addresses. */
#ifndef CFM_M68K_H
#define CFM_M68K_H

#include <stddef.h>
#include <stdint.h>

#include "cfm_host.h"
#include "emu_m68k.h"

enum cfm_m68k_status {
	CFM_M68K_OK = 0,
	CFM_M68K_ERR_MODEL,   /* CFM-68K needs a 68020 or later (p. 3-10): the model is a 68000 or a 68010 */
	CFM_M68K_ERR_MEMORY,  /* the host could not map the engine's region */
	CFM_M68K_ERR_PROTECT, /* the host could not protect the guard page, the stubs or the vector table */
	CFM_M68K_ERR_CREATE,  /* the engine would not be created; it says why on stderr */
	CFM_M68K_ERR_ARGS,    /* more than CFM_M68K_MAX_ARGS arguments */
	CFM_M68K_ERR_FAULT,   /* the routine, or the read of its vector, accessed memory that is not mapped or accessible */
	CFM_M68K_ERR_EXCEPTION,  /* the routine raised a 68k exception (a divide by zero, an A-line trap, ...): value is the vector */
	CFM_M68K_ERR_NATIVE,  /* the routine called a native routine through a stub; none is served yet (imports, task C4) */
	CFM_M68K_ERR_HALT,    /* the routine executed STOP and nothing can wake it */
	CFM_M68K_ERR_EVENT,   /* an event that a run with no budget cannot give */
};

#define CFM_M68K_MAX_ARGS 16u

/* What a failure was about. address is the faulting address (FAULT) or the pc of the STOP (HALT); value the size of the
   access with M68K_FAULT_WRITE (FAULT), the vector (EXCEPTION), the stub number (NATIVE), the model (MODEL, CREATE) or the
   event (EVENT); pc is where the routine was when the run ended, for an exception the pc that its frame holds. */
struct cfm_m68k_error {
	enum cfm_m68k_status status;
	uint32_t pc, address, value;
};

/* The stubs below this number are the exceptions: the vector table (VBR) sends vector n, 2 to 255, to stub n, which the engine
   reports as a native call of that number. Native routines are numbered from here. */
#define CFM_M68K_FIRST_NATIVE 256u

/* One engine and the guest memory it works in, one region the host maps, from the lowest address: a guard page that
   nothing may touch, the stack, the low-memory block, the stub page (read-only, all ILLEGAL, stub 0 the RETURN stub), a
   read-only page holding the VBR vector table and the vector-entry trampoline, and the register page. */
struct cfm_m68k {
	m68k_ctx *ctx;
	const struct cfm_host *host;
	uint32_t model;
	uint8_t *region;
	uint32_t region_address, region_length, stubs, vectors, entry, regs, stack_top;
};

/* Creates the engine for CPU model (M68K_MODEL_*) with a stack of stack_size bytes (a nonzero multiple of
   CFM_PAGE_SIZE). A 68000 or 68010 is refused, before anything is mapped, with CFM_M68K_ERR_MODEL. */
enum cfm_m68k_status cfm_m68k_open(struct cfm_m68k *m, const struct cfm_host *host, uint32_t model, uint32_t stack_size,
	struct cfm_m68k_error *err);

/* Destroys the engine and gives the region back to the host (if it can), and detaches m from cfm_m68k_host_call if it was
   the engine behind it. Safe on an m that cfm_m68k_open failed on, and on one that is closed already. */
void cfm_m68k_close(struct cfm_m68k *m);

/* Runs the CFM-68K routine whose transition vector is at tvect, until it returns, and stores D0 in *d0.
   - The frame is the C convention's: the arguments (nargs 32-bit words) pushed right to left, then result_ptr when nonzero,
     then the RETURN stub's address. Every call starts from a fresh stack.
   - SR is 0x2000 (supervisor mode), and VBR points at a read-only table sending every exception to a stub, so a divide by
     zero or a trap ends the call with CFM_M68K_ERR_EXCEPTION and the vector.
   - A1 is tvect + 4 (pp. 2-13, 5-8); the entry trampoline reads A5 and the routine address under the engine's fault guard.
   - Not reentrant: a call from a native routine that this call serves is task C6's. */
enum cfm_m68k_status cfm_m68k_call(struct cfm_m68k *m, uint32_t tvect, const uint32_t *args, unsigned nargs,
	uint32_t result_ptr, uint32_t *d0, struct cfm_m68k_error *err);

/* The one-line description of e, written like snprintf. */
int cfm_m68k_error_message(const struct cfm_m68k_error *e, char *buf, size_t cap);

/* Makes m the engine behind cfm_m68k_host_call (one per process) and marks host as able to run CFM-68K fragments, which
   is what cfm_prepare asks for. */
void cfm_m68k_attach(struct cfm_m68k *m, struct cfm_host *host);

/* cfm_host.call for a CFM-68K fragment, in the form that cfm_posix_init takes: the routine at tvect gets arg as its one
   argument, and its D0 comes back. A failure ends the process after a message on stderr, as the host seam has no way to
   report one. */
uint32_t cfm_m68k_host_call(uint32_t tvect, uint32_t arg);

#endif
