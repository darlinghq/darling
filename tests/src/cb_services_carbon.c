/* Copyright (C) 2026 Lubos Dolezel */

#include <Carbon/Carbon.h>
#include <Ink/Ink.h>
#undef NDEBUG
#include <assert.h>
#include <unistd.h>

#if !__LP64__

static void colorChanged(long data, PMColor* color)
{
	assert(data == 7);
	color->color.rgb.red = 32000;
}

static Boolean userEvent(EventRecord* event)
{
	return event->what == mouseDown;
}

static Boolean filterURL(char* url, Str255 display)
{
	return url[0] == 'h' && display[0] == 0;
}

static void nslEvent(EventRecord* event, void* context)
{
	*(UInt16*) context = event->what;
}

static void testPanels(void)
{
	PMColor color = { 0 };
	ColorChangedUPP change = NewColorChangedUPP(colorChanged);
	InvokeColorChangedUPP(7, &color, change);
	assert(color.color.rgb.red == 32000);
	DisposeColorChangedUPP(change);
	EventRecord event = { .what = mouseDown };
	UserEventUPP eventProc = NewUserEventUPP(userEvent);
	assert(InvokeUserEventUPP(&event, eventProc));
	DisposeUserEventUPP(eventProc);
	NSLURLFilterUPP filter = NewNSLURLFilterUPP(filterURL);
	NSLEventUPP notify = NewNSLEventUPP(nslEvent);
	Str255 name = { 0 };
	assert(InvokeNSLURLFilterUPP("http:", name, filter));
	UInt16 observed = 0;
	InvokeNSLEventUPP(&event, &observed, notify);
	assert(observed == mouseDown);
	NSLDialogOptions options;
	assert(NSLGetDefaultDialogOptions(&options) == noErr);
	assert(options.dialogOptionFlags == kNSLDefaultNSLDlogOptions);
#ifdef DARLING
	char* selected = NULL;
	assert(NSLStandardGetURL(&options, notify, &observed, filter, "http", &selected) == kNSLUILibraryNotAvailable);
	assert(NSLSaveURLAliasToFolder(0, "http:", "Link") == kNSLNotImplementedYet);
#endif
	assert(NSLFreeURL(NULL) == NULL);
	DisposeNSLEventUPP(notify);
	DisposeNSLURLFilterUPP(filter);
}

static void testNavigation(void)
{
	NavDialogCreationOptions options;
	assert(NavGetDefaultDialogCreationOptions(&options) == noErr);
	NavDialogRef save = NULL;
	assert(NavCreatePutFileDialog(&options, 0, 0, NULL, NULL, &save) == noErr && save);
	assert(NavDialogSetSaveFileExtensionHidden(save, true) == noErr);
	assert(NavDialogGetSaveFileExtensionHidden(save));
	assert(NavDialogSetSaveFileExtensionHidden(save, false) == noErr);
	assert(!NavDialogGetSaveFileExtensionHidden(save));
	NavDialogDispose(save);
}

static OSErr active(long data)
{
	return data == 133 ? noErr : paramErr;
}

static OSErr createEvent(AEEventClass eventClass, AEEventID eventID, const AEAddressDesc* target, short returnID,
	long transactionID, AppleEvent* result, long data)
{
	assert(data == 133);
	return AECreateAppleEvent(eventClass, eventID, target, returnID, transactionID, result);
}

static OSErr sendEvent(const AppleEvent* event, AppleEvent* reply, AESendMode mode, AESendPriority priority,
	long timeOut, AEIdleUPP idle, AEFilterUPP filter, long data)
{
	assert(event && mode == kAENoReply && data == 133);
	return errAEEventNotHandled;
}

