// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef SHARING_UNIMPLEMENTED_H
#define SHARING_UNIMPLEMENTED_H

#include <stdio.h>
#include <stdlib.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
	verbose = getenv("STUB_VERBOSE") != NULL;
}

#define SHARING_UNIMPLEMENTED(name) \
	long name() { \
		if (verbose) puts("STUB: " #name " called"); \
		return 0; \
	}

// Swift-mangled names are not C identifiers: the C name is a counter and the Mach-O name comes from the asm
// label. clang emits an asm label verbatim, with no extra underscore, so the label is the tbd name as given.
#define SHARING_SWIFT_FUNC(id, label) \
	long id(void) __asm__(label); \
	long id(void) { \
		if (verbose) puts("STUB: " label " called"); \
		return 0; \
	}

#endif
