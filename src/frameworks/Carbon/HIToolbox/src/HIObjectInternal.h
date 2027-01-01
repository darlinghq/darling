/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef HITOOLBOX_HIOBJECT_INTERNAL_H
#define HITOOLBOX_HIOBJECT_INTERNAL_H

#include <HIToolbox/HIObject.h>
#include <CoreFoundation/CFRuntime.h>
#include <stdbool.h>

#if !__LP64__
__attribute__((visibility("hidden"))) void _HIAccessibilityForgetObject(HIObjectRef object);
struct HIObjectAttributes {
	bool accessibilityIgnored;
	bool archivingIgnored;
	CFDictionaryRef customData;
};

__attribute__((visibility("hidden"))) struct HIObjectAttributes* _HIControlObjectAttributes(HIObjectRef object);
__attribute__((visibility("hidden"))) CFTypeID _HIObjectTypeID(void);
__attribute__((visibility("hidden"))) CFStringRef _HIObjectCopyRegisteredClassID(HIObjectClassRef reference);
__attribute__((visibility("hidden"))) bool _HIObjectIsManaged(HIObjectRef object);
__attribute__((visibility("hidden"))) void _HIObjectAdoptEventTarget(HIObjectRef object, EventTargetRef target);
__attribute__((visibility("hidden"))) ControlRef _HICreateObjectView(void);
__attribute__((visibility("hidden"))) void _HIFinalizeObjectView(ControlRef view);
__attribute__((visibility("hidden"))) void _HIObjectSendDestruct(HIObjectRef object);
__attribute__((visibility("hidden"))) EventTargetRef _HIExistingObjectTarget(HIObjectRef object);
#endif
#endif
