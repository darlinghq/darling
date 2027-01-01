/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test harness only, never part of a guest build.
 *
 * The macOS SDK ships no CFRuntime.h, but the VideoToolbox sessions register their classes through it. This declares
 * only what they use, with the 12 fields of CFRuntimeClass in Darling's own CFRuntime.h. */
#pragma once
#include <CoreFoundation/CoreFoundation.h>

typedef struct {
	uintptr_t opaque[2];
} CFRuntimeBase;

typedef struct {
	CFIndex version;
	const char *className;
	void (*init)(CFTypeRef);
	CFTypeRef (*copy)(CFAllocatorRef, CFTypeRef);
	void (*finalize)(CFTypeRef);
	Boolean (*equal)(CFTypeRef, CFTypeRef);
	CFHashCode (*hash)(CFTypeRef);
	CFStringRef (*copyFormattingDesc)(CFTypeRef, CFDictionaryRef);
	CFStringRef (*copyDebugDesc)(CFTypeRef);
	void (*reclaim)(CFTypeRef);
	uint32_t (*refcount)(intptr_t, CFTypeRef);
	uintptr_t requiredAlignment;
} CFRuntimeClass;
_Static_assert(sizeof(CFRuntimeClass) == 12 * sizeof(void *), "CFRuntimeClass has 12 fields of pointer size");

#define _kCFRuntimeNotATypeID 0

extern CFTypeID _CFRuntimeRegisterClass(const CFRuntimeClass *const cls);
extern CFTypeRef _CFRuntimeCreateInstance(CFAllocatorRef allocator, CFTypeID typeID, CFIndex extraBytes,
	unsigned char *category);
