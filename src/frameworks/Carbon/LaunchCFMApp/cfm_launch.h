/* SPDX-License-Identifier: GPL-3.0-only */
/* Preparing and starting a PEF fragment for LaunchCFMApp (Mac OS Runtime Architectures, chapter 1,
   "Preparing a Closure" and "Fragment Initialization"), everything except the PowerPC call itself. */
#ifndef CFM_LAUNCH_H
#define CFM_LAUNCH_H

#include "cfm_host.h"
#include "cfm_status.h"

/* The entry points of a prepared fragment: the guest addresses of the transition vectors of main, init and
   term (Listing 8-3). main is always present. */
struct cfm_fragment {
	struct pef_entry_points entries;
};

/* Takes the PEF file in file (len bytes, which must stay alive: the names the resolver keeps point into it)
   to a fragment ready to run: libpef opens it, a main-less one is refused, a container of the other architecture than the host runs is refused, every section gets a
   region, imports are resolved through the host, sections are relocated and then protected by kind. On any
   failure err says what and out is not written; regions mapped so far stay (the caller exits). */
enum cfm_status cfm_prepare(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err);

#endif
