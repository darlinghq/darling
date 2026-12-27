// CFLAGS: -framework CoreFoundation -framework ApplicationServices
//
// Copyright (C) 2026 Darling developers
//
// AXUIElement: creation, identity, process id, timeout, and the errors for arguments and for
// processes that cannot answer. It asks no other program for anything, so it needs no permission.
// Passes on macOS 26.7.3 (arm64).
// Prints OK, or one line per failure with a non-zero exit status.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void checkDescription(AXUIElementRef element, const char *format, int pid)
{
	char text[200] = "", expected[200];
	CFStringRef description = CFCopyDescription(element);
	CFStringGetCString(description, text, sizeof text, kCFStringEncodingUTF8);
	CFRelease(description);
	snprintf(expected, sizeof expected, format, element, pid);
	if (strcmp(text, expected) != 0) {
		printf("FAIL: description %s instead of %s\n", text, expected);
		failures++;
	}
}

static void checkError(const char *who, const char *call, AXError error, AXError expected)
{
	if (error == expected)
		return;
	printf("FAIL: %s, %s: %d instead of %d\n", who, call, (int)error, (int)expected);
	failures++;
}

// Every request to the element gives the error, and a missing argument is reported before that
static void checkRequests(const char *who, AXUIElementRef e, AXError expected)
{
	const CFStringRef role = CFSTR("AXRole"), unknown = CFSTR("AXNoSuchName");
	CFArrayRef names = CFArrayCreate(NULL, (const void **)&role, 1, &kCFTypeArrayCallBacks);
	CFArrayRef noNames = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	const AXError illegal = kAXErrorIllegalArgument;
	CFArrayRef array;
	CFTypeRef value;
	CFStringRef string;
	CFIndex count;
	Boolean settable;
	AXUIElementRef at;

#define EXPECT(call, error) checkError(who, #call, AXUIElement##call, error)
	EXPECT(CopyAttributeNames(e, &array), expected);
	EXPECT(CopyAttributeNames(e, NULL), illegal);
	EXPECT(CopyAttributeValue(e, role, &value), expected);
	EXPECT(CopyAttributeValue(e, NULL, &value), illegal);
	EXPECT(CopyAttributeValue(e, role, NULL), illegal);
	EXPECT(GetAttributeValueCount(e, role, &count), expected);
	EXPECT(GetAttributeValueCount(e, NULL, &count), illegal);
	EXPECT(GetAttributeValueCount(e, role, NULL), illegal);
	EXPECT(CopyAttributeValues(e, role, 0, 1, &array), expected);
	EXPECT(CopyAttributeValues(e, NULL, 0, 1, &array), illegal);
	EXPECT(CopyAttributeValues(e, role, -1, 1, &array), illegal);
	EXPECT(CopyAttributeValues(e, role, 0, -1, &array), illegal);
	EXPECT(CopyAttributeValues(e, role, 0, 1, NULL), illegal);
	EXPECT(CopyMultipleAttributeValues(e, names, 0, &array), expected);
	EXPECT(CopyMultipleAttributeValues(e, names, kAXCopyMultipleAttributeOptionStopOnError, &array), expected);
	EXPECT(CopyMultipleAttributeValues(e, NULL, 0, &array), illegal);
	EXPECT(CopyMultipleAttributeValues(e, noNames, 0, &array), illegal);
	EXPECT(CopyMultipleAttributeValues(e, names, 0, NULL), illegal);
	EXPECT(IsAttributeSettable(e, role, &settable), expected);
	EXPECT(IsAttributeSettable(e, NULL, &settable), illegal);
	EXPECT(IsAttributeSettable(e, role, NULL), illegal);
	EXPECT(SetAttributeValue(e, unknown, role), expected);
	EXPECT(SetAttributeValue(e, NULL, role), illegal);
	EXPECT(SetAttributeValue(e, unknown, NULL), illegal);
	EXPECT(CopyParameterizedAttributeNames(e, &array), expected);
	EXPECT(CopyParameterizedAttributeNames(e, NULL), illegal);
	EXPECT(CopyParameterizedAttributeValue(e, unknown, role, &value), expected);
	EXPECT(CopyParameterizedAttributeValue(e, NULL, role, &value), illegal);
	EXPECT(CopyParameterizedAttributeValue(e, unknown, NULL, &value), illegal);
	EXPECT(CopyParameterizedAttributeValue(e, unknown, role, NULL), illegal);
	EXPECT(CopyActionNames(e, &array), expected);
	EXPECT(CopyActionNames(e, NULL), illegal);
	EXPECT(CopyActionDescription(e, unknown, &string), expected);
	EXPECT(CopyActionDescription(e, NULL, &string), illegal);
	EXPECT(CopyActionDescription(e, unknown, NULL), illegal);
	EXPECT(PerformAction(e, unknown), expected);
	EXPECT(PerformAction(e, NULL), illegal);
	EXPECT(CopyElementAtPosition(e, 0, 0, &at), expected);
	EXPECT(CopyElementAtPosition(e, 0, 0, NULL), illegal);
	CFRelease(names);
	CFRelease(noNames);
}

