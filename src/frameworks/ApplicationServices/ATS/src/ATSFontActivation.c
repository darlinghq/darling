/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "ATSInternal.h"
#include <CarbonCore/Resources.h>
#include <CoreServices/FileManager.h>
#include <pthread.h>
#include <stdlib.h>

struct Container {
	struct Container *next;
	ATSFontContainerRef id;
	ATSFontContext context;
	CFURLRef url;
	CFArrayRef descriptors;
	CFMutableArrayRef graphicsFonts;
	Boolean registeredURL;
};

static pthread_mutex_t gContainerLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t gResourceLock = PTHREAD_MUTEX_INITIALIZER;
static struct Container *gContainers;
static ATSFontContainerRef gNextContainer = 1;

static CFArrayRef copyForkFonts(const FSRef *ref)
{
	CFMutableArrayRef descriptors = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!descriptors)
		return NULL;
	pthread_mutex_lock(&gResourceLock);
	ResFileRefNum previous = CurResFile();
	ResFileRefNum fork;
	if (FSOpenResourceFile(ref, 0, NULL, fsRdPerm, &fork) == noErr) {
		UseResFile(fork);
		short count = Count1Resources('sfnt');
		for (int i = 1; i <= count; i++) {
			Handle resource = Get1IndResource('sfnt', (short) i);
			if (!resource)
				continue;
			Size size = GetHandleSize(resource);
			if (size > 0) {
				SInt8 state = HGetState(resource);
				HLock(resource);
				CFDataRef bytes = CFDataCreate(NULL, (const UInt8 *) *resource, size);
				HSetState(resource, state);
				if (bytes) {
					CFArrayRef faces = CTFontManagerCreateFontDescriptorsFromData(bytes);
					if (faces) {
						CFArrayAppendArray(descriptors, faces, CFRangeMake(0, CFArrayGetCount(faces)));
						CFRelease(faces);
					}
					CFRelease(bytes);
				}
			}
			ReleaseResource(resource);
		}
		CloseResFile(fork);
		UseResFile(previous);
	}
	pthread_mutex_unlock(&gResourceLock);
	return descriptors;
}

static CTFontManagerScope coreTextScope(ATSFontContext context)
{
	return context == kATSFontContextGlobal ? kCTFontManagerScopeUser : kCTFontManagerScopeProcess;
}

static void disposeContainer(struct Container *container)
{
	if (container->url)
		CFRelease(container->url);
	if (container->descriptors)
		CFRelease(container->descriptors);
	if (container->graphicsFonts)
		CFRelease(container->graphicsFonts);
	free(container);
}

static OSStatus validateActivation(ATSFontContext context, ATSFontFormat format, const void *reserved,
		ATSOptionFlags options, ATSFontContainerRef *out)
{
	if (out)
		*out = kATSFontContainerRefUnspecified;
	ATSOptionFlags valid = kATSOptionFlagsUseDataFork | kATSOptionFlagsProcessSubdirectories | kATSOptionFlagsDoNotNotify;
	if ((context != kATSFontContextUnspecified && context != kATSFontContextLocal && context != kATSFontContextGlobal) ||
			format != kATSFontFormatUnspecified || reserved || (options & ~valid))
		return paramErr;
	return noErr;
}

static OSStatus registerContainer(struct Container *container, Boolean fromFile, ATSOptionFlags options,
		ATSFontContainerRef *out)
{
	OSStatus status = noErr;
	if (!container->descriptors || !CFArrayGetCount(container->descriptors)) {
		status = kATSInvalidFontContainerAccess;
	} else if (fromFile) {
		container->registeredURL = CTFontManagerRegisterFontsForURL(container->url, coreTextScope(container->context), NULL);
		if (!container->registeredURL)
			status = kATSInvalidFontContainerAccess;
	} else {
		container->graphicsFonts = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		if (!container->graphicsFonts)
			status = memFullErr;
		for (CFIndex i = 0; status == noErr && i < CFArrayGetCount(container->descriptors); i++) {
			CTFontDescriptorRef descriptor = (CTFontDescriptorRef) CFArrayGetValueAtIndex(container->descriptors, i);
			CTFontRef font = CTFontCreateWithFontDescriptor(descriptor, 12, NULL);
			CGFontRef graphics = font ? CTFontCopyGraphicsFont(font, NULL) : NULL;
			if (font)
				CFRelease(font);
			if (graphics && CTFontManagerRegisterGraphicsFont(graphics, NULL))
				CFArrayAppendValue(container->graphicsFonts, graphics);
			else
				status = kATSInvalidFontContainerAccess;
			if (graphics)
				CGFontRelease(graphics);
		}
	}
	if (status != noErr) {
		for (CFIndex i = 0; container->graphicsFonts && i < CFArrayGetCount(container->graphicsFonts); i++)
			CTFontManagerUnregisterGraphicsFont((CGFontRef) CFArrayGetValueAtIndex(container->graphicsFonts, i), NULL);
		disposeContainer(container);
		return status;
	}

	pthread_mutex_lock(&gContainerLock);
	container->id = gNextContainer++;
	if (!gNextContainer)
		gNextContainer++;
	container->next = gContainers;
	gContainers = container;
	if (out)
		*out = container->id;
	pthread_mutex_unlock(&gContainerLock);
	return ATSRefreshFontRegistry((options & kATSOptionFlagsDoNotNotify) == 0, kATSFontNotifyActionFontsChanged, NULL);
}

