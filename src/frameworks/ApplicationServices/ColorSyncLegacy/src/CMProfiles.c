/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "CMLegacyPrivate.h"
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Folders.h>
#include <limits.h>
#include <pthread.h>
#include <stddef.h>
#include <string.h>

static UInt16 read16(const UInt8 *bytes)
{
	return (UInt16) bytes[0] << 8 | bytes[1];
}

static UInt32 read32(const UInt8 *bytes)
{
	return (UInt32) read16(bytes) << 16 | read16(bytes + 2);
}

CGColorSpaceRef _CMCreateColorSpace(CMProfileRef profile)
{
	if (!_CMIsProfile(profile))
		return NULL;
	CFDataRef data = ColorSyncProfileCopyData((ColorSyncProfileRef) profile, NULL);
	if (!data)
		return NULL;
	CGColorSpaceRef space = CGColorSpaceCreateWithICCData(data);
	CFRelease(data);
	return space;
}

OSType _CMProfileSpace(CMProfileRef profile)
{
	if (!_CMIsProfile(profile))
		return 0;
	CFDataRef data = ColorSyncProfileCopyData((ColorSyncProfileRef) profile, NULL);
	if (!data)
		return 0;
	OSType space = CFDataGetLength(data) >= 20 ? read32(CFDataGetBytePtr(data) + 16) : 0;
	CFRelease(data);
	return space;
}

static CFURLRef locationURL(const CMProfileLocation *location)
{
	if (location->locType == cmPathBasedProfile) {
		const UInt8 *path = (const UInt8 *) location->u.pathLoc.path;
		size_t length = strnlen((const char *) path, sizeof(location->u.pathLoc.path));
		if (length < sizeof(location->u.pathLoc.path))
			return CFURLCreateFromFileSystemRepresentation(NULL, path, length, false);
	} else if (location->locType == cmFileBasedProfile) {
		FSRef ref;
		OSStatus status = FSpMakeFSRef(&location->u.fileLoc.spec, &ref);
		if (status == fnfErr) {
			status = FSpCreate(&location->u.fileLoc.spec, 'prfl', 'prof', -1);
			if (status == noErr)
				status = FSpMakeFSRef(&location->u.fileLoc.spec, &ref);
		}
		if (status == noErr)
			return CFURLCreateFromFSRef(NULL, &ref);
	}
	return NULL;
}

CMError _CMWriteProfileData(const CMProfileLocation *location, CFDataRef data)
{
	if (!location || !data)
		return paramErr;
	CFIndex length = CFDataGetLength(data);
	const UInt8 *bytes = CFDataGetBytePtr(data);
	switch (location->locType) {
		case cmHandleBasedProfile: {
			Handle handle = location->u.handleLoc.h;
			if (!handle)
				return paramErr;
			SetHandleSize(handle, length);
			OSErr status = MemError();
			if (status == noErr)
				memcpy(*handle, bytes, length);
			return status;
		}
		case cmBufferBasedProfile:
			if (!location->u.bufferLoc.buffer || (UInt32) length > location->u.bufferLoc.size)
				return cmRangeOverFlow;
			memcpy(location->u.bufferLoc.buffer, bytes, length);
			return noErr;
		case cmPathBasedProfile:
		case cmFileBasedProfile: {
			CFURLRef url = locationURL(location);
			if (!url)
				return cmInvalidProfileLocation;
			Boolean saved = CFURLWriteDataAndPropertiesToResource(url, data, NULL, NULL);
			CFRelease(url);
			return saved ? noErr : ioErr;
		}
		default:
			return cmInvalidProfileLocation;
	}
}

