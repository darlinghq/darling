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

// The Scrap Manager (32-bit only): a scrap is a pasteboard of the Pasteboard Manager, and the flavors of the scrap
// are the flavors of the first item of the pasteboard, a flavor type being the OSType form of a uniform type
// identifier. The current scrap is the clipboard.

#ifndef __LP64__

#include <HIToolbox/Scrap.h>
#include <HIServices/Pasteboard.h>
#include <CarbonCore/MacErrors.h>
#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CFPasteboard_Private.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "HIToolboxInternal.h"

enum
{
	kScrapMagic = 0x53435250, // 'SCRP'
};

struct OpaqueScrapRef
{
	UInt32 magic;
	bool valid;
	PasteboardRef pasteboard;
	CFStringRef name;
	ScrapPromiseKeeperUPP keeper;   // SetScrapPromiseKeeper's function and its data
	void* keeperData;
	struct OpaqueScrapRef* next;
};

extern CFPasteboardRef PasteboardGetCFPasteboard(PasteboardRef);
extern OSStatus _HIPasteboardClearWithGeneration(PasteboardRef, CFIndex*);

static ScrapFlavorType typeOfFlavor(CFStringRef flavor);

// A promise made through PutScrapFlavor (size kScrapFlavorSizeUnknown) is kept by the scrap's promise keeper when the data
// is asked for: it puts the data with PutScrapFlavor. With no keeper, or one that does not put it, asking fails (Scrap
// Manager Reference, ScrapPromiseKeeperProcPtr).
static OSStatus scrapPromiseKeeper(PasteboardRef pasteboard, PasteboardItemID item, CFStringRef flavor, void* context)
{
	struct OpaqueScrapRef* scrap = context;
	ScrapFlavorType type = typeOfFlavor(flavor);

	(void) pasteboard;
	(void) item;
	if (!scrap || !scrap->keeper || !type)
		return cantGetFlavorErr;
	return scrap->keeper(scrap, type, scrap->keeperData);
}

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct OpaqueScrapRef* g_scraps;

static ScrapRef scrapNamed(CFStringRef name)
{
	CFStringRef pasteboardName = CFEqual(name, kScrapClipboardScrap) ? kPasteboardClipboard : name;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueScrapRef* s = g_scraps; s; s = s->next)
	{
		if (s->valid && CFEqual(s->name, name))
		{
			pthread_mutex_unlock(&g_lock);
			return s;
		}
	}

	struct OpaqueScrapRef* scrap = calloc(1, sizeof(*scrap));

	if (scrap && PasteboardCreate(pasteboardName, &scrap->pasteboard) == noErr)
	{
		PasteboardSetPromiseKeeper(scrap->pasteboard, scrapPromiseKeeper, scrap);
		scrap->magic = kScrapMagic;
		scrap->valid = true;
		scrap->name = CFRetain(name);
		scrap->next = g_scraps;
		g_scraps = scrap;
	}
	else
	{
		free(scrap);
		scrap = NULL;
	}
	pthread_mutex_unlock(&g_lock);
	return scrap;
}

static bool isScrap(ScrapRef ref)
{
	bool found = false;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueScrapRef* s = g_scraps; s && !found; s = s->next)
		found = s == ref && s->valid;
	pthread_mutex_unlock(&g_lock);
	return found;
}

// The flavor type as a uniform type identifier, and back
static CFStringRef copyFlavorOfType(ScrapFlavorType type)
{
	UInt32 big = CFSwapInt32HostToBig(type);
	CFStringRef tag = CFStringCreateWithBytes(NULL, (const UInt8*) &big, 4, kCFStringEncodingMacRoman, false);
	CFStringRef flavor = tag ? UTTypeCreatePreferredIdentifierForTag(kUTTagClassOSType, tag, NULL) : NULL;

	if (tag)
		CFRelease(tag);
	return flavor;
}

static ScrapFlavorType typeOfFlavor(CFStringRef flavor)
{
	CFStringRef tag = UTTypeCopyPreferredTagWithClass(flavor, kUTTagClassOSType);
	ScrapFlavorType type = 0;

	if (tag)
	{
		UInt32 big = 0;
		CFIndex used = 0;

		if (CFStringGetBytes(tag, CFRangeMake(0, CFStringGetLength(tag)), kCFStringEncodingMacRoman, 0, false, (UInt8*) &big, 4, &used) == 4 && used == 4)
			type = CFSwapInt32BigToHost(big);
		CFRelease(tag);
	}
	return type;
}

