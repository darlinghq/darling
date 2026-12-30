/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _HITOOLBOX_HIARCHIVE_H_
#define _HITOOLBOX_HIARCHIVE_H_

#include <HIToolbox/HIObject.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
typedef struct OpaqueHIArchiveRef* HIArchiveRef;

enum {
	hiArchiveTypeMismatchErr = -6780,
	hiArchiveKeyNotAvailableErr = -6781,
	hiArchiveEncodingCompleteErr = -6782,
	hiArchiveHIObjectIgnoresArchivingErr = -6783,
	kHIArchiveDecodeSuperclassForUnregisteredObjects = 1 << 0,
};

CFTypeID HIArchiveGetTypeID(void);
OSStatus HIArchiveCreateForEncoding(HIArchiveRef* outEncoder);
OSStatus HIArchiveEncodeBoolean(HIArchiveRef inEncoder, CFStringRef inKey, Boolean inBoolean);
OSStatus HIArchiveEncodeNumber(HIArchiveRef inEncoder, CFStringRef inKey, CFNumberType inNumberType,
	const void* inNumberValue);
OSStatus HIArchiveEncodeCFType(HIArchiveRef inEncoder, CFStringRef inKey, CFTypeRef inCFType);
OSStatus HIArchiveCopyEncodedData(HIArchiveRef inEncoder, CFDataRef* outData);
OSStatus HIArchiveCreateForDecoding(CFDataRef inData, OptionBits inOptions, HIArchiveRef* outDecoder);
OSStatus HIArchiveDecodeBoolean(HIArchiveRef inDecoder, CFStringRef inKey, Boolean* outBoolean);
OSStatus HIArchiveDecodeNumber(HIArchiveRef inDecoder, CFStringRef inKey, CFNumberType inNumberType, void* outNumberValue);
OSStatus HIArchiveCopyDecodedCFType(HIArchiveRef inDecoder, CFStringRef inKey, CFTypeRef* outCFType);
#endif

#ifdef __cplusplus
}
#endif

#endif
