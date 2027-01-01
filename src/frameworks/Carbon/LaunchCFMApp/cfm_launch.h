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
	/* The regions that the host mapped for the sections (NULL for a section that has none, or that lies in a place the caller gave), for
	   cfm_fragment_free, which gives them back when the host can take them */
	uint8_t **section_region;
	uint32_t *region_length;
	const struct cfm_host *host;
};

/* The guest address of the 8-byte transition vector that the fragment exports as name, found the way RT p. 8-23 describes.
   Nonzero if the fragment has such an export; an export that is not an 8-byte transition vector wholly inside an instantiated
   section's totalSize is not found. */
int cfm_find_export(const struct cfm_fragment *f, const char *name, uint32_t *tvect);

/* The symbols a fragment exports, as FindSymbol, CountSymbols and GetIndSymbol report them (Inside Macintosh: PowerPC System Software,
   chapter 3): the guest address and the class (PEF_SYMBOL_CODE, _DATA or _TVECT; an export of another class is not found). The
   re-exported imports are counted but have no address here, so cfm_export_at does not find them. */
enum { CFM_EXPORT_NAME_MAX = 256 };  /* a Str255's bytes and the NUL */
int cfm_find_symbol_export(const struct cfm_fragment *f, const char *name, uint32_t *address, uint8_t *symbol_class);
uint32_t cfm_export_count(const struct cfm_fragment *f);
/* Export number index (0 to cfm_export_count - 1, in the container's table order) with its name as a C string in name, which has
   CFM_EXPORT_NAME_MAX bytes. Zero for a re-export or a name that is too long. */
int cfm_export_at(const struct cfm_fragment *f, uint32_t index, char *name, uint32_t *address, uint8_t *symbol_class);

void cfm_fragment_free(struct cfm_fragment *f);

/* Whether the guest address is inside a code section of a PowerPC fragment that cfm_prepare and its variants made and cfm_fragment_free
   has not released: the code of the program and of the libraries it loaded, as opposed to the launcher's own, the Toolbox's and the
   system's. Takes no lock, so that a safe point of the program's thread may ask wherever the thread is. */
int cfm_launch_in_code(uint32_t address);

/* Takes the PEF file in file (len bytes, which must stay alive: the names the resolver keeps point into it)
   to a fragment ready to run: libpef opens it, a main-less one is refused (but for a CFM-68K library, which has no main
   and is used through cfm_find_export), a container of the other architecture than the host runs is refused, every section gets a
   region, imports are resolved through the host, sections are relocated and then protected by kind. On any
   failure err says what and out is not written; regions mapped so far stay (the caller exits). */
enum cfm_status cfm_prepare(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err);

/* The same for a fragment that is a library, which a program asks the Code Fragment Manager for (GetMemFragment): it has no main
   (Mac OS Runtime Architectures, chapter 1, "Fragment Initialization": only an application must define one). entries.main is then absent. */
/* cfm_prepare_library that tells mapped, before the imports are bound, that the fragment's sections have their addresses:
   its exports can be looked up from then on, which libraries that import each other need. */
enum cfm_status cfm_prepare_mapped(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, void (*mapped)(void *ctx, const struct cfm_fragment *), void *ctx, struct cfm_error *err);
enum cfm_status cfm_prepare_library(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err);

/* cfm_prepare with the fragment's one unpacked or pattern data section placed in a region the caller owns (cfm_layout.h): no region is
   mapped for it, and it is not protected. The CFM-68K application loader's way to put the A5 world where the classic image's A5
   is. CFM_ERR_PLACEMENT if the fragment does not fit it; any other failure is cfm_prepare's. */
enum cfm_status cfm_prepare_placed(const uint8_t *file, size_t len, const struct cfm_host *host, const struct cfm_placement *placement,
	struct cfm_fragment *out, struct cfm_error *err);

#endif
