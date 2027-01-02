// Copyright (C) 2027 Lubos Dolezel
#ifndef _COLOR_SYNC_HOST_CONSTANTS_H_
#define _COLOR_SYNC_HOST_CONSTANTS_H_
#include <CoreFoundation/CFString.h>
#if __BIG_ENDIAN__
#define HOST_CF_STRING_INFO 0x00000000C8070000
#else
#define HOST_CF_STRING_INFO 0x07C8
#endif
#define HOST_CONSTANT(name, literal) \
	static struct __CFConstStr name##Storage = { \
		{ (uintptr_t)&_CF_CONSTANT_STRING_SWIFT_CLASS, _CF_CONSTANT_OBJECT_STRONG_RC, HOST_CF_STRING_INFO }, \
		(uint8_t*)literal, sizeof literal - 1 \
	}; \
	CFStringRef name = (CFStringRef)&name##Storage
#endif
