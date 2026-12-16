/* SPDX-License-Identifier: GPL-3.0-only */
/* What can go wrong in the host-testable core of LaunchCFMApp, and the sentence for each. Plain C on
   uint32 guest addresses: it builds for the host (ctest) and for the PowerPC guest alike. */
#ifndef CFM_STATUS_H
#define CFM_STATUS_H

#include <stddef.h>
#include <stdint.h>

#include <pef/pef.h>

enum cfm_status {
	CFM_OK = 0,
	CFM_ERR_PEF,        /* libpef refused the container or a step of preparing it; cfm_error.pef says why */
	CFM_ERR_ARCH,       /* a CFM-68K container, and the host has no 68K emulator */
	CFM_ERR_NO_MAIN,    /* an application must define a main symbol (Mac OS Runtime Architectures, p. 1-34) */
	CFM_ERR_INIT,       /* an initialization routine returned an error; cfm_error.value is the code (GUESS L2) */
	CFM_ERR_MEMORY,     /* no memory for the working arrays or for a transition vector */
	CFM_ERR_ALIGNMENT,  /* a section asks for more alignment than a page (GUESS L7) */
	CFM_ERR_TOO_BIG,    /* a section's pages cannot fit the 32-bit guest */
	CFM_ERR_MAP,        /* the host could not map a region */
	CFM_ERR_ADDRESS,    /* the host mapped a region that is unaligned or not wholly below 4 GiB */
	CFM_ERR_PROTECT,    /* the host could not set a region's protection */
	CFM_ERR_NOT_M68K,   /* a PowerPC container, and the host runs CFM-68K (runs_m68k) */
	CFM_ERR_M68K_IMPORTS,  /* a CFM-68K container that imports symbols: no 68k stubs for them yet */
	CFM_ERR_PLACEMENT,  /* the fragment does not fit the region the caller placed its data section in: section says which */
};

/* Why an import was not resolved: what the resolver last failed to find that was not weak. library and symbol
   point into the PEF file's buffer, image into the library table; symbol is NULL for CFM_MISS_LIBRARY,
   CFM_MISS_LOAD and CFM_MISS_ABSENT. */
enum cfm_miss_reason {
	CFM_MISS_NONE = 0,
	CFM_MISS_LIBRARY,  /* no Mach-O image behind the CFM library */
	CFM_MISS_LOAD,     /* there are images behind it and the host cannot load one of them (cfm_miss.image) */
	CFM_MISS_SYMBOL,   /* the library does not have the symbol */
	CFM_MISS_CLASS,    /* the import class is not supported (GUESS L9) */
	CFM_MISS_MEMORY,   /* no memory for a transition vector */
	CFM_MISS_RUNTIME,  /* the code and data behind a symbol of cfm_stdclib.h could not be placed */
	CFM_MISS_CALLBACK, /* a parameter takes a procedure pointer that no adapter converts (cfm_adapt.h): cfm_miss.param */
	CFM_MISS_ADAPTER,  /* an adapter converts it, and the host cannot place the adapter's routine (no bridge, or it refuses): param */
	CFM_MISS_MARSHAL,  /* no CFM-68K marshaller for this symbol (m68k-classic C4) */
	CFM_MISS_ENGINE,   /* the 68k engine's native stubs belong to a serve hook: it cannot serve imports */
	CFM_MISS_NO_STUB,  /* a CFM-68K container's first import, when the host has no 68k import stubs (CFM_ERR_M68K_IMPORTS) */
	CFM_MISS_ABSENT,   /* the host has nothing of the CFM library (cfm_host.h has_library) */
};

struct cfm_miss {
	enum cfm_miss_reason reason;
	const char *library;
	const char *symbol;
	const char *image;  /* CFM_MISS_LOAD only: the Mach-O image that did not load; NULL otherwise */
	const char *why;    /* CFM_MISS_LOAD only: the host's reason (cfm_host.library_error), or NULL */
	unsigned symbol_class;
	unsigned param;  /* CFM_MISS_CALLBACK and CFM_MISS_ADAPTER only: the index of the parameter, from 0 */
};

/* Writes the one-line description of m (empty for CFM_MISS_NONE) into buf, at most cap bytes with the NUL,
   and returns its length as snprintf does. */
int cfm_miss_message(const struct cfm_miss *m, char *buf, size_t cap);

/* Why a placement of the data section was refused (CFM_ERR_PLACEMENT). */
enum cfm_placement_why {
	CFM_PLACE_NO_DATA = 1,  /* the container has no unpacked or pattern data section */
	CFM_PLACE_SECOND,       /* section is a second one */
	CFM_PLACE_TOO_BIG,      /* section's total_size (value) is over the region's length */
	CFM_PLACE_NO_HOST,      /* the placement has no host pointer */
};

/* section is the section the failure is about, value the number that the message quotes (the alignment
   exponent, the page-rounded length, or an init error code). */
struct cfm_error {
	enum cfm_status status;
	enum pef_status pef;  /* CFM_ERR_PEF only */
	uint32_t section;
	uint64_t value;
	enum cfm_placement_why placement_why;  /* CFM_ERR_PLACEMENT only */
	char detail[160];  /* CFM_ERR_MAP only: the host's own account of why map failed (cfm_host.map_failure), or empty */
	struct cfm_miss miss;  /* the last import that was not found, when preparing failed in or after resolution */
};

const char *cfm_status_string(enum cfm_status status);

/* Writes the one-line message for e into buf (at most cap bytes, NUL included) and returns its length
   as snprintf does. */
int cfm_error_message(const struct cfm_error *e, char *buf, size_t cap);

#endif
