/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <QD/FontSync.h>
#include <ATS/ATSFont.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Script.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/FileManager.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { kReferenceMagic = 'FNSR', kProfileMagic = 'FNSP', kVersion = 1, kGroups = 10 };

struct OpaqueFNSFontReference {
	UInt32 magic;
	CFArrayRef values;
};

struct OpaqueFNSFontProfile {
	UInt32 magic;
	Boolean writable;
	char path[PATH_MAX];
	CFMutableArrayRef references;
};

static const FourCharCode kMatchTables[kGroups][8] = {
	{'name'}, {0}, {'glyf', 'CFF ', 'CFF2', 'loca', 'maxp'}, {'cmap'},
	{'head', 'hhea', 'hmtx', 'OS/2'}, {'vhea', 'vmtx', 'bsln', 'trak', 'opbd'},
	{'kern', 'kerx'}, {'GSUB', 'GPOS', 'GDEF'}, {'mort', 'morx', 'feat', 'prop', 'just', 'lcar'},
	{'post', 'CFF '}
};

static Boolean isType(CFTypeRef value, CFTypeID type)
{
	return value && CFGetTypeID(value) == type;
}

static Boolean readNumber(CFTypeRef number, SInt32 *value)
{
	return isType(number, CFNumberGetTypeID()) && CFNumberGetValue(number, kCFNumberSInt32Type, value);
}

static Boolean appendNumber(CFMutableArrayRef array, SInt32 value)
{
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &value);
	if (!number)
		return false;
	CFArrayAppendValue(array, number);
	CFRelease(number);
	return true;
}

static SInt32 numberAt(CFArrayRef array, CFIndex index)
{
	SInt32 value = 0;
	readNumber(CFArrayGetValueAtIndex(array, index), &value);
	return value;
}

static CFDataRef copyTable(FMFont font, FourCharCode tag)
{
	ByteCount size = 0;
	if (ATSFontGetTable(font, tag, 0, 0, NULL, &size) != noErr || !size || size > INT_MAX)
		return NULL;
	UInt8 *buffer = malloc(size);
	if (!buffer)
		return NULL;
	CFDataRef result = NULL;
	ByteCount actual;
	if (ATSFontGetTable(font, tag, 0, size, buffer, &actual) == noErr && actual == size)
		result = CFDataCreate(NULL, buffer, size);
	free(buffer);
	return result;
}

static CFDataRef checksum(FMFont font, unsigned group)
{
	// GUESS: group checksums use the bytes of the applicable OpenType tables.
	UInt64 hash = UINT64_C(14695981039346656037);
	Boolean present = false;
	for (unsigned i = 0; i < sizeof(kMatchTables[0]) / sizeof(kMatchTables[0][0]) && kMatchTables[group][i]; i++) {
		FourCharCode tag = kMatchTables[group][i];
		CFDataRef table = copyTable(font, tag);
		if (!table)
			continue;
		present = true;
		for (unsigned b = 0; b < 32; b += 8)
			hash = (hash ^ ((tag >> b) & 255)) * UINT64_C(1099511628211);
		const UInt8 *bytes = CFDataGetBytePtr(table);
		for (CFIndex j = 0; j < CFDataGetLength(table); j++)
			hash = (hash ^ bytes[j]) * UINT64_C(1099511628211);
		CFRelease(table);
	}
	UInt8 bytes[8];
	for (unsigned i = 0; i < sizeof(bytes); i++)
		bytes[i] = hash >> (56 - 8 * i);
	return CFDataCreate(NULL, bytes, present ? sizeof(bytes) : 0);
}

