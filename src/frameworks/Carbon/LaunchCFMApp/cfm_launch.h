/* SPDX-License-Identifier: GPL-3.0-only */
/* Preparing and starting a PEF fragment for LaunchCFMApp (Mac OS Runtime Architectures, chapter 1,
   "Preparing a Closure" and "Fragment Initialization"), everything except the PowerPC call itself. */
#ifndef CFM_LAUNCH_H
#define CFM_LAUNCH_H

#include "cfm_host.h"
#include "cfm_layout.h"
#include "cfm_status.h"

/* The entry points of a prepared fragment: the guest addresses of the transition vectors of main, init and
   term (Listing 8-3). main is always present, except in a CFM-68K shared library. */
struct cfm_fragment {
	enum pef_arch arch;
	struct pef_entry_points entries;
	/* what cfm_find_export needs: the loader section (inside the file cfm_prepare was given) and the guest address and
	   totalSize of every section, by section index. Released by cfm_fragment_free. */
	struct pef_loader loader;
	uint32_t *section_address;
	uint32_t *section_size;
	uint32_t section_count;
};

/* The guest address of the 8-byte transition vector that the fragment exports as name, found the way RT p. 8-23 describes.
   Nonzero if the fragment has such an export; an export that is not an 8-byte transition vector wholly inside an instantiated
   section's totalSize is not found. */
int cfm_find_export(const struct cfm_fragment *f, const char *name, uint32_t *tvect);

void cfm_fragment_free(struct cfm_fragment *f);

/* Takes the PEF file in file (len bytes, which must stay alive: the names the resolver keeps point into it)
   to a fragment ready to run: libpef opens it, a main-less one is refused (but for a CFM-68K library, which has no main
   and is used through cfm_find_export), a container of the other architecture than the host runs is refused, every section gets a
   region, imports are resolved through the host, sections are relocated and then protected by kind. On any
   failure err says what and out is not written; regions mapped so far stay (the caller exits). */
enum cfm_status cfm_prepare(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err);

/* The same for a fragment that is a library, which a program asks the Code Fragment Manager for (GetMemFragment): it has no main
   (Mac OS Runtime Architectures, chapter 1, "Fragment Initialization": only an application must define one). entries.main is then absent. */
enum cfm_status cfm_prepare_library(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err);

/* cfm_prepare with the fragment's one unpacked or pattern data section placed in a region the caller owns (cfm_layout.h): no region is
   mapped for it, and it is not protected. The CFM-68K application loader's way to put the A5 world where the classic image's A5
   is. CFM_ERR_PLACEMENT if the fragment does not fit it; any other failure is cfm_prepare's. */
enum cfm_status cfm_prepare_placed(const uint8_t *file, size_t len, const struct cfm_host *host, const struct cfm_placement *placement,
	struct cfm_fragment *out, struct cfm_error *err);

#endif
