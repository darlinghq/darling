// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DSP_UNIMPLEMENTED_H
#define DSP_UNIMPLEMENTED_H

#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
	verbose = getenv("STUB_VERBOSE") != NULL;
}

#define DSP_UNIMPLEMENTED(name) \
	long name() { \
		if (verbose) puts("STUB: " #name " called"); \
		return 0; \
	}

#endif