static void testScripting(void)
{
	OSAActiveUPP activeUPP = NewOSAActiveUPP(active);
	OSACreateAppleEventUPP createUPP = NewOSACreateAppleEventUPP(createEvent);
	OSASendUPP sendUPP = NewOSASendUPP(sendEvent);
	assert(InvokeOSAActiveUPP(133, activeUPP) == noErr);
	assert(InvokeOSAActiveUPP(0, activeUPP) == paramErr);
	AppleEvent event;
	AEAddressDesc address;
	pid_t pid = getpid();
	assert(AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &address) == noErr);
	assert(InvokeOSACreateAppleEventUPP('test', 'test', &address, kAutoGenerateReturnID, kAnyTransactionID, &event,
		133, createUPP) == noErr);
	assert(InvokeOSASendUPP(&event, NULL, kAENoReply, 0, 0, NULL, NULL, 133, sendUPP) == errAEEventNotHandled);
	assert(ASSetProperty(NULL, 0, &address, 0) != noErr);
	assert(ASSetHandler(NULL, 0, &address, 0) != noErr);
	OSAID id = 0;
	assert(ASGetProperty(NULL, 0, &address, &id) != noErr);
	assert(ASGetHandler(NULL, 0, &address, &id) != noErr);
	AppleEvent terms;
	Boolean launched = false;
	assert(OSAGetAppTerminology(NULL, 0, NULL, 0, &launched, &terms) != noErr);
	assert(ASGetAppTerminology(NULL, NULL, 0, &launched, &terms) != noErr);
	AEDisposeDesc(&event);
	AEDisposeDesc(&address);
	DisposeOSAActiveUPP(activeUPP);
	DisposeOSASendUPP(sendUPP);
	DisposeOSACreateAppleEventUPP(createUPP);
}

static Boolean visited(const char* url, void* ref)
{
	return url[0] == 'f' && ref == NULL;
}
static Boolean visitedCF(CFURLRef url, void* ref) { return url && ref == NULL; }
static OSStatus newURL(const char* url, const char* target, Boolean history, void* ref) { return history ? noErr : paramErr; }
static OSStatus newCFURL(CFURLRef url, CFStringRef target, Boolean history, void* ref) { return history ? noErr : paramErr; }
static OSStatus toSpec(const char* root, const char* link, FSSpec* spec, URLSourceType type, void* ref)
{
	return type == kHRLookingForHTMLSource ? HRUtilGetFSSpecFromURL(root, link, spec) : paramErr;
}
static OSStatus toRef(CFStringRef root, CFStringRef link, FSRef* fref, URLSourceType type, void* ref)
{
	return type == kHRLookingForHTMLSource ? HRUtilGetFSRefFromURL(root, link, fref) : paramErr;
}

