// CFLAGS: -framework CoreFoundation -framework ApplicationServices
//
// Copyright (C) 2026 Darling developers
//
// The accessibility client functions return an AXError. kAXErrorSuccess means that the work was
// done: a result was stored, or the element or observer exists and was acted on. So a call that
// stored nothing, or that was given no element or observer, has to return one of the error codes.
// The test does not depend on whether the process is a trusted accessibility client.
// Not yet run on macOS.
// Prints OK, or one line per failure with a non-zero exit status.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <unistd.h>

// Declared here because Darling's HIServices headers do not declare the functions.
typedef struct __AXObserver *AXObserverRef;
typedef void (*AXObserverCallback)(AXObserverRef, AXUIElementRef, CFStringRef, void *);
typedef void (*AXObserverCallbackWithInfo)(AXObserverRef, AXUIElementRef, CFStringRef, CFDictionaryRef, void *);

extern AXError AXMakeProcessTrusted(CFStringRef);
extern AXUIElementRef AXUIElementCreateApplication(pid_t);
extern AXError AXUIElementCopyActionDescription(AXUIElementRef, CFStringRef, CFStringRef *);
extern AXError AXUIElementCopyActionNames(AXUIElementRef, CFArrayRef *);
extern AXError AXUIElementCopyAttributeNames(AXUIElementRef, CFArrayRef *);
extern AXError AXUIElementCopyAttributeValue(AXUIElementRef, CFStringRef, CFTypeRef *);
extern AXError AXUIElementCopyAttributeValues(AXUIElementRef, CFStringRef, CFIndex, CFIndex, CFArrayRef *);
extern AXError AXUIElementCopyElementAtPosition(AXUIElementRef, float, float, AXUIElementRef *);
extern AXError AXUIElementCopyMultipleAttributeValues(AXUIElementRef, CFArrayRef, UInt32, CFArrayRef *);
extern AXError AXUIElementCopyParameterizedAttributeNames(AXUIElementRef, CFArrayRef *);
extern AXError AXUIElementCopyParameterizedAttributeValue(AXUIElementRef, CFStringRef, CFTypeRef, CFTypeRef *);
extern AXError AXUIElementGetAttributeValueCount(AXUIElementRef, CFStringRef, CFIndex *);
extern AXError AXUIElementGetPid(AXUIElementRef, pid_t *);
extern AXError AXUIElementIsAttributeSettable(AXUIElementRef, CFStringRef, Boolean *);
extern AXError AXUIElementPerformAction(AXUIElementRef, CFStringRef);
extern AXError AXUIElementPostKeyboardEvent(AXUIElementRef, CGCharCode, CGKeyCode, Boolean);
extern AXError AXUIElementSetAttributeValue(AXUIElementRef, CFStringRef, CFTypeRef);
extern AXError AXUIElementSetMessagingTimeout(AXUIElementRef, float);
extern AXError AXObserverCreate(pid_t, AXObserverCallback, AXObserverRef *);
extern AXError AXObserverCreateWithInfoCallback(pid_t, AXObserverCallbackWithInfo, AXObserverRef *);
extern AXError AXObserverAddNotification(AXObserverRef, AXUIElementRef, CFStringRef, void *);
extern AXError AXObserverRemoveNotification(AXObserverRef, AXUIElementRef, CFStringRef);

static int failures;

// done: whether the call has something to show for a success
static void expect(const char *name, AXError error, int done)
{
	int isError = error <= kAXErrorFailure && error >= kAXErrorNotEnoughPrecision;
	if (isError || (error == kAXErrorSuccess && done))
		return;
	printf("FAIL: %s returned %d%s\n", name, (int)error, done ? "" : " without doing anything");
	failures++;
}

static void callback(AXObserverRef observer, AXUIElementRef element, CFStringRef notification, void *context)
{
}