CMError NCMUnflattenProfile(CMProfileLocation *targetLocation, CMFlattenUPP proc, void *refCon,
		Boolean *preferredCMMnotfound)
{
	if (!targetLocation || !proc)
		return paramErr;
	if (preferredCMMnotfound)
		*preferredCMMnotfound = false;
	CMFlattenProcPtr spool = _MixedModeCallableProc(proc);
	SInt32 size = 0;
	CMError status = spool(cmOpenReadSpool, &size, NULL, refCon);
	if (status != noErr)
		return status;
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	UInt8 bytes[4096];
	UInt32 total = 0;
	if (!data)
		status = memFullErr;
	while (status == noErr) {
		size = total ? sizeof(bytes) : 4 - CFDataGetLength(data);
		if (total && total - CFDataGetLength(data) < size)
			size = total - CFDataGetLength(data);
		if (size == 0)
			break;
		SInt32 requested = size;
		status = spool(cmReadSpool, &size, bytes, refCon);
		if (status != noErr)
			break;
		if (size <= 0 || size > requested || CFDataGetLength(data) > INT_MAX - size) {
			status = cmInvalidProfile;
			break;
		}
		CFDataAppendBytes(data, bytes, size);
		if (!total && CFDataGetLength(data) >= 4) {
			total = read32(CFDataGetBytePtr(data));
			if (total < 128 || total > INT_MAX || total < (UInt32) CFDataGetLength(data))
				status = cmInvalidProfile;
		}
	}
	size = 0;
	OSErr closed = spool(cmCloseSpool, &size, NULL, refCon);
	if (status == noErr)
		status = closed;
	if (status == noErr) {
		ColorSyncProfileRef profile = ColorSyncProfileCreate(data, NULL);
		status = profile ? _CMWriteProfileData(targetLocation, data) : cmInvalidProfile;
		if (profile)
			CFRelease(profile);
	}
	if (data)
		CFRelease(data);
	return status;
}

static pthread_mutex_t gDefaultsLock = PTHREAD_MUTEX_INITIALIZER;
static CMProfileRef gSystemProfile;
static struct { OSType code; CMProfileRef profile; } gByUse[] = {
	{cmInputUse, NULL}, {cmOutputUse, NULL}, {cmDisplayUse, NULL}, {cmProofUse, NULL}
};
static struct { OSType code; CMProfileRef profile; } gBySpace[] = {
	{cmRGBData, NULL}, {cmGrayData, NULL}, {cmCMYKData, NULL}, {cmXYZData, NULL}, {cmLabData, NULL}
};

static CMError replaceProfile(CMProfileRef *slot, CMProfileRef profile)
{
	if (!_CMIsProfile(profile))
		return cmInvalidProfile;
	pthread_mutex_lock(&gDefaultsLock);
	CMProfileRef previous = *slot;
	*slot = (CMProfileRef) CFRetain(profile);
	pthread_mutex_unlock(&gDefaultsLock);
	if (previous)
		CFRelease(previous);
	return noErr;
}

static CMProfileRef copyDefault(CMProfileRef *slot)
{
	pthread_mutex_lock(&gDefaultsLock);
	CMProfileRef profile = *slot ? (CMProfileRef) CFRetain(*slot) : NULL;
	pthread_mutex_unlock(&gDefaultsLock);
	return profile;
}

CMError NCMSetSystemProfile(const CMProfileLocation *profLoc)
{
	CMProfileRef profile;
	CMError status = CMOpenProfile(&profile, profLoc);
	if (status == noErr) {
		status = replaceProfile(&gSystemProfile, profile);
		CMCloseProfile(profile);
	}
	return status;
}

CMError CMGetSystemProfile(CMProfileRef *prof)
{
	if (!prof)
		return paramErr;
	*prof = copyDefault(&gSystemProfile);
	if (!*prof)
		*prof = (CMProfileRef) ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	return *prof ? noErr : cmNoCurrentProfile;
}

CMError CMSetDefaultProfileBySpace(OSType dataColorSpace, CMProfileRef prof)
{
	if (!_CMIsProfile(prof))
		return cmInvalidProfile;
	if (_CMProfileSpace(prof) != dataColorSpace)
		return cmErrIncompatibleProfile;
	for (unsigned i = 0; i < sizeof(gBySpace) / sizeof(*gBySpace); i++)
		if (gBySpace[i].code == dataColorSpace)
			return replaceProfile(&gBySpace[i].profile, prof);
	return cmInvalidColorSpace;
}

