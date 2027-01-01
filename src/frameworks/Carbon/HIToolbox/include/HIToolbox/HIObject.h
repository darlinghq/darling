#ifndef _HITOOLBOX_HIOBJECT_H_
#define _HITOOLBOX_HIOBJECT_H_

#include <HIToolbox/CarbonEventsCore.h>
#include <HIServices/AXUIElement.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueControlRef* ControlRef;
typedef ControlRef ControlHandle;

typedef struct OpaqueHIObjectClassRef* HIObjectClassRef;
typedef struct OpaqueHIObjectRef* HIObjectRef;

enum {
	hiObjectClassExistsErr = -22080,
	hiObjectClassHasInstancesErr = -22081,
	hiObjectClassHasSubclassesErr = -22082,
	hiObjectClassIsAbstractErr = -22083,
};

enum {
	kEventClassHIObject = 'hiob',
	kEventParamHIObjectInstance = 'hioi',
	kEventParamHIArchive = 'hiac',
	typeHIObjectRef = 'hiob',
	kEventHIObjectConstruct = 1,
	kEventHIObjectInitialize = 2,
	kEventHIObjectDestruct = 3,
	kEventHIObjectIsEqual = 4,
	kEventHIObjectPrintDebugInfo = 5,
	kEventHIObjectEncode = 6,
};

#if !__LP64__
OSStatus HIObjectRegisterSubclass(CFStringRef inClassID, CFStringRef inBaseClassID, OptionBits inOptions,
	EventHandlerUPP inConstructProc, UInt32 inNumEvents, const EventTypeSpec* inEventList,
	void* inConstructData, HIObjectClassRef* outClassRef);
OSStatus HIObjectUnregisterClass(HIObjectClassRef inClassRef);
OSStatus HIObjectCreate(CFStringRef inClassID, EventRef inConstructData, HIObjectRef* outObject);
EventTargetRef HIObjectGetEventTarget(HIObjectRef inObject);
void HIObjectPrintDebugInfo(HIObjectRef inObject);
CFStringRef HIObjectCopyClassID(HIObjectRef inObject);
Boolean HIObjectIsOfClass(HIObjectRef inObject, CFStringRef inObjectClassID);
void* HIObjectDynamicCast(HIObjectRef inObject, CFStringRef inClassID);
OSStatus HIObjectCreateFromBundle(CFBundleRef inBundle, HIObjectRef* outObject);
Boolean HIObjectIsAccessibilityIgnored(HIObjectRef inObject);
OSStatus HIObjectSetAccessibilityIgnored(HIObjectRef inObject, Boolean inIgnored);
OSStatus HIObjectSetAuxiliaryAccessibilityAttribute(HIObjectRef inHIObject, UInt64 inIdentifier,
	CFStringRef inAttributeName, CFTypeRef inAttributeData);
OSStatus HIObjectOverrideAccessibilityContainment(HIObjectRef inHIObject, AXUIElementRef inDesiredParent,
	AXUIElementRef inDesiredWindow, AXUIElementRef inDesiredTopLevelUIElement);
Boolean HIObjectIsArchivingIgnored(HIObjectRef inObject);
OSStatus HIObjectSetArchivingIgnored(HIObjectRef inObject, Boolean inIgnored);
OSStatus HIObjectCopyCustomArchiveData(HIObjectRef inObject, CFDictionaryRef* outCustomData);
OSStatus HIObjectSetCustomArchiveData(HIObjectRef inObject, CFDictionaryRef inCustomData);
#endif

#ifdef __cplusplus
}
#endif

#endif