static void callbackWithInfo(AXObserverRef observer, AXUIElementRef element, CFStringRef notification,
	CFDictionaryRef info, void *context)
{
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);

	const CFStringRef role = CFSTR("AXRole"), children = CFSTR("AXChildren"), unknown = CFSTR("AXNoSuchName");
	AXUIElementRef app = AXUIElementCreateApplication(getpid());
	AXError error;

	error = AXUIElementSetMessagingTimeout(app, 1);
	expect("AXUIElementSetMessagingTimeout", error, app != NULL);

	CFStringRef string = NULL;
	error = AXUIElementCopyActionDescription(app, CFSTR("AXPress"), &string);
	expect("AXUIElementCopyActionDescription", error, string != NULL);

	CFArrayRef array = NULL;
	error = AXUIElementCopyActionNames(app, &array);
	expect("AXUIElementCopyActionNames", error, array != NULL);

	array = NULL;
	error = AXUIElementCopyAttributeNames(app, &array);
	expect("AXUIElementCopyAttributeNames", error, array != NULL);

	array = NULL;
	error = AXUIElementCopyAttributeValues(app, children, 0, 1, &array);
	expect("AXUIElementCopyAttributeValues", error, array != NULL);

	array = NULL;
	error = AXUIElementCopyParameterizedAttributeNames(app, &array);
	expect("AXUIElementCopyParameterizedAttributeNames", error, array != NULL);

	array = NULL;
	CFArrayRef names = CFArrayCreate(NULL, (const void **)&role, 1, &kCFTypeArrayCallBacks);
	error = AXUIElementCopyMultipleAttributeValues(app, names, 0, &array);
	expect("AXUIElementCopyMultipleAttributeValues", error, array != NULL);

	CFTypeRef value = NULL;
	error = AXUIElementCopyAttributeValue(app, role, &value);
	expect("AXUIElementCopyAttributeValue", error, value != NULL);

	value = NULL;
	error = AXUIElementCopyParameterizedAttributeValue(app, unknown, role, &value);
	expect("AXUIElementCopyParameterizedAttributeValue", error, value != NULL);

	AXUIElementRef element = NULL;
	error = AXUIElementCopyElementAtPosition(app, 0, 0, &element);
	expect("AXUIElementCopyElementAtPosition", error, element != NULL);

	CFIndex count = -1;
	error = AXUIElementGetAttributeValueCount(app, children, &count);
	expect("AXUIElementGetAttributeValueCount", error, count != -1);

	pid_t pid = -1;
	error = AXUIElementGetPid(app, &pid);
	expect("AXUIElementGetPid", error, pid == getpid());

	Boolean settable = 0xaa;
	error = AXUIElementIsAttributeSettable(app, role, &settable);
	expect("AXUIElementIsAttributeSettable", error, settable != 0xaa);

	// No element has an action or an attribute of this name
	expect("AXUIElementPerformAction", AXUIElementPerformAction(app, unknown), 0);
	expect("AXUIElementSetAttributeValue", AXUIElementSetAttributeValue(app, unknown, role), 0);

	// There is no such program to make trusted
	expect("AXMakeProcessTrusted", AXMakeProcessTrusted(CFSTR("/nonexistent/program")), 0);

	// With an element this would type a key
	if (app == NULL)
		expect("AXUIElementPostKeyboardEvent", AXUIElementPostKeyboardEvent(app, 0, 0, true), 0);

	AXObserverRef observer = NULL;
	error = AXObserverCreateWithInfoCallback(getpid(), callbackWithInfo, &observer);
	expect("AXObserverCreateWithInfoCallback", error, observer != NULL);

	observer = NULL;
	error = AXObserverCreate(getpid(), callback, &observer);
	expect("AXObserverCreate", error, observer != NULL);

	const CFStringRef notification = CFSTR("AXWindowCreated");
	error = AXObserverAddNotification(observer, app, notification, NULL);
	expect("AXObserverAddNotification", error, observer != NULL && app != NULL);
	error = AXObserverRemoveNotification(observer, app, notification);
	expect("AXObserverRemoveNotification", error, observer != NULL && app != NULL);

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
