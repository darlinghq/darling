/* SPDX-License-Identifier: GPL-3.0-only */
/* The Code Fragment Manager's API for classic 68k code (plan task C7): the trap _CodeFragmentDispatch (0xAA5A) and its
   selectors, served over the connection table that the PowerPC front end uses (LaunchCFMApp/cfm_fragments.h). This file is the
   second front end: the Pascal frame, the connection IDs the 68k program holds, and the glue between the two. It runs on the
   engine thread with the engine lock held (nothing here locks: the table does its own).

   The frame (GUESS C92): Pascal. From sp up: the return address (4 bytes), the selector word (2), the parameters last to first
   (every one 4 bytes: a pointer, an OSType, a long), then the OSErr result slot (2). The trap pops the selector and the
   parameters and the caller's JSR pops the return address; the result is in the slot. The generated rows of the trap table
   (classic_traps.h) give the same parameter counts, which a test compares. */
#ifndef CLASSIC_CFM_H
#define CLASSIC_CFM_H

#include <stddef.h>
#include <stdint.h>

#include "classic_glue.h"
#include "classic_mm.h"
#include "../LaunchCFMApp/cfm_fragments.h"

enum { CLASSIC_CFM_MAX_SELECTOR = 7 };

struct classic_cfm_id {
	uint32_t id;
	struct cfm_connection *connection;
	struct cfm_fragments *table;   /* the table the connection is in: the 68k one or the PowerPC one */
};

/* The sections registered for one fragment, as they were at load time: released unregisters exactly these, whatever init or term did to the
   vectors in guest memory since */
struct classic_cfm_worlds {
	const struct cfm_fragment *fragment;
	unsigned count;
	uint32_t starts[CLASSIC_MM_MAX_WORLDS];
};

struct classic_cfm {
	struct cfm_fragments fragments;
	struct classic_cfm_id *ids;
	size_t count, capacity;
	uint32_t last_id;   /* the ConnectionIDs come from this counter and are never reused (GUESS C93) */
	struct classic_cfm_worlds *registered;
	size_t registered_count, registered_capacity;
	cfm_rd_read read;   /* guest memory, for the A5 word of a vector */
	void *read_ctx;
	unsigned loads;         /* the calls of GetMemFragment and GetDiskFragment so far: one that sees it move had its init routine load something */
	/* The disk read of GetDiskFragment: length bytes (0: to the end) of the data fork of the file the 70-byte specification names, from offset, in a
	   malloc'd buffer (*buf, *got) that the call frees; an OSErr, with *buf NULL, on failure. Set by the engine after classic_cfm_init; NULL (the
	   default) leaves the selector not served. Called with the engine lock held, a synchronous local read that never calls back in. */
	int16_t (*read_fork)(const void *spec, uint32_t offset, uint32_t length, uint8_t **buf, uint32_t *got);
	char load_error[200];   /* why the last GetMemFragment failed that had a reason to give: the hook's, or what preparing the container said (an import is named) */
	/* The PowerPC side (classic_cfm_set_powerpc): a second table on the process's PowerPC host, for the 'pwpc' containers and the PowerPC libraries a
	   68k program asks for. Its connections get IDs from the same counter, so an ID names one connection of either table. */
	const struct cfm_host *ppc_host;
	struct cfm_fragments ppc;
	int ppc_ready;          /* ppc has been made (at the first PowerPC load) */
	int ppc_refused;        /* PowerPC fragments are refused: the program runs with 24-bit addressing */
	unsigned ppc_refusals;  /* the loads refused for that so far, for the run's message */
	uint32_t lowmem_at;     /* the program's low-memory block (classic_cfm_set_lowmem), 0 for none */
};

