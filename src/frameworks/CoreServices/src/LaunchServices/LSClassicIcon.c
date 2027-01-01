/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Icons of the files of the classic Mac OS (Inside Macintosh: Macintosh Toolbox Essentials, "Finder Interface"). A file
// with a custom icon has it in the resources of ID -16455. Otherwise the bundle resource ('BNDL') whose signature is the
// creator of the file pairs a file reference ('FREF') of the file's type with the local ID of an icon, and the local ID
// with the resource ID of its 'ICN#', 'icl4', 'icl8', 'ics#', 'ics4' and 'ics8' resources. These are the elements of an
// icon family ('icns') too, so they are put into one. A document without such an icon in its own resources gets the one
// that the registered application with its creator gives to its type.

#include <CoreServices/CoreServices.h>
#include <LaunchServices/IconsCorePriv.h>
#include "LSClassic.h"
#include "LSIIgsIconFile.h"
#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define kCustomIconResource (-16455)
// The Finder flag kHasCustomIcon (Finder.h)
#define kCustomIconFlag 0x0400

static uint16_t be16(const uint8_t *p)
{
	return (uint16_t) ((p[0] << 8) | p[1]);
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t) be16(p) << 16) | be16(p + 2);
}

// The elements an icon can have, with the size of their data; an image without its mask is half the size of the pair
static const struct
{
	ResType type;
	Size size;
	Size withoutMask;
} kElements[] = {
	{'ICN#', 256, 128}, {'icl4', 512, 0}, {'icl8', 1024, 0}, {'ics#', 64, 32}, {'ics4', 128, 0}, {'ics8', 256, 0},
};

static void appendBE32(CFMutableDataRef data, uint32_t value)
{
	const UInt8 bytes[4] = {value >> 24, value >> 16, value >> 8, value};

	CFDataAppendBytes(data, bytes, sizeof(bytes));
}

// The icon family of the icon resources of one ID in the current resource file, NULL if there are none. A resource
// that is too short for what it is stays out.
static CFDataRef copyFamily(SInt16 resourceID)
{
	CFMutableDataRef family = CFDataCreateMutable(NULL, 0);

	CFDataAppendBytes(family, (const UInt8 *) "icns\0\0\0\0", 8);
	for (size_t i = 0; i < sizeof(kElements) / sizeof(kElements[0]); i++)
	{
		Handle resource = Get1Resource(kElements[i].type, resourceID);
		if (resource == NULL)
			continue;

		Size have = GetHandleSize(resource), use = 0;
		if (have >= kElements[i].size)
			use = kElements[i].size;
		else if (kElements[i].withoutMask != 0 && have >= kElements[i].withoutMask)
			use = kElements[i].withoutMask;
		if (use != 0 && *resource != NULL)
		{
			appendBE32(family, kElements[i].type);
			appendBE32(family, (uint32_t) use + 8);
			CFDataAppendBytes(family, (const UInt8 *) *resource, use);
		}
		ReleaseResource(resource);
	}

	CFIndex length = CFDataGetLength(family);
	if (length == 8)
	{
		CFRelease(family);
		return NULL;
	}

	UInt8 *total = CFDataGetMutableBytePtr(family) + 4;
	total[0] = length >> 24;
	total[1] = length >> 16;
	total[2] = length >> 8;
	total[3] = length;
	return family;
}

// The pairs of local ID and resource ID of one type in the data of a bundle resource, NULL if it has no list of the type
// or the list does not fit into the data. After the signature and the version, the bundle holds the number of types less
// one and for each type its code, the number of pairs less one and the pairs.
static const uint8_t *bundleList(const uint8_t *bundle, Size size, OSType type, uint32_t *count)
{
	if (size < 8)
		return NULL;

	uint32_t types = (uint16_t) (be16(bundle + 6) + 1);
	Size at = 8;

	for (uint32_t i = 0; i < types && at + 6 <= size; i++)
	{
		uint32_t pairs = (uint16_t) (be16(bundle + at + 4) + 1);

		if (pairs > (size - at - 6) / 4)
			return NULL;
		if (be32(bundle + at) == type)
		{
			*count = pairs;
			return bundle + at + 6;
		}
		at += 6 + 4 * (Size) pairs;
	}
	return NULL;
}

