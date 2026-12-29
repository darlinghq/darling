/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/HIArchive.h>
#include <CarbonCore/MacErrors.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>
#include "HIObjectInternal.h"

struct OpaqueHIArchiveRef {
	CFRuntimeBase base;
	CFDictionaryRef entries;
	CFDataRef encoded;
	bool decoding;
};

static CFTypeID archiveTypeID;
static pthread_once_t archiveOnce = PTHREAD_ONCE_INIT;

static void finalizeArchive(CFTypeRef ref)
{
	HIArchiveRef archive = (HIArchiveRef) ref;

	if (archive->entries)
		CFRelease(archive->entries);
	if (archive->encoded)
		CFRelease(archive->encoded);
}

static const CFRuntimeClass archiveClass = {
	.className = "HIArchive",
	.finalize = finalizeArchive,
};

static void registerArchive(void)
{
	archiveTypeID = _CFRuntimeRegisterClass(&archiveClass);
}

CFTypeID HIArchiveGetTypeID(void)
{
	pthread_once(&archiveOnce, registerArchive);
	return archiveTypeID;
}

static HIArchiveRef newArchive(void)
{
	return (HIArchiveRef) _CFRuntimeCreateInstance(NULL, HIArchiveGetTypeID(),
		sizeof(struct OpaqueHIArchiveRef) - sizeof(CFRuntimeBase), NULL);
}

static bool isArchive(HIArchiveRef archive)
{
	return archive && CFGetTypeID(archive) == HIArchiveGetTypeID();
}

OSStatus HIArchiveCreateForEncoding(HIArchiveRef* outEncoder)
{
	if (!outEncoder)
		return paramErr;
	*outEncoder = NULL;
	HIArchiveRef archive = newArchive();
	if (!archive)
		return memFullErr;

	archive->entries = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!archive->entries)
	{
		CFRelease(archive);
		return memFullErr;
	}
	*outEncoder = archive;
	return noErr;
}

OSStatus HIArchiveEncodeCFType(HIArchiveRef inEncoder, CFStringRef inKey, CFTypeRef inCFType)
{
	if (!isArchive(inEncoder) || inEncoder->decoding || !inKey || CFGetTypeID(inKey) != CFStringGetTypeID() || !inCFType)
		return paramErr;
	if (inEncoder->encoded)
		return hiArchiveEncodingCompleteErr;

	// The standard controls are not CF objects: views are looked up before CFGetTypeID()
	if (_HIControlObjectAttributes((HIObjectRef) inCFType) || CFGetTypeID(inCFType) == _HIObjectTypeID())
	{
		if (HIObjectIsArchivingIgnored((HIObjectRef) inCFType))
			return hiArchiveHIObjectIgnoresArchivingErr;
		return unimpErr; // Archive data currently stores property-list values.
	}
	if (!CFPropertyListIsValid(inCFType, kCFPropertyListBinaryFormat_v1_0))
		return hiArchiveTypeMismatchErr;

	CFPropertyListRef copy = CFPropertyListCreateDeepCopy(NULL, inCFType, kCFPropertyListImmutable);
	CFStringRef key = CFStringCreateCopy(NULL, inKey);
	if (copy && key)
		CFDictionarySetValue((CFMutableDictionaryRef) inEncoder->entries, key, copy);
	if (key)
		CFRelease(key);
	if (copy)
		CFRelease(copy);
	return copy && key ? noErr : memFullErr;
}

OSStatus HIArchiveEncodeBoolean(HIArchiveRef inEncoder, CFStringRef inKey, Boolean inBoolean)
{
	return HIArchiveEncodeCFType(inEncoder, inKey, inBoolean ? kCFBooleanTrue : kCFBooleanFalse);
}