static CFArrayRef copyNames(FMFont font)
{
	ItemCount count;
	if (ATSUCountFontNames(font, &count) != noErr)
		return NULL;
	CFMutableArrayRef names = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!names)
		return NULL;
	for (ItemCount i = 0; i < count; i++) {
		ByteCount size = 0;
		FontNameCode name;
		FontPlatformCode platform;
		FontScriptCode script;
		FontLanguageCode language;
		if (ATSUGetIndFontName(font, i, 0, NULL, &size, &name, &platform, &script, &language) != noErr || !size)
			continue;
		Ptr bytes = malloc(size);
		if (!bytes)
			goto failure;
		OSStatus status = ATSUGetIndFontName(font, i, size, bytes, &size, &name, &platform, &script, &language);
		CFDataRef data = status == noErr ? CFDataCreate(NULL, (const UInt8 *) bytes, size) : NULL;
		free(bytes);
		if (!data)
			goto failure;
		CFMutableArrayRef entry = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		if (entry && appendNumber(entry, name) && appendNumber(entry, platform) &&
			appendNumber(entry, script) && appendNumber(entry, language)) {
			CFArrayAppendValue(entry, data);
			CFArrayAppendValue(names, entry);
		} else {
			CFRelease(data);
			if (entry)
				CFRelease(entry);
			goto failure;
		}
		CFRelease(entry);
		CFRelease(data);
	}
	return names;

failure:
	CFRelease(names);
	return NULL;
}

static Boolean validValues(CFArrayRef values)
{
	// GUESS: a versioned property list keeps our records independent of host byte order.
	if (!isType(values, CFArrayGetTypeID()) || CFArrayGetCount(values) != 4 + kGroups ||
		numberAt(values, 0) != kVersion || !isType(CFArrayGetValueAtIndex(values, 1), CFDataGetTypeID()))
		return false;
	CFDataRef name = CFArrayGetValueAtIndex(values, 1);
	CFIndex length = CFDataGetLength(name);
	if (length < 1 || length > 256 || CFDataGetBytePtr(name)[0] != length - 1)
		return false;
	SInt32 n;
	if (!readNumber(CFArrayGetValueAtIndex(values, 2), &n) ||
		!readNumber(CFArrayGetValueAtIndex(values, 3), &n))
		return false;
	for (unsigned group = 0; group < kGroups; group++) {
		CFTypeRef value = CFArrayGetValueAtIndex(values, 4 + group);
		if (!group) {
			if (!isType(value, CFArrayGetTypeID()))
				return false;
			for (CFIndex i = 0; i < CFArrayGetCount(value); i++) {
				CFArrayRef entry = CFArrayGetValueAtIndex(value, i);
				if (!isType(entry, CFArrayGetTypeID()) || CFArrayGetCount(entry) != 5 ||
					!isType(CFArrayGetValueAtIndex(entry, 4), CFDataGetTypeID()))
					return false;
				for (CFIndex j = 0; j < 4; j++)
					if (!readNumber(CFArrayGetValueAtIndex(entry, j), &n))
						return false;
			}
		} else if (group == 1) {
			if (!readNumber(value, &n))
				return false;
		} else if (!isType(value, CFDataGetTypeID()) ||
			(CFDataGetLength(value) != 0 && CFDataGetLength(value) != 8)) {
			return false;
		}
	}
	return true;
}

static OSStatus newReference(CFArrayRef values, FNSFontReference *result)
{
	FNSFontReference reference = malloc(sizeof(*reference));
	if (!reference)
		return memFullErr;
	reference->magic = kReferenceMagic;
	reference->values = CFRetain(values);
	*result = reference;
	return noErr;
}

Boolean FNSEnabled(void)
{
	return true;
}

FNSMatchOptions FNSMatchDefaultsGet(void)
{
	// GUESS: names, technology and glyphs identify a default match.
	return kFNSMatchNames | kFNSMatchTechnology | kFNSMatchGlyphs;
}

void FNSSysInfoGet(FNSSysInfo *ioInfo)
{
	if (!ioInfo || ioInfo->iSysInfoVersion != kFNSCurSysInfoVersion)
		return;
	*ioInfo = (FNSSysInfo) { kFNSCurSysInfoVersion, 0, kVersion, kVersion, kVersion, kVersion, 0x0100 };
}

