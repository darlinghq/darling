/* SPDX-License-Identifier: GPL-3.0-only */
/* The seam between the host-testable core of LaunchCFMApp and the machine under it. The launcher fills
   it with mmap, mprotect, dlopen/dlsym, malloc and the PowerPC thunk; the tests fill it with fakes.
   Every address that crosses it is a uint32 guest address: in the ppc guest, a host address below 4 GiB. */
#ifndef CFM_HOST_H
#define CFM_HOST_H

#include <stdint.h>

struct cfm_bridge_routine;

#define CFM_PAGE_SHIFT 12  /* the guest page, src/startup/mldr/emu/emu_guest_alloc32.h */
#define CFM_PAGE_SIZE (1u << CFM_PAGE_SHIFT)

enum cfm_prot { CFM_PROT_READ = 1, CFM_PROT_WRITE = 2, CFM_PROT_EXEC = 4 };

struct cfm_host {
	void *ctx;
	/* A zeroed, readable and writable region of length bytes (a nonzero multiple of CFM_PAGE_SIZE),
	   page aligned, wholly below 4 GiB. Nonzero on success. */
	int (*map)(void *ctx, uint32_t length, uint8_t **host, uint32_t *address);
	/* Sets the protection (an or of enum cfm_prot) of a region that map returned. Nonzero on success. */
	int (*protect)(void *ctx, uint8_t *host, uint32_t length, unsigned prot);
	/* Whether the Mach-O image at path (absolute, one of the images of a cfm_library_group) can be loaded. Nonzero if
	   so. */
	int (*open_library)(void *ctx, const char *path);
	/* The guest address of the symbol called name (its C name, with no leading underscore) in the image at
	   path, which open_library accepted. Nonzero if it exists. */
	int (*lookup)(void *ctx, const char *path, const char *name, uint32_t *address);
	/* Eight bytes of guest memory that stay valid until the process ends, for a transition vector. */
	int (*alloc_tvect)(void *ctx, uint8_t **host, uint32_t *address);
	/* Calls the CFM routine whose transition vector is at tvect with r3 = arg and returns r3 (the PowerPC
	   thunk: it saves r2, loads the entry and the new r2 from the vector, calls it and restores r2). */
	uint32_t (*call)(void *ctx, uint32_t tvect, uint32_t arg);
	/* Arranges for the routine at tvect to be called, with no argument, when the process exits normally. */
	void (*at_exit)(void *ctx, uint32_t tvect);
	/* The guest address of an entry for the bridge routine (cfm_bridge.h): a guest call to it must run
	   cfm_bridge_call (which runs routine->fn) with the call's r3 to r10 and return its result in r3. Nonzero if the
	   host has it. May be NULL in a host that has no routines. */
	int (*bridge)(void *ctx, const struct cfm_bridge_routine *routine, uint32_t *address);
	/* Makes the guest execute the instructions just stored in [address, address + length): per cache line, dcbst,
	   sync, icbi, sync, isync. An interpreter has nothing to do; required (non-NULL) wherever code is written at
	   run time (cfm_upp.h, cfm_stdclib.h). */
	void (*flush)(void *ctx, uint32_t address, uint32_t length);
};

#endif
