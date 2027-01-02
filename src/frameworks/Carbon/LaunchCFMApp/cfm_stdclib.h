/* SPDX-License-Identifier: GPL-3.0-only */
/* The names of the CFM StdCLib that libSystem cannot supply: __setjmp, longjmp, __C_phase,
   __target_for_exit, _IntEnv, _exit_status, MacOSErr, __NubAt3 and __p_CType. I found no public document that describes them (GUESS S1 to S7, rung 6); what is here is the least
   that lets a fragment which imports them run, and every choice is a row of GUESS.tsv.

   They are provided by code and data that the core writes into guest memory (no Mach-O library is involved),
   so they are tested on the PowerPC interpreter of tests/ppc-cfm/pefrun.c and need nothing from the launcher
   but cfm_host's map and protect. Protecting the code page read and execute is the host's cue to make the
   words executable (the same call the sections get). */
#ifndef CFM_STDCLIB_H
#define CFM_STDCLIB_H

#include "cfm_host.h"

enum cfm_stdclib_kind { CFM_STDCLIB_NONE = 0, CFM_STDCLIB_CODE, CFM_STDCLIB_DATA };

/* Whether name is one of them, and which kind; exact, case-sensitive. */
enum cfm_stdclib_kind cfm_stdclib_kind(const char *name);

enum {
	CFM_STDCLIB_SLOTS = 64,   /* jmp_bufs that __setjmp can serve; the 65th distinct one traps (GUESS S2) */
	CFM_STDCLIB_SLOT = 240,   /* bytes of saved state per jmp_buf, see cfm_setjmp.s */
	CFM_STDCLIB_C_PHASE_SIZE = 256,    /* bytes reserved for __C_phase (GUESS S4) */
	CFM_STDCLIB_TARGET_SIZE = 3840,    /* bytes reserved for __target_for_exit (GUESS S3) */
	CFM_STDCLIB_NUB_AT3_SIZE = 1024,   /* bytes reserved for __NubAt3 (GUESS S8) */
};

/* The bits of the character classification table that __p_CType points to (GUESS S9): those of the System V and BSD
   <ctype.h> tables, which C programs of the era test with macros compiled into them. */
enum {
	CFM_CTYPE_UPPER = 0x01, CFM_CTYPE_LOWER = 0x02, CFM_CTYPE_DIGIT = 0x04, CFM_CTYPE_SPACE = 0x08,
	CFM_CTYPE_PUNCT = 0x10, CFM_CTYPE_CNTRL = 0x20, CFM_CTYPE_BLANK = 0x40, CFM_CTYPE_XDIGIT = 0x80,
};

/* The guest addresses of the names, after cfm_stdclib_install. ctype is __p_CType: a word that holds the address of the
   entry for character 0 of a table of 257 bytes, whose first byte is the entry for EOF. */
struct cfm_stdclib {
	int installed;
	uint32_t setjmp_code, longjmp_code, c_phase, target_for_exit, int_env, exit_status, mac_os_err, nub_at3, ctype;
};

/* The table entry of c (EOF, or 0 to 255) in the C locale. */
uint8_t cfm_stdclib_ctype(int c);

/* Maps and fills the code page and the data region, flushes the code and protects it read and execute. Nonzero on
   success, 0 at once if the host has no flush; on failure s->installed stays 0 (what was mapped stays mapped, as cfm_host has no unmap). */
int cfm_stdclib_install(const struct cfm_host *host, struct cfm_stdclib *s);

/* The address of name in an installed s: the entry point of the code, or the data object; 0 if name is not one of
   them. A code address is not a transition vector. */
uint32_t cfm_stdclib_address(const struct cfm_stdclib *s, const char *name);

/* The words of the code page, for the oracle test that compares them with cfm_setjmp.s */
extern const uint32_t cfm_stdclib_code[];
extern const unsigned cfm_stdclib_code_words;

#endif
