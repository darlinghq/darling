/* SPDX-License-Identifier: GPL-3.0-only */
/* The names of the CFM StdCLib that libSystem cannot supply: __setjmp, longjmp, __C_phase,
   __target_for_exit, _IntEnv, _exit_status and __NubAt3. I found no public document that describes them (GUESS S1 to S7, rung 6); what is here is the least
   that lets a fragment which imports them run, and every choice is a row of GUESS.tsv.

   They are provided by code and data that the core writes into guest memory (no Mach-O library is involved),
   so they are tested on the PowerPC interpreter of tests/ppc-cfm/pefrun.c and need nothing from the launcher
   but cfm_host's map and protect. Protecting the code page read and execute is the host's cue to make the
   words executable (the same call the sections get). */
#ifndef CFM_STDCLIB_H
#define CFM_STDCLIB_H

#include "cfm_host.h"

enum cfm_stdclib_kind { CFM_STDCLIB_NONE = 0, CFM_STDCLIB_CODE, CFM_STDCLIB_DATA };

/* Whether name is one of the seven, and which kind; exact, case-sensitive. */
enum cfm_stdclib_kind cfm_stdclib_kind(const char *name);

enum {
	CFM_STDCLIB_SLOTS = 64,   /* jmp_bufs that __setjmp can serve; the 65th distinct one traps (GUESS S2) */
	CFM_STDCLIB_SLOT = 240,   /* bytes of saved state per jmp_buf, see cfm_setjmp.s */
	CFM_STDCLIB_C_PHASE_SIZE = 256,    /* bytes reserved for __C_phase (GUESS S4) */
	CFM_STDCLIB_TARGET_SIZE = 3840,    /* bytes reserved for __target_for_exit (GUESS S3) */
	CFM_STDCLIB_NUB_AT3_SIZE = 1024,   /* bytes reserved for __NubAt3 (GUESS S8) */
};

/* The guest addresses of the seven, after cfm_stdclib_install. */
struct cfm_stdclib {
	int installed;
	uint32_t setjmp_code, longjmp_code, c_phase, target_for_exit, int_env, exit_status, nub_at3;
};

/* Maps and fills the code page and the data region, flushes the code and protects it read and execute. Nonzero on
   success, 0 at once if the host has no flush; on failure s->installed stays 0 (what was mapped stays mapped, as cfm_host has no unmap). */
int cfm_stdclib_install(const struct cfm_host *host, struct cfm_stdclib *s);

/* The address of name in an installed s: the entry point of the code, or the data object; 0 if name is not one of
   the four. A code address is not a transition vector. */
uint32_t cfm_stdclib_address(const struct cfm_stdclib *s, const char *name);

/* The words of the code page, for the oracle test that compares them with cfm_setjmp.s */
extern const uint32_t cfm_stdclib_code[];
extern const unsigned cfm_stdclib_code_words;

#endif
