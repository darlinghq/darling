/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Fail-loud placeholder for IOSurfaceAccelerator.framework (private) with the eight symbols
 * that stock Xcode 26 imports when running without Apple's dyld shared cache.
 *
 * Source: symbol names and install path from demand analysis (rung 5) of stock Xcode 26.
 * GUESS: CFStringRef types and string values for the four kIOSurfaceAccelerator* keys.
 * No permitted source documents the function parameter lists or return types, so calling any
 * function prints its name to stderr and aborts.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

#define EXPORT __attribute__((visibility("default")))

EXPORT const CFStringRef kIOSurfaceAcceleratorComm = CFSTR("IOSurfaceAcceleratorComm");
EXPORT const CFStringRef kIOSurfaceAcceleratorHDREnable = CFSTR("IOSurfaceAcceleratorHDREnable");
EXPORT const CFStringRef kIOSurfaceAcceleratorReadOnly = CFSTR("IOSurfaceAcceleratorReadOnly");
EXPORT const CFStringRef kIOSurfaceAcceleratorSkipAsyncCallback = CFSTR("IOSurfaceAcceleratorSkipAsyncCallback");

#define ISA_FAIL_LOUD(name) \
	EXPORT __attribute__((noreturn)) void name(void); \
	void name(void) { \
		fprintf(stderr, "IOSurfaceAccelerator: %s is not implemented\n", #name); \
		fflush(stderr); \
		abort(); \
	}

ISA_FAIL_LOUD(IOSurfaceAcceleratorCreate)
ISA_FAIL_LOUD(IOSurfaceAcceleratorGetRunLoopSource)
ISA_FAIL_LOUD(IOSurfaceAcceleratorGetServiceObject)
ISA_FAIL_LOUD(IOSurfaceAcceleratorTransformSurface)
