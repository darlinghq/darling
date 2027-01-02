#ifndef __AppleEvents_H__
#define __AppleEvents_H__

#include <AE/AEDataModel.h>
#include <CoreFoundation/CFRunLoop.h>
#include <CoreFoundation/CFStream.h>
#include <CoreFoundation/CFURL.h>
#include <os/availability.h>

enum : AEEventID {
kAEOpenApplication = 'oapp',
kAEReopenApplication = 'rapp',
kAEOpenDocuments = 'odoc',
kAEPrintDocuments = 'pdoc',
kAEOpenContents = 'ocon',
kAEQuitApplication = 'quit',
kAEAnswer = 'ansr',
kAEApplicationDied = 'obit',
kAEShowPreferences = 'pref',
};

enum : DescType {
    kCoreEventClass = 'aevt',
    kInternetEventClass = 'GURL',
};

enum : AEEventID {
    kAEGetURL = 'GURL',
};

#ifdef __cplusplus
extern "C" {
#endif

OSErr AEInstallEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerUPP handler, SRefCon handlerRefcon, Boolean isSysHandler);
OSErr AERemoveEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerUPP handler, Boolean isSysHandler);
OSErr AEGetEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerUPP *handler, SRefCon *handlerRefcon, Boolean isSysHandler);

typedef struct AERemoteProcessResolver *AERemoteProcessResolverRef;
typedef void (*AERemoteProcessResolverCallback)(AERemoteProcessResolverRef ref, void *info);

#if !__LP64__
#pragma pack(push, 2)
#endif
typedef struct AERemoteProcessResolverContext {
	CFIndex version;
	void *info;
	CFAllocatorRetainCallBack retain;
	CFAllocatorReleaseCallBack release;
	CFAllocatorCopyDescriptionCallBack copyDescription;
} AERemoteProcessResolverContext;
#if !__LP64__
#pragma pack(pop)
#endif

AERemoteProcessResolverRef AECreateRemoteProcessResolver(CFAllocatorRef allocator, CFURLRef url)
	__OSX_AVAILABLE_STARTING(__MAC_10_3, __IPHONE_NA);
void AEDisposeRemoteProcessResolver(AERemoteProcessResolverRef ref)
	__OSX_AVAILABLE_STARTING(__MAC_10_3, __IPHONE_NA);
CFArrayRef AERemoteProcessResolverGetProcesses(AERemoteProcessResolverRef ref, CFStreamError *outError)
	__OSX_AVAILABLE_STARTING(__MAC_10_3, __IPHONE_NA);
void AERemoteProcessResolverScheduleWithRunLoop(AERemoteProcessResolverRef ref, CFRunLoopRef runLoop,
	CFStringRef runLoopMode, AERemoteProcessResolverCallback callback, const AERemoteProcessResolverContext *ctx)
	__OSX_AVAILABLE_STARTING(__MAC_10_3, __IPHONE_NA);

OSStatus AEDeterminePermissionToAutomateTarget(const AEAddressDesc *target, AEEventClass theAEEventClass, AEEventID theAEEventID, Boolean askUserIfNeeded) API_AVAILABLE(macos(10.14));

#ifdef __cplusplus
}
#endif

#endif
