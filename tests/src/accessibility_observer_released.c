// Copyright (C) 2026 Darling contributors
//
// The callback of an AXObserver can release the observer and what its refcon points to. It is not called again then, also
// if more notifications wait. On macOS 26.7.3 it is the same, for a process that observes itself.
// This process observes itself too, and posts with HIServices/AXServer.h, which is Darling's own.
// Prints OK, or one line per failure with a non-zero exit status.

#include <ApplicationServices/ApplicationServices.h>
#include <HIServices/AXServer.h>
#include <stdio.h>
#include <unistd.h>

static const CFStringRef kValue = CFSTR("AXValueChanged");
static int failures;

static AXError copyAttributeNames(AXServerToken token, CFArrayRef *names)
{
	*names = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	return kAXErrorSuccess;
}

static const AXServerCallbacks callbacks = { .copyAttributeNames = copyAttributeNames };

typedef struct {
	Boolean release;
	int calls;
} Context;

static void callback(AXObserverRef observer, AXUIElementRef element, CFStringRef notification, void *refcon)
{
	Context *context = refcon;
	if (++context->calls == 1 && context->release)
		CFRelease(observer);
}

static void test(AXUIElementRef element, Boolean release, int expected)
{
	Context context = { release, 0 };
	AXObserverRef observer = NULL;
	const AXError error = AXObserverCreate(getpid(), callback, &observer);
	if (error != kAXErrorSuccess || AXObserverAddNotification(observer, element, kValue, &context) != kAXErrorSuccess) {
		printf("FAIL: no observer\n");
		failures++;
		return;
	}
	CFRunLoopAddSource(CFRunLoopGetCurrent(), AXObserverGetRunLoopSource(observer), kCFRunLoopDefaultMode);
	AXServerPostNotification(element, kValue);
	AXServerPostNotification(element, kValue);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.5, false);
	if (context.calls != expected) {
		printf("FAIL: %s: %d calls, not %d\n", release ? "released in the callback" : "not released", context.calls, expected);
		failures++;
	}
	if (!release)
		CFRelease(observer);
}

int main(void)
{
	alarm(30);
	if (AXServerStart(&callbacks) != kAXErrorSuccess) {
		printf("FAIL: AXServerStart\n");
		return 1;
	}
	AXUIElementRef element = AXServerCreateElement(1);
	test(element, false, 2);
	test(element, true, 1);
	CFRelease(element);
	if (failures == 0)
		printf("OK\n");
	return failures != 0;
}