// The item that has the flavors of the scrap: the first one
static OSStatus firstItem(ScrapRef scrap, PasteboardItemID* item)
{
	ItemCount count = 0;

	if (!isScrap(scrap))
		return badScrapRefErr;
	PasteboardSynchronize(scrap->pasteboard);
	if (PasteboardGetItemCount(scrap->pasteboard, &count) != noErr || count == 0)
		return noTypeErr;
	return PasteboardGetItemIdentifier(scrap->pasteboard, 1, item);
}

OSStatus GetCurrentScrap(ScrapRef* scrap)
{
	if (!scrap)
		return paramErr;
	*scrap = scrapNamed(kScrapClipboardScrap);
	return *scrap ? noErr : internalScrapErr;
}

// Classic focus and low-memory state need the store generation even if a scrap read
// already synchronized the PasteboardRef.
UInt32 _HIScrapClipboardGeneration(void)
{
	ScrapRef scrap = scrapNamed(kScrapClipboardScrap);

	return scrap ? (UInt32) CFPasteboardGetChangeCount(PasteboardGetCFPasteboard(scrap->pasteboard)) : 0;
}

OSStatus GetScrapByName(CFStringRef name, OptionBits options, ScrapRef* scrap)
{
	if (!name || !scrap)
		return paramErr;
	*scrap = scrapNamed(name);
	if (!*scrap)
		return internalScrapErr;
	if (options & kScrapClearNamedScrap)
		return ClearScrap(scrap);
	return noErr;
}

OSStatus ClearCurrentScrap(void)
{
	ScrapRef scrap = scrapNamed(kScrapClipboardScrap);

	return scrap ? ClearScrap(&scrap) : internalScrapErr;
}

// Acquires the scrap: what was in it is gone, and the program is its owner.
// QUIRK: clearing a scrap gives it a new scrap reference, and the references from before are no longer valid
// (badScrapRefErr); this holds for ClearScrap, ClearCurrentScrap and GetScrapByName with kScrapClearNamedScrap.
// Not documented. Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2: the reference after the clear
// differed from the one before, and the old one was refused by every call). ClearScrap(NULL) is paramErr there.
// Test: test_flavors, test_named_scrap and test_invalid in tests/src/classic_scrap_manager.c
static OSStatus clearScrap(ScrapRef* scrap, CFIndex* generation)
{
	if (!scrap)
		return paramErr;
	if (!isScrap(*scrap))
		return badScrapRefErr;

	struct OpaqueScrapRef* fresh = calloc(1, sizeof(*fresh));

	if (!fresh || _HIPasteboardClearWithGeneration((*scrap)->pasteboard, generation) != noErr)
	{
		free(fresh);
		return internalScrapErr;
	}
	pthread_mutex_lock(&g_lock);
	fresh->magic = kScrapMagic;
	fresh->valid = true;
	fresh->pasteboard = (PasteboardRef) CFRetain((*scrap)->pasteboard);
	fresh->name = CFRetain((*scrap)->name);
	fresh->next = g_scraps;
	g_scraps = fresh;
	// The old reference stays allocated (and in the list), so that it can never be mistaken for a new one
	(*scrap)->valid = false;
	pthread_mutex_unlock(&g_lock);
	// promises put on the scrap from now on belong to the new reference and are kept by its promise keeper (none yet)
	PasteboardSetPromiseKeeper(fresh->pasteboard, scrapPromiseKeeper, fresh);
	*scrap = fresh;
	return noErr;
}

OSStatus ClearScrap(ScrapRef* scrap)
{
	return clearScrap(scrap, NULL);
}

OSStatus _HIClearClipboardScrap(UInt32* generation)
{
	ScrapRef scrap = scrapNamed(kScrapClipboardScrap);
	CFIndex cleared = 0;
	OSStatus status = scrap ? clearScrap(&scrap, &cleared) : internalScrapErr;

	if (status == noErr)
		*generation = (UInt32) cleared;
	return status;
}

static ScrapFlavorFlags scrapFlavorFlags(PasteboardFlavorFlags flags)
{
	ScrapFlavorFlags scrapFlags = 0;

	if (flags & kPasteboardFlavorSenderOnly)
		scrapFlags |= kScrapFlavorMaskSenderOnly;
	if (flags & kPasteboardFlavorSystemTranslated)
		scrapFlags |= kScrapFlavorMaskTranslated;
	return scrapFlags;
}