int main(void)
{
	const pid_t none = 999999; // not running
	AXUIElementRef self = AXUIElementCreateApplication(getpid()), self2 = AXUIElementCreateApplication(getpid());
	AXUIElementRef other = AXUIElementCreateApplication(none), zero = AXUIElementCreateApplication(0);
	AXUIElementRef negative = AXUIElementCreateApplication(-1);
	AXUIElementRef system = AXUIElementCreateSystemWide(), system2 = AXUIElementCreateSystemWide();
	AXUIElementRef string = (AXUIElementRef)CFSTR("string");
	pid_t pid = -9;

	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);
	CHECK(self && self2 && other && zero && negative && system && system2);
	if (failures)
		return 1;

	CFStringRef name = CFCopyTypeIDDescription(AXUIElementGetTypeID());
	CHECK(name != NULL && CFEqual(name, CFSTR("AXUIElement")));
	CHECK(CFGetTypeID(self) == AXUIElementGetTypeID() && CFGetTypeID(system) == AXUIElementGetTypeID());
	checkDescription(self, "<AXUIElement Application %p> {pid=%d}", getpid());
	checkDescription(system, "<AXUIElement System Wide %p>", 0);

	CHECK(self != self2 && CFEqual(self, self2) && CFHash(self) == CFHash(self2));
	CHECK(system != system2 && CFEqual(system, system2) && CFHash(system) == CFHash(system2));
	CHECK(!CFEqual(self, other) && !CFEqual(self, system));
	CHECK(!CFEqual(zero, system) && !CFEqual(negative, system));

	CHECK(AXUIElementGetPid(self, &pid) == kAXErrorSuccess && pid == getpid());
	CHECK(AXUIElementGetPid(other, &pid) == kAXErrorSuccess && pid == none);
	CHECK(AXUIElementGetPid(system, &pid) == kAXErrorInvalidUIElement);
	CHECK(AXUIElementGetPid(zero, &pid) == kAXErrorInvalidUIElement);
	CHECK(AXUIElementGetPid(negative, &pid) == kAXErrorInvalidUIElement);
	CHECK(AXUIElementGetPid(string, &pid) == kAXErrorInvalidUIElement);
	CHECK(AXUIElementGetPid(NULL, &pid) == kAXErrorIllegalArgument);
	CHECK(AXUIElementGetPid(self, NULL) == kAXErrorIllegalArgument);

	CHECK(AXUIElementSetMessagingTimeout(self, 1.5) == kAXErrorSuccess);
	CHECK(CFEqual(self, self2) && CFHash(self) == CFHash(self2));
	CHECK(AXUIElementSetMessagingTimeout(self, 0) == kAXErrorSuccess);
	CHECK(AXUIElementSetMessagingTimeout(self, -1) == kAXErrorIllegalArgument);
	CHECK(AXUIElementSetMessagingTimeout(system, 2) == kAXErrorSuccess);
	CHECK(AXUIElementSetMessagingTimeout(system, 0) == kAXErrorSuccess);
	CHECK(AXUIElementSetMessagingTimeout(system, -1) == kAXErrorIllegalArgument);
	CHECK(AXUIElementSetMessagingTimeout(string, 1) == kAXErrorInvalidUIElement);
	CHECK(AXUIElementSetMessagingTimeout(NULL, 1) == kAXErrorIllegalArgument);

	// This process has no NSApplication, so it does not support the accessibility API
	checkRequests("this process", self, kAXErrorNotImplemented);
	checkRequests("no such process", other, kAXErrorCannotComplete);
	checkRequests("process 0", zero, kAXErrorInvalidUIElement);
	checkRequests("process -1", negative, kAXErrorInvalidUIElement);
	checkRequests("not an element", string, kAXErrorInvalidUIElement);
	checkRequests("NULL", NULL, kAXErrorIllegalArgument);

	// macOS answers this one; without an answer it has to be an error
	CFTypeRef role = NULL;
	AXError error = AXUIElementCopyAttributeValue(system, CFSTR("AXRole"), &role);
	CHECK((error == kAXErrorSuccess) == (role != NULL));

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