OSStatus FNSReferenceCreate(FMFont iFont, FNSObjectVersion iDesiredVersion, FNSFontReference *oReference)
{
	if (!oReference)
		return paramErr;
	if (iDesiredVersion != kFNSVersionDontCare && iDesiredVersion != kVersion)
		return kFNSBadReferenceVersionErr;
	FMFontFamily family;
	FMFontStyle style;
	OSStatus status = FMGetFontFamilyInstanceFromFont(iFont, &family, &style);
	if (status != noErr)
		return status;
	Str255 name;
	status = FMGetFontFamilyName(family, name);
	if (status != noErr)
		return status;
	FourCharCode format = 0;
	FMGetFontFormat(iFont, &format);
	UInt32 encoding = kTextEncodingMacRoman;
	FMGetFontFamilyTextEncoding(family, &encoding);
	CFMutableArrayRef values = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	CFDataRef familyName = CFDataCreate(NULL, name, name[0] + 1);
	CFArrayRef names = copyNames(iFont);
	status = memFullErr;
	if (values && familyName && names && appendNumber(values, kVersion)) {
		CFArrayAppendValue(values, familyName);
		if (appendNumber(values, encoding & 0x7f) && appendNumber(values, style)) {
			CFArrayAppendValue(values, names);
			if (appendNumber(values, format)) {
				for (unsigned group = 2; group < kGroups; group++) {
					CFDataRef sum = checksum(iFont, group);
					if (!sum)
						break;
					CFArrayAppendValue(values, sum);
					CFRelease(sum);
				}
				if (CFArrayGetCount(values) == 4 + kGroups)
					status = newReference(values, oReference);
			}
		}
	}
	if (names)
		CFRelease(names);
	if (familyName)
		CFRelease(familyName);
	if (values)
		CFRelease(values);
	return status;
}

OSStatus FNSReferenceCreateFromFamily(FMFontFamily iFamily, FMFontStyle iStyle,
		FNSObjectVersion iDesiredVersion, FNSFontReference *oReference, FMFontStyle *oActualStyle)
{
	if (!oReference)
		return paramErr;
	FMFont font;
	FMFontStyle style;
	OSStatus status = FMGetFontFromFontFamilyInstance(iFamily, iStyle, &font, &style);
	if (status == noErr)
		status = FNSReferenceCreate(font, iDesiredVersion, oReference);
	if (status == noErr && oActualStyle)
		*oActualStyle = style;
	return status;
}

OSStatus FNSReferenceGetVersion(FNSFontReference iReference, FNSObjectVersion *oVersion)
{
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	if (!oVersion)
		return paramErr;
	*oVersion = kVersion;
	return noErr;
}

OSStatus FNSReferenceDispose(FNSFontReference iReference)
{
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	CFRelease(iReference->values);
	free(iReference);
	return noErr;
}

static FNSMatchOptions failedOptions(CFArrayRef one, CFArrayRef two, FNSMatchOptions options)
{
	if (!options)
		options = FNSMatchDefaultsGet();
	FNSMatchOptions failed = 0;
	for (unsigned group = 0; group < kGroups; group++) {
		FNSMatchOptions bit = 1u << group;
		if (!(options & bit))
			continue;
		CFTypeRef left = CFArrayGetValueAtIndex(one, 4 + group);
		CFTypeRef right = CFArrayGetValueAtIndex(two, 4 + group);
		Boolean missing = group > 1 && (!CFDataGetLength(left) || !CFDataGetLength(right));
		if (missing ? (options & kFNSMissingDataNoMatch) != 0 : !CFEqual(left, right))
			failed |= bit;
	}
	return failed;
}

