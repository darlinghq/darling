/* SPDX-License-Identifier: GPL-3.0-or-later
 * Minimal public-ABI CFRuntime declarations for standalone macOS SDK builds of VTSessions.c.
 */
#ifndef _COMPAT_CFRUNTIME_H_
#define _COMPAT_CFRUNTIME_H_

#include <CoreFoundation/CFBase.h>
#include <CoreFoundation/CFDictionary.h>
#include <stddef.h>
#include <stdint.h>

CF_EXTERN_C_BEGIN

enum { _kCFRuntimeNotATypeID = 0 };

typedef struct __CFRuntimeClass {
	CFIndex version;
	const char *className;
	void (*init)(CFTypeRef cf);
	CFTypeRef (*copy)(CFAllocatorRef allocator, CFTypeRef cf);
	void (*finalize)(CFTypeRef cf);
	Boolean (*equal)(CFTypeRef cf1, CFTypeRef cf2);
	CFHashCode (*hash)(CFTypeRef cf);
	CFStringRef (*copyFormattingDesc)(CFTypeRef cf, CFDictionaryRef formatOptions);
	CFStringRef (*copyDebugDesc)(CFTypeRef cf);
} CFRuntimeClass;

typedef struct __CFRuntimeBase {
	uintptr_t _cfisa;
	uint8_t _cfinfo[4];
#if __LP64__
	uint32_t _rc;
#endif
} CFRuntimeBase;

CF_EXPORT CFTypeID _CFRuntimeRegisterClass(const CFRuntimeClass *const cls);
CF_EXPORT CFTypeRef _CFRuntimeCreateInstance(CFAllocatorRef allocator, CFTypeID typeID,
	CFIndex extraBytes, unsigned char *category);

CF_EXTERN_C_END

#endif
