/*
 This file is part of Darling.

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

// In-process Apple Event Descriptor Manager: descriptors, lists, records and Apple Events
// (parameters and attributes). Sending and handler dispatch are in AEEvents.c.

#include <AE/AE.h>
#include <AE/AEPrivate.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MixedModeCallable.h>
#ifndef __LP64__
#include <CarbonCore/Endian.h>
#include <CarbonCore/Files.h>
#endif
#include <CoreFoundation/CoreFoundation.h>
#include <float.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// How a descriptor's contents are stored. This is tracked separately from the descriptor type,
// because a record keeps its structure when it is coerced to another type (e.g. 'obj ').
typedef enum AEKind {
	kAEKindData,
	kAEKindList,
	kAEKindRecord,
	kAEKindEvent,
} AEKind;

typedef struct AEItem {
	AEKeyword key;
	AEDesc desc;
} AEItem;

// What a descriptor holds beyond its data: the elements of a list, the parameters and attributes of a record or an Apple Event.
// The data of a plain descriptor needs none of it: dataHandle is a Memory Manager handle that holds the data bytes, as it is
// in Carbon on the Mac, and a program reads it through the handle (GetHandleSize, *dataHandle) as well as through AEGetDescData.
// The handle of a list, record, Apple Event or external descriptor holds no bytes.
typedef struct AEStorage {
	struct AEStorage* next;  // the next structure in the same slot of g_structured
	Handle handle;
	AEKind kind;
	AEItem* items;           // elements (lists) or parameters (records, events)
	long itemCount;
	long itemCapacity;
	AEItem* attributes;      // Apple Event attributes
	long attributeCount;
	long attributeCapacity;
	const void* externalBytes;
	Size externalSize;
	AEDisposeExternalUPP externalDispose;
	long externalRefcon;
} AEStorage;

// The structures of the lists, records and Apple Events that exist, found by their handles (a program's handle is not a record of ours)
enum { kAEStructuredSlots = 256 };
static AEStorage* g_structured[kAEStructuredSlots];
static pthread_mutex_t g_structuredLock = PTHREAD_MUTEX_INITIALIZER;

static size_t structuredSlot(const void* handle)
{
	return ((uintptr_t) handle >> 4) % kAEStructuredSlots;
}

static AEStorage* registeredStorageOf(const AEDesc* desc)
{
	if (desc == NULL || desc->dataHandle == NULL)
		return NULL;
	AEStorage* found = NULL;
	pthread_mutex_lock(&g_structuredLock);
	for (AEStorage* s = g_structured[structuredSlot(desc->dataHandle)]; s != NULL; s = s->next) {
		if ((AEDataStorage) s->handle == desc->dataHandle) {
			found = s;
			break;
		}
	}
	pthread_mutex_unlock(&g_structuredLock);
	return found;
}

static AEStorage* storageOf(const AEDesc* desc)
{
	AEStorage* storage = registeredStorageOf(desc);
	return storage && storage->kind != kAEKindData ? storage : NULL;
}

static void registerStorage(AEStorage* storage)
{
	size_t slot = structuredSlot(storage->handle);
	pthread_mutex_lock(&g_structuredLock);
	storage->next = g_structured[slot];
	g_structured[slot] = storage;
	pthread_mutex_unlock(&g_structuredLock);
}

static void unregisterStorage(AEStorage* storage)
{
	pthread_mutex_lock(&g_structuredLock);
	for (AEStorage** link = &g_structured[structuredSlot(storage->handle)]; *link != NULL; link = &(*link)->next) {
		if (*link == storage) {
			*link = storage->next;
			break;
		}
	}
	pthread_mutex_unlock(&g_structuredLock);
}

// The bytes of a plain descriptor: those of its handle, which a program may have made itself (the old way of filling an AEDesc)
// or changed the size of since. False for a null descriptor, for a list, record or Apple Event, and for a handle that is not one.
static Boolean dataOf(const AEDesc* desc, const uint8_t** bytes, Size* size)
{
	if (desc == NULL || desc->dataHandle == NULL)
		return false;
	AEStorage* storage = registeredStorageOf(desc);
	if (storage) {
		if (storage->kind != kAEKindData)
			return false;
		*bytes = storage->externalBytes;
		*size = storage->externalSize;
		return true;
	}
	Handle handle = (Handle) desc->dataHandle;
	long length = _RecordHandleBlockSize((void**) handle);
	if (length < 0)
		return false;
	*bytes = (const uint8_t*) *handle;
	*size = length;
	return true;
}

static AEKind kindForType(DescType type)
{
	switch (type) {
		case typeAEList: return kAEKindList;
		case typeAERecord: return kAEKindRecord;
		case typeAppleEvent: return kAEKindEvent;
		default: return kAEKindData;
	}
}

static Boolean isList(const AEStorage* storage)
{
	return storage != NULL && storage->kind != kAEKindData;
}

static Boolean isRecordLike(const AEStorage* storage)
{
	return storage != NULL && (storage->kind == kAEKindRecord || storage->kind == kAEKindEvent);
}

static Boolean isEvent(const AEStorage* storage)
{
	return storage != NULL && storage->kind == kAEKindEvent;
}

static OSErr newStorage(DescType type, AEKind kind, const void* dataPtr, Size dataSize, AEDesc* result)
{
	// dataHandle is what a program holds on to: a Memory Manager handle made in the heap of the records (MacRecordHeap.h), which an
	// application with 24-bit addressing can address
	Handle handle = _RecordNewMMHandle(kind == kAEKindData ? (size_t) dataSize : 0);
	if (handle == NULL || *handle == NULL) {
		if (handle != NULL)
			_RecordDisposeMMHandle(handle);
		return memFullErr;
	}
	if (kind == kAEKindData) {
		if (dataSize > 0 && dataPtr)
			memcpy(*handle, dataPtr, dataSize);
		else if (dataSize > 0)
			memset(*handle, 0, dataSize);
	} else {
		AEStorage* storage = _RecordNewPtr(sizeof(*storage));
		if (storage == NULL) {
			_RecordDisposeMMHandle(handle);
			return memFullErr;
		}
		memset(storage, 0, sizeof(*storage));
		storage->handle = handle;
		storage->kind = kind;
		registerStorage(storage);
	}
	result->descriptorType = type;
	result->dataHandle = (AEDataStorage) handle;
	return noErr;
}

static void freeItems(AEItem* items, long count)
{
	for (long i = 0; i < count; i++)
		AEDisposeDesc(&items[i].desc);
	free(items);
}

static OSErr appendItem(AEItem** items, long* count, long* capacity, AEKeyword key, const AEDesc* desc)
{
	if (*count == *capacity) {
		long newCapacity = *capacity ? *capacity * 2 : 4;
		AEItem* grown = realloc(*items, newCapacity * sizeof(AEItem));
		if (grown == NULL)
			return memFullErr;
		*items = grown;
		*capacity = newCapacity;
	}
	AEItem* item = &(*items)[*count];
	item->key = key;
	OSErr err = AEDuplicateDesc(desc, &item->desc);
	if (err == noErr)
		(*count)++;
	return err;
}

static AEItem* findItem(AEItem* items, long count, AEKeyword key)
{
	for (long i = 0; i < count; i++)
		if (items[i].key == key)
			return &items[i];
	return NULL;
}

// --- Built-in coercions ---

typedef struct AENumber {
	enum { kAENumberSigned, kAENumberUnsigned, kAENumberFloat } kind;
	int64_t s;
	uint64_t u;
	double d;
} AENumber;

#define READ_NUMBER(ctype, field, numberKind) \
	do { \
		ctype value; \
		if (size != sizeof(value)) \
			return false; \
		memcpy(&value, data, sizeof(value)); \
		number->kind = numberKind; \
		number->field = value; \
		return true; \
	} while (0)

// Reads a numeric or boolean descriptor's data in host byte order.
static Boolean readNumber(DescType type, const void* data, Size size, AENumber* number)
{
	switch (type) {
		case typeSInt16: READ_NUMBER(SInt16, s, kAENumberSigned);
		case typeUInt16: READ_NUMBER(UInt16, s, kAENumberSigned);
		case typeSInt32: READ_NUMBER(SInt32, s, kAENumberSigned);
		case typeUInt32: READ_NUMBER(UInt32, s, kAENumberSigned);
		case typeSInt64: READ_NUMBER(SInt64, s, kAENumberSigned);
		case typeUInt64: READ_NUMBER(UInt64, u, kAENumberUnsigned);
		case typeIEEE32BitFloatingPoint: READ_NUMBER(Float32, d, kAENumberFloat);
		case typeIEEE64BitFloatingPoint: READ_NUMBER(Float64, d, kAENumberFloat);
		case typeBoolean: READ_NUMBER(Boolean, s, kAENumberSigned);
		case typeTrue:
			number->kind = kAENumberSigned;
			number->s = 1;
			return true;
		case typeFalse:
			number->kind = kAENumberSigned;
			number->s = 0;
			return true;
		default:
			return false;
	}
}

#undef READ_NUMBER

// Converts a number to a signed integer in [min, max]; fails for out-of-range values.
// QUIRK: a floating-point value with a fractional part is rounded to the nearest integer, with
// ties to even (2.5 becomes 2, 3.5 becomes 4), instead of failing the coercion.
// Evidence: black-box observation on macOS 27.0.1 (tier 2), vd-upstream/mac-probes/v121-ae-probe.c.
// Test: test_coercions in tests/src/ae_descriptors.c
static Boolean numberToInteger(const AENumber* number, int64_t min, int64_t max, int64_t* out)
{
	int64_t value;
	switch (number->kind) {
		case kAENumberSigned:
			value = number->s;
			break;
		case kAENumberUnsigned:
			if (number->u > (uint64_t) INT64_MAX)
				return false;
			value = (int64_t) number->u;
			break;
		default:
			double rounded = nearbyint(number->d);
			if (!isfinite(rounded) || rounded < -9223372036854775808.0 || rounded >= 9223372036854775808.0)
				return false;
			value = (int64_t) rounded;
			break;
	}
	if (value < min || value > max)
		return false;
	*out = value;
	return true;
}

static Boolean numberToUInt64(const AENumber* number, uint64_t* out)
{
	switch (number->kind) {
		case kAENumberSigned:
			if (number->s < 0)
				return false;
			*out = (uint64_t) number->s;
			return true;
		case kAENumberUnsigned:
			*out = number->u;
			return true;
		default:
			double rounded = nearbyint(number->d);
			if (!isfinite(rounded) || rounded < 0 || rounded >= 18446744073709551616.0)
				return false;
			*out = (uint64_t) rounded;
			return true;
	}
}

static double numberToDouble(const AENumber* number)
{
	switch (number->kind) {
		case kAENumberSigned: return (double) number->s;
		case kAENumberUnsigned: return (double) number->u;
		default: return number->d;
	}
}

static OSErr writeNumber(const AENumber* number, DescType toType, AEDesc* result)
{
	int64_t integer;
	switch (toType) {
		case typeSInt16: {
			if (!numberToInteger(number, INT16_MIN, INT16_MAX, &integer))
				return errAECoercionFail;
			SInt16 value = (SInt16) integer;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeUInt16: {
			if (!numberToInteger(number, 0, UINT16_MAX, &integer))
				return errAECoercionFail;
			UInt16 value = (UInt16) integer;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeSInt32: {
			if (!numberToInteger(number, INT32_MIN, INT32_MAX, &integer))
				return errAECoercionFail;
			SInt32 value = (SInt32) integer;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeUInt32: {
			if (!numberToInteger(number, 0, UINT32_MAX, &integer))
				return errAECoercionFail;
			UInt32 value = (UInt32) integer;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeSInt64: {
			if (!numberToInteger(number, INT64_MIN, INT64_MAX, &integer))
				return errAECoercionFail;
			SInt64 value = integer;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeUInt64: {
			UInt64 value;
			if (!numberToUInt64(number, &value))
				return errAECoercionFail;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeIEEE32BitFloatingPoint: {
			double d = numberToDouble(number);
			if (isfinite(d) && fabs(d) > FLT_MAX)
				return errAECoercionFail;
			Float32 value = (Float32) d;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeIEEE64BitFloatingPoint: {
			Float64 value = numberToDouble(number);
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		case typeBoolean: {
			// A floating-point value with a fractional part does not coerce to Boolean, even
			// when it would round to 0 or 1 (see numberToInteger).
			if (number->kind == kAENumberFloat && number->d != nearbyint(number->d))
				return errAECoercionFail;
			if (!numberToInteger(number, 0, 1, &integer))
				return errAECoercionFail;
			Boolean value = (Boolean) integer;
			return AECreateDesc(toType, &value, sizeof(value), result);
		}
		default:
			return errAECoercionFail;
	}
}

static Boolean textEncodingForType(DescType type, CFStringEncoding* encoding)
{
	switch (type) {
		case typeUTF8Text:
			*encoding = kCFStringEncodingUTF8;
			return true;
		case typeUnicodeText: // UTF-16 in host byte order, without a byte order mark
#ifdef __BIG_ENDIAN__
			*encoding = kCFStringEncodingUTF16BE;
#else
			*encoding = kCFStringEncodingUTF16LE;
#endif
			return true;
		case typeChar:
			*encoding = CFStringGetSystemEncoding();
			return true;
		default:
			return false;
	}
}

static OSErr coerceText(CFStringEncoding fromEncoding, const void* data, Size size, DescType toType,
	CFStringEncoding toEncoding, AEDesc* result)
{
	CFStringRef string = CFStringCreateWithBytes(kCFAllocatorDefault, size > 0 ? data : (const UInt8*) "", size,
		fromEncoding, false);
	if (string == NULL)
		return errAECoercionFail;

	CFRange range = CFRangeMake(0, CFStringGetLength(string));
	CFIndex needed = 0;
	OSErr err = errAECoercionFail;
	// A loss byte of 0 makes characters that the target encoding lacks fail the coercion.
	if (CFStringGetBytes(string, range, toEncoding, 0, false, NULL, 0, &needed) == range.length) {
		UInt8* bytes = malloc(needed > 0 ? needed : 1);
		if (bytes == NULL) {
			err = memFullErr;
		} else {
			CFStringGetBytes(string, range, toEncoding, 0, false, bytes, needed, &needed);
			err = AECreateDesc(toType, bytes, needed, result);
			free(bytes);
		}
	}
	CFRelease(string);
	return err;
}

static Boolean isTypeCode(DescType type)
{
	return type == typeType || type == typeEnumerated || type == typeKeyword;
}

// Bookmark data coerces to the file URL it resolves to.
static OSErr coerceBookmarkToFileURL(const void* data, Size size, AEDesc* result)
{
	CFDataRef bookmark = CFDataCreate(kCFAllocatorDefault, data, size);
	Boolean stale = false;
	CFURLRef url = bookmark ? CFURLCreateByResolvingBookmarkData(kCFAllocatorDefault, bookmark, 0, NULL, NULL, &stale, NULL) : NULL;
	OSErr err = errAECoercionFail;

	if (url != NULL) {
		CFStringRef string = CFURLGetString(url);
		CFIndex length = CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8) + 1;
		char* utf8 = malloc(length);
		if (utf8 == NULL)
			err = memFullErr;
		else if (CFStringGetCString(string, utf8, length, kCFStringEncodingUTF8))
			err = AECreateDesc(typeFileURL, utf8, strlen(utf8), result);
		free(utf8);
		CFRelease(url);
	}
	if (bookmark != NULL)
		CFRelease(bookmark);
	return err;
}

// The descriptor types that name a file: typeFileURL, typeFSRef, typeAlias and, in the 32-bit File Manager, typeFSS
static Boolean isFileType(DescType type)
{
#ifndef __LP64__
	if (type == typeFSS)
		return true;
#endif
	return type == typeFileURL || type == typeFSRef || type == typeAlias;
}

static OSErr fileRefFromData(DescType type, const void* data, Size size, FSRef* ref)
{
	if (type == typeFSRef) {
		if (size != sizeof(FSRef))
			return errAECoercionFail;
		memcpy(ref, data, sizeof(FSRef));
		return noErr;
	}
#ifndef __LP64__
	if (type == typeFSS)
		return size == sizeof(FSSpec) && FSpMakeFSRef((const FSSpec*) data, ref) == noErr ? noErr : errAECoercionFail;
#endif
	if (type == typeAlias) {
		AliasHandle alias = NULL;
		Boolean changed;
		OSErr err = errAECoercionFail;
		if (size > 0 && PtrToHand(data, (Handle*) &alias, size) == noErr) {
			if (FSResolveAlias(NULL, alias, ref, &changed) == noErr)
				err = noErr;
			DisposeHandle((Handle) alias);
		}
		return err;
	}

	CFURLRef url = CFURLCreateWithBytes(kCFAllocatorDefault, data, size, kCFStringEncodingUTF8, NULL);
	if (url == NULL)
		return errAECoercionFail;
	Boolean found = CFURLGetFSRef(url, ref);
	CFRelease(url);
	return found ? noErr : errAECoercionFail;
}

#ifndef __LP64__
// QUIRK: a file that is not there still has a file specification if its folder is there, and that specification coerces
// back to a file URL; it has no FSRef and no alias. Black-box observation on macOS 10.14.4 (i386, with Carbon loaded):
// typeFileURL to typeFSS and back succeed for a missing file, to typeFSRef and typeAlias fail with errAECoercionFail.
// Test: test_file_coercions in tests/src/ae_descriptors.c
static OSErr missingFileSpecFromURL(const void* data, Size size, AEDesc* result)
{
	CFURLRef url = CFURLCreateWithBytes(kCFAllocatorDefault, data, size, kCFStringEncodingUTF8, NULL);
	if (url == NULL)
		return errAECoercionFail;
	CFURLRef folder = CFURLCreateCopyDeletingLastPathComponent(kCFAllocatorDefault, url);
	CFStringRef leaf = CFURLCopyLastPathComponent(url);
	OSErr err = errAECoercionFail;
	FSRef ref;
	FSCatalogInfo info;
	Str255 name;

	if (folder != NULL && leaf != NULL && CFURLGetFSRef(folder, &ref)
			&& FSGetCatalogInfo(&ref, kFSCatInfoVolume | kFSCatInfoNodeID, &info, NULL, NULL, NULL) == noErr
			&& CFStringGetPascalString(leaf, name, sizeof(name), kCFStringEncodingMacRoman)) {
		for (int i = 1; i <= name[0]; i++)
			if (name[i] == ':')
				name[i] = '/';
		FSSpec spec;
		OSErr made = FSMakeFSSpec(info.volume, info.nodeID, name, &spec);
		if (made == noErr || made == fnfErr)
			err = AECreateDesc(typeFSS, &spec, sizeof(spec), result);
	}
	if (folder != NULL)
		CFRelease(folder);
	if (leaf != NULL)
		CFRelease(leaf);
	CFRelease(url);
	return err;
}

static CFURLRef createURLOfMissingFileSpec(const FSSpec* spec)
{
	// a specification without a name is its folder
	FSSpec folderSpec = *spec;
	folderSpec.name[0] = 0;
	FSRef ref;
	if (spec->name[0] == 0 || spec->name[0] >= sizeof(spec->name) || FSpMakeFSRef(&folderSpec, &ref) != noErr)
		return NULL;

	CFURLRef folder = CFURLCreateFromFSRef(kCFAllocatorDefault, &ref);
	UInt8 bytes[256];
	for (int i = 0; i < spec->name[0]; i++)
		bytes[i] = spec->name[i + 1] == '/' ? ':' : spec->name[i + 1];
	CFStringRef leaf = CFStringCreateWithBytes(kCFAllocatorDefault, bytes, spec->name[0], kCFStringEncodingMacRoman, false);
	CFURLRef url = folder != NULL && leaf != NULL
		? CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, folder, leaf, false) : NULL;
	if (folder != NULL)
		CFRelease(folder);
	if (leaf != NULL)
		CFRelease(leaf);
	return url;
}
#endif

// The forms name the same file, so one coerces to another by way of an FSRef, as long as the file exists.
// GUESS: macOS offers these coercions only in a process that has loaded Carbon (observed on 10.14.4); here the Apple
// Event Manager always does.
static OSErr coerceFile(DescType fromType, const void* data, Size size, DescType toType, AEDesc* result)
{
	FSRef ref;
	CFURLRef url = NULL;
	OSErr err = fileRefFromData(fromType, data, size, &ref);
	if (err != noErr) {
#ifndef __LP64__
		if (fromType == typeFileURL && toType == typeFSS)
			return missingFileSpecFromURL(data, size, result);
		if (fromType == typeFSS && toType == typeFileURL && size == sizeof(FSSpec))
			url = createURLOfMissingFileSpec((const FSSpec*) data);
#endif
		if (url == NULL)
			return err;
	}

	if (toType == typeFSRef)
		return AECreateDesc(typeFSRef, &ref, sizeof(ref), result);
#ifndef __LP64__
	if (toType == typeFSS) {
		FSSpec spec;
		if (FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) != noErr)
			return errAECoercionFail;
		return AECreateDesc(typeFSS, &spec, sizeof(spec), result);
	}
#endif
	if (toType == typeAlias) {
		AliasHandle alias = NULL;
		if (FSNewAlias(NULL, &ref, &alias) != noErr)
			return errAECoercionFail;
		HLock((Handle) alias);
		err = AECreateDesc(typeAlias, *alias, GetHandleSize((Handle) alias), result);
		DisposeHandle((Handle) alias);
		return err;
	}

	if (url == NULL)
		url = CFURLCreateFromFSRef(kCFAllocatorDefault, &ref);
	if (url == NULL)
		return errAECoercionFail;
	CFStringRef string = CFURLGetString(url);
	CFIndex length = CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8) + 1;
	char* utf8 = malloc(length);
	if (utf8 == NULL)
		err = memFullErr;
	else if (CFStringGetCString(string, utf8, length, kCFStringEncodingUTF8))
		err = AECreateDesc(typeFileURL, utf8, strlen(utf8), result);
	else
		err = errAECoercionFail;
	free(utf8);
	CFRelease(url);
	return err;
}

static OSErr coerceData(DescType fromType, const void* data, Size size, DescType toType, AEDesc* result)
{
	if (fromType != toType && isFileType(fromType) && isFileType(toType))
		return coerceFile(fromType, data, size, toType, result);
	if (fromType == typeBookmarkData && toType == typeFileURL)
		return coerceBookmarkToFileURL(data, size, result);

	AENumber number;
	if (readNumber(fromType, data, size, &number))
		return writeNumber(&number, toType, result);

	CFStringEncoding fromEncoding, toEncoding;
	if (textEncodingForType(fromType, &fromEncoding) && textEncodingForType(toType, &toEncoding))
		return coerceText(fromEncoding, data, size, toType, toEncoding, result);

	if (isTypeCode(fromType) && isTypeCode(toType) && size == sizeof(FourCharCode))
		return AECreateDesc(toType, data, size, result);

	return errAECoercionFail;
}

// --- Installed coercion handlers ---

typedef struct AECoercionEntry {
	DescType fromType;
	DescType toType;
	AECoercionHandlerUPP handler;
	SRefCon refcon;
	Boolean fromTypeIsDesc;
	Boolean system;
} AECoercionEntry;

static pthread_mutex_t g_coercionLock = PTHREAD_MUTEX_INITIALIZER;
static AECoercionEntry* g_coercions;
static size_t g_coercionCount, g_coercionCapacity;

static AECoercionEntry* findCoercion(DescType fromType, DescType toType, Boolean system)
{
	for (size_t i = 0; i < g_coercionCount; i++) {
		AECoercionEntry* e = &g_coercions[i];
		if (e->fromType == fromType && e->toType == toType && e->system == system)
			return e;
	}
	return NULL;
}

OSErr AEInstallCoercionHandler(DescType fromType, DescType toType, AECoercionHandlerUPP handler, SRefCon handlerRefcon,
	Boolean fromTypeIsDesc, Boolean isSysHandler)
{
	if (handler == NULL)
		return paramErr;

	OSErr err = noErr;
	pthread_mutex_lock(&g_coercionLock);
	AECoercionEntry* entry = findCoercion(fromType, toType, isSysHandler);
	if (entry == NULL) {
		if (g_coercionCount == g_coercionCapacity) {
			size_t capacity = g_coercionCapacity ? g_coercionCapacity * 2 : 8;
			AECoercionEntry* grown = realloc(g_coercions, capacity * sizeof(*grown));
			if (grown != NULL) {
				g_coercions = grown;
				g_coercionCapacity = capacity;
			} else
				err = memFullErr;
		}
		if (err == noErr)
			entry = &g_coercions[g_coercionCount++];
	}
	if (entry != NULL)
		*entry = (AECoercionEntry) { fromType, toType, handler, handlerRefcon, fromTypeIsDesc, isSysHandler };
	pthread_mutex_unlock(&g_coercionLock);
	return err;
}

// Only an exact entry is returned, not a wildcard one that would serve the types.
OSErr AEGetCoercionHandler(DescType fromType, DescType toType, AECoercionHandlerUPP* handler, SRefCon* handlerRefcon,
	Boolean* fromTypeIsDesc, Boolean isSysHandler)
{
	OSErr err = errAEHandlerNotFound;
	pthread_mutex_lock(&g_coercionLock);
	AECoercionEntry* entry = findCoercion(fromType, toType, isSysHandler);
	if (entry != NULL) {
		if (handler)
			*handler = entry->handler;
		if (handlerRefcon)
			*handlerRefcon = entry->refcon;
		if (fromTypeIsDesc)
			*fromTypeIsDesc = entry->fromTypeIsDesc;
		err = noErr;
	}
	pthread_mutex_unlock(&g_coercionLock);
	return err;
}

OSErr AERemoveCoercionHandler(DescType fromType, DescType toType, AECoercionHandlerUPP handler, Boolean isSysHandler)
{
	OSErr err = errAEHandlerNotFound;
	pthread_mutex_lock(&g_coercionLock);
	AECoercionEntry* entry = findCoercion(fromType, toType, isSysHandler);
	if (entry != NULL && (handler == NULL || entry->handler == handler)) {
		*entry = g_coercions[--g_coercionCount];
		err = noErr;
	}
	pthread_mutex_unlock(&g_coercionLock);
	return err;
}

// Offers the coercion to the installed handlers: the application table before the system table, and in each the exact
// entry before the wildcard ones. A handler that answers errAECoercionFail passes the coercion on. Returns false
// when no handler took it.
static Boolean coerceWithHandlers(const AEDesc* desc, DescType toType, AEDesc* result, OSErr* err)
{
	const DescType fromType = desc->descriptorType;

	for (int system = 0; system < 2; system++) {
		for (int order = 0; order < 4; order++) {
			AECoercionEntry entry;
			pthread_mutex_lock(&g_coercionLock);
			AECoercionEntry* found = findCoercion((order & 2) ? typeWildCard : fromType,
				(order & 1) ? typeWildCard : toType, system);
			Boolean have = found != NULL;
			if (have)
				entry = *found;
			pthread_mutex_unlock(&g_coercionLock);
			if (!have)
				continue;

			if (entry.fromTypeIsDesc) {
				*err = _MixedModeCallableProc(entry.handler)(desc, toType, entry.refcon, result);
			} else {
				const uint8_t* bytes = NULL;
				Size size = 0;
				// a list or record has no bytes to point at
				if (desc->dataHandle != NULL && !dataOf(desc, &bytes, &size))
					continue;
				*err = _MixedModeCallableProc((AECoercePtrUPP) entry.handler)(fromType, bytes, size, toType, entry.refcon, result);
			}
			if (*err != errAECoercionFail)
				return true;
			AEDisposeDesc(result);
		}
	}
	return false;
}

AECoerceDescUPP NewAECoerceDescUPP(AECoerceDescProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeAECoerceDescUPP(AECoerceDescUPP userUPP)
{
}

OSErr InvokeAECoerceDescUPP(const AEDesc* fromDesc, DescType toType, SRefCon handlerRefcon, AEDesc* toDesc, AECoerceDescUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(fromDesc, toType, handlerRefcon, toDesc);
}

AECoercePtrUPP NewAECoercePtrUPP(AECoercePtrProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeAECoercePtrUPP(AECoercePtrUPP userUPP)
{
}

OSErr InvokeAECoercePtrUPP(DescType typeCode, const void* dataPtr, Size dataSize, DescType toType, SRefCon handlerRefcon,
	AEDesc* result, AECoercePtrUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(typeCode, dataPtr, dataSize, toType, handlerRefcon, result);
}

static OSErr coerceDesc(const AEDesc* desc, DescType desiredType, AEDesc* result)
{
	AEInitializeDesc(result);
	if (desiredType == typeWildCard || desiredType == desc->descriptorType)
		return AEDuplicateDesc(desc, result);

	OSErr handlerErr;
	if (coerceWithHandlers(desc, desiredType, result, &handlerErr))
		return handlerErr;

	AEStorage* storage = storageOf(desc);
	if (storage != NULL && storage->kind == kAEKindRecord) {
		// A record can be coerced to any type other than a list or an Apple Event, and stays a record.
		if (desiredType == typeAEList || desiredType == typeAppleEvent)
			return errAECoercionFail;
		OSErr err = AEDuplicateDesc(desc, result);
		if (err == noErr)
			result->descriptorType = desiredType;
		return err;
	}
	if (storage != NULL && storage->kind == kAEKindList) {
		// QUIRK: a list that holds exactly one item coerces to what that item coerces to (an empty list, or a
		// list of several items, does not: errAECoercionFail). Not documented. Evidence: black-box observation
		// on macOS 26.7.3 (tier 2): a list of one typeFSRef item coerced to typeFSRef, an empty list and a
		// list of two items did not; Apple's public Carbon sample code coerces the selection of a Navigation
		// Services reply, a list, to typeFSRef this way. Test: test_quirk_one_item_list_coerces_to_its_item in
		// tests/src/ae_descriptors.c
		if (storage->itemCount != 1)
			return errAECoercionFail;
		return coerceDesc(&storage->items[0].desc, desiredType, result);
	}
	const uint8_t* bytes;
	Size size;
	if (!dataOf(desc, &bytes, &size))
		return errAECoercionFail;
	return coerceData(desc->descriptorType, bytes, size, desiredType, result);
}

// Shared tail of the Get*Ptr functions: coerce, then copy at most maximumSize bytes.
static OSErr copyCoercedData(const AEDesc* item, DescType desiredType, DescType* typeCode, void* dataPtr,
	Size maximumSize, Size* actualSize)
{
	AEDesc desc;
	OSErr err = coerceDesc(item, desiredType, &desc);
	if (err != noErr)
		return err;
	if (typeCode)
		*typeCode = desc.descriptorType;
	if (actualSize)
		*actualSize = AEGetDescDataSize(&desc);
	if (dataPtr)
		err = AEGetDescData(&desc, dataPtr, maximumSize);
	AEDisposeDesc(&desc);
	return err;
}

// --- Descriptors ---

void AEInitializeDesc(AEDesc* desc)
{
	if (desc) {
		desc->descriptorType = typeNull;
		desc->dataHandle = NULL;
	}
}

OSErr AECreateDesc(DescType typeCode, const void* dataPtr, Size dataSize, AEDesc* result)
{
	if (result == NULL || dataSize < 0)
		return paramErr;
	AEInitializeDesc(result);
	if (typeCode == typeNull && dataSize == 0)
		return noErr;
	return newStorage(typeCode, kindForType(typeCode), dataPtr, dataSize, result);
}

OSStatus AECreateDescFromExternalPtr(OSType descriptorType, const void* dataPtr, Size dataLength,
	AEDisposeExternalUPP disposeCallback, long disposeRefcon, AEDesc* theDesc)
{
	if (theDesc == NULL)
		return paramErr;
	AEInitializeDesc(theDesc);
	// Measured on 10.14.4: NULL data is paramErr, and every type is taken, including 'list', 'reco' and 'aevt'.
	// The bytes stay flat data whatever the type says.
	if (dataLength < 0 || dataPtr == NULL)
		return paramErr;

	AEStorage* storage = _RecordNewPtr(sizeof(*storage));
	if (storage == NULL)
		return memFullErr;
	memset(storage, 0, sizeof(*storage));
	storage->handle = _RecordNewMMHandle(0);
	if (storage->handle == NULL || *storage->handle == NULL) {
		if (storage->handle)
			_RecordDisposeMMHandle(storage->handle);
		_RecordDisposePtr(storage);
		return memFullErr;
	}
	storage->kind = kAEKindData;
	storage->externalBytes = dataPtr;
	storage->externalSize = dataLength;
	storage->externalDispose = disposeCallback;
	storage->externalRefcon = disposeRefcon;
	registerStorage(storage);
	theDesc->descriptorType = descriptorType;
	theDesc->dataHandle = (AEDataStorage) storage->handle;
	return noErr;
}

AEDisposeExternalUPP NewAEDisposeExternalUPP(AEDisposeExternalProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeAEDisposeExternalUPP(AEDisposeExternalUPP userUPP)
{
}

void InvokeAEDisposeExternalUPP(const void* dataPtr, Size dataLength, long refcon, AEDisposeExternalUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(dataPtr, dataLength, refcon);
}

OSErr AEDisposeDesc(AEDesc* desc)
{
	if (desc == NULL)
		return paramErr;
	if (desc->dataHandle != NULL) {
		AEStorage* storage = registeredStorageOf(desc);
		Handle handle = (Handle) desc->dataHandle;
		if (storage) {
			unregisterStorage(storage);
			AEInitializeDesc(desc);
			freeItems(storage->items, storage->itemCount);
			freeItems(storage->attributes, storage->attributeCount);
			_RecordDisposeMMHandle(handle);
			if (storage->externalDispose)
				InvokeAEDisposeExternalUPP(storage->externalBytes, storage->externalSize, storage->externalRefcon,
					storage->externalDispose);
			_RecordDisposePtr(storage);
			return noErr;
		} else if (_RecordHandleBlockSize((void**) handle) >= 0) {
			_RecordDisposeMMHandle(handle);
		}
	}
	AEInitializeDesc(desc);
	return noErr;
}

OSErr AEDuplicateDesc(const AEDesc* desc, AEDesc* result)
{
	if (desc == NULL || result == NULL)
		return paramErr;
	AEStorage* source = storageOf(desc);
	AEDesc copy;
	AEInitializeDesc(&copy);
	if (source == NULL) {
		const uint8_t* bytes;
		Size size;
		if (dataOf(desc, &bytes, &size)) {
			OSErr err = newStorage(desc->descriptorType, kAEKindData, bytes, size, &copy);
			if (err != noErr)
				return err;
		} else {
			copy.descriptorType = desc->descriptorType;
		}
		*result = copy;
		return noErr;
	}

	OSErr err = newStorage(desc->descriptorType, source->kind, NULL, 0, &copy);
	if (err != noErr)
		return err;
	AEStorage* target = storageOf(&copy);
	for (long i = 0; i < source->itemCount && err == noErr; i++)
		err = appendItem(&target->items, &target->itemCount, &target->itemCapacity, source->items[i].key, &source->items[i].desc);
	for (long i = 0; i < source->attributeCount && err == noErr; i++)
		err = appendItem(&target->attributes, &target->attributeCount, &target->attributeCapacity, source->attributes[i].key, &source->attributes[i].desc);
	if (err != noErr) {
		AEDisposeDesc(&copy);
		return err;
	}
	*result = copy;
	return noErr;
}

Size AEGetDescDataSize(const AEDesc* desc)
{
	const uint8_t* bytes;
	Size size;
	return dataOf(desc, &bytes, &size) ? size : 0;
}

OSErr AEGetDescData(const AEDesc* desc, void* dataPtr, Size maximumSize)
{
	if (desc == NULL || dataPtr == NULL || maximumSize < 0)
		return paramErr;
	const uint8_t* bytes;
	Size size;
	if (!dataOf(desc, &bytes, &size)) {
		if (isList(storageOf(desc)))
			return errAEWrongDataType;
		return desc->descriptorType == typeNull ? noErr : errAENotAEDesc;
	}
	if (size && maximumSize)
		memcpy(dataPtr, bytes, size < maximumSize ? size : maximumSize);
	return noErr;
}

OSStatus AEGetDescDataRange(const AEDesc* dataDesc, void* buffer, Size offset, Size length)
{
	// 10.14.4 reads before the data for a negative offset; that is not copied here.
	if (dataDesc == NULL || offset < 0 || (length > 0 && buffer == NULL))
		return paramErr;
	const uint8_t* bytes;
	Size size;
	if (!dataOf(dataDesc, &bytes, &size)) {
		if (storageOf(dataDesc))
			return errAEWrongDataType;
		if (dataDesc->descriptorType != typeNull)
			return errAENotAEDesc;
		size = 0;
	}
	// Measured on 10.14.4: an offset past the end and a negative length fail; a range that runs past the end
	// copies what there is.
	if (offset > size || length < 0)
		return errAEBufferTooSmall;
	if (length > size - offset)
		length = size - offset;
	if (length)
		memmove(buffer, bytes + offset, length);
	return noErr;
}

static Boolean sameDesc(const AEDesc* a, const AEDesc* b);

// The item of b that a[index] is compared with where the order does not count: the one with the same key, and with as many
// items of that key before it (an unflattened record can hold a key twice).
static const AEItem* counterpart(const AEItem* a, long index, const AEItem* b, long countB)
{
	long earlier = 0;
	for (long i = 0; i < index; i++)
		earlier += a[i].key == a[index].key;
	for (long i = 0; i < countB; i++)
		if (b[i].key == a[index].key && earlier-- == 0)
			return &b[i];
	return NULL;
}

static Boolean sameItems(const AEItem* a, long countA, const AEItem* b, long countB, Boolean ordered)
{
	if (countA != countB)
		return false;
	for (long i = 0; i < countA; i++) {
		const AEItem* other = ordered ? &b[i] : counterpart(a, i, b, countB);
		if (other == NULL || !sameDesc(&a[i].desc, &other->desc))
			return false;
	}
	return true;
}

static Boolean sameDesc(const AEDesc* a, const AEDesc* b)
{
	if (a->descriptorType != b->descriptorType)
		return false;
	const AEStorage *storageA = storageOf(a), *storageB = storageOf(b);
	if (storageA != NULL && storageB != NULL) {
		return storageA->kind == storageB->kind
			&& sameItems(storageA->items, storageA->itemCount, storageB->items, storageB->itemCount, !isRecordLike(storageA))
			&& sameItems(storageA->attributes, storageA->attributeCount, storageB->attributes, storageB->attributeCount, false);
	}
	if (storageA != NULL || storageB != NULL)
		return false;
	const uint8_t *bytesA = NULL, *bytesB = NULL;
	Size sizeA = 0, sizeB = 0;
	Boolean readableA = dataOf(a, &bytesA, &sizeA), readableB = dataOf(b, &bytesB, &sizeB);
	if (!readableA && !readableB)
		return a->dataHandle == b->dataHandle;
	return sizeA == sizeB && (sizeA == 0 || memcmp(bytesA, bytesB, sizeA) == 0);
}

// Observed on macOS 26.7.3: the type counts as well as the data, the order of a list counts, that of a record's keys
// does not. Test: ae_compare_desc.c
OSErr AECompareDesc(const AEDesc* desc1, const AEDesc* desc2, Boolean* resultP)
{
	if (desc1 == NULL || desc2 == NULL || resultP == NULL)
		return paramErr;
	*resultP = sameDesc(desc1, desc2);
	return noErr;
}

OSErr AEReplaceDescData(DescType typeCode, const void* dataPtr, Size dataSize, AEDesc* desc)
{
	if (desc == NULL)
		return paramErr;
	AEDisposeDesc(desc);
	return AECreateDesc(typeCode, dataPtr, dataSize, desc);
}

OSErr AECoercePtr(DescType typeCode, const void* dataPtr, Size dataSize, DescType toType, AEDesc* result)
{
	if (result == NULL)
		return paramErr;
	AEDesc desc;
	OSErr err = AECreateDesc(typeCode, dataPtr, dataSize, &desc);
	if (err != noErr) {
		AEInitializeDesc(result);
		return err;
	}
	err = coerceDesc(&desc, toType, result);
	AEDisposeDesc(&desc);
	return err;
}

OSErr AECoerceDesc(const AEDesc* desc, DescType toType, AEDesc* result)
{
	if (desc == NULL || result == NULL)
		return paramErr;
	if (desc == result) {
		// Coercing in place: build the result first, then replace the original.
		AEDesc coerced;
		OSErr err = coerceDesc(desc, toType, &coerced);
		if (err != noErr)
			return err;
		AEDisposeDesc(result);
		*result = coerced;
		return noErr;
	}
	return coerceDesc(desc, toType, result);
}

Boolean AECheckIsRecord(const AEDesc* desc)
{
	return isRecordLike(storageOf(desc));
}

// --- Lists and records ---

OSErr AECreateList(const void* factoringPtr, Size factoredSize, Boolean isRecord, AEDescList* result)
{
	if (result == NULL)
		return paramErr;
	AEInitializeDesc(result);
	return newStorage(isRecord ? typeAERecord : typeAEList, isRecord ? kAEKindRecord : kAEKindList, NULL, 0, result);
}

OSErr AECountItems(const AEDescList* list, long* count)
{
	if (list == NULL || count == NULL)
		return paramErr;
	AEStorage* storage = storageOf(list);
	if (!isList(storage))
		return errAEWrongDataType;
	*count = storage->itemCount;
	return noErr;
}

OSErr AEPutDesc(AEDescList* list, long index, const AEDesc* desc)
{
	if (list == NULL || desc == NULL)
		return paramErr;
	AEStorage* storage = storageOf(list);
	// QUIRK: putting by index into a record (rather than a list) fails with errAEWrongDataType.
	// Evidence: black-box observation on macOS 27.0.1 (tier 2), vd-upstream/mac-probes/v121-ae-probe.c.
	// Test: test_record_and_event in tests/src/ae_descriptors.c
	if (storage == NULL || storage->kind != kAEKindList)
		return errAEWrongDataType;
	// 0 or count + 1 appends; 1...count replaces; anything else is out of range.
	if (index == 0 || index == storage->itemCount + 1)
		return appendItem(&storage->items, &storage->itemCount, &storage->itemCapacity, 0, desc);
	if (index < 0 || index > storage->itemCount)
		return errAEIllegalIndex;

	AEDesc copy;
	OSErr err = AEDuplicateDesc(desc, &copy);
	if (err != noErr)
		return err;
	AEDisposeDesc(&storage->items[index - 1].desc);
	storage->items[index - 1].desc = copy;
	return noErr;
}

OSErr AEPutPtr(AEDescList* list, long index, DescType typeCode, const void* dataPtr, Size dataSize)
{
	AEDesc desc;
	OSErr err = AECreateDesc(typeCode, dataPtr, dataSize, &desc);
	if (err != noErr)
		return err;
	err = AEPutDesc(list, index, &desc);
	AEDisposeDesc(&desc);
	return err;
}

static OSErr nthItem(const AEDescList* list, long index, AEItem** item)
{
	AEStorage* storage = storageOf(list);
	if (!isList(storage))
		return errAEWrongDataType;
	if (index < 1 || index > storage->itemCount)
		return errAEDescNotFound;
	*item = &storage->items[index - 1];
	return noErr;
}

OSErr AEGetNthDesc(const AEDescList* list, long index, DescType desiredType, AEKeyword* keyword, AEDesc* result)
{
	if (list == NULL || result == NULL)
		return paramErr;
	AEInitializeDesc(result);
	AEItem* item;
	OSErr err = nthItem(list, index, &item);
	if (err != noErr)
		return err;
	if (keyword)
		*keyword = item->key;
	return coerceDesc(&item->desc, desiredType, result);
}

OSErr AEGetNthPtr(const AEDescList* list, long index, DescType desiredType, AEKeyword* keyword,
	DescType* typeCode, void* dataPtr, Size maximumSize, Size* actualSize)
{
	if (list == NULL)
		return paramErr;
	AEItem* item;
	OSErr err = nthItem(list, index, &item);
	if (err != noErr)
		return err;
	if (keyword)
		*keyword = item->key;
	return copyCoercedData(&item->desc, desiredType, typeCode, dataPtr, maximumSize, actualSize);
}

OSErr AESizeOfNthItem(const AEDescList* list, long index, DescType* typeCode, Size* dataSize)
{
	if (list == NULL)
		return paramErr;
	AEItem* item;
	OSErr err = nthItem(list, index, &item);
	if (err != noErr)
		return err;
	if (typeCode)
		*typeCode = item->desc.descriptorType;
	if (dataSize)
		*dataSize = AEGetDescDataSize(&item->desc);
	return noErr;
}

OSErr AEDeleteItem(AEDescList* list, long index)
{
	if (list == NULL)
		return paramErr;
	AEStorage* storage = storageOf(list);
	if (!isList(storage))
		return errAEWrongDataType;
	if (index < 1 || index > storage->itemCount)
		return errAEDescNotFound;
	AEDisposeDesc(&storage->items[index - 1].desc);
	memmove(&storage->items[index - 1], &storage->items[index], (storage->itemCount - index) * sizeof(AEItem));
	storage->itemCount--;
	return noErr;
}

// --- Parameters (records and Apple Events) ---

static OSErr putKeyed(AEItem** items, long* count, long* capacity, AEKeyword keyword, const AEDesc* desc)
{
	AEItem* existing = findItem(*items, *count, keyword);
	if (existing == NULL)
		return appendItem(items, count, capacity, keyword, desc);

	AEDesc copy;
	OSErr err = AEDuplicateDesc(desc, &copy);
	if (err != noErr)
		return err;
	AEDisposeDesc(&existing->desc);
	existing->desc = copy;
	return noErr;
}

// --- Arrays ---

// The items of a data array start on even offsets, those of a packed array follow each other.
static Size arrayStride(AEArrayType arrayType, Size itemSize)
{
	return arrayType == kAEDataArray ? (itemSize + 1) & ~(Size) 1 : itemSize;
}

OSErr AEPutArray(AEDescList* list, AEArrayType arrayType, const AEArrayData* arrayPtr, DescType itemType,
	Size itemSize, long itemCount)
{
	if (list == NULL || itemCount < 0 || (arrayPtr == NULL && itemCount > 0))
		return paramErr;
	AEStorage* storage = storageOf(list);
	if (!isList(storage) || (arrayType == kAEKeyDescArray && !isRecordLike(storage)))
		return errAEWrongDataType;
	if (arrayType != kAEDataArray && arrayType != kAEPackedArray && arrayType != kAEDescArray &&
		arrayType != kAEKeyDescArray && arrayType != kAEHandleArray)
		return paramErr;
	if ((arrayType == kAEDataArray || arrayType == kAEPackedArray) && itemSize < 0)
		return paramErr;

	// The new items replace the old ones once all of them exist
	AEItem* items = NULL;
	long count = 0, capacity = 0;
	OSErr err = noErr;
	for (long i = 0; i < itemCount && err == noErr; i++) {
		if (arrayType == kAEDescArray) {
			err = appendItem(&items, &count, &capacity, 0, &arrayPtr->AEDescArray[i]);
		} else if (arrayType == kAEKeyDescArray) {
			const AEKeyDesc* keyed = &arrayPtr->AEKeyDescArray[i];
			err = putKeyed(&items, &count, &capacity, keyed->descKey, &keyed->descContent);
		} else {
			const void* data;
			Size size = itemSize;
			if (arrayType == kAEHandleArray) {
				Handle handle = arrayPtr->AEHandleArray[i];
				long length = handle != NULL ? _RecordHandleBlockSize((void**) handle) : -1;
				if (length < 0) {
					err = paramErr;
					break;
				}
				data = *handle;
				size = length;
			} else
				data = arrayPtr->AEPackedArray + i * arrayStride(arrayType, itemSize);

			AEDesc desc;
			err = AECreateDesc(itemType, data, size, &desc);
			if (err == noErr) {
				err = appendItem(&items, &count, &capacity, 0, &desc);
				AEDisposeDesc(&desc);
			}
		}
	}
	if (err != noErr) {
		freeItems(items, count);
		return err;
	}
	freeItems(storage->items, storage->itemCount);
	storage->items = items;
	storage->itemCount = count;
	storage->itemCapacity = capacity;
	return noErr;
}

// Only whole items that fit in maximumSize are returned. Descriptors and handles are copies that the caller disposes.
OSErr AEGetArray(const AEDescList* list, AEArrayType arrayType, AEArrayDataPointer arrayPtr, Size maximumSize,
	DescType* itemType, Size* itemSize, long* itemCount)
{
	if (list == NULL || maximumSize < 0 || (arrayPtr == NULL && maximumSize > 0))
		return paramErr;
	AEStorage* storage = storageOf(list);
	if (!isList(storage) || (arrayType == kAEKeyDescArray && !isRecordLike(storage)))
		return errAEWrongDataType;

	const long available = storage->itemCount;
	long count = 0;
	OSErr err = noErr;
	DescType type = typeNull;
	Size size = 0;

	switch (arrayType) {
		case kAEDataArray:
		case kAEPackedArray: {
			if (available == 0)
				break;
			// All items take the type and size of the first one
			type = storage->items[0].desc.descriptorType;
			size = AEGetDescDataSize(&storage->items[0].desc);
			const Size stride = arrayStride(arrayType, size);
			for (; count < available && count * stride + size <= maximumSize; count++) {
				Size actual = 0;
				err = copyCoercedData(&storage->items[count].desc, type, NULL, arrayPtr->AEPackedArray + count * stride,
					size, &actual);
				if (err == noErr && actual != size)
					err = errAEWrongDataType;
				if (err != noErr)
					break;
			}
			if (itemSize)
				*itemSize = size;
			if (itemType)
				*itemType = type;
			break;
		}
		case kAEHandleArray:
			if (available > 0)
				type = storage->items[0].desc.descriptorType;
			for (; count < available && (count + 1) * (Size) sizeof(Handle) <= maximumSize; count++) {
				const AEDesc* item = &storage->items[count].desc;
				const uint8_t* bytes;
				Size length;
				if (!dataOf(item, &bytes, &length)) {
					err = errAEWrongDataType;
					break;
				}
				Handle handle = _RecordNewMMHandle(length);
				if (handle == NULL || *handle == NULL) {
					if (handle != NULL)
						_RecordDisposeMMHandle(handle);
					err = memFullErr;
					break;
				}
				memcpy(*handle, bytes, length);
				arrayPtr->AEHandleArray[count] = handle;
			}
			if (err != noErr) {
				while (count > 0)
					_RecordDisposeMMHandle(arrayPtr->AEHandleArray[--count]);
			}
			if (itemType)
				*itemType = type;
			break;
		case kAEDescArray:
			for (; count < available && (count + 1) * (Size) sizeof(AEDesc) <= maximumSize; count++) {
				err = AEDuplicateDesc(&storage->items[count].desc, &arrayPtr->AEDescArray[count]);
				if (err != noErr)
					break;
			}
			if (err != noErr) {
				while (count > 0)
					AEDisposeDesc(&arrayPtr->AEDescArray[--count]);
			}
			break;
		case kAEKeyDescArray:
			for (; count < available && (count + 1) * (Size) sizeof(AEKeyDesc) <= maximumSize; count++) {
				arrayPtr->AEKeyDescArray[count].descKey = storage->items[count].key;
				err = AEDuplicateDesc(&storage->items[count].desc, &arrayPtr->AEKeyDescArray[count].descContent);
				if (err != noErr)
					break;
			}
			if (err != noErr) {
				while (count > 0)
					AEDisposeDesc(&arrayPtr->AEKeyDescArray[--count].descContent);
			}
			break;
		default:
			return paramErr;
	}
	if (itemCount)
		*itemCount = count;
	return err;
}

OSErr AEPutParamDesc(AERecord* record, AEKeyword keyword, const AEDesc* desc)
{
	if (record == NULL || desc == NULL)
		return paramErr;
	AEStorage* storage = storageOf(record);
	if (!isRecordLike(storage))
		return errAENotAEDesc;
	return putKeyed(&storage->items, &storage->itemCount, &storage->itemCapacity, keyword, desc);
}

OSErr AEPutParamPtr(AERecord* record, AEKeyword keyword, DescType typeCode, const void* dataPtr, Size dataSize)
{
	AEDesc desc;
	OSErr err = AECreateDesc(typeCode, dataPtr, dataSize, &desc);
	if (err != noErr)
		return err;
	err = AEPutParamDesc(record, keyword, &desc);
	AEDisposeDesc(&desc);
	return err;
}

static OSErr findParam(const AERecord* record, AEKeyword keyword, AEItem** item)
{
	AEStorage* storage = storageOf(record);
	if (!isRecordLike(storage))
		return errAENotAEDesc;
	*item = findItem(storage->items, storage->itemCount, keyword);
	return *item ? noErr : errAEDescNotFound;
}

OSErr AEGetParamDesc(const AERecord* record, AEKeyword keyword, DescType desiredType, AEDesc* result)
{
	if (record == NULL || result == NULL)
		return paramErr;
	AEInitializeDesc(result);
	AEItem* item;
	OSErr err = findParam(record, keyword, &item);
	if (err != noErr)
		return err;
	return coerceDesc(&item->desc, desiredType, result);
}

OSErr AEGetParamPtr(const AERecord* record, AEKeyword keyword, DescType desiredType, DescType* typeCode,
	void* dataPtr, Size maximumSize, Size* actualSize)
{
	if (record == NULL)
		return paramErr;
	AEItem* item;
	OSErr err = findParam(record, keyword, &item);
	if (err != noErr)
		return err;
	return copyCoercedData(&item->desc, desiredType, typeCode, dataPtr, maximumSize, actualSize);
}

OSErr AESizeOfParam(const AERecord* record, AEKeyword keyword, DescType* typeCode, Size* dataSize)
{
	if (record == NULL)
		return paramErr;
	AEItem* item;
	OSErr err = findParam(record, keyword, &item);
	if (err != noErr)
		return err;
	if (typeCode)
		*typeCode = item->desc.descriptorType;
	if (dataSize)
		*dataSize = AEGetDescDataSize(&item->desc);
	return noErr;
}

OSErr AEDeleteParam(AERecord* record, AEKeyword keyword)
{
	if (record == NULL)
		return paramErr;
	AEItem* item;
	OSErr err = findParam(record, keyword, &item);
	if (err != noErr)
		return err;
	AEStorage* storage = storageOf(record);
	long index = item - storage->items;
	AEDisposeDesc(&item->desc);
	memmove(item, item + 1, (storage->itemCount - index - 1) * sizeof(AEItem));
	storage->itemCount--;
	return noErr;
}

/* The record forms of the parameter calls (Inside Macintosh: Interapplication Communication, "Apple Event Manager"): an AE record
   is what the parameters of an Apple event are kept in. */