OSStatus GetScrapFlavorFlags(ScrapRef scrap, ScrapFlavorType flavorType, ScrapFlavorFlags* flavorFlags)
{
	PasteboardItemID item;
	OSStatus status = firstItem(scrap, &item);

	if (status != noErr)
		return status;
	if (!flavorFlags)
		return paramErr;

	CFStringRef flavor = copyFlavorOfType(flavorType);
	PasteboardFlavorFlags flags = 0;

	if (!flavor)
		return noTypeErr;
	status = PasteboardGetItemFlavorFlags(scrap->pasteboard, item, flavor, &flags);
	CFRelease(flavor);
	if (status != noErr)
		return noTypeErr;
	*flavorFlags = scrapFlavorFlags(flags);
	return noErr;
}

static OSStatus copyFlavorData(ScrapRef scrap, ScrapFlavorType flavorType, CFDataRef* data)
{
	PasteboardItemID item;
	OSStatus status = firstItem(scrap, &item);

	if (status != noErr)
		return status;

	CFStringRef flavor = copyFlavorOfType(flavorType);

	if (!flavor)
		return noTypeErr;
	status = PasteboardCopyItemFlavorData(scrap->pasteboard, item, flavor, data);
	CFRelease(flavor);
	return status == noErr ? noErr : noTypeErr;
}

OSStatus GetScrapFlavorSize(ScrapRef scrap, ScrapFlavorType flavorType, Size* byteCount)
{
	CFDataRef data = NULL;
	OSStatus status = copyFlavorData(scrap, flavorType, &data);

	if (status != noErr)
		return status;
	if (!byteCount)
	{
		CFRelease(data);
		return paramErr;
	}
	*byteCount = CFDataGetLength(data);
	CFRelease(data);
	return noErr;
}

OSStatus GetScrapFlavorData(ScrapRef scrap, ScrapFlavorType flavorType, Size* byteCount, void* destination)
{
	CFDataRef data = NULL;
	OSStatus status = copyFlavorData(scrap, flavorType, &data);

	if (status != noErr)
		return status;
	if (!byteCount)
	{
		CFRelease(data);
		return paramErr;
	}

	Size available = CFDataGetLength(data);
	Size copied = available < *byteCount ? available : *byteCount;

	if (destination && copied > 0)
		memcpy(destination, CFDataGetBytePtr(data), copied);
	// The size says how much there was, even if the buffer took less
	*byteCount = available;
	CFRelease(data);
	return noErr;
}

OSStatus PutScrapFlavor(ScrapRef scrap, ScrapFlavorType flavorType, ScrapFlavorFlags flavorFlags, Size flavorSize, const void* flavorData)
{
	if (!isScrap(scrap))
		return badScrapRefErr;
	// QUIRK: a size below kScrapFlavorSizeUnknown is -4999. Not documented. Evidence: black-box observation on
	// Mojave 10.14.4 i386 (tier 2). Test: test_flavors in tests/src/classic_scrap_manager.c
	if (flavorSize < kScrapFlavorSizeUnknown)
		return -4999;
	if (flavorSize > 0 && !flavorData)
		return paramErr;

	PasteboardItemID item;
	ItemCount count = 0;

	// Flavors are put into a scrap the program has cleared: it must be the owner of it
	// (a scrap that was not cleared by the program is noScrapErr: observed on Mojave 10.14.4 i386, tier 2)
	if (!(PasteboardSynchronize(scrap->pasteboard) & kPasteboardClientIsOwner))
		return noScrapErr;
	if (PasteboardGetItemCount(scrap->pasteboard, &count) != noErr)
		return internalScrapErr;
	// The first item of the pasteboard is where the flavors go; with none, the item is made by the put
	item = (PasteboardItemID) 1;
	if (count > 0 && PasteboardGetItemIdentifier(scrap->pasteboard, 1, &item) != noErr)
		return internalScrapErr;

	CFStringRef flavor = copyFlavorOfType(flavorType);
	// A promise has no data: the flavor is promised, and nobody can keep the promise
	bool promise = flavorSize == kScrapFlavorSizeUnknown;
	CFDataRef data = promise ? NULL : CFDataCreate(NULL, flavorData, flavorSize);
	PasteboardFlavorFlags flags = promise ? kPasteboardFlavorPromised : kPasteboardFlavorNoFlags;
	OSStatus status = internalScrapErr;

	if (flavorFlags & kScrapFlavorMaskSenderOnly)
		flags |= kPasteboardFlavorSenderOnly;
	if (flavor && (data || promise))
	{
		// A flavor the scrap already has cannot be put again (the scrap is cleared first), except that the data of a
		// promised flavor is put this way to keep the promise
		CFPasteboardFlavorFlags existing;
		if (promise && count > 0 && CFPasteboardGetDataFlags(PasteboardGetCFPasteboard(scrap->pasteboard),
			(CFPasteboardItemID)(uintptr_t) item, flavor, &existing) == kCFPasteboardSuccess)
			status = duplicateScrapFlavorErr;
		else
		{
			OSStatus put = PasteboardPutItemFlavor(scrap->pasteboard, item, flavor, data, flags);
			status = put == noErr ? noErr : put == duplicatePasteboardFlavorErr ? duplicateScrapFlavorErr : internalScrapErr;
		}
	}
	if (flavor)
		CFRelease(flavor);
	if (data)
		CFRelease(data);
	return status;
}