OSStatus HIArchiveEncodeNumber(HIArchiveRef inEncoder, CFStringRef inKey, CFNumberType inNumberType,
	const void* inNumberValue)
{
	if (!inNumberValue || inNumberType < kCFNumberSInt8Type || inNumberType > kCFNumberMaxType)
		return paramErr;
	CFNumberRef number = CFNumberCreate(NULL, inNumberType, inNumberValue);
	if (!number)
		return memFullErr;
	OSStatus status = HIArchiveEncodeCFType(inEncoder, inKey, number);
	CFRelease(number);
	return status;
}

OSStatus HIArchiveCopyEncodedData(HIArchiveRef inEncoder, CFDataRef* outData)
{
	if (!isArchive(inEncoder) || inEncoder->decoding || !outData)
		return paramErr;
	// GUESS: use a binary property list for the portable subset of keyed values.
	if (!inEncoder->encoded)
		inEncoder->encoded = CFPropertyListCreateData(NULL, inEncoder->entries, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	*outData = inEncoder->encoded ? CFRetain(inEncoder->encoded) : NULL;
	return *outData ? noErr : memFullErr;
}

OSStatus HIArchiveCreateForDecoding(CFDataRef inData, OptionBits inOptions, HIArchiveRef* outDecoder)
{
	if (!outDecoder)
		return paramErr;
	*outDecoder = NULL;
	if (!inData || CFGetTypeID(inData) != CFDataGetTypeID() ||
		(inOptions & ~kHIArchiveDecodeSuperclassForUnregisteredObjects))
		return paramErr;

	CFPropertyListRef entries = CFPropertyListCreateWithData(NULL, inData, kCFPropertyListImmutable, NULL, NULL);
	if (!entries)
		return paramErr;
	if (CFGetTypeID(entries) != CFDictionaryGetTypeID())
	{
		CFRelease(entries);
		return hiArchiveTypeMismatchErr;
	}

	HIArchiveRef archive = newArchive();
	if (!archive)
	{
		CFRelease(entries);
		return memFullErr;
	}
	archive->entries = entries;
	archive->decoding = true;
	*outDecoder = archive;
	return noErr;
}

static OSStatus decodeValue(HIArchiveRef archive, CFStringRef key, CFTypeID typeID, CFTypeRef* value)
{
	if (!isArchive(archive) || !archive->decoding || !key || CFGetTypeID(key) != CFStringGetTypeID())
		return paramErr;
	*value = CFDictionaryGetValue(archive->entries, key);
	if (!*value)
		return hiArchiveKeyNotAvailableErr;
	if (typeID && CFGetTypeID(*value) != typeID)
		return hiArchiveTypeMismatchErr;
	return noErr;
}

OSStatus HIArchiveDecodeBoolean(HIArchiveRef inDecoder, CFStringRef inKey, Boolean* outBoolean)
{
	if (!outBoolean)
		return paramErr;
	CFTypeRef value;
	OSStatus status = decodeValue(inDecoder, inKey, CFBooleanGetTypeID(), &value);
	if (status == noErr)
		*outBoolean = CFBooleanGetValue(value);
	return status;
}

OSStatus HIArchiveDecodeNumber(HIArchiveRef inDecoder, CFStringRef inKey, CFNumberType inNumberType, void* outNumberValue)
{
	if (!outNumberValue || inNumberType < kCFNumberSInt8Type || inNumberType > kCFNumberMaxType)
		return paramErr;
	CFTypeRef value;
	OSStatus status = decodeValue(inDecoder, inKey, CFNumberGetTypeID(), &value);
	if (status == noErr && !CFNumberGetValue(value, inNumberType, outNumberValue))
		return hiArchiveTypeMismatchErr;
	return status;
}

OSStatus HIArchiveCopyDecodedCFType(HIArchiveRef inDecoder, CFStringRef inKey, CFTypeRef* outCFType)
{
	if (!outCFType)
		return paramErr;
	*outCFType = NULL;
	CFTypeRef value;
	OSStatus status = decodeValue(inDecoder, inKey, 0, &value);
	if (status == noErr)
		*outCFType = CFRetain(value);
	return status;
}
#endif