// The resource ID of the icon that a bundle gives to files of the type, or false
static Boolean iconOfBundle(const uint8_t *bundle, Size size, OSType fileType, SInt16 *iconID)
{
	uint32_t references = 0, icons = 0;
	const uint8_t *reference = bundleList(bundle, size, 'FREF', &references);
	const uint8_t *icon = bundleList(bundle, size, 'ICN#', &icons);

	if (reference == NULL || icon == NULL)
		return FALSE;

	for (uint32_t i = 0; i < references; i++)
	{
		// A file reference is the file type, the local ID of its icon and a file name
		Handle resource = Get1Resource('FREF', (SInt16) be16(reference + 4 * i + 2));
		if (resource == NULL)
			continue;

		Boolean matches = GetHandleSize(resource) >= 6 && be32((const uint8_t *) *resource) == fileType;
		uint16_t localID = matches ? be16((const uint8_t *) *resource + 4) : 0;
		ReleaseResource(resource);
		if (!matches)
			continue;

		for (uint32_t j = 0; j < icons; j++)
		{
			if (be16(icon + 4 * j) == localID)
			{
				*iconID = (SInt16) be16(icon + 4 * j + 2);
				return TRUE;
			}
		}
	}
	return FALSE;
}

// The icon that the bundle with the creator as its signature gives to the type, from the current resource file
static CFDataRef copyBundleIcon(OSType creator, OSType fileType)
{
	CFDataRef family = NULL;
	ResourceCount count = Count1Resources('BNDL');

	for (ResourceIndex i = 1; i <= count && family == NULL; i++)
	{
		Handle bundle = Get1IndResource('BNDL', i);
		if (bundle == NULL)
			continue;

		Size size = GetHandleSize(bundle);
		SInt16 iconID;
		if (size >= 4 && be32((const uint8_t *) *bundle) == creator &&
				iconOfBundle((const uint8_t *) *bundle, size, fileType, &iconID))
			family = copyFamily(iconID);
		ReleaseResource(bundle);
	}
	return family;
}

// One lock for the reading of resource files here: the current resource file is shared
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

// The types of the file references of the bundles with the creator as their signature, from the current resource file
static void appendBundleTypes(OSType creator, CFMutableArrayRef types)
{
	ResourceCount count = Count1Resources('BNDL');

	for (ResourceIndex i = 1; i <= count; i++)
	{
		Handle bundle = Get1IndResource('BNDL', i);
		if (bundle == NULL)
			continue;

		Size size = GetHandleSize(bundle);
		uint32_t references = 0;
		const uint8_t *reference = size >= 4 && be32((const uint8_t *) *bundle) == creator
				? bundleList((const uint8_t *) *bundle, size, 'FREF', &references) : NULL;

		for (uint32_t j = 0; j < references; j++)
		{
			Handle resource = Get1Resource('FREF', (SInt16) be16(reference + 4 * j + 2));
			if (resource == NULL)
				continue;

			int32_t type = GetHandleSize(resource) >= 4 ? (int32_t) be32((const uint8_t *) *resource) : 0;
			ReleaseResource(resource);
			// 'APPL' is the program itself
			if (type == 0 || type == 'APPL')
				continue;

			CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &type);
			if (!CFArrayContainsValue(types, CFRangeMake(0, CFArrayGetCount(types)), number))
				CFArrayAppendValue(types, number);
			CFRelease(number);
		}
		ReleaseResource(bundle);
	}
}

// The resource fork of the file, opened for reading; with the lock held
static ResFileRefNum openResources(const FSRef *ref)
{
	HFSUniStr255 forkName;
	ResFileRefNum file = kResFileNotOpened;

	if (FSGetResourceForkName(&forkName) != noErr ||
			FSOpenResourceFile(ref, forkName.length, forkName.unicode, fsRdPerm, &file) != noErr)
		return kResFileNotOpened;
	return file;
}