OSErr AEPutKeyDesc(AERecord* record, AEKeyword keyword, const AEDesc* desc)
{
	return AEPutParamDesc(record, keyword, desc);
}

OSErr AEPutKeyPtr(AERecord* record, AEKeyword keyword, DescType typeCode, const void* dataPtr, Size dataSize)
{
	return AEPutParamPtr(record, keyword, typeCode, dataPtr, dataSize);
}

OSErr AEGetKeyDesc(const AERecord* record, AEKeyword keyword, DescType desiredType, AEDesc* result)
{
	return AEGetParamDesc(record, keyword, desiredType, result);
}

OSErr AEGetKeyPtr(const AERecord* record, AEKeyword keyword, DescType desiredType, DescType* typeCode,
	void* dataPtr, Size maximumSize, Size* actualSize)
{
	return AEGetParamPtr(record, keyword, desiredType, typeCode, dataPtr, maximumSize, actualSize);
}

OSErr AESizeOfKeyDesc(const AERecord* record, AEKeyword keyword, DescType* typeCode, Size* dataSize)
{
	return AESizeOfParam(record, keyword, typeCode, dataSize);
}

OSErr AEDeleteKeyDesc(AERecord* record, AEKeyword keyword)
{
	return AEDeleteParam(record, keyword);
}

