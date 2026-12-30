/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

struct Counts {
	int construct, initialize, destruct, debug;
	HIObjectRef object;
};

static OSStatus objectHandler(EventHandlerCallRef call, EventRef event, void* data)
{
	struct Counts* counts = data;

	switch (GetEventKind(event))
	{
		case kEventHIObjectConstruct:
		{
			OSStatus status = GetEventParameter(event, kEventParamHIObjectInstance, typeHIObjectRef, NULL,
				sizeof(counts->object), NULL, &counts->object);
			if (status != noErr)
				return status;
			counts->construct++;
			return SetEventParameter(event, kEventParamHIObjectInstance, typeVoidPtr, sizeof(counts), &counts);
		}
		case kEventHIObjectInitialize:
		{
			counts->initialize++;
			OSStatus status = CallNextEventHandler(call, event);
			return status == eventNotHandledErr ? noErr : status;
		}
		case kEventHIObjectDestruct:
			counts->destruct++;
			return eventNotHandledErr;
		case kEventHIObjectPrintDebugInfo:
			counts->debug++;
			return eventNotHandledErr;
		default:
			return eventNotHandledErr;
	}
}

int main(void)
{
	const EventTypeSpec events[] = {
		{ kEventClassHIObject, kEventHIObjectConstruct },
		{ kEventClassHIObject, kEventHIObjectInitialize },
		{ kEventClassHIObject, kEventHIObjectDestruct },
		{ kEventClassHIObject, kEventHIObjectPrintDebugInfo },
	};
	CFStringRef baseID = CFSTR("org.darling.test.base");
	CFStringRef leafID = CFSTR("org.darling.test.leaf");
	struct Counts base = { 0 }, leaf = { 0 };
	HIObjectClassRef baseClass = NULL, leafClass = NULL;
	EventHandlerUPP handler = NewEventHandlerUPP(objectHandler);

	CHECK(HIObjectRegisterSubclass(baseID, NULL, 0, handler, GetEventTypeCount(events), events,
		&base, &baseClass) == noErr);
	CHECK(HIObjectRegisterSubclass(leafID, baseID, 0, handler, GetEventTypeCount(events), events,
		&leaf, &leafClass) == noErr);
	CHECK(HIObjectUnregisterClass(baseClass) == hiObjectClassHasSubclassesErr);
	HIObjectRef object = NULL;
	EventRef init;
	CHECK(CreateEvent(NULL, kEventClassHIObject, kEventHIObjectInitialize, 0, 0, &init) == noErr);
	CHECK(HIObjectCreate(leafID, init, &object) == noErr && object);
	ReleaseEvent(init);
	CHECK(base.construct == 1 && leaf.construct == 1 && base.object == object && leaf.object == object);
	CHECK(base.initialize == 1 && leaf.initialize == 1);
	CHECK(HIObjectUnregisterClass(leafClass) == hiObjectClassHasInstancesErr);
	CHECK(HIObjectGetEventTarget(object));
	CHECK(HIObjectIsOfClass(object, baseID) && HIObjectIsOfClass(object, leafID));
	CHECK(!HIObjectIsOfClass(object, CFSTR("org.darling.test.unknown")));
	CHECK(HIObjectDynamicCast(object, baseID) == &base && HIObjectDynamicCast(object, leafID) == &leaf);
	CFStringRef classID = HIObjectCopyClassID(object);
	CHECK(classID && CFEqual(classID, leafID));
	CFRelease(classID);

	HIObjectPrintDebugInfo(object);
	CHECK(leaf.debug == 1);
	CHECK(HIObjectSetAccessibilityIgnored(object, true) == noErr && HIObjectIsAccessibilityIgnored(object));
	CHECK(HIObjectSetArchivingIgnored(object, true) == noErr && HIObjectIsArchivingIgnored(object));
	CHECK(HIObjectSetAccessibilityIgnored(object, false) == noErr && !HIObjectIsAccessibilityIgnored(object));
	CHECK(HIObjectSetArchivingIgnored(object, false) == noErr && !HIObjectIsArchivingIgnored(object));
	CHECK(HIObjectSetAuxiliaryAccessibilityAttribute(object, 0, CFSTR("AXTitle"), CFSTR("Title")) == noErr);
	CHECK(HIObjectOverrideAccessibilityContainment(object, NULL, NULL, NULL) == noErr);
	AXUIElementRef element = AXUIElementCreateWithHIObjectAndIdentifier(object, 0);
	CFTypeRef title = NULL;
	CHECK(element && AXUIElementCopyAttributeValue(element, CFSTR("AXTitle"), &title) == kAXErrorSuccess &&
		title && CFEqual(title, CFSTR("Title")));
	CFRelease(title);
	CFRelease(element);

	const void* key = CFSTR("key");
	const void* value = CFSTR("value");
	CFDictionaryRef data = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CHECK(data && HIObjectSetCustomArchiveData(object, data) == noErr);
	CFDictionaryRef copy = NULL;
	CHECK(HIObjectCopyCustomArchiveData(object, &copy) == noErr && CFEqual(data, copy));
	CFRelease(copy);
	CFRelease(data);

#if defined(DARLING)
	HIObjectRef fromBundle = NULL;
	CHECK(HIObjectCreateFromBundle(CFBundleGetMainBundle(), &fromBundle) != noErr && !fromBundle);
	CHECK(HIObjectSetAuxiliaryAccessibilityAttribute(NULL, 0, CFSTR("AXTitle"), CFSTR("Title")) == paramErr);
	CHECK(HIObjectOverrideAccessibilityContainment(NULL, NULL, NULL, NULL) == paramErr);
#endif
	CFRelease(object);
	CHECK(base.destruct == 1 && leaf.destruct == 1);
	CHECK(HIObjectUnregisterClass(leafClass) == noErr && HIObjectUnregisterClass(baseClass) == noErr);
	DisposeEventHandlerUPP(handler);
	return 0;
}