OSStatus FNSReferenceMatch(FNSFontReference iReference1, FNSFontReference iReference2,
		FNSMatchOptions iOptions, FNSMatchOptions *oFailedMatchOptions)
{
	if (!iReference1 || iReference1->magic != kReferenceMagic || !iReference2 || iReference2->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	FNSMatchOptions failed = failedOptions(iReference1->values, iReference2->values, iOptions);
	if (oFailedMatchOptions)
		*oFailedMatchOptions = failed;
	return failed ? kFNSMismatchErr : noErr;
}

OSStatus FNSReferenceGetFamilyInfo(FNSFontReference iReference, Str255 oFamilyName,
		ScriptCode *oFamilyNameScript, FMFontStyle *oActualStyle)
{
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	CFDataRef data = CFArrayGetValueAtIndex(iReference->values, 1);
	if (oFamilyName)
		memcpy(oFamilyName, CFDataGetBytePtr(data), CFDataGetLength(data));
	if (oFamilyNameScript)
		*oFamilyNameScript = numberAt(iReference->values, 2);
	if (oActualStyle)
		*oActualStyle = numberAt(iReference->values, 3);
	return noErr;
}

OSStatus FNSReferenceCountNames(FNSFontReference iReference, ItemCount *oNameCount)
{
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	if (!oNameCount)
		return paramErr;
	*oNameCount = CFArrayGetCount(CFArrayGetValueAtIndex(iReference->values, 4));
	return noErr;
}

OSStatus FNSReferenceGetIndName(FNSFontReference iReference, ItemCount iFontNameIndex,
		ByteCount iMaximumNameLength, Ptr oName, ByteCount *oActualNameLength, FontNameCode *oFontNameCode,
		FontPlatformCode *oFontNamePlatform, FontScriptCode *oFontNameScript, FontLanguageCode *oFontNameLanguage)
{
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	if (iMaximumNameLength && !oName)
		return paramErr;
	CFArrayRef names = CFArrayGetValueAtIndex(iReference->values, 4);
	if (iFontNameIndex >= (ItemCount) CFArrayGetCount(names))
		return kFNSNameNotFoundErr;
	CFArrayRef entry = CFArrayGetValueAtIndex(names, iFontNameIndex);
	CFDataRef data = CFArrayGetValueAtIndex(entry, 4);
	ByteCount length = CFDataGetLength(data);
	if (oActualNameLength)
		*oActualNameLength = length;
	if (oFontNameCode)
		*oFontNameCode = numberAt(entry, 0);
	if (oFontNamePlatform)
		*oFontNamePlatform = numberAt(entry, 1);
	if (oFontNameScript)
		*oFontNameScript = numberAt(entry, 2);
	if (oFontNameLanguage)
		*oFontNameLanguage = numberAt(entry, 3);
	if (!oName)
		return noErr;
	if (length > iMaximumNameLength)
		return kFNSInsufficientDataErr;
	memcpy(oName, CFDataGetBytePtr(data), length);
	return noErr;
}

OSStatus FNSReferenceFindName(FNSFontReference iReference, FontNameCode iFontNameCode,
		FontPlatformCode iFontNamePlatform, FontScriptCode iFontNameScript, FontLanguageCode iFontNameLanguage,
		ByteCount iMaximumNameLength, Ptr oName, ByteCount *oActualNameLength, ItemCount *oFontNameIndex)
{
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	CFArrayRef names = CFArrayGetValueAtIndex(iReference->values, 4);
	for (CFIndex i = 0; i < CFArrayGetCount(names); i++) {
		CFArrayRef entry = CFArrayGetValueAtIndex(names, i);
		if ((iFontNameCode != (FontNameCode) -1 && iFontNameCode != numberAt(entry, 0)) ||
			(iFontNamePlatform != (FontPlatformCode) -1 && iFontNamePlatform != numberAt(entry, 1)) ||
			(iFontNameScript != (FontScriptCode) -1 && iFontNameScript != numberAt(entry, 2)) ||
			(iFontNameLanguage != (FontLanguageCode) -1 && iFontNameLanguage != numberAt(entry, 3)))
			continue;
		if (oFontNameIndex)
			*oFontNameIndex = i;
		return FNSReferenceGetIndName(iReference, i, iMaximumNameLength, oName, oActualNameLength, NULL, NULL, NULL, NULL);
	}
	return kFNSNameNotFoundErr;
}

static CFDataRef serialize(CFPropertyListRef value)
{
	return CFPropertyListCreateData(NULL, value, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
}

static CFPropertyListRef unflatten(const void *bytes, ByteCount size)
{
	CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, bytes, size, kCFAllocatorNull);
	if (!data)
		return NULL;
	CFPropertyListRef result = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL);
	CFRelease(data);
	return result;
}