// --- Apple Events ---

OSErr AECreateAppleEvent(AEEventClass theAEEventClass, AEEventID theAEEventID, const AEAddressDesc* target,
	AEReturnID returnID, AETransactionID transactionID, AppleEvent* result)
{
	if (result == NULL)
		return paramErr;
	AEInitializeDesc(result);
	OSErr err = newStorage(typeAppleEvent, kAEKindEvent, NULL, 0, result);
	if (err != noErr)
		return err;

	SInt32 transaction = transactionID;
	SInt16 returnValue = returnID;
	if (returnID == kAutoGenerateReturnID) {
		// A positive value that differs from the previous event's.
		static _Atomic uint32_t nextReturnID;
		returnValue = (SInt16) (atomic_fetch_add(&nextReturnID, 1) % INT16_MAX + 1);
	}
	if ((err = AEPutAttributePtr(result, keyEventClassAttr, typeType, &theAEEventClass, sizeof(theAEEventClass))) == noErr &&
		(err = AEPutAttributePtr(result, keyEventIDAttr, typeType, &theAEEventID, sizeof(theAEEventID))) == noErr &&
		(err = AEPutAttributePtr(result, keyReturnIDAttr, typeSInt16, &returnValue, sizeof(returnValue))) == noErr &&
		(err = AEPutAttributePtr(result, keyTransactionIDAttr, typeSInt32, &transaction, sizeof(transaction))) == noErr &&
		target != NULL)
	{
		err = AEPutAttributeDesc(result, keyAddressAttr, target);
	}
	if (err != noErr)
		AEDisposeDesc(result);
	return err;
}