OSStatus GetScrapFlavorCount(ScrapRef scrap, UInt32* infoCount)
{
	PasteboardItemID item;
	OSStatus status = firstItem(scrap, &item);

	if (!infoCount)
		return paramErr;
	if (status == noTypeErr)
	{
		*infoCount = 0;
		return noErr;
	}
	if (status != noErr)
		return status;

	CFArrayRef flavors = NULL;

	if (PasteboardCopyItemFlavors(scrap->pasteboard, item, &flavors) != noErr)
		return internalScrapErr;
	*infoCount = 0;
	for (CFIndex i = 0; i < CFArrayGetCount(flavors); i++)
	{
		if (typeOfFlavor(CFArrayGetValueAtIndex(flavors, i)) != 0)
			(*infoCount)++;
	}
	CFRelease(flavors);
	return noErr;
}

OSStatus GetScrapFlavorInfoList(ScrapRef scrap, UInt32* infoCount, ScrapFlavorInfo info[])
{
	PasteboardItemID item;
	OSStatus status = firstItem(scrap, &item);

	if (!infoCount || (*infoCount && !info))
		return paramErr;
	if (status == noTypeErr)
	{
		*infoCount = 0;
		return noErr;
	}
	if (status != noErr)
		return status;

	CFArrayRef flavors = NULL;
	UInt32 filled = 0;

	if (PasteboardCopyItemFlavors(scrap->pasteboard, item, &flavors) != noErr)
		return internalScrapErr;
	for (CFIndex i = 0; i < CFArrayGetCount(flavors) && filled < *infoCount; i++)
	{
		CFStringRef flavor = CFArrayGetValueAtIndex(flavors, i);
		ScrapFlavorType type = typeOfFlavor(flavor);
		PasteboardFlavorFlags flags = 0;

		// Flavors that have no OSType form are not flavors of a scrap
		if (type == 0)
			continue;
		status = PasteboardGetItemFlavorFlags(scrap->pasteboard, item, flavor, &flags);
		if (status != noErr)
		{
			CFRelease(flavors);
			return internalScrapErr;
		}
		info[filled].flavorType = type;
		info[filled].flavorFlags = scrapFlavorFlags(flags);
		filled++;
	}
	CFRelease(flavors);
	*infoCount = filled;
	return noErr;
}

ScrapPromiseKeeperUPP NewScrapPromiseKeeperUPP(ScrapPromiseKeeperProcPtr userRoutine) { return userRoutine; }
void DisposeScrapPromiseKeeperUPP(ScrapPromiseKeeperUPP userUPP) { (void) userUPP; }
OSStatus InvokeScrapPromiseKeeperUPP(ScrapRef scrap, ScrapFlavorType flavorType, void* userData, ScrapPromiseKeeperUPP userUPP)
{
	return userUPP(scrap, flavorType, userData);
}

// The function that keeps the promises of a scrap; NULL removes it (Scrap Manager Reference, SetScrapPromiseKeeper)
OSStatus SetScrapPromiseKeeper(ScrapRef scrap, ScrapPromiseKeeperUPP upp, const void* userData)
{
	if (!isScrap(scrap))
		return badScrapRefErr;
	pthread_mutex_lock(&g_lock);
	scrap->keeper = upp;
	scrap->keeperData = (void*) userData;
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

OSStatus CallInScrapPromises(void)
{
	ScrapRef scrap = scrapNamed(kScrapClipboardScrap);

	return scrap ? (PasteboardResolvePromises(scrap->pasteboard) == noErr ? noErr : internalScrapErr) : internalScrapErr;
}

// These move the scrap between memory and the scrap file, and do nothing when it is there already (Scrap Manager
// Reference). Darling has no scrap file, so there is nothing to move.
OSStatus LoadScrap(void) { return noErr; }
OSStatus UnloadScrap(void) { return noErr; }

#endif