CMError CMGetDefaultProfileBySpace(OSType dataColorSpace, CMProfileRef *prof)
{
	if (!prof)
		return paramErr;
	const CFStringRef *names[] = { &kColorSyncGenericRGBProfile, &kColorSyncGenericGrayProfile,
		&kColorSyncGenericCMYKProfile, &kColorSyncGenericXYZProfile, &kColorSyncGenericLabProfile };
	*prof = NULL;
	for (unsigned i = 0; i < sizeof(gBySpace) / sizeof(*gBySpace); i++)
		if (gBySpace[i].code == dataColorSpace) {
			*prof = copyDefault(&gBySpace[i].profile);
			if (!*prof)
				*prof = (CMProfileRef) ColorSyncProfileCreateWithName(*names[i]);
			return *prof ? noErr : cmNoCurrentProfile;
		}
	return cmInvalidColorSpace;
}

CMError CMSetDefaultProfileByUse(OSType use, CMProfileRef prof)
{
	for (unsigned i = 0; i < sizeof(gByUse) / sizeof(*gByUse); i++)
		if (gByUse[i].code == use)
			return replaceProfile(&gByUse[i].profile, prof);
	return paramErr;
}

CMError CMGetDefaultProfileByUse(OSType use, CMProfileRef *prof)
{
	if (!prof)
		return paramErr;
	for (unsigned i = 0; i < sizeof(gByUse) / sizeof(*gByUse); i++)
		if (gByUse[i].code == use) {
			*prof = copyDefault(&gByUse[i].profile);
			if (*prof)
				return noErr;
			if (use == cmDisplayUse)
				return CMGetSystemProfile(prof);
			return CMGetDefaultProfileBySpace(use == cmInputUse ? cmRGBData : cmCMYKData, prof);
		}
	return paramErr;
}

CMError CMGetPreferredCMM(OSType *cmmType, Boolean *preferredCMMnotfound)
{
	if (!cmmType)
		return paramErr;
	*cmmType = kDefaultCMMSignature;
	if (preferredCMMnotfound)
		*preferredCMMnotfound = false;
	return noErr;
}

CMError CMGetColorSyncFolderSpec(short vRefNum, Boolean createFolder, short *foundVRefNum, long *foundDirID)
{
	if (!foundVRefNum || !foundDirID)
		return paramErr;
	SInt32 directory;
	OSErr status = FindFolder(vRefNum, kColorSyncFolderType, createFolder, foundVRefNum, &directory);
	if (status == noErr)
		*foundDirID = directory;
	return status;
}

static CMDateTime readDate(const UInt8 *bytes)
{
	return (CMDateTime) {read16(bytes), read16(bytes + 2), read16(bytes + 4), read16(bytes + 6),
		read16(bytes + 8), read16(bytes + 10)};
}