OSErr AEPutAttributeDesc(AppleEvent* theAppleEvent, AEKeyword keyword, const AEDesc* desc)
{
	if (theAppleEvent == NULL || desc == NULL)
		return paramErr;
	AEStorage* storage = storageOf(theAppleEvent);
	if (!isEvent(storage))
		return errAEWrongDataType;
	return putKeyed(&storage->attributes, &storage->attributeCount, &storage->attributeCapacity, keyword, desc);
}

OSErr AEPutAttributePtr(AppleEvent* theAppleEvent, AEKeyword keyword, DescType typeCode, const void* dataPtr, Size dataSize)
{
	AEDesc desc;
	OSErr err = AECreateDesc(typeCode, dataPtr, dataSize, &desc);
	if (err != noErr)
		return err;
	err = AEPutAttributeDesc(theAppleEvent, keyword, &desc);
	AEDisposeDesc(&desc);
	return err;
}

static OSErr findAttribute(const AppleEvent* theAppleEvent, AEKeyword keyword, AEItem** item)
{
	AEStorage* storage = storageOf(theAppleEvent);
	if (!isEvent(storage))
		return errAEWrongDataType;
	*item = findItem(storage->attributes, storage->attributeCount, keyword);
	return *item ? noErr : errAEDescNotFound;
}

