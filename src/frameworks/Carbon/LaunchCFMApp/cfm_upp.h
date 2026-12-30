/* SPDX-License-Identifier: GPL-3.0-only */
/* Reverse thunks: a Mach-O caller can call a PEF procedure only through code, and a PEF procedure pointer is
   the address of a transition vector {code, TOC base} (Mac OS Runtime Architectures, chapter 2). A thunk is
   six instructions that load the vector and jump, so a Mach-O caller jumps to the thunk and the PEF routine
   returns straight to it. Mach-O treats r2 as volatile (Mac OS X ABI Function Call Guide, 32-bit PowerPC), so
   the thunk needs no frame and does not save or restore it. */
#ifndef CFM_UPP_H
#define CFM_UPP_H

#include <pthread.h>
#include <stddef.h>

#include "cfm_codepool.h"
#include "cfm_host.h"

enum { CFM_THUNK_WORDS = 7, CFM_THUNK_SIZE = 4 * CFM_THUNK_WORDS };

/* The first word of a thunk is lhz r12,0(r1), which reads the top of the stack into a scratch register and does nothing else on a
   PowerPC, and whose 16 high bits, 0xA181, are an A-line trap word on a 68K. A 68K routine that calls a universal procedure pointer that
   is a thunk (JSR or JMP to it) therefore takes a line 1010 exception at the thunk's address, where the 68K engine's host finds the
   thunk and makes the switch to PowerPC code (cfm_mm68k.h). The marker has no other meaning: nothing but the address says that a
   thunk is one. */
#define CFM_THUNK_MARKER 0xA1810000u

/* The thunk of a transition vector at tvect: lhz r12,0(r1) (the marker); lis r12,hi16(tvect); ori r12,r12,lo16(tvect); lwz r0,0(r12);
   lwz r2,4(r12); mtctr r0; bctr. It reads the vector when it runs, so a vector patched later is seen. */
void cfm_thunk_words(uint32_t tvect, uint32_t words[CFM_THUNK_WORDS]);
/* The same length of code, which jumps to entry with the address of the vector in r12, for the entry to load it: the marker; lis and ori of r12;
   lis r11,hi16(entry); ori r11,r11,lo16(entry); mtctr r11; bctr */
void cfm_thunk_words_through(uint32_t tvect, uint32_t entry, uint32_t words[CFM_THUNK_WORDS]);

struct cfm_upp {
	const struct cfm_host *host;
	pthread_mutex_t lock;  /* guards everything below */
	struct cfm_codepool pool;
	struct cfm_upp_entry { uint32_t tvect, thunk; } *entries;
	size_t count, capacity;
	uint32_t entry;  /* the code that the thunks go through (cfm_records.h), 0 for the vector's routine itself */
};

/* Nonzero on success; 0 if host->flush is not set (code is written at run time, so it is required) or the lock cannot be
   made. */
int cfm_upp_init(struct cfm_upp *u, const struct cfm_host *host);
void cfm_upp_destroy(struct cfm_upp *u);

/* Stores in *thunk the guest address of the thunk for the vector at tvect, made and flushed on the first
   request and the same afterwards, from any thread. A NULL tvect gives a NULL thunk (a caller clearing a
   callback). Nonzero on success; 0 if the host cannot give memory, with nothing changed. */
int cfm_upp_thunk(struct cfm_upp *u, uint32_t tvect, uint32_t *thunk);

/* Whether address is a thunk this u made (a descriptor, to CallUniversalProc); NULL is not. */
int cfm_upp_is_thunk(struct cfm_upp *u, uint32_t address);

/* The first half-word of a routine descriptor, the Mixed Manager's trap word (goMixedModeTrap); a program that builds its UPPs as static
   data hands a Mach-O function the address of such a descriptor and not of a transition vector. The descriptor's first routine record has
   the ISA byte at offset 17 (kPowerPCISA = 1) and the transition vector of the routine at offset 20 (Mac OS Runtime Architectures,
   "Mixed Mode Manager"). Returns the address of the PowerPC routine's transition vector when the 8 bytes at address are such a descriptor
   (bytes is the host's view of 24 bytes there), else 0. */
uint32_t cfm_upp_static_descriptor_vector(const uint8_t *bytes);

#endif