OSStatus FNSReferenceFlattenedSize(FNSFontReference iReference, ByteCount *oFlattenedSize)
{
	return FNSReferenceFlatten(iReference, NULL, oFlattenedSize);
}

OSStatus FNSReferenceFlatten(FNSFontReference iReference, void *oFlatReference, ByteCount *oFlattenedSize)
{
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	if (!oFlattenedSize)
		return paramErr;
	CFDataRef data = serialize(iReference->values);
	if (!data)
		return memFullErr;
	ByteCount size = CFDataGetLength(data);
	OSStatus status = noErr;
	if (oFlatReference) {
		if (*oFlattenedSize < size)
			status = kFNSBadFlattenedSizeErr;
		else
			memcpy(oFlatReference, CFDataGetBytePtr(data), size);
	}
	*oFlattenedSize = size;
	CFRelease(data);
	return status;
}

OSStatus FNSReferenceUnflatten(const void *iFlatReference, ByteCount iFlattenedSize, FNSFontReference *oReference)
{
	if (!iFlatReference || !oReference)
		return paramErr;
	if (!iFlattenedSize || iFlattenedSize > INT_MAX)
		return kFNSBadFlattenedSizeErr;
	CFArrayRef values = unflatten(iFlatReference, iFlattenedSize);
	OSStatus status = kFNSInvalidReferenceErr;
	if (isType(values, CFArrayGetTypeID()) && CFArrayGetCount(values) && numberAt(values, 0) != kVersion)
		status = kFNSBadReferenceVersionErr;
	else if (validValues(values))
		status = newReference(values, oReference);
	if (values)
		CFRelease(values);
	return status;
}

