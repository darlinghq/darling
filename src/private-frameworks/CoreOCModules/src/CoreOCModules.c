/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Fail-loud placeholder for CoreOCModules.framework (private) with the five symbols
 * that stock Xcode 26 imports when running without Apple's dyld shared cache.
 *
 * Source: symbol names and install path from demand analysis (rung 5) of stock Xcode 26.
 * No permitted source documents their parameter lists or return types, so calling any of
 * them prints its name to stderr and aborts rather than returning an unverified value.
 */

#include <stdio.h>
#include <stdlib.h>

#define OC_FAIL_LOUD(name) \
	__attribute__((visibility("default"), noreturn)) void name(void); \
	void name(void) { \
		fprintf(stderr, "CoreOCModules: %s is not implemented\n", #name); \
		fflush(stderr); \
		abort(); \
	}

OC_FAIL_LOUD(OCNonModularSPI_CMPhoto_HeicReadCreate)
OC_FAIL_LOUD(OCNonModularSPI_CMPhoto_HeicReadDestroy)
OC_FAIL_LOUD(OCNonModularSPI_CMPhoto_HeicReadStart)
OC_FAIL_LOUD(OCNonModularSPI_CMPhoto_HeicReadStop)
OC_FAIL_LOUD(OCNonModularSPI_CMPhoto_readVersion)