Boolean _LSCopyClassicRegistration(const char *path, OSType *creator, CFArrayRef *types)
{
	FSRef ref;
	FSCatalogInfo info;
	CFURLRef url;
	Boolean classic;

	if (path == NULL || FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr ||
			FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) != noErr)
		return FALSE;

	url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *) path, strlen(path), FALSE);
	classic = url != NULL && _LSIsClassicApplicationURL(url);
	if (url != NULL)
		CFRelease(url);

	memcpy(creator, info.finderInfo + 4, sizeof(*creator));
	if (!classic || *creator == 0)
		return FALSE;

	CFMutableArrayRef list = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);

	pthread_mutex_lock(&lock);
	ResFileRefNum previous = CurResFile();
	ResFileRefNum file = openResources(&ref);
	if (file != kResFileNotOpened)
	{
		appendBundleTypes(*creator, list);
		CloseResFile(file);
		UseResFile(previous);
	}
	pthread_mutex_unlock(&lock);

	*types = list;
	return TRUE;
}

// The icon that the application with the creator gives to files of the type
static CFDataRef copyCreatorIcon(OSType creator, OSType fileType)
{
	CFStringRef application = _LSCopyClassicCreatorApplicationPath(creator);
	char path[PATH_MAX];
	FSRef ref;
	CFDataRef family = NULL;

	if (application == NULL)
		return NULL;
	if (CFStringGetFileSystemRepresentation(application, path, sizeof(path)) &&
			FSPathMakeRef((const UInt8 *) path, &ref, NULL) == noErr)
	{
		pthread_mutex_lock(&lock);
		ResFileRefNum previous = CurResFile();
		ResFileRefNum file = openResources(&ref);
		if (file != kResFileNotOpened)
		{
			family = copyBundleIcon(creator, fileType);
			CloseResFile(file);
			UseResFile(previous);
		}
		pthread_mutex_unlock(&lock);
	}
	CFRelease(application);
	return family;
}

CFDataRef _LSCopyClassicIconData(const char *path)
{
	struct stat st;
	FSRef ref;
	FSCatalogInfo info;

	if (path == NULL || stat(path, &st) != 0 || !S_ISREG(st.st_mode))
		return NULL;
	Boolean haveInfo = FSPathMakeRef((const UInt8 *) path, &ref, NULL) == noErr &&
		FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) == noErr;
	OSType type = 0, creator = 0;
	UInt16 flags = 0;
	if (haveInfo)
	{
		memcpy(&type, info.finderInfo, sizeof(type));
		memcpy(&creator, info.finderInfo + 4, sizeof(creator));
		memcpy(&flags, info.finderInfo + 8, sizeof(flags));
	}
	// A companion or a name suffix can identify the file when catalog information cannot.
	size_t length;
	uint8_t *bytes = _LSCopyIIgsIconData(path, type, creator, &length);
	if (bytes != NULL)
	{
		CFDataRef family = CFDataCreate(NULL, bytes, (CFIndex) length);
		free(bytes);
		if (family != NULL)
			return family;
	}
	// A file without a type and a custom icon is not of the classic Mac OS; its resources are not looked at
	if (!haveInfo || (type == 0 && !(flags & kCustomIconFlag)))
		return NULL;

	CFDataRef family = NULL;

	pthread_mutex_lock(&lock);
	ResFileRefNum previous = CurResFile();
	// An access path of its own, which closing does not take away from a program that has the file open
	ResFileRefNum file = openResources(&ref);
	if (file != kResFileNotOpened)
	{
		if (flags & kCustomIconFlag)
		{
			Handle custom = Get1Resource('icns', kCustomIconResource);
			if (custom != NULL)
			{
				Size size = GetHandleSize(custom);
				const uint8_t *data = (const uint8_t *) *custom;
				if (size >= 8 && be32(data) == 'icns' && be32(data + 4) >= 8 && be32(data + 4) <= (uint32_t) size)
					family = CFDataCreate(NULL, data, be32(data + 4));
				ReleaseResource(custom);
			}
			if (family == NULL)
				family = copyFamily(kCustomIconResource);
		}
		if (family == NULL && type != 0)
			family = copyBundleIcon(creator, type);
		CloseResFile(file);
		UseResFile(previous);
	}
	pthread_mutex_unlock(&lock);
	// A document without an icon of its own has the one that its application gives to its type
	if (family == NULL && type != 0 && type != 'APPL' && creator != 0)
		family = copyCreatorIcon(creator, type);
	return family;
}