// A flattened event may hold a keyword more than once
void _AEDeleteAttribute(AppleEvent* event, AEKeyword keyword)
{
	AEStorage* storage = storageOf(event);
	if (!isEvent(storage))
		return;
	long kept = 0;
	for (long i = 0; i < storage->attributeCount; i++) {
		if (storage->attributes[i].key == keyword)
			AEDisposeDesc(&storage->attributes[i].desc);
		else
			storage->attributes[kept++] = storage->attributes[i];
	}
	storage->attributeCount = kept;
}

OSErr AEGetAttributeDesc(const AppleEvent* theAppleEvent, AEKeyword keyword, DescType desiredType, AEDesc* result)
{
	if (theAppleEvent == NULL || result == NULL)
		return paramErr;
	AEInitializeDesc(result);
	AEItem* item;
	OSErr err = findAttribute(theAppleEvent, keyword, &item);
	if (err != noErr)
		return err;
	return coerceDesc(&item->desc, desiredType, result);
}

OSErr AEGetAttributePtr(const AppleEvent* theAppleEvent, AEKeyword keyword, DescType desiredType, DescType* typeCode,
	void* dataPtr, Size maximumSize, Size* actualSize)
{
	if (theAppleEvent == NULL)
		return paramErr;
	AEItem* item;
	OSErr err = findAttribute(theAppleEvent, keyword, &item);
	if (err != noErr)
		return err;
	return copyCoercedData(&item->desc, desiredType, typeCode, dataPtr, maximumSize, actualSize);
}

