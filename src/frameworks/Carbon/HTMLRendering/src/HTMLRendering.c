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
#include <stdlib.h>

// WebKit depends on Carbon. Carbon cannot use it to create a legacy rendering reference.
OSStatus HRGetHTMLRenderingLibVersion(NumVersion*returnVers)
{
	return returnVers ? unimpErr : paramErr;
}

OSStatus HRNewReference(HRReference*hrRef, OSType rendererType, GrafPtr grafPtr)
{
	if (hrRef == NULL)
		return paramErr;
	*hrRef = NULL;
	return grafPtr && rendererType == kHRRendererHTML32Type ? unimpErr : paramErr;
}

OSStatus HRNewReferenceInWindow(HRReference*hrRef, OSType rendererType, WindowRef inWindowRef)
{
	if (hrRef == NULL)
		return paramErr;
	*hrRef = NULL;
	return inWindowRef && rendererType == kHRRendererHTML32Type ? unimpErr : paramErr;
}

OSStatus HRDisposeReference(HRReference hrRef)
{
	return hrRef ? unimpErr : paramErr;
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
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRSetWindowRef(HRReference hrRef, WindowRef windowRef)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRSetEmbeddingControl(HRReference hrRef, ControlRef controlRef)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRActivate(HRReference hrRef)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRDeactivate(HRReference hrRef)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRDraw(HRReference hrRef, RgnHandle updateRgnH)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRDrawInPort(HRReference hrRef, RgnHandle updateRgnH, CGrafPtr grafPtr)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRSetRenderingRect(HRReference hrRef, const Rect*renderingRect)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetRenderedImageSize(HRReference hrRef, Point*renderingSize)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetRenderedImageSize32(HRReference hrRef, UInt32*height, UInt32*width)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRScrollToLocation(HRReference hrRef, Point*location)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRScrollToImageLocation32(HRReference hrRef, SInt32 h, SInt32 v)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRForceQuickdraw(HRReference hrRef, Boolean forceQuickdraw)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRSetScrollbarState(HRReference hrRef, HRScrollbarState hScrollbarState, HRScrollbarState
	vScrollbarState)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRSetDrawBorder(HRReference hrRef, Boolean drawBorder)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRSetGrowboxCutout(HRReference hrRef, Boolean allowCutout)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToFile(HRReference hrRef, const FSSpec*fsspec, Boolean addToHistory, Boolean forceRefresh)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToURL(HRReference hrRef, const char*url, Boolean addToHistory, Boolean forceRefresh)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToAnchor(HRReference hrRef, const char*anchorName)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToPtr(HRReference hrRef, char*buffer, UInt32 bufferSize, Boolean addToHistory, Boolean
	forceRefresh)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToFSRef(HRReference hrRef, const FSRef*fref, Boolean addToHistory, Boolean forceRefresh)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToCFURL(HRReference hrRef, CFURLRef url, Boolean addToHistory, Boolean forceRefresh)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToAnchorCFString(HRReference hrRef, CFStringRef anchorName)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGoToData(HRReference hrRef, CFDataRef data, Boolean addToHistory, Boolean forceRefresh)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetRootURL(HRReference hrRef, Handle rootURLH)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetBaseURL(HRReference hrRef, Handle baseURLH)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetHTMLURL(HRReference hrRef, Handle HTMLURLH)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetTitle(HRReference hrRef, StringPtr title)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetHTMLFile(HRReference hrRef, FSSpec*fsspec)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetRootURLAsCFString(HRReference hrRef, CFStringRef*rootString)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetBaseURLAsCFString(HRReference hrRef, CFStringRef*baseString)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetHTMLURLAsCFURL(HRReference hrRef, CFURLRef*theURL)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetTitleAsCFString(HRReference hrRef, CFStringRef*title)
{
	return hrRef ? unimpErr : paramErr;
}

OSStatus HRGetHTMLFileAsFSRef(HRReference hrRef, FSRef*fref)
{
	return hrRef ? unimpErr : paramErr;
}

void HRRegisterWasURLVisitedUPP(HRWasURLVisitedUPP inWasURLVisitedUPP, HRReference hrRef, void*inRefCon)
{
}

void HRUnregisterWasURLVisitedUPP(HRReference hrRef)
{
}

void HRRegisterWasCFURLVisitedUPP(HRWasCFURLVisitedUPP inWasCFURLVisitedUPP, HRReference hrRef,
	void*inRefCon)
{
}

void HRUnregisterWasCFURLVisitedUPP(HRReference hrRef)
{
}

void HRRegisterNewURLUPP(HRNewURLUPP inNewURLUPP, HRReference hrRef, void*inRefCon)
{
}

void HRUnregisterNewURLUPP(HRReference hrRef)
{
}

void HRRegisterNewCFURLUPP(HRNewCFURLUPP inURLUPP, HRReference hrRef, void*inRefCon)
{
}

void HRUnregisterNewCFURLUPP(HRReference hrRef)
{
}

void HRRegisterURLToFSSpecUPP(HRURLToFSSpecUPP inURLToFSSpecUPP, HRReference hrRef, void*inRefCon)
{
}

void HRUnregisterURLToFSSpecUPP(HRReference hrRef)
{
}

void HRRegisterURLToFSRefUPP(HRURLToFSRefUPP inURLToFSRefUPP, HRReference hrRef, void*inRefCon)
{
}

void HRUnregisterURLToFSRefUPP(HRReference hrRef)
{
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
	if (!url || !linkString || CFGetTypeID(linkString) != CFStringGetTypeID() ||
		(rootString && CFGetTypeID(rootString) != CFStringGetTypeID()))
		return paramErr;
	*url = NULL;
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
	if (!fileRef || !url)
		return paramErr;
	FSRef ref = *fileRef;
	*url = CFURLCreateFromFSRef(NULL, &ref);
	return *url ? noErr : fnfErr;
}

#endif
