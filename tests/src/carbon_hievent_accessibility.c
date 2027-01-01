/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"
#include <ApplicationServices/ApplicationServices.h>
#include <unistd.h>

static void observed(AXObserverRef observer, AXUIElementRef element, CFStringRef notification, void* data)
{
	unsigned* count = data;
	UInt64 identifier = 0;
	AXUIElementGetIdentifier(element, &identifier);
	if (identifier == 42 && CFEqual(notification, CFSTR("AXValueChanged")))
		++*count;
}

int main(void)
{
	HIObjectRef object = HIApplicationGetCurrent();
	CHECK(object);
	AXUIElementRef first = AXUIElementCreateWithHIObjectAndIdentifier(object, 42);
	AXUIElementRef same = AXUIElementCreateWithHIObjectAndIdentifier(object, 42);
	AXUIElementRef second = AXUIElementCreateWithHIObjectAndIdentifier(object, UINT64_C(0xfedcba9812345678));
	CHECK(first && second && same && AXUIElementGetHIObject(first) == object);
	CHECK(CFEqual(first, same) && !CFEqual(first, second));
	UInt64 identifier = 0;
	AXUIElementGetIdentifier(second, &identifier);
	CHECK(identifier == UINT64_C(0xfedcba9812345678));
	pid_t owner = 0;
	CHECK(AXUIElementGetPid(first, &owner) == kAXErrorSuccess && owner == getpid());
	AXUIElementRef app = AXUIElementCreateApplication(getpid());
	CHECK(app && !AXUIElementGetHIObject(app));
	CFRelease(app);

	CFStringRef role = HICopyAccessibilityRoleDescription(CFSTR("AXButton"), NULL);
	CFStringRef action = HICopyAccessibilityActionDescription(CFSTR("AXPress"));
	CHECK(role && CFStringGetLength(role) && action && CFStringGetLength(action));
	CFRelease(action);
	CFRelease(role);

	AXObserverRef observer = NULL;
	CHECK(AXObserverCreate(getpid(), observed, &observer) == kAXErrorSuccess && observer);
	unsigned count = 0;
	CFStringRef notification = CFSTR("AXValueChanged");
	AXError status = AXObserverAddNotification(observer, first, notification, &count);
#if defined(DARLING)
	CHECK(status == kAXErrorSuccess);
#endif
	if (status == kAXErrorSuccess)
	{
		CHECK(AXObserverAddNotification(observer, first, notification, &count) == kAXErrorNotificationAlreadyRegistered);
		CFRunLoopSourceRef source = AXObserverGetRunLoopSource(observer);
		CFRunLoopAddSource(CFRunLoopGetCurrent(), source, kCFRunLoopDefaultMode);
		AXNotificationHIObjectNotify(notification, object, 42);
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.3, true);
		CHECK(count == 1);
		CHECK(AXObserverRemoveNotification(observer, first, notification) == kAXErrorSuccess);
		CHECK(AXObserverRemoveNotification(observer, first, notification) == kAXErrorNotificationNotRegistered);
		CFRunLoopRemoveSource(CFRunLoopGetCurrent(), source, kCFRunLoopDefaultMode);
	}
	else
		AXNotificationHIObjectNotify(notification, object, 42);
	CFRelease(observer);
	CFRelease(first);
	CFRelease(same);
	CFRelease(second);
	return 0;
}
