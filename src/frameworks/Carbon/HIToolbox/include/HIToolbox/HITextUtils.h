/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _HITOOLBOX_HITEXTUTILS_H_
#define _HITOOLBOX_HITEXTUTILS_H_

#include <CoreFoundation/CoreFoundation.h>
#include <CarbonCore/TextCommon.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
OSStatus GetTextAndEncodingFromCFString(CFStringRef inString, BytePtr outText, ByteCount inTextMaxLength,
	ByteCount* outTextLength, TextEncoding* outEncoding);
#endif

#ifdef __cplusplus
}
#endif

#endif