/* Nonzero on success. host must stay valid until classic_cfm_destroy. read reads guest memory (the sections the host maps).
   The table's hooks are set here (GUESS C98): when a fragment is loaded, before its initialization routine runs, the section that holds
   each of its transition vectors (every exported one, and its main, init and term) is registered with Mixed Mode as a world whose A5 is
   the vector's second long, so that a descriptor over a vector is entered as a CFM-68K routine; they are unregistered when the last
   use is closed, after the termination routine. A load whose vectors disagree about a section's A5, whose vector code is not in
   another section, or that does not fit the registry is refused (fragNoMem) with load_error set. */
int classic_cfm_init(struct classic_cfm *c, const struct cfm_host *host, cfm_rd_read read, void *read_ctx);
void classic_cfm_destroy(struct classic_cfm *c);

/* Lets the program load PowerPC fragments (GUESS C157, C160): a 'pwpc' container given to GetDiskFragment or GetMemFragment, and GetSharedLibrary with
   the architecture 'pwpc', go to a second table on host, a PowerPC host (runs_m68k 0: cfm_call, the library map and the bridge of the launcher), made
   at the first such call; FindSymbol of such a connection gives the routine's PowerPC transition vector, which the program calls through a descriptor
   it makes with NewRoutineDescriptor(kPowerPCISA). No section of a PowerPC fragment is registered with Mixed Mode as a CFM-68K world. With addr24
   set (a program that runs with 24-bit addressing: a PowerPC Macintosh has no 24-bit mode, and PowerPC code would dereference the flag bits of its
   master pointers) a 'pwpc' container is refused with cfragArchitectureErr, as CFM-68K on a 68k Macintosh refuses it, and GetSharedLibrary('pwpc')
   finds nothing, as without a PowerPC host. Without this call (the host tests, a host that cannot run PowerPC code) 'pwpc' containers fail as the
   68k table's core says (cfragLibConnErr). */
void classic_cfm_set_powerpc(struct classic_cfm *c, const struct cfm_host *host, int addr24);

/* The guest address of the program's low-memory block (CLASSIC_LOWMEM_SIZE bytes, the system globals its 68k code reads below 0x10000). When the
   PowerPC table is made, the PowerPC host's low-memory window (cfm_host.register_lowmem) is pointed at it, so that the PowerPC code the program
   loaded reads and writes the same globals with loads and stores below 0x10000, as on a PowerPC Macintosh, where both kinds of code share one low
   memory (GUESS C162). A program that never loads PowerPC code keeps the host without a window. */
void classic_cfm_set_lowmem(struct classic_cfm *c, uint32_t lowmem_at);

/* Releases every fragment of both tables that the program loaded and whose use has not ended, each with its termination routine, as
   cfm_fragments_release_all does (the 68k table first). Tables that are busy with an init or term routine of another thread, or a term
   anywhere, are left alone. */
void classic_cfm_release_all(struct classic_cfm *c);

/* The routine of a selector (1 to CLASSIC_CFM_MAX_SELECTOR) and the number of 4-byte parameters of its frame; NULL and 0 for any other */
const char *classic_cfm_name(unsigned selector);
unsigned classic_cfm_nargs(unsigned selector);

/* The connection a ConnectionID stands for, NULL for 0 and for one that was never given */
struct cfm_connection *classic_cfm_connection(const struct classic_cfm *c, uint32_t id);

/* Refused (with a message) while a fragment's initialization or termination routine runs, but for the call an initialization routine
   makes itself, on its own thread, which is served (cfm_fragments_own_init): another thread's call would wait in the core for the end of
   init with the engine lock held, and init's thread needs that lock to go on (GUESS C99). A termination routine's call is refused on
   every thread.
   Serves the call whose return address is at the guest address sp. Returns 1 when it did: the result is in the frame's slot and
   *pop is the bytes above the return address that the trap removes (the selector and the parameters). Returns 0 and writes a
   sentence to why (at most cap bytes) for a selector that is not served, with nothing changed: the run ends with it. */
int classic_cfm_serve(struct classic_cfm *c, const struct classic_glue_env *env, uint32_t sp, uint32_t *pop, char *why, size_t cap);

#endif