OSErr AESizeOfAttribute(const AppleEvent* theAppleEvent, AEKeyword keyword, DescType* typeCode, Size* dataSize)
{
	if (theAppleEvent == NULL)
		return paramErr;
	AEItem* item;
	OSErr err = findAttribute(theAppleEvent, keyword, &item);
	if (err != noErr)
		return err;
	if (typeCode)
		*typeCode = item->desc.descriptorType;
	if (dataSize)
		*dataSize = AEGetDescDataSize(&item->desc);
	return noErr;
}

// --- Flattening ---

// A flattened descriptor is a private, self-describing byte stream (host byte order), used to carry
// descriptors between processes. It starts with a magic value, a format version and the total length,
// followed by the descriptor tree.
//
// The writer's byte order shows in the magic value. A stream of the other byte order (an event between a
// ppc and an x86 process) is read with its numbers swapped, and the data of each descriptor is flipped by
// its type: the Apple Event Manager flips the data types it defines, and an application's own types with
// the flippers it installed for the Apple Event Manager domain (CoreEndianInstallFlipper); data of a type
// without a flipper is left as it is. See "Universal Binary Programming Guidelines", Apple events.
#define AE_FLAT_MAGIC 0x41454C46 // 'AELF'
#define AE_FLAT_VERSION 1
#define AE_FLAT_MAX_DEPTH 64

