#ifndef _CARBON_IB_CARBON_RUNTIME_H_
#define _CARBON_IB_CARBON_RUNTIME_H_

#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CFBase.h>
#include <HIToolbox/Menus.h>
#include <HIToolbox/MacWindows.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	kIBCarbonRuntimeCantFindNibFile = -10960,
	kIBCarbonRuntimeObjectNotOfRequestedType = -10961,
	kIBCarbonRuntimeCantFindObject = -10962
};

typedef struct OpaqueIBNibRef * IBNibRef;

#if !__LP64__
OSStatus CreateMenuBarFromNib(IBNibRef inNibRef, CFStringRef inName, Handle *outMenuBar);
#endif
OSStatus CreateMenuFromNib(IBNibRef inNibRef, CFStringRef inName, MenuRef *outMenuRef);
OSStatus CreateNibReference(CFStringRef inNibName, IBNibRef *outNibRef);
OSStatus CreateNibReferenceWithCFBundle(CFBundleRef inBundle, CFStringRef inNibName, IBNibRef *outNibRef);
OSStatus CreateWindowFromNib(IBNibRef inNibRef, CFStringRef inName, WindowRef *outWindow);

void DisposeNibReference(IBNibRef inNibRef);

OSStatus SetMenuBarFromNib(IBNibRef inNibRef, CFStringRef inName);

#ifdef __cplusplus
}
#endif

#endif // _CARBON_IB_CARBON_RUNTIME_H_