static OSStatus matchInstalled(FNSFontReference reference, FNSMatchOptions options, ItemCount capacity,
		FMFont *fonts, FMFontFamilyInstance *families, ItemCount *count)
{
	if (!reference || reference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	if (!count || (capacity && !fonts && !families))
		return paramErr;
	FMFontIterator iterator;
	OSStatus status = FMCreateFontIterator(NULL, NULL, 0, &iterator);
	if (status != noErr)
		return status;
	*count = 0;
	FMFont font;
	while (FMGetNextFont(&iterator, &font) == noErr) {
		FNSFontReference candidate;
		if (FNSReferenceCreate(font, kVersion, &candidate) != noErr)
			continue;
		Boolean match = FNSReferenceMatch(reference, candidate, options, NULL) == noErr;
		FNSReferenceDispose(candidate);
		if (!match)
			continue;
		FMFontFamilyInstance instance;
		if (families && FMGetFontFamilyInstanceFromFont(font, &instance.fontFamily, &instance.fontStyle) != noErr)
			continue;
		if (*count < capacity) {
			if (fonts)
				fonts[*count] = font;
			else
				families[*count] = instance;
		}
		(*count)++;
	}
	FMDisposeFontIterator(&iterator);
	return noErr;
}

OSStatus FNSReferenceMatchFonts(FNSFontReference iReference, FNSMatchOptions iMatchOptions,
		ItemCount iOutputSize, FMFont oFonts[], ItemCount *oNumMatches)
{
	return matchInstalled(iReference, iMatchOptions, iOutputSize, oFonts, NULL, oNumMatches);
}

OSStatus FNSReferenceMatchFamilies(FNSFontReference iReference, FNSMatchOptions iMatchOptions,
		ItemCount iOutputSize, FMFontFamilyInstance oFonts[], ItemCount *oNumMatches)
{
	return matchInstalled(iReference, iMatchOptions, iOutputSize, NULL, oFonts, oNumMatches);
}

static OSStatus writeProfile(FNSFontProfile profile, CFArrayRef references)
{
	SInt32 version = kVersion;
	CFNumberRef marker = CFNumberCreate(NULL, kCFNumberSInt32Type, &version);
	if (!marker)
		return memFullErr;
	const void *contents[] = { marker, references };
	CFArrayRef document = CFArrayCreate(NULL, contents, 2, &kCFTypeArrayCallBacks);
	CFRelease(marker);
	if (!document)
		return memFullErr;
	CFDataRef data = serialize(document);
	CFRelease(document);
	if (!data)
		return memFullErr;
	char temporary[PATH_MAX];
	int length = snprintf(temporary, sizeof(temporary), "%s.XXXXXX", profile->path);
	OSStatus status = ioErr;
	if (length >= 0 && (size_t) length < sizeof(temporary)) {
		// the new file takes over the type, creator and permissions of the one it replaces
		FSRef ref;
		FSCatalogInfo info;
		Boolean haveInfo = FSPathMakeRef((const UInt8 *) profile->path, &ref, NULL) == noErr &&
			FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) == noErr;
		struct stat st;
		Boolean haveStat = stat(profile->path, &st) == 0;
		int file = mkstemp(temporary);
		if (file >= 0) {
			if (haveStat)
				(void) fchmod(file, st.st_mode & 0777);
			CFIndex length = CFDataGetLength(data);
			const UInt8 *bytes = CFDataGetBytePtr(data);
			CFIndex offset = 0;
			while (offset < length) {
				ssize_t written = write(file, bytes + offset, length - offset);
				if (written < 0 && errno == EINTR)
					continue;
				if (written <= 0)
					break;
				offset += written;
			}
			int closed = close(file);
			if (offset == length && !closed && !rename(temporary, profile->path)) {
				status = noErr;
				if (haveInfo && FSPathMakeRef((const UInt8 *) profile->path, &ref, NULL) == noErr)
					FSSetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info);
			} else
				unlink(temporary);
		}
	}
	CFRelease(data);
	return status;
}

static OSStatus profileForFile(const FSRef *file, Boolean writable, FNSFontProfile *result)
{
	if (!file || !result)
		return paramErr;
	FNSFontProfile profile = calloc(1, sizeof(*profile));
	if (!profile)
		return memFullErr;
	OSStatus status = FSRefMakePath(file, (UInt8 *) profile->path, sizeof(profile->path));
	if (status != noErr) {
		free(profile);
		return status;
	}
	profile->magic = kProfileMagic;
	profile->writable = writable;
	*result = profile;
	return noErr;
}

static OSStatus createProfile(const FSRef *file, FNSFontProfile *result)
{
	FNSFontProfile profile;
	OSStatus status = profileForFile(file, true, &profile);
	if (status != noErr)
		return status;
	profile->references = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	status = profile->references ? writeProfile(profile, profile->references) : memFullErr;
	if (status != noErr) {
		if (profile->references)
			CFRelease(profile->references);
		free(profile);
		return status;
	}
	*result = profile;
	return noErr;
}

OSStatus FNSProfileCreate(const FSSpec *iFile, FourCharCode iCreator, ItemCount iEstNumRefs,
		FNSObjectVersion iDesiredVersion, FNSFontProfile *oProfile)
{
	if (!iFile || !oProfile)
		return paramErr;
	if (iDesiredVersion != kFNSVersionDontCare && iDesiredVersion != kVersion)
		return kFNSBadProfileVersionErr;
	OSStatus status = FSpCreate(iFile, iCreator, kFNSProfileFileType, smSystemScript);
	if (status != noErr)
		return status;
	FSRef file;
	status = FSpMakeFSRef(iFile, &file);
	if (status == noErr)
		status = createProfile(&file, oProfile);
	if (status != noErr)
		FSpDelete(iFile);
	return status;
}

