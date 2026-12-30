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

#ifndef _HTMLRENDERING_HTMLRENDERING_H_
#define _HTMLRENDERING_HTMLRENDERING_H_

#include <ApplicationServices/ApplicationServices.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/MacWindows.h>

#if !__LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueHRReference* HRReference;
typedef SInt16 HRScrollbarState;
typedef UInt16 URLSourceType;

enum {
	kHRRendererHTML32Type = 'ht32',
	eHRScrollbarOn = 0,
	eHRScrollbarOff = 1,
	eHRScrollbarAuto = 2,
	kHRLookingForHTMLSource = 1,
	kHRLookingForImage = 2,
	kHRLookingForEmbedded = 3,
	kHRLookingForImageMap = 4,
	kHRLookingForFrame = 5,
};

typedef Boolean (*HRWasURLVisitedProcPtr)(const char *url, void *refCon);
typedef HRWasURLVisitedProcPtr HRWasURLVisitedUPP;
typedef Boolean (*HRWasCFURLVisitedProcPtr)(CFURLRef url, void *refCon);
typedef HRWasCFURLVisitedProcPtr HRWasCFURLVisitedUPP;
typedef OSStatus (*HRNewURLProcPtr)(const char *url, const char *targetFrame, Boolean addToHistory, void
	*refCon);
typedef HRNewURLProcPtr HRNewURLUPP;
typedef OSStatus (*HRNewCFURLProcPtr)(CFURLRef url, CFStringRef targetString, Boolean addToHistory, void
	*refCon);
typedef HRNewCFURLProcPtr HRNewCFURLUPP;
typedef OSStatus (*HRURLToFSSpecProcPtr)(const char *rootURL, const char *linkURL, FSSpec *fsspec,
	URLSourceType urlSourceType, void *refCon);
typedef HRURLToFSSpecProcPtr HRURLToFSSpecUPP;
typedef OSStatus (*HRURLToFSRefProcPtr)(CFStringRef rootString, CFStringRef linkString, FSRef *fref,
	URLSourceType urlSourceType, void *refCon);
typedef HRURLToFSRefProcPtr HRURLToFSRefUPP;

OSStatus HRGetHTMLRenderingLibVersion(NumVersion *returnVers);
OSStatus HRNewReference(HRReference *hrRef, OSType rendererType, GrafPtr grafPtr);
OSStatus HRNewReferenceInWindow(HRReference *hrRef, OSType rendererType, WindowRef inWindowRef);
OSStatus HRDisposeReference(HRReference hrRef);
SInt32 HRFreeMemory(Size inBytesNeeded);
void HRScreenConfigurationChanged(void);
Boolean HRIsHREvent(const EventRecord *eventRecord);
OSStatus HRSetGrafPtr(HRReference hrRef, GrafPtr grafPtr);
OSStatus HRSetWindowRef(HRReference hrRef, WindowRef windowRef);
OSStatus HRSetEmbeddingControl(HRReference hrRef, ControlRef controlRef);
OSStatus HRActivate(HRReference hrRef);
OSStatus HRDeactivate(HRReference hrRef);
OSStatus HRDraw(HRReference hrRef, RgnHandle updateRgnH);
OSStatus HRDrawInPort(HRReference hrRef, RgnHandle updateRgnH, CGrafPtr grafPtr);
OSStatus HRSetRenderingRect(HRReference hrRef, const Rect *renderingRect);
OSStatus HRGetRenderedImageSize(HRReference hrRef, Point *renderingSize);
OSStatus HRGetRenderedImageSize32(HRReference hrRef, UInt32 *height, UInt32 *width);
OSStatus HRScrollToLocation(HRReference hrRef, Point *location);
OSStatus HRScrollToImageLocation32(HRReference hrRef, SInt32 h, SInt32 v);
OSStatus HRForceQuickdraw(HRReference hrRef, Boolean forceQuickdraw);
OSStatus HRSetScrollbarState(HRReference hrRef, HRScrollbarState hScrollbarState, HRScrollbarState
	vScrollbarState);
OSStatus HRSetDrawBorder(HRReference hrRef, Boolean drawBorder);
OSStatus HRSetGrowboxCutout(HRReference hrRef, Boolean allowCutout);
OSStatus HRGoToFile(HRReference hrRef, const FSSpec *fsspec, Boolean addToHistory, Boolean forceRefresh);
OSStatus HRGoToURL(HRReference hrRef, const char *url, Boolean addToHistory, Boolean forceRefresh);
OSStatus HRGoToAnchor(HRReference hrRef, const char *anchorName);
OSStatus HRGoToPtr(HRReference hrRef, char *buffer, UInt32 bufferSize, Boolean addToHistory, Boolean
	forceRefresh);