static void testRendering(void)
{
	CFURLRef url;
	assert(HRUtilCreateFullCFURL(CFSTR("file:///"), CFSTR("a/../"), &url) == noErr);
	CFStringRef scheme = CFURLCopyScheme(url);
	assert(scheme && CFEqual(scheme, CFSTR("file")));
	CFRelease(scheme);
	Handle handle = NewHandle(1);
	assert(HRUtilCreateFullURL("file:///", "b/../", handle) == noErr);
	assert(GetHandleSize(handle) > 1);
	FSRef ref;
	FSSpec spec;
	assert(HRUtilGetFSRefFromURL(CFSTR("file:///"), CFSTR("."), &ref) == noErr);
	assert(HRUtilGetFSSpecFromURL("file:///", ".", &spec) == noErr);
	assert(HRUtilGetURLFromFSSpec(&spec, handle) == noErr);
	CFURLRef roundTrip;
	assert(HRUtilGetURLFromFSRef(&ref, &roundTrip) == noErr);
	CFRelease(roundTrip);
	HRWasURLVisitedUPP visit = NewHRWasURLVisitedUPP(visited);
	HRWasCFURLVisitedUPP visitCF = NewHRWasCFURLVisitedUPP(visitedCF);
	HRNewURLUPP next = NewHRNewURLUPP(newURL);
	HRNewCFURLUPP nextCF = NewHRNewCFURLUPP(newCFURL);
	HRURLToFSSpecUPP specUPP = NewHRURLToFSSpecUPP(toSpec);
	HRURLToFSRefUPP refUPP = NewHRURLToFSRefUPP(toRef);
	assert(InvokeHRWasURLVisitedUPP("file:///", NULL, visit));
	assert(InvokeHRWasCFURLVisitedUPP(url, NULL, visitCF));
	assert(InvokeHRNewURLUPP("file:///", NULL, true, NULL, next) == noErr);
	assert(InvokeHRNewCFURLUPP(url, NULL, false, NULL, nextCF) == paramErr);
	assert(InvokeHRURLToFSSpecUPP("file:///", ".", &spec, kHRLookingForHTMLSource, NULL, specUPP) == noErr);
	assert(InvokeHRURLToFSRefUPP(CFSTR("file:///"), CFSTR("."), &ref, kHRLookingForHTMLSource, NULL, refUPP) == noErr);
#ifdef DARLING
	HRReference renderer = NULL;
	assert(HRNewReference(&renderer, kHRRendererHTML32Type, NULL) != noErr && !renderer);
	assert(HRNewReferenceInWindow(&renderer, kHRRendererHTML32Type, NULL) != noErr && !renderer);
	assert(HRDisposeReference(renderer) != noErr);
	NumVersion version;
	assert(HRGetHTMLRenderingLibVersion(&version) == unimpErr);
	assert(HRFreeMemory(16) == 0);
	HRScreenConfigurationChanged();
	assert(!HRIsHREvent(NULL));
	assert(HRSetGrafPtr(renderer, NULL) != noErr);
	assert(HRSetWindowRef(renderer, NULL) != noErr);
	assert(HRSetEmbeddingControl(renderer, NULL) != noErr);
	assert(HRActivate(renderer) != noErr);
	assert(HRDeactivate(renderer) != noErr);
	assert(HRDraw(renderer, NULL) != noErr);
	assert(HRDrawInPort(renderer, NULL, NULL) != noErr);
	assert(HRSetRenderingRect(renderer, NULL) != noErr);
	assert(HRGetRenderedImageSize(renderer, NULL) != noErr);
	assert(HRGetRenderedImageSize32(renderer, NULL, NULL) != noErr);
	assert(HRScrollToLocation(renderer, NULL) != noErr);
	assert(HRScrollToImageLocation32(renderer, 0, 0) != noErr);
	assert(HRForceQuickdraw(renderer, false) != noErr);
	assert(HRSetScrollbarState(renderer, eHRScrollbarOff, eHRScrollbarOff) != noErr);
	assert(HRSetDrawBorder(renderer, false) != noErr);
	assert(HRSetGrowboxCutout(renderer, false) != noErr);
	assert(HRGoToFile(renderer, &spec, false, false) != noErr);
	assert(HRGoToURL(renderer, "file:///", false, false) != noErr);
	assert(HRGoToAnchor(renderer, "a") != noErr);
	assert(HRGoToPtr(renderer, NULL, 0, false, false) != noErr);
	assert(HRGoToFSRef(renderer, &ref, false, false) != noErr);
	assert(HRGoToCFURL(renderer, url, false, false) != noErr);
	assert(HRGoToAnchorCFString(renderer, CFSTR("a")) != noErr);
	assert(HRGoToData(renderer, NULL, false, false) != noErr);
	assert(HRGetRootURL(renderer, handle) != noErr);
	assert(HRGetBaseURL(renderer, handle) != noErr);
	assert(HRGetHTMLURL(renderer, handle) != noErr);
	assert(HRGetTitle(renderer, NULL) != noErr);
	assert(HRGetHTMLFile(renderer, &spec) != noErr);
	assert(HRGetRootURLAsCFString(renderer, NULL) != noErr);
	assert(HRGetBaseURLAsCFString(renderer, NULL) != noErr);
	assert(HRGetHTMLURLAsCFURL(renderer, NULL) != noErr);
	assert(HRGetTitleAsCFString(renderer, NULL) != noErr);
	assert(HRGetHTMLFileAsFSRef(renderer, &ref) != noErr);
	HRRegisterWasURLVisitedUPP(visit, renderer, NULL);
	HRUnregisterWasURLVisitedUPP(renderer);
	HRRegisterWasCFURLVisitedUPP(visitCF, renderer, NULL);
	HRUnregisterWasCFURLVisitedUPP(renderer);
	HRRegisterNewURLUPP(next, renderer, NULL);
	HRUnregisterNewURLUPP(renderer);
	HRRegisterNewCFURLUPP(nextCF, renderer, NULL);
	HRUnregisterNewCFURLUPP(renderer);
	HRRegisterURLToFSSpecUPP(specUPP, renderer, NULL);
	HRUnregisterURLToFSSpecUPP(renderer);
	HRRegisterURLToFSRefUPP(refUPP, renderer, NULL);
	HRUnregisterURLToFSRefUPP(renderer);
#endif
	DisposeHRWasURLVisitedUPP(visit);
	DisposeHRWasCFURLVisitedUPP(visitCF);
	DisposeHRNewURLUPP(next);
	DisposeHRNewCFURLUPP(nextCF);
	DisposeHRURLToFSSpecUPP(specUPP);
	DisposeHRURLToFSRefUPP(refUPP);
	DisposeHandle(handle);
	CFRelease(url);
}

int main(void)
{
	testPanels();
	testNavigation();
	testScripting();
	testRendering();
#ifdef DARLING
	assert(InkTextInsertAlternatesInMenu(NULL, NULL, 0) == 0);
	Size size = -1;
	assert(URLGetPropertySize(NULL, "url", &size) == kURLInvalidURLReferenceError && size == -1);
#endif
	return 0;
}

#endif