typedef struct AEFlatBuffer {
	uint8_t* bytes;
	size_t length;
	size_t capacity;
	Boolean failed;
} AEFlatBuffer;

static void flatPut(AEFlatBuffer* buffer, const void* data, size_t size)
{
	if (buffer->failed)
		return;
	if (buffer->length + size > buffer->capacity) {
		size_t newCapacity = (buffer->length + size) * 2 + 64;
		uint8_t* grown = realloc(buffer->bytes, newCapacity);
		if (grown == NULL) {
			buffer->failed = true;
			return;
		}
		buffer->bytes = grown;
		buffer->capacity = newCapacity;
	}
	if (size)
		memcpy(buffer->bytes + buffer->length, data, size);
	buffer->length += size;
}

static void flatPut32(AEFlatBuffer* buffer, uint32_t value)
{
	flatPut(buffer, &value, sizeof(value));
}

static OSErr flattenNode(const AEDesc* desc, AEFlatBuffer* buffer, int depth);

static OSErr flattenItems(const AEItem* items, long count, AEFlatBuffer* buffer, int depth)
{
	for (long i = 0; i < count; i++) {
		flatPut32(buffer, items[i].key);
		OSErr err = flattenNode(&items[i].desc, buffer, depth + 1);
		if (err != noErr)
			return err;
	}
	return noErr;
}

static OSErr flattenNode(const AEDesc* desc, AEFlatBuffer* buffer, int depth)
{
	if (depth > AE_FLAT_MAX_DEPTH)
		return errAECorruptData;
	AEStorage* storage = storageOf(desc);
	flatPut32(buffer, desc->descriptorType);
	if (storage == NULL) {
		const uint8_t* bytes = NULL;
		Size dataSize = 0;
		if (!dataOf(desc, &bytes, &dataSize))
			dataSize = 0;
		flatPut32(buffer, kAEKindData);
		uint64_t size = (uint64_t) dataSize;
		flatPut(buffer, &size, sizeof(size));
		flatPut(buffer, bytes, dataSize);
		return buffer->failed ? memFullErr : noErr;
	}
	flatPut32(buffer, storage->kind);
	{
		flatPut32(buffer, (uint32_t) storage->itemCount);
		flatPut32(buffer, (uint32_t) storage->attributeCount);
		OSErr err = flattenItems(storage->items, storage->itemCount, buffer, depth);
		if (err == noErr)
			err = flattenItems(storage->attributes, storage->attributeCount, buffer, depth);
		if (err != noErr)
			return err;
	}
	return buffer->failed ? memFullErr : noErr;
}

OSStatus AEFlattenDesc(const AEDesc* theAEDesc, Ptr buffer, Size bufferSize, Size* actualSize)
{
	if (theAEDesc == NULL)
		return paramErr;
	AEFlatBuffer flat = { 0 };
	flatPut32(&flat, AE_FLAT_MAGIC);
	flatPut32(&flat, AE_FLAT_VERSION);
	flatPut32(&flat, 0); // total length, patched below
	OSErr err = flattenNode(theAEDesc, &flat, 0);
	if (err != noErr) {
		free(flat.bytes);
		return err;
	}
	uint32_t total = (uint32_t) flat.length;
	memcpy(flat.bytes + 8, &total, sizeof(total));
	if (actualSize)
		*actualSize = (Size) flat.length;
	if (buffer == NULL || bufferSize < (Size) flat.length) {
		free(flat.bytes);
		return errAEBufferTooSmall;
	}
	memcpy(buffer, flat.bytes, flat.length);
	free(flat.bytes);
	return noErr;
}

// The size AEFlattenDesc needs, 0 for a descriptor that cannot be flattened.
Size AESizeOfFlattenedDesc(const AEDesc* theAEDesc)
{
	Size size = 0;
	AEFlattenDesc(theAEDesc, NULL, 0, &size);
	return size;
}

typedef struct AEFlatReader {
	const uint8_t* bytes;
	size_t length;
	size_t position;
	Boolean swapped; // written in the other byte order
} AEFlatReader;

static Boolean flatGet(AEFlatReader* reader, void* out, size_t size)
{
	if (size > reader->length - reader->position)
		return false;
	memcpy(out, reader->bytes + reader->position, size);
	reader->position += size;
	return true;
}

static Boolean flatGet32(AEFlatReader* reader, uint32_t* out)
{
	if (!flatGet(reader, out, sizeof(*out)))
		return false;
	if (reader->swapped)
		*out = __builtin_bswap32(*out);
	return true;
}

