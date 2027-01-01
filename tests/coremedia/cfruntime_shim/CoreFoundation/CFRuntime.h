/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test harness only, never part of a guest build.
 *
 * The macOS SDK ships no CFRuntime.h, but CoreMedia and CoreVideo register their classes through it. This file
 * declares only what those sources use, with placeholders for the slots they leave empty. Field order and sizes were
 * checked against Darling CF's CFRuntime.h (src/external/corefoundation, d31ce23b84). */
#pragma once
#include <CoreFoundation/CoreFoundation.h>

typedef struct {
	uintptr_t opaque[2];
} CFRuntimeBase;

typedef struct {
	CFIndex version;
	const char *className;
	void *unusedInit;
	void *unusedCopy;
	void (*finalize)(CFTypeRef);
	Boolean (*equal)(CFTypeRef, CFTypeRef);
	CFHashCode (*hash)(CFTypeRef);
	void *unusedCopyFormattingDesc;
	CFStringRef (*copyDebugDesc)(CFTypeRef);
} CFRuntimeClass;

#define _kCFRuntimeNotATypeID 0

extern CFTypeID _CFRuntimeRegisterClass(const CFRuntimeClass *const cls);
extern CFTypeRef _CFRuntimeCreateInstance(CFAllocatorRef allocator, CFTypeID typeID, CFIndex extraBytes,
	unsigned char *category);