OSStatus FNSProfileCreateWithFSRef(const FSRef *iParentDirectory, UniCharCount iNameLength,
		const UniChar *iName, FourCharCode iCreator, ItemCount iEstNumRefs,
		FNSObjectVersion iDesiredVersion, FNSFontProfile *oProfile)
{
	if (!iParentDirectory || !iName || !iNameLength || !oProfile)
		return paramErr;
	if (iDesiredVersion != kFNSVersionDontCare && iDesiredVersion != kVersion)
		return kFNSBadProfileVersionErr;
	FSRef file;
	FSCatalogInfo info = {0};
	FInfo finder = {0};
	finder.fdType = kFNSProfileFileType;
	finder.fdCreator = iCreator;
	memcpy(info.finderInfo, &finder, sizeof(finder));
	OSStatus status = FSCreateFileUnicode(iParentDirectory, iNameLength, iName,
		kFSCatInfoFinderInfo, &info, &file, NULL);
	if (status != noErr)
		return status;
	status = createProfile(&file, oProfile);
	if (status != noErr)
		FSDeleteObject(&file);
	return status;
}

OSStatus FNSProfileOpenWithFSRef(const FSRef *iFile, Boolean iOpenForWrite, FNSFontProfile *oProfile)
{
	if (!oProfile)
		return paramErr;
	FNSFontProfile profile;
	OSStatus status = profileForFile(iFile, iOpenForWrite, &profile);
	if (status != noErr)
		return status;
	if (iOpenForWrite && access(profile->path, W_OK) != 0) {
		free(profile);
		return permErr;
	}
	FSRef file = *iFile;
	CFURLRef url = CFURLCreateFromFSRef(NULL, &file);
	CFDataRef data = NULL;
	SInt32 error;
	if (url)
		CFURLCreateDataAndPropertiesFromResource(NULL, url, &data, NULL, NULL, &error);
	if (url)
		CFRelease(url);
	CFArrayRef document = data && CFDataGetLength(data) <= INT_MAX ?
		unflatten(CFDataGetBytePtr(data), CFDataGetLength(data)) : NULL;
	if (data)
		CFRelease(data);
	status = kFNSInvalidProfileErr;
	if (isType(document, CFArrayGetTypeID()) && CFArrayGetCount(document) == 2) {
		CFArrayRef references = CFArrayGetValueAtIndex(document, 1);
		if (numberAt(document, 0) != kVersion) {
			status = kFNSBadProfileVersionErr;
		} else if (isType(references, CFArrayGetTypeID())) {
			Boolean valid = true;
			for (CFIndex i = 0; i < CFArrayGetCount(references) && valid; i++)
				valid = validValues(CFArrayGetValueAtIndex(references, i));
			if (valid) {
				profile->references = CFArrayCreateMutableCopy(NULL, 0, references);
				status = profile->references ? noErr : memFullErr;
			}
		}
	}
	if (document)
		CFRelease(document);
	if (status != noErr) {
		free(profile);
		return status;
	}
	*oProfile = profile;
	return noErr;
}

OSStatus FNSProfileOpen(const FSSpec *iFile, Boolean iOpenForWrite, FNSFontProfile *oProfile)
{
	if (!iFile || !oProfile)
		return paramErr;
	FSRef file;
	OSStatus status = FSpMakeFSRef(iFile, &file);
	return status == noErr ? FNSProfileOpenWithFSRef(&file, iOpenForWrite, oProfile) : status;
}

OSStatus FNSProfileGetVersion(FNSFontProfile iProfile, FNSObjectVersion *oVersion)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	if (!oVersion)
		return paramErr;
	*oVersion = kVersion;
	return noErr;
}