static Boolean flatGet64(AEFlatReader* reader, uint64_t* out)
{
	if (!flatGet(reader, out, sizeof(*out)))
		return false;
	if (reader->swapped)
		*out = __builtin_bswap64(*out);
	return true;
}

static void swapUnits(uint8_t* data, Size size, size_t unit)
{
	for (Size i = 0; i + (Size) unit <= size; i += unit) {
		for (size_t j = 0; j < unit / 2; j++) {
			uint8_t t = data[i + j];
			data[i + j] = data[i + unit - 1 - j];
			data[i + unit - 1 - j] = t;
		}
	}
}

// Flips data of another byte order into this one: the types the Apple Event Manager defines, else with the
// flipper installed for the type, if any. (Types the headers here do not name are spelled out.)
static void flipForeignData(DescType type, uint8_t* data, Size size)
{
	switch (type) {
		case typeSInt16:
		case typeUInt16:
		case 'QDpt': // typeQDPoint
		case 'qdrt': // typeQDRectangle
		case typeUnicodeText:
			swapUnits(data, size, 2);
			return;
		case typeSInt32:
		case typeUInt32:
		case typeIEEE32BitFloatingPoint:
		case typeType:
		case typeEnumerated:
		case typeKeyword:
		case 'prop': // typeProperty
		case 'abso': // typeAbsoluteOrdinal
		case 'sign': // typeApplSignature
		case typeKernelProcessID:
		case 'psn ': // typeProcessSerialNumber
			swapUnits(data, size, 4);
			return;
		case typeSInt64:
		case typeUInt64:
		case typeIEEE64BitFloatingPoint:
		case typeLongDateTime:
			swapUnits(data, size, 8);
			return;
		default:
			CoreEndianFlipData(kCoreEndianAppleEventManagerDomain, type, 0, data, (unsigned long) size, false);
			return;
	}
}

static OSErr unflattenNode(AEFlatReader* reader, AEDesc* result, int depth);

static OSErr unflattenItems(AEFlatReader* reader, AEItem** items, long* count, long* capacity, uint32_t number, int depth)
{
	for (uint32_t i = 0; i < number; i++) {
		uint32_t key;
		AEDesc child;
		if (!flatGet32(reader, &key))
			return errAECorruptData;
		OSErr err = unflattenNode(reader, &child, depth + 1);
		if (err != noErr)
			return err;
		err = appendItem(items, count, capacity, key, &child);
		AEDisposeDesc(&child);
		if (err != noErr)
			return err;
	}
	return noErr;
}

static OSErr unflattenNode(AEFlatReader* reader, AEDesc* result, int depth)
{
	uint32_t type, kind;
	AEInitializeDesc(result);
	if (depth > AE_FLAT_MAX_DEPTH || !flatGet32(reader, &type) || !flatGet32(reader, &kind))
		return errAECorruptData;

	if (kind == kAEKindData) {
		uint64_t size;
		if (!flatGet64(reader, &size) || size > reader->length - reader->position)
			return errAECorruptData;
		const uint8_t* data = reader->bytes + reader->position;
		reader->position += (size_t) size;
		if (type == typeNull && size == 0)
			return noErr;
		if (!reader->swapped || size == 0)
			return newStorage(type, kAEKindData, data, (Size) size, result);
		uint8_t* flipped = malloc((size_t) size);
		if (flipped == NULL)
			return memFullErr;
		memcpy(flipped, data, (size_t) size);
		flipForeignData(type, flipped, (Size) size);
		OSErr err = newStorage(type, kAEKindData, flipped, (Size) size, result);
		free(flipped);
		return err;
	}

	uint32_t itemCount, attributeCount;
	if ((kind != kAEKindList && kind != kAEKindRecord && kind != kAEKindEvent) ||
		!flatGet32(reader, &itemCount) || !flatGet32(reader, &attributeCount))
		return errAECorruptData;
	// Every element takes at least 12 bytes, which bounds the counts by the remaining input.
	size_t remaining = reader->length - reader->position;
	if ((uint64_t) itemCount * 12 > remaining || (uint64_t) attributeCount * 12 > remaining)
		return errAECorruptData;

	OSErr err = newStorage(type, (AEKind) kind, NULL, 0, result);
	if (err != noErr)
		return err;
	AEStorage* storage = storageOf(result);
	err = unflattenItems(reader, &storage->items, &storage->itemCount, &storage->itemCapacity, itemCount, depth);
	if (err == noErr)
		err = unflattenItems(reader, &storage->attributes, &storage->attributeCount, &storage->attributeCapacity, attributeCount, depth);
	if (err != noErr)
		AEDisposeDesc(result);
	return err;
}

OSStatus _AEUnflattenDescWithSize(const void* buffer, size_t size, AEDesc* result)
{
	if (buffer == NULL || result == NULL)
		return paramErr;
	AEInitializeDesc(result);
	uint32_t header[3];
	if (size < sizeof(header))
		return errAECorruptData;
	memcpy(header, buffer, sizeof(header));
	Boolean swapped = header[0] == __builtin_bswap32(AE_FLAT_MAGIC);
	if (swapped) {
		for (int i = 0; i < 3; i++)
			header[i] = __builtin_bswap32(header[i]);
	}
	if (header[0] != AE_FLAT_MAGIC)
		return errAECorruptData;
	if (header[1] != AE_FLAT_VERSION)
		return errAENewerVersion;
	if (header[2] < sizeof(header) || header[2] > size)
		return errAECorruptData;
	AEFlatReader reader = { buffer, header[2], sizeof(header), swapped };
	return unflattenNode(&reader, result, 0);
}

OSStatus AEUnflattenDesc(const void* buffer, AEDesc* result)
{
	return _AEUnflattenDescWithSize(buffer, SIZE_MAX, result);
}

// --- Object specifiers ---

// An object specifier is a record of type 'obj ' holding the desired class, the container,
// the key form and the key data.
OSErr CreateObjSpecifier(DescType desiredClass, AEDesc* theContainer, DescType keyForm, AEDesc* keyData,
	Boolean disposeInputs, AEDesc* objSpecifier)
{
	if (!objSpecifier || !keyData)
		return paramErr;
	AEInitializeDesc(objSpecifier);

	AEDesc record;
	OSErr err = AECreateList(NULL, 0, true, &record);
	if (err == noErr)
		err = AEPutParamPtr(&record, keyAEDesiredClass, typeType, &desiredClass, sizeof(desiredClass));
	if (err == noErr)
	{
		if (theContainer && theContainer->descriptorType != typeNull)
			err = AEPutParamDesc(&record, keyAEContainer, theContainer);
		else
			err = AEPutParamPtr(&record, keyAEContainer, typeNull, NULL, 0);
	}
	if (err == noErr)
		err = AEPutParamPtr(&record, keyAEKeyForm, typeEnumerated, &keyForm, sizeof(keyForm));
	if (err == noErr)
		err = AEPutParamDesc(&record, keyAEKeyData, keyData);

	if (err == noErr)
	{
		record.descriptorType = typeObjectSpecifier;
		*objSpecifier = record;
	}
	else
	{
		AEDisposeDesc(&record);
	}

	if (disposeInputs)
	{
		if (theContainer)
			AEDisposeDesc(theContainer);
		AEDisposeDesc(keyData);
	}
	return err;
}

// --- Debugging ---

static void appendText(char** buffer, size_t* length, size_t* capacity, const char* text)
{
	size_t add = strlen(text);
	if (*length + add + 1 > *capacity) {
		size_t newCapacity = (*length + add + 1) * 2;
		char* grown = realloc(*buffer, newCapacity);
		if (grown == NULL)
			return;
		*buffer = grown;
		*capacity = newCapacity;
	}
	memcpy(*buffer + *length, text, add + 1);
	*length += add;
}

static void fourCC(char out[5], FourCharCode code)
{
	for (int i = 0; i < 4; i++) {
		char c = (char) (code >> (24 - 8 * i));
		out[i] = (c >= 32 && c < 127) ? c : '?';
	}
	out[4] = 0;
}

static void describe(const AEDesc* desc, char** buffer, size_t* length, size_t* capacity)
{
	char type[5], key[5], text[64];
	fourCC(type, desc->descriptorType);
	AEStorage* storage = storageOf(desc);
	if (!isList(storage)) {
		snprintf(text, sizeof(text), "'%s'(%ld bytes)", type, (long) AEGetDescDataSize(desc));
		appendText(buffer, length, capacity, text);
		return;
	}
	snprintf(text, sizeof(text), "'%s'{", type);
	appendText(buffer, length, capacity, text);
	for (long i = 0; i < storage->itemCount; i++) {
		if (i)
			appendText(buffer, length, capacity, ", ");
		if (storage->kind != kAEKindList) {
			fourCC(key, storage->items[i].key);
			snprintf(text, sizeof(text), "'%s':", key);
			appendText(buffer, length, capacity, text);
		}
		describe(&storage->items[i].desc, buffer, length, capacity);
	}
	appendText(buffer, length, capacity, "}");
}

OSStatus AEPrintDescToHandle(const AEDesc* desc, Handle* result)
{
	if (desc == NULL || result == NULL)
		return paramErr;
	char* buffer = NULL;
	size_t length = 0, capacity = 0;
	describe(desc, &buffer, &length, &capacity);
	if (buffer == NULL)
		return memFullErr;

	Handle handle = NewHandle(length + 1);
	if (handle == NULL) {
		free(buffer);
		return memFullErr;
	}
	memcpy(*handle, buffer, length + 1);
	free(buffer);
	*result = handle;
	return noErr;
}
