/* SPDX-License-Identifier: GPL-3.0-only */
/* The seam between the classic image builder and the machine under it. Launch68kApp fills it with mmap
   and stderr; the tests fill it with fakes. Every address that crosses it is a uint32 guest address: in
   the ppc guest, a host address below 4 GiB (as for struct cfm_host). */
#ifndef CLASSIC_HOST_H
#define CLASSIC_HOST_H

#include <stdint.h>

#define CLASSIC_PAGE_SIZE 4096u

struct classic_host {
	void *ctx;
	/* A zeroed, readable and writable region of length bytes (a nonzero multiple of CLASSIC_PAGE_SIZE),
	   page aligned, wholly below 4 GiB. Nonzero on success. The region is never unmapped by the builder. This is
	   cfm_host.map's contract (LaunchCFMApp/cfm_host.h), checked as cfm_map_sections does (cfm_layout.c), plus the
	   limits of the 68k: a region lies at or above 64 KiB (below that the engine redirects to the low-memory block) and,
	   for a 68000 or 68010 model, ends at or below 16 MiB (those models reach 24 address bits). */
	int (*map)(void *ctx, uint32_t length, uint8_t **host, uint32_t *address);
	/* One line about something the app will run with despite a problem (no newline). Required. */
	void (*warn)(void *ctx, const char *message);
	/* Optional: called once, before the first map, when the application runs with 24-bit addressing, so that every region the
	   builder maps from then on lies below 16 MiB. A host that cannot place memory ignores it (map then fails past 16 MiB). */
	void (*low)(void *ctx);
};

#endif
