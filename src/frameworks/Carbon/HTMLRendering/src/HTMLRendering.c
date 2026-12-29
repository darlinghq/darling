/* Copyright (C) 2026 Lubos Dolezel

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

#include <HTMLRendering/HTMLRendering.h>

#if !__LP64__
#include <CarbonCore/MixedModeCallable.h>
#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <pthread.h>
#include <string.h>
#include <stdlib.h>

struct OpaqueHRReference {
	HRReference next;
	GrafPtr port;
	WindowRef window;
	ControlRef control;
	Rect bounds;
	SInt32 horizontal, vertical;
	HRScrollbarState horizontalBar, verticalBar;
	Boolean active, quickdraw, border, growbox;
	HRWasURLVisitedUPP wasURLVisited;
	HRWasCFURLVisitedUPP wasCFURLVisited;
	HRNewURLUPP newURL;
	HRNewCFURLUPP newCFURL;
	HRURLToFSSpecUPP urlToFSSpec;
	HRURLToFSRefUPP urlToFSRef;
	void* wasURLVisitedContext;
	void* wasCFURLVisitedContext;
	void* newURLContext;
	void* newCFURLContext;
	void* urlToFSSpecContext;
	void* urlToFSRefContext;
};

static pthread_mutex_t referenceLock = PTHREAD_MUTEX_INITIALIZER;
static HRReference references;

static HRReference* referenceSlot(HRReference ref)
{
	HRReference* slot = &references;
	while (*slot && *slot != ref)
		slot = &(*slot)->next;
	return slot;
}

OSStatus HRGetHTMLRenderingLibVersion(NumVersion* returnVers)
{
	if (!returnVers)
		return paramErr;
	// GUESS: Advertise the HTML 3.2 reference interface at version 1.0.
	*returnVers = (NumVersion) { .majorRev = 1, .stage = 0x80 };
	return noErr;
}

static OSStatus newReference(HRReference* out, OSType renderer, GrafPtr port, WindowRef window)
{
	if (!out)
		return paramErr;
	*out = NULL;
	if ((!port && !window) || renderer != kHRRendererHTML32Type)
		return paramErr;

	HRReference ref = calloc(1, sizeof(*ref));
	if (!ref)
		return memFullErr;
	ref->port = port;
	ref->window = window;
	// GUESS: Choose automatic scrollbars until the caller sets a policy.
	ref->horizontalBar = ref->verticalBar = eHRScrollbarAuto;
	pthread_mutex_lock(&referenceLock);
	ref->next = references;
	references = ref;
	pthread_mutex_unlock(&referenceLock);
	*out = ref;
	return noErr;
}

OSStatus HRNewReference(HRReference* hrRef, OSType rendererType, GrafPtr grafPtr)
{
	return newReference(hrRef, rendererType, grafPtr, NULL);
}

OSStatus HRNewReferenceInWindow(HRReference* hrRef, OSType rendererType, WindowRef inWindowRef)
{
	return newReference(hrRef, rendererType, NULL, inWindowRef);
}

OSStatus HRDisposeReference(HRReference hrRef)
{
	pthread_mutex_lock(&referenceLock);
	HRReference* slot = referenceSlot(hrRef);
	HRReference ref = *slot;
	if (ref)
		*slot = ref->next;
	pthread_mutex_unlock(&referenceLock);
	free(ref);
	return ref ? noErr : paramErr;
}

// Drawing and document loading require a renderer. WebKit depends on Carbon.
static OSStatus unavailable(HRReference hrRef)
{
	pthread_mutex_lock(&referenceLock);
	Boolean valid = *referenceSlot(hrRef) != NULL;
	pthread_mutex_unlock(&referenceLock);
	return valid ? unimpErr : paramErr;
}

SInt32 HRFreeMemory(Size inBytesNeeded)
{
	return 0;
}

void HRScreenConfigurationChanged(void)
{
}

Boolean HRIsHREvent(const EventRecord*eventRecord)
{
	return false;
}

OSStatus HRSetGrafPtr(HRReference hrRef, GrafPtr grafPtr)
{
	if (!grafPtr)
		return paramErr;
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->port = grafPtr;
		ref->window = NULL;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRSetWindowRef(HRReference hrRef, WindowRef windowRef)
{
	if (!windowRef)
		return paramErr;
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->window = windowRef;
		ref->port = NULL;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRSetEmbeddingControl(HRReference hrRef, ControlRef controlRef)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->control = controlRef;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRActivate(HRReference hrRef)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->active = true;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRDeactivate(HRReference hrRef)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->active = false;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRDraw(HRReference hrRef, RgnHandle updateRgnH)
{
	return unavailable(hrRef);
}

OSStatus HRDrawInPort(HRReference hrRef, RgnHandle updateRgnH, CGrafPtr grafPtr)
{
	return unavailable(hrRef);
}

OSStatus HRSetRenderingRect(HRReference hrRef, const Rect*renderingRect)
{
	if (!renderingRect)
		return paramErr;
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->bounds = *renderingRect;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRGetRenderedImageSize(HRReference hrRef, Point*renderingSize)
{
	if (!renderingSize)
		return paramErr;
	*renderingSize = (Point) { 0 };
	return unavailable(hrRef);
}

OSStatus HRGetRenderedImageSize32(HRReference hrRef, UInt32*height, UInt32*width)
{
	if (height)
		*height = 0;
	if (width)
		*width = 0;
	return height && width ? unavailable(hrRef) : paramErr;
}

OSStatus HRScrollToLocation(HRReference hrRef, Point*location)
{
	return location ? HRScrollToImageLocation32(hrRef, location->h, location->v) : paramErr;
}

OSStatus HRScrollToImageLocation32(HRReference hrRef, SInt32 h, SInt32 v)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->horizontal = h;
		ref->vertical = v;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRForceQuickdraw(HRReference hrRef, Boolean forceQuickdraw)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->quickdraw = forceQuickdraw;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRSetScrollbarState(HRReference hrRef, HRScrollbarState hScrollbarState, HRScrollbarState
	vScrollbarState)
{
	if (hScrollbarState < eHRScrollbarOn || hScrollbarState > eHRScrollbarAuto ||
		vScrollbarState < eHRScrollbarOn || vScrollbarState > eHRScrollbarAuto)
		return paramErr;
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->horizontalBar = hScrollbarState;
		ref->verticalBar = vScrollbarState;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRSetDrawBorder(HRReference hrRef, Boolean drawBorder)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->border = drawBorder;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRSetGrowboxCutout(HRReference hrRef, Boolean allowCutout)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->growbox = allowCutout;
	}
	pthread_mutex_unlock(&referenceLock);
	return ref ? noErr : paramErr;
}

OSStatus HRGoToFile(HRReference hrRef, const FSSpec*fsspec, Boolean addToHistory, Boolean forceRefresh)
{
	return unavailable(hrRef);
}

OSStatus HRGoToURL(HRReference hrRef, const char*url, Boolean addToHistory, Boolean forceRefresh)
{
	return unavailable(hrRef);
}

OSStatus HRGoToAnchor(HRReference hrRef, const char*anchorName)
{
	return unavailable(hrRef);
}

OSStatus HRGoToPtr(HRReference hrRef, char*buffer, UInt32 bufferSize, Boolean addToHistory, Boolean
	forceRefresh)
{
	return unavailable(hrRef);
}

OSStatus HRGoToFSRef(HRReference hrRef, const FSRef*fref, Boolean addToHistory, Boolean forceRefresh)
{
	return unavailable(hrRef);
}

OSStatus HRGoToCFURL(HRReference hrRef, CFURLRef url, Boolean addToHistory, Boolean forceRefresh)
{
	return unavailable(hrRef);
}

OSStatus HRGoToAnchorCFString(HRReference hrRef, CFStringRef anchorName)
{
	return unavailable(hrRef);
}

OSStatus HRGoToData(HRReference hrRef, CFDataRef data, Boolean addToHistory, Boolean forceRefresh)
{
	return unavailable(hrRef);
}

OSStatus HRGetRootURL(HRReference hrRef, Handle rootURLH)
{
	return unavailable(hrRef);
}

OSStatus HRGetBaseURL(HRReference hrRef, Handle baseURLH)
{
	return unavailable(hrRef);
}

OSStatus HRGetHTMLURL(HRReference hrRef, Handle HTMLURLH)
{
	return unavailable(hrRef);
}

OSStatus HRGetTitle(HRReference hrRef, StringPtr title)
{
	if (!title)
		return paramErr;
	title[0] = 0;
	return unavailable(hrRef);
}

OSStatus HRGetHTMLFile(HRReference hrRef, FSSpec*fsspec)
{
	if (!fsspec)
		return paramErr;
	memset(fsspec, 0, sizeof(*fsspec));
	return unavailable(hrRef);
}

OSStatus HRGetRootURLAsCFString(HRReference hrRef, CFStringRef*rootString)
{
	if (!rootString)
		return paramErr;
	*rootString = NULL;
	return unavailable(hrRef);
}

OSStatus HRGetBaseURLAsCFString(HRReference hrRef, CFStringRef*baseString)
{
	if (!baseString)
		return paramErr;
	*baseString = NULL;
	return unavailable(hrRef);
}

OSStatus HRGetHTMLURLAsCFURL(HRReference hrRef, CFURLRef*theURL)
{
	if (!theURL)
		return paramErr;
	*theURL = NULL;
	return unavailable(hrRef);
}

OSStatus HRGetTitleAsCFString(HRReference hrRef, CFStringRef*title)
{
	if (!title)
		return paramErr;
	*title = NULL;
	return unavailable(hrRef);
}

OSStatus HRGetHTMLFileAsFSRef(HRReference hrRef, FSRef*fref)
{
	if (!fref)
		return paramErr;
	memset(fref, 0, sizeof(*fref));
	return unavailable(hrRef);
}

void HRRegisterWasURLVisitedUPP(HRWasURLVisitedUPP inWasURLVisitedUPP, HRReference hrRef, void*inRefCon)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->wasURLVisited = inWasURLVisitedUPP;
		ref->wasURLVisitedContext = inRefCon;
	}
	pthread_mutex_unlock(&referenceLock);
}

void HRUnregisterWasURLVisitedUPP(HRReference hrRef)
{
	HRRegisterWasURLVisitedUPP(NULL, hrRef, NULL);
}

void HRRegisterWasCFURLVisitedUPP(HRWasCFURLVisitedUPP inWasCFURLVisitedUPP, HRReference hrRef,
	void*inRefCon)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->wasCFURLVisited = inWasCFURLVisitedUPP;
		ref->wasCFURLVisitedContext = inRefCon;
	}
	pthread_mutex_unlock(&referenceLock);
}

void HRUnregisterWasCFURLVisitedUPP(HRReference hrRef)
{
	HRRegisterWasCFURLVisitedUPP(NULL, hrRef, NULL);
}

void HRRegisterNewURLUPP(HRNewURLUPP inNewURLUPP, HRReference hrRef, void*inRefCon)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->newURL = inNewURLUPP;
		ref->newURLContext = inRefCon;
	}
	pthread_mutex_unlock(&referenceLock);
}

void HRUnregisterNewURLUPP(HRReference hrRef)
{
	HRRegisterNewURLUPP(NULL, hrRef, NULL);
}

void HRRegisterNewCFURLUPP(HRNewCFURLUPP inURLUPP, HRReference hrRef, void*inRefCon)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->newCFURL = inURLUPP;
		ref->newCFURLContext = inRefCon;
	}
	pthread_mutex_unlock(&referenceLock);
}

void HRUnregisterNewCFURLUPP(HRReference hrRef)
{
	HRRegisterNewCFURLUPP(NULL, hrRef, NULL);
}

void HRRegisterURLToFSSpecUPP(HRURLToFSSpecUPP inURLToFSSpecUPP, HRReference hrRef, void*inRefCon)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->urlToFSSpec = inURLToFSSpecUPP;
		ref->urlToFSSpecContext = inRefCon;
	}
	pthread_mutex_unlock(&referenceLock);
}

void HRUnregisterURLToFSSpecUPP(HRReference hrRef)
{
	HRRegisterURLToFSSpecUPP(NULL, hrRef, NULL);
}

void HRRegisterURLToFSRefUPP(HRURLToFSRefUPP inURLToFSRefUPP, HRReference hrRef, void*inRefCon)
{
	pthread_mutex_lock(&referenceLock);
	HRReference ref = *referenceSlot(hrRef);
	if (ref) {
		ref->urlToFSRef = inURLToFSRefUPP;
		ref->urlToFSRefContext = inRefCon;
	}
	pthread_mutex_unlock(&referenceLock);
}

void HRUnregisterURLToFSRefUPP(HRReference hrRef)
{
	HRRegisterURLToFSRefUPP(NULL, hrRef, NULL);
}

HRWasURLVisitedUPP NewHRWasURLVisitedUPP(HRWasURLVisitedProcPtr userRoutine)
{
	return userRoutine;
}

HRWasCFURLVisitedUPP NewHRWasCFURLVisitedUPP(HRWasCFURLVisitedProcPtr userRoutine)
{
	return userRoutine;
}

HRNewURLUPP NewHRNewURLUPP(HRNewURLProcPtr userRoutine)
{
	return userRoutine;
}

HRNewCFURLUPP NewHRNewCFURLUPP(HRNewCFURLProcPtr userRoutine)
{
	return userRoutine;
}

HRURLToFSSpecUPP NewHRURLToFSSpecUPP(HRURLToFSSpecProcPtr userRoutine)
{
	return userRoutine;
}

HRURLToFSRefUPP NewHRURLToFSRefUPP(HRURLToFSRefProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeHRWasURLVisitedUPP(HRWasURLVisitedUPP userUPP)
{
}

void DisposeHRWasCFURLVisitedUPP(HRWasCFURLVisitedUPP userUPP)
{
}

void DisposeHRNewURLUPP(HRNewURLUPP userUPP)
{
}

void DisposeHRNewCFURLUPP(HRNewCFURLUPP userUPP)
{
}

void DisposeHRURLToFSSpecUPP(HRURLToFSSpecUPP userUPP)
{
}

void DisposeHRURLToFSRefUPP(HRURLToFSRefUPP userUPP)
{
}

Boolean InvokeHRWasURLVisitedUPP(const char*url, void*refCon, HRWasURLVisitedUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(url, refCon);
}

Boolean InvokeHRWasCFURLVisitedUPP(CFURLRef url, void*refCon, HRWasCFURLVisitedUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(url, refCon);
}

OSStatus InvokeHRNewURLUPP(const char*url, const char*targetFrame, Boolean addToHistory, void*refCon,
	HRNewURLUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(url, targetFrame, addToHistory, refCon);
}

OSStatus InvokeHRNewCFURLUPP(CFURLRef url, CFStringRef targetString, Boolean addToHistory, void*refCon,
	HRNewCFURLUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(url, targetString, addToHistory, refCon);
}

OSStatus InvokeHRURLToFSSpecUPP(const char*rootURL, const char*linkURL, FSSpec*fsspec, URLSourceType
	urlSourceType, void*refCon, HRURLToFSSpecUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(rootURL, linkURL, fsspec, urlSourceType, refCon);
}

OSStatus InvokeHRURLToFSRefUPP(CFStringRef rootString, CFStringRef linkString, FSRef*fref, URLSourceType
	urlSourceType, void*refCon, HRURLToFSRefUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(rootString, linkString, fref, urlSourceType, refCon);
}

OSStatus HRUtilCreateFullCFURL(CFStringRef rootString, CFStringRef linkString, CFURLRef* url)
{
	if (url)
		*url = NULL;
	if (!url || !linkString || CFGetTypeID(linkString) != CFStringGetTypeID() ||
		(rootString && CFGetTypeID(rootString) != CFStringGetTypeID()))
		return paramErr;
	CFURLRef base = rootString ? CFURLCreateWithString(NULL, rootString, NULL) : NULL;
	if (rootString && !base)
		return paramErr;
	CFURLRef relative = CFURLCreateWithString(NULL, linkString, base);
	if (base)
		CFRelease(base);
	if (!relative)
		return paramErr;
	*url = CFURLCopyAbsoluteURL(relative);
	CFRelease(relative);
	return *url ? noErr : paramErr;
}

static OSStatus resolveCString(const char* root, const char* link, CFURLRef* url)
{
	if (!link)
		return paramErr;
	CFStringRef base = root ? CFStringCreateWithCString(NULL, root, kCFStringEncodingUTF8) : NULL;
	CFStringRef path = CFStringCreateWithCString(NULL, link, kCFStringEncodingUTF8);
	OSStatus status = root && !base ? paramErr : HRUtilCreateFullCFURL(base, path, url);
	if (base)
		CFRelease(base);
	if (path)
		CFRelease(path);
	return status;
}

static OSStatus copyURLToHandle(CFURLRef url, Handle handle)
{
	if (!handle)
		return paramErr;
	CFStringRef string = CFURLGetString(url);
	CFIndex length = CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8);
	if (length < 0 || length == LONG_MAX)
		return memFullErr;
	char* bytes = malloc(length + 1);
	if (!bytes)
		return memFullErr;
	Boolean converted = CFStringGetCString(string, bytes, length + 1, kCFStringEncodingUTF8);
	// GUESS: The handle contains a C string, including the terminating NUL.
	OSStatus status = converted ? PtrToXHand(bytes, handle, strlen(bytes) + 1) : paramErr;
	free(bytes);
	return status;
}

OSStatus HRUtilCreateFullURL(const char* rootURL, const char* linkURL, Handle fullURLH)
{
	if (!fullURLH)
		return paramErr;
	CFURLRef url;
	OSStatus status = resolveCString(rootURL, linkURL, &url);
	if (status == noErr) {
		status = copyURLToHandle(url, fullURLH);
		CFRelease(url);
	}
	return status;
}

OSStatus HRUtilGetFSSpecFromURL(const char* rootURL, const char* linkURL, FSSpec* destSpec)
{
	if (!destSpec)
		return paramErr;
	CFURLRef url;
	OSStatus status = resolveCString(rootURL, linkURL, &url);
	if (status == noErr) {
		FSRef ref;
		status = CFURLGetFSRef(url, &ref) ? FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, destSpec, NULL) : fnfErr;
		CFRelease(url);
	}
	return status;
}

OSStatus HRUtilGetURLFromFSSpec(const FSSpec* fsspec, Handle urlHandle)
{
	if (!fsspec || !urlHandle)
		return paramErr;
	FSRef ref;
	OSStatus status = FSpMakeFSRef(fsspec, &ref);
	if (status != noErr)
		return status;
	CFURLRef url;
	status = HRUtilGetURLFromFSRef(&ref, &url);
	if (status == noErr) {
		status = copyURLToHandle(url, urlHandle);
		CFRelease(url);
	}
	return status;
}

OSStatus HRUtilGetFSRefFromURL(CFStringRef rootString, CFStringRef linkString, FSRef* destRef)
{
	if (!destRef)
		return paramErr;
	CFURLRef url;
	OSStatus status = HRUtilCreateFullCFURL(rootString, linkString, &url);
	if (status == noErr) {
		status = CFURLGetFSRef(url, destRef) ? noErr : fnfErr;
		CFRelease(url);
	}
	return status;
}

OSStatus HRUtilGetURLFromFSRef(const FSRef* fileRef, CFURLRef* url)
{
	if (url)
		*url = NULL;
	if (!fileRef || !url)
		return paramErr;
	FSRef ref = *fileRef;
	*url = CFURLCreateFromFSRef(NULL, &ref);
	return *url ? noErr : fnfErr;
}

#endif