OSStatus FNSProfileCompact(FNSFontProfile iProfile)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	return iProfile->writable ? writeProfile(iProfile, iProfile->references) : permErr;
}

OSStatus FNSProfileClose(FNSFontProfile iProfile)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	CFRelease(iProfile->references);
	free(iProfile);
	return noErr;
}

static OSStatus updateProfile(FNSFontProfile profile, CFArrayRef append, CFIndex remove)
{
	if (!profile || profile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	if (!profile->writable)
		return permErr;
	CFMutableArrayRef copy = CFArrayCreateMutableCopy(NULL, 0, profile->references);
	if (!copy)
		return memFullErr;
	if (append)
		CFArrayAppendValue(copy, append);
	else if (remove == kCFNotFound)
		CFArrayRemoveAllValues(copy);
	else
		CFArrayRemoveValueAtIndex(copy, remove);
	OSStatus status = writeProfile(profile, copy);
	if (status == noErr) {
		CFRelease(profile->references);
		profile->references = copy;
	} else
		CFRelease(copy);
	return status;
}

OSStatus FNSProfileAddReference(FNSFontProfile iProfile, FNSFontReference iReference)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	if (CFArrayContainsValue(iProfile->references, CFRangeMake(0, CFArrayGetCount(iProfile->references)), iReference->values))
		return kFNSDuplicateReferenceErr;
	return updateProfile(iProfile, iReference->values, kCFNotFound);
}

OSStatus FNSProfileRemoveReference(FNSFontProfile iProfile, FNSFontReference iReference)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	CFIndex index = CFArrayGetFirstIndexOfValue(iProfile->references,
		CFRangeMake(0, CFArrayGetCount(iProfile->references)), iReference->values);
	return index == kCFNotFound ? kFNSMismatchErr : updateProfile(iProfile, NULL, index);
}

OSStatus FNSProfileRemoveIndReference(FNSFontProfile iProfile, UInt32 iIndex)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	if (iIndex >= (UInt32) CFArrayGetCount(iProfile->references))
		return paramErr;
	return updateProfile(iProfile, NULL, iIndex);
}

OSStatus FNSProfileClear(FNSFontProfile iProfile)
{
	return updateProfile(iProfile, NULL, kCFNotFound);
}

OSStatus FNSProfileCountReferences(FNSFontProfile iProfile, ItemCount *oCount)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	if (!oCount)
		return paramErr;
	*oCount = CFArrayGetCount(iProfile->references);
	return noErr;
}

OSStatus FNSProfileGetIndReference(FNSFontProfile iProfile, UInt32 iWhichReference, FNSFontReference *oReference)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	// GUESS: profile indices use zero-based ordering like the font name arrays.
	if (!oReference || iWhichReference >= (UInt32) CFArrayGetCount(iProfile->references))
		return paramErr;
	return newReference(CFArrayGetValueAtIndex(iProfile->references, iWhichReference), oReference);
}

OSStatus FNSProfileMatchReference(FNSFontProfile iProfile, FNSFontReference iReference,
		FNSMatchOptions iMatchOptions, ItemCount iOutputSize, UInt32 oIndices[], ItemCount *oNumMatches)
{
	if (!iProfile || iProfile->magic != kProfileMagic)
		return kFNSInvalidProfileErr;
	if (!iReference || iReference->magic != kReferenceMagic)
		return kFNSInvalidReferenceErr;
	if (!oNumMatches || (iOutputSize && !oIndices))
		return paramErr;
	*oNumMatches = 0;
	for (CFIndex i = 0; i < CFArrayGetCount(iProfile->references); i++)
		if (!failedOptions(CFArrayGetValueAtIndex(iProfile->references, i), iReference->values, iMatchOptions)) {
			if (*oNumMatches < iOutputSize)
				oIndices[*oNumMatches] = i;
			(*oNumMatches)++;
		}
	return noErr;
}
#endif