OSStatus HRGoToFSRef(HRReference hrRef, const FSRef *fref, Boolean addToHistory, Boolean forceRefresh);
OSStatus HRGoToCFURL(HRReference hrRef, CFURLRef url, Boolean addToHistory, Boolean forceRefresh);
OSStatus HRGoToAnchorCFString(HRReference hrRef, CFStringRef anchorName);
OSStatus HRGoToData(HRReference hrRef, CFDataRef data, Boolean addToHistory, Boolean forceRefresh);
OSStatus HRGetRootURL(HRReference hrRef, Handle rootURLH);
OSStatus HRGetBaseURL(HRReference hrRef, Handle baseURLH);
OSStatus HRGetHTMLURL(HRReference hrRef, Handle HTMLURLH);
OSStatus HRGetTitle(HRReference hrRef, StringPtr title);
OSStatus HRGetHTMLFile(HRReference hrRef, FSSpec *fsspec);
OSStatus HRGetRootURLAsCFString(HRReference hrRef, CFStringRef *rootString);
OSStatus HRGetBaseURLAsCFString(HRReference hrRef, CFStringRef *baseString);
OSStatus HRGetHTMLURLAsCFURL(HRReference hrRef, CFURLRef *theURL);
OSStatus HRGetTitleAsCFString(HRReference hrRef, CFStringRef *title);
OSStatus HRGetHTMLFileAsFSRef(HRReference hrRef, FSRef *fref);
OSStatus HRUtilCreateFullURL(const char *rootURL, const char *linkURL, Handle fullURLH);
OSStatus HRUtilGetFSSpecFromURL(const char *rootURL, const char *linkURL, FSSpec *destSpec);
OSStatus HRUtilGetURLFromFSSpec(const FSSpec *fsspec, Handle urlHandle);
OSStatus HRUtilCreateFullCFURL(CFStringRef rootString, CFStringRef linkString, CFURLRef *url);
OSStatus HRUtilGetFSRefFromURL(CFStringRef rootString, CFStringRef linkString, FSRef *destRef);
OSStatus HRUtilGetURLFromFSRef(const FSRef *fileRef, CFURLRef *url);
void HRRegisterWasURLVisitedUPP(HRWasURLVisitedUPP inWasURLVisitedUPP, HRReference hrRef, void *inRefCon);
void HRUnregisterWasURLVisitedUPP(HRReference hrRef);
void HRRegisterWasCFURLVisitedUPP(HRWasCFURLVisitedUPP inWasCFURLVisitedUPP, HRReference hrRef, void
	*inRefCon);
void HRUnregisterWasCFURLVisitedUPP(HRReference hrRef);
void HRRegisterNewURLUPP(HRNewURLUPP inNewURLUPP, HRReference hrRef, void *inRefCon);
void HRUnregisterNewURLUPP(HRReference hrRef);
void HRRegisterNewCFURLUPP(HRNewCFURLUPP inURLUPP, HRReference hrRef, void *inRefCon);
void HRUnregisterNewCFURLUPP(HRReference hrRef);
void HRRegisterURLToFSSpecUPP(HRURLToFSSpecUPP inURLToFSSpecUPP, HRReference hrRef, void *inRefCon);
void HRUnregisterURLToFSSpecUPP(HRReference hrRef);
void HRRegisterURLToFSRefUPP(HRURLToFSRefUPP inURLToFSRefUPP, HRReference hrRef, void *inRefCon);
void HRUnregisterURLToFSRefUPP(HRReference hrRef);
HRWasURLVisitedUPP NewHRWasURLVisitedUPP(HRWasURLVisitedProcPtr userRoutine);
HRWasCFURLVisitedUPP NewHRWasCFURLVisitedUPP(HRWasCFURLVisitedProcPtr userRoutine);
HRNewURLUPP NewHRNewURLUPP(HRNewURLProcPtr userRoutine);
HRNewCFURLUPP NewHRNewCFURLUPP(HRNewCFURLProcPtr userRoutine);
HRURLToFSSpecUPP NewHRURLToFSSpecUPP(HRURLToFSSpecProcPtr userRoutine);
HRURLToFSRefUPP NewHRURLToFSRefUPP(HRURLToFSRefProcPtr userRoutine);
void DisposeHRWasURLVisitedUPP(HRWasURLVisitedUPP userUPP);
void DisposeHRWasCFURLVisitedUPP(HRWasCFURLVisitedUPP userUPP);
void DisposeHRNewURLUPP(HRNewURLUPP userUPP);
void DisposeHRNewCFURLUPP(HRNewCFURLUPP userUPP);
void DisposeHRURLToFSSpecUPP(HRURLToFSSpecUPP userUPP);
void DisposeHRURLToFSRefUPP(HRURLToFSRefUPP userUPP);
Boolean InvokeHRWasURLVisitedUPP(const char *url, void *refCon, HRWasURLVisitedUPP userUPP);
Boolean InvokeHRWasCFURLVisitedUPP(CFURLRef url, void *refCon, HRWasCFURLVisitedUPP userUPP);
OSStatus InvokeHRNewURLUPP(const char *url, const char *targetFrame, Boolean addToHistory, void *refCon,
	HRNewURLUPP userUPP);
OSStatus InvokeHRNewCFURLUPP(CFURLRef url, CFStringRef targetString, Boolean addToHistory, void *refCon,
	HRNewCFURLUPP userUPP);
OSStatus InvokeHRURLToFSSpecUPP(const char *rootURL, const char *linkURL, FSSpec *fsspec, URLSourceType
	urlSourceType, void *refCon, HRURLToFSSpecUPP userUPP);
OSStatus InvokeHRURLToFSRefUPP(CFStringRef rootString, CFStringRef linkString, FSRef *fref, URLSourceType
	urlSourceType, void *refCon, HRURLToFSRefUPP userUPP);

#ifdef __cplusplus
}
#endif
#endif

#endif