CMError CMCreateProfileIdentifier(CMProfileRef prof, CMProfileIdentifierPtr ident, UInt32 *size)
{
	if (!_CMIsProfile(prof))
		return cmInvalidProfile;
	if (!size)
		return paramErr;
	CFDataRef header = ColorSyncProfileCopyData((ColorSyncProfileRef) prof, NULL);
	if (!header || CFDataGetLength(header) < 128) {
		if (header)
			CFRelease(header);
		return cmInvalidProfile;
	}
	Str255 desc;
	ScriptCode script;
	CMGetScriptProfileDescription(prof, desc, &script);
	UInt32 needed = offsetof(CMProfileIdentifier, ASCIIProfileDescription) + desc[0] + 1;
	UInt32 capacity = ident ? *size : 0;
	*size = needed;
	CMError status = noErr;
	if (ident && capacity >= needed) {
		const UInt8 *bytes = CFDataGetBytePtr(header);
		CM2Header *out = &ident->profileHeader;
		memset(ident, 0, needed);
		out->size = read32(bytes);
		out->CMMType = read32(bytes + 4);
		out->profileVersion = read32(bytes + 8);
		out->profileClass = read32(bytes + 12);
		out->dataColorSpace = read32(bytes + 16);
		out->profileConnectionSpace = read32(bytes + 20);
		out->dateTime = readDate(bytes + 24);
		out->CS2profileSignature = read32(bytes + 36);
		out->platform = read32(bytes + 40);
		out->flags = read32(bytes + 44);
		out->deviceManufacturer = read32(bytes + 48);
		out->deviceModel = read32(bytes + 52);
		out->deviceAttributes[0] = read32(bytes + 56);
		out->deviceAttributes[1] = read32(bytes + 60);
		out->renderingIntent = read32(bytes + 64);
		out->white = (CMFixedXYZColor) {read32(bytes + 68), read32(bytes + 72), read32(bytes + 76)};
		out->creator = read32(bytes + 80);
		CFDataRef calibration = ColorSyncProfileCopyTag((ColorSyncProfileRef) prof, CFSTR("calt"));
		if (calibration) {
			if (CFDataGetLength(calibration) >= 20)
				ident->calibrationDate = readDate(CFDataGetBytePtr(calibration) + 8);
			CFRelease(calibration);
		}
		ident->ASCIIProfileDescriptionLen = desc[0];
		memcpy(ident->ASCIIProfileDescription, desc + 1, desc[0]);
	} else if (ident)
		status = cmRangeOverFlow;
	CFRelease(header);
	return status;
}

static Boolean rejectIdentifier(CMProfileRef profile, void *context)
{
	const CMProfileIdentifier *identifier = context;
	union {
		CMProfileIdentifier header;
		UInt8 bytes[sizeof(CMProfileIdentifier) + 256];
	} candidate;
	UInt32 size = sizeof(candidate);
	return CMCreateProfileIdentifier(profile, &candidate.header, &size) != noErr ||
		memcmp(&identifier->profileHeader, &candidate.header.profileHeader, sizeof(CM2Header)) ||
		memcmp(&identifier->calibrationDate, &candidate.header.calibrationDate, sizeof(CMDateTime)) ||
		identifier->ASCIIProfileDescriptionLen != candidate.header.ASCIIProfileDescriptionLen ||
		memcmp(identifier->ASCIIProfileDescription, candidate.header.ASCIIProfileDescription, identifier->ASCIIProfileDescriptionLen);
}

CMError CMProfileIdentifierFolderSearch(CMProfileIdentifierPtr ident, UInt32 *matchedCount, CMProfileSearchRef *searchResult)
{
	if (!ident || ident->ASCIIProfileDescriptionLen > 255)
		return paramErr;
	CMSearchRecord search = { .filter = rejectIdentifier };
	CFDataRef context = CFDataCreate(NULL, (const UInt8 *) ident,
		offsetof(CMProfileIdentifier, ASCIIProfileDescription) + ident->ASCIIProfileDescriptionLen);
	if (!context)
		return memFullErr;
	CMError status = CMNewProfileSearch(&search, (void *) CFDataGetBytePtr(context), matchedCount, searchResult);
	if (status == noErr) {
		extern void _CMSetProfileSearchContext(CMProfileSearchRef search, CFDataRef context);
		_CMSetProfileSearchContext(*searchResult, context);
	}
	CFRelease(context);
	return status;
}

CMError CMProfileIdentifierListSearch(CMProfileIdentifierPtr ident, CMProfileRef *profileList,
		UInt32 listSize, UInt32 *matchedCount, CMProfileRef *matchedList)
{
	if (!ident || ident->ASCIIProfileDescriptionLen > 255 || (listSize && !profileList) || !matchedCount)
		return paramErr;
	*matchedCount = 0;
	for (UInt32 i = 0; i < listSize; i++)
		if (!rejectIdentifier(profileList[i], ident)) {
			if (matchedList)
				matchedList[*matchedCount] = profileList[i];
			(*matchedCount)++;
		}
	return noErr;
}
#endif