OSStatus ATSFontActivateFromFileSpecification(const FSSpec *iFile, ATSFontContext iContext, ATSFontFormat iFormat,
		void *iReserved, ATSOptionFlags iOptions, ATSFontContainerRef *oContainer)
{
	OSStatus status = validateActivation(iContext, iFormat, iReserved, iOptions, oContainer);
	if (status != noErr || !iFile)
		return status != noErr ? status : paramErr;
	FSRef ref;
	if (FSpMakeFSRef(iFile, &ref) != noErr)
		return kATSInvalidFontContainerAccess;
	CFURLRef url = CFURLCreateFromFSRef(NULL, &ref);
	if (!url)
		return kATSInvalidFontContainerAccess;
	struct Container *container = calloc(1, sizeof(*container));
	if (!container) {
		CFRelease(url);
		return memFullErr;
	}
	container->context = iContext;
	container->url = url;
	Boolean resource = (iOptions & kATSOptionFlagsUseDataFork) == kATSOptionFlagsUseResourceFork;
	container->descriptors = resource ? copyForkFonts(&ref) : CTFontManagerCreateFontDescriptorsFromURL(url);
	return registerContainer(container, !resource, iOptions, oContainer);
}

OSStatus ATSFontActivateFromMemory(LogicalAddress iData, ByteCount iLength, ATSFontContext iContext,
		ATSFontFormat iFormat, void *iReserved, ATSOptionFlags iOptions, ATSFontContainerRef *oContainer)
{
	OSStatus status = validateActivation(iContext, iFormat, iReserved, iOptions, oContainer);
	if (status != noErr)
		return status;
	if (!iData || !iLength || iLength > LONG_MAX)
		return paramErr;
	CFDataRef data = CFDataCreate(NULL, iData, (CFIndex) iLength);
	if (!data)
		return memFullErr;
	struct Container *container = calloc(1, sizeof(*container));
	if (!container) {
		CFRelease(data);
		return memFullErr;
	}
	container->context = iContext;
	container->descriptors = CTFontManagerCreateFontDescriptorsFromData(data);
	CFRelease(data);
	return registerContainer(container, false, iOptions, oContainer);
}

static struct Container **findContainer(ATSFontContainerRef id)
{
	struct Container **link = &gContainers;
	while (*link && (*link)->id != id)
		link = &(*link)->next;
	return link;
}

OSStatus ATSFontDeactivate(ATSFontContainerRef iContainer, void *iRefCon, ATSOptionFlags iOptions)
{
	if (iOptions & ~kATSOptionFlagsDoNotNotify)
		return paramErr;
	pthread_mutex_lock(&gContainerLock);
	struct Container **link = findContainer(iContainer);
	struct Container *container = *link;
	if (container)
		*link = container->next;
	pthread_mutex_unlock(&gContainerLock);
	if (!container)
		return kATSInvalidFontContainerAccess;

	Boolean removed = true;
	if (container->registeredURL) {
		removed = CTFontManagerUnregisterFontsForURL(container->url, coreTextScope(container->context), NULL);
	} else {
		for (CFIndex i = 0; i < CFArrayGetCount(container->graphicsFonts); i++)
			if (!CTFontManagerUnregisterGraphicsFont((CGFontRef) CFArrayGetValueAtIndex(container->graphicsFonts, i), NULL))
				removed = false;
	}
	disposeContainer(container);
	OSStatus status = ATSRefreshFontRegistry((iOptions & kATSOptionFlagsDoNotNotify) == 0,
		kATSFontNotifyActionFontsChanged, iRefCon);
	return removed ? status : kATSInvalidFontContainerAccess;
}

OSStatus ATSFontFindFromContainer(ATSFontContainerRef iContainer, ATSOptionFlags iOptions,
		ItemCount iCount, ATSFontRef ioArray[], ItemCount *oCount)
{
	if (!oCount || (iCount && !ioArray) || iOptions != kATSOptionFlagsDefault)
		return paramErr;
	pthread_mutex_lock(&gContainerLock);
	struct Container *container = *findContainer(iContainer);
	CFArrayRef descriptors = container ? CFRetain(container->descriptors) : NULL;
	pthread_mutex_unlock(&gContainerLock);
	if (!descriptors)
		return kATSInvalidFontContainerAccess;

	ItemCount count = 0;
	for (CFIndex i = 0; i < CFArrayGetCount(descriptors); i++) {
		CTFontDescriptorRef descriptor = (CTFontDescriptorRef) CFArrayGetValueAtIndex(descriptors, i);
		CFStringRef name = CTFontDescriptorCopyAttribute(descriptor, kCTFontNameAttribute);
		if (!name)
			continue;
		ATSFontRef id = ATSFontFindFromPostScriptName(name, kATSOptionFlagsDefault);
		CFRelease(name);
		if (id) {
			if (count < iCount && ioArray)
				ioArray[count] = id;
			count++;
		}
	}
	CFRelease(descriptors);
	*oCount = count;
	return noErr;
}

Boolean ATSFontInContext(ATSFontRef font, ATSFontContext context)
{
	if (context == kATSFontContextUnspecified)
		return true;
	CFStringRef name = ATSFontCopyNameString(font, kFontPostscriptName);
	Boolean local = false;
	pthread_mutex_lock(&gContainerLock);
	for (struct Container *c = gContainers; c && !local; c = c->next) {
		if (c->context == kATSFontContextGlobal)
			continue;
		for (CFIndex i = 0; i < CFArrayGetCount(c->descriptors); i++) {
			CTFontDescriptorRef d = (CTFontDescriptorRef) CFArrayGetValueAtIndex(c->descriptors, i);
			CFStringRef candidate = CTFontDescriptorCopyAttribute(d, kCTFontNameAttribute);
			local = name && candidate && CFEqual(candidate, name);
			if (candidate)
				CFRelease(candidate);
			if (local)
				break;
		}
	}
	pthread_mutex_unlock(&gContainerLock);
	if (name)
		CFRelease(name);
	return context == kATSFontContextLocal ? local : !local;
}
#endif
