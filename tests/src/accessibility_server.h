// Copyright (C) 2026 Darling developers
//
// What accessibility_server.c and accessibility_requests.c have in common: functions that answer accessibility requests
// (HIServices/AXServer.h, Darling's own), a process that does so, messages that are made by hand, and every request.
#include "../../src/frameworks/ApplicationServices/HIServices/src/AXTransport.h"
#include <ApplicationServices/ApplicationServices.h>
#include <HIServices/AXServer.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <mach-o/dyld.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static int failures;
#define CHECK(condition, ...) \
	do { if (!(condition)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static char ownPath[1024];

// --- A process that answers ---

enum { kChild = 0x100000007, kAtPosition = 1508 };
static int counter;
static CFTypeRef stored;

static CFArrayRef strings(CFStringRef first, CFStringRef second)
{
	const void *values[] = { first, second };
	return CFArrayCreate(NULL, values, 2, &kCFTypeArrayCallBacks);
}

static CFNumberRef number(int64_t value)
{
	return CFNumberCreate(NULL, kCFNumberSInt64Type, &value);
}

static AXError copyAttributeNames(AXServerToken token, CFArrayRef *names)
{
	*names = strings(CFSTR("AXRole"), CFSTR("AXChildren"));
	return kAXErrorSuccess;
}

static AXError copyAttributeValue(AXServerToken token, CFStringRef attribute, CFTypeRef *value)
{
	if (token != 0 && token != kChild && token != kAtPosition)
		return kAXErrorInvalidUIElement;
	if (CFEqual(attribute, CFSTR("token"))) {
		*value = number(token);
	} else if (CFEqual(attribute, CFSTR("AXChildren"))) {
		const void *child = AXServerCreateElement(kChild);
		*value = CFArrayCreate(NULL, &child, 1, &kCFTypeArrayCallBacks);
		CFRelease(child);
	} else if (CFEqual(attribute, CFSTR("counter"))) {
		*value = number(counter);
	} else if (CFEqual(attribute, CFSTR("stored"))) {
		*value = stored != NULL ? CFRetain(stored) : NULL;
	} else if (CFEqual(attribute, CFSTR("null"))) {
		*value = CFRetain(kCFNull);
	} else if (CFEqual(attribute, CFSTR("set"))) {
		*value = CFSetCreate(NULL, NULL, 0, &kCFTypeSetCallBacks);
	} else if (CFEqual(attribute, CFSTR("foreign"))) {
		*value = AXUIElementCreateApplication(1);
	} else if (CFEqual(attribute, CFSTR("large"))) {
		CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
		CFDataSetLength(data, 1 << 20);
		*value = data;
	} else if (CFEqual(attribute, CFSTR("too large"))) {
		CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
		CFDataSetLength(data, 5 << 20);
		*value = data;
	} else if (CFEqual(attribute, CFSTR("main thread"))) {
		*value = CFRetain(pthread_main_np() ? kCFBooleanTrue : kCFBooleanFalse);
	} else if (CFEqual(attribute, CFSTR("exit"))) {
		_exit(0);
	} else if (CFStringHasPrefix(attribute, CFSTR("echo"))) {
		*value = CFRetain(attribute);
	} else {
		return kAXErrorAttributeUnsupported;
	}
	return kAXErrorSuccess;
}

static AXError getAttributeValueCount(AXServerToken token, CFStringRef attribute, CFIndex *count)
{
	*count = 12;
	return CFEqual(attribute, CFSTR("AXChildren")) ? kAXErrorSuccess : kAXErrorIllegalArgument;
}

static AXError copyAttributeValues(AXServerToken token, CFStringRef attribute, CFIndex index, CFIndex maxValues,
	CFArrayRef *values)
{
	if (index < 0 || maxValues < 0 || maxValues > LONG_MAX - index)
		return kAXErrorFailure;
	CFNumberRef first = number(index), second = number(maxValues);
	*values = strings((CFStringRef) first, (CFStringRef) second);
	CFRelease(first);
	CFRelease(second);
	return kAXErrorSuccess;
}

static AXError isAttributeSettable(AXServerToken token, CFStringRef attribute, Boolean *settable)
{
	*settable = CFEqual(attribute, CFSTR("stored"));
	return kAXErrorSuccess;
}

static AXError setAttributeValue(AXServerToken token, CFStringRef attribute, CFTypeRef value)
{
	if (!CFEqual(attribute, CFSTR("stored")))
		return kAXErrorAttributeUnsupported;
	if (stored != NULL)
		CFRelease(stored);
	stored = CFRetain(value);
	return kAXErrorSuccess;
}

static AXError copyParameterizedAttributeNames(AXServerToken token, CFArrayRef *names)
{
	*names = strings(CFSTR("p1"), CFSTR("p2"));
	return kAXErrorSuccess;
}

static AXError copyParameterizedAttributeValue(AXServerToken token, CFStringRef attribute, CFTypeRef parameter,
	CFTypeRef *value)
{
	*value = strings(attribute, parameter);
	return kAXErrorSuccess;
}

static AXError copyActionNames(AXServerToken token, CFArrayRef *names)
{
	*names = strings(CFSTR("count"), CFSTR("restart"));
	return kAXErrorSuccess;
}

static AXError copyActionDescription(AXServerToken token, CFStringRef action, CFStringRef *description)
{
	*description = CFStringCreateWithFormat(NULL, NULL, CFSTR("does %@"), action);
	return kAXErrorSuccess;
}

static void restart(CFRunLoopTimerRef timer, void *info)
{
	char *arguments[] = { ownPath, "server", NULL };
	execv(ownPath, arguments);
}

static AXError performAction(AXServerToken token, CFStringRef action)
{
	if (CFEqual(action, CFSTR("restart"))) {
		// After the reply
		CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.1, 0, 0, 0, restart, NULL);
		CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
		return kAXErrorSuccess;
	}
	if (CFEqual(action, CFSTR("sleep"))) {
		usleep(700000);
		return kAXErrorSuccess;
	}
	if (CFEqual(action, CFSTR("run loop"))) {
		// As a menu does until it is closed
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.5, false);
		return kAXErrorSuccess;
	}
	if (!CFEqual(action, CFSTR("count")))
		return kAXErrorActionUnsupported;
	counter++;
	return kAXErrorSuccess;
}

static AXError copyElementAtPosition(AXServerToken token, float x, float y, AXUIElementRef *element)
{
	*element = AXServerCreateElement((AXServerToken) (x * 1000 + y));
	return kAXErrorSuccess;
}

static const AXServerCallbacks callbacks = {
	copyAttributeNames, copyAttributeValue, getAttributeValueCount, copyAttributeValues, isAttributeSettable,
	setAttributeValue, copyParameterizedAttributeNames, copyParameterizedAttributeValue, copyActionNames,
	copyActionDescription, performAction, copyElementAtPosition,
};

static void ready(void)
{
	write(3, "r", 1);
}

static int serve(void)
{
	if (AXServerStart(&callbacks) != kAXErrorSuccess)
		return 1;
	ready();
	CFRunLoopRun();
	return 0;
}

// --- Messages that are made by hand ---

typedef struct {
	const char *name;
	const char *bytes; // the values
	UInt32 length;
	int kind;
} TestMessage;
enum { kGood, kOtherID, kOtherVersion, kLongerThanItIs, kShorterThanItIs, kWithRight, kDestroyed, kError5, kShortMessage,
	kTooLong };
#define VALUES(bytes) bytes, sizeof(bytes) - 1
typedef union {
	AXMessage message;
	UInt8 bytes[4096];
} Buffer;

static void fill(Buffer *buffer, mach_msg_id_t id, UInt32 code, const char *values, UInt32 length)
{
	memset(buffer, 0, sizeof *buffer);
	buffer->message.header.msgh_id = id;
	buffer->message.header.msgh_size = (sizeof(AXMessage) + length + 3) & ~3;
	buffer->message.version = CFSwapInt32HostToLittle(kAXMessageVersion);
	buffer->message.code = CFSwapInt32HostToLittle(code);
	buffer->message.length = CFSwapInt32HostToLittle(length);
	memcpy(&buffer->message + 1, values, length);
}

// A message of this length with data as its last value, in memory from malloc
static AXMessage *createLong(mach_msg_id_t id, UInt32 code, const char *values, UInt32 valuesLength, UInt32 size)
{
	AXMessage *message = calloc(1, size);
	UInt8 *next = (UInt8 *) (message + 1);
	const UInt32 length = size - sizeof *message, data = CFSwapInt32HostToLittle(length - valuesLength - 5);
	message->header.msgh_id = id;
	message->header.msgh_size = size;
	message->version = CFSwapInt32HostToLittle(kAXMessageVersion);
	message->code = CFSwapInt32HostToLittle(code);
	message->length = CFSwapInt32HostToLittle(length);
	memcpy(next, values, valuesLength);
	next[valuesLength] = 'b';
	memcpy(next + valuesLength + 1, &data, 4);
	return message;
}

// --- Other processes ---

static int readyPipe[2];

static void waitUntilReady(void)
{
	char byte;
	struct pollfd end = { readyPipe[0], POLLIN };
	if (poll(&end, 1, 10000) != 1 || read(readyPipe[0], &byte, 1) != 1) {
		printf("FAIL: a process does not start\n");
		exit(1);
	}
}

static pid_t start(const char *program, const char *mode, const char *argument)
{
	char *arguments[] = { (char *) program, (char *) mode, (char *) argument, NULL };
	posix_spawn_file_actions_t actions;
	pid_t pid = 0;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, readyPipe[1], 3);
	if (posix_spawn(&pid, program, &actions, NULL, arguments, environ) != 0) {
		printf("FAIL: cannot start %s\n", program);
		exit(1);
	}
	posix_spawn_file_actions_destroy(&actions);
	waitUntilReady();
	return pid;
}

static void end(pid_t pid)
{
	kill(pid, SIGKILL);
	waitpid(pid, NULL, 0);
}

static int64_t integer(AXUIElementRef element, CFStringRef attribute)
{
	CFTypeRef value = NULL;
	int64_t result = -1;
	if (AXUIElementCopyAttributeValue(element, attribute, &value) == kAXErrorSuccess) {
		CFNumberGetValue(value, kCFNumberSInt64Type, &result);
		CFRelease(value);
	}
	return result;
}

static AXError valueError(AXUIElementRef element, CFStringRef attribute)
{
	CFTypeRef value = CFSTR("untouched");
	const AXError error = AXUIElementCopyAttributeValue(element, attribute, &value);
	if (error == kAXErrorSuccess)
		CFRelease(value);
	else
		CHECK(value == CFSTR("untouched"), "a result with error %d", (int) error);
	return error;
}

static AXUIElementRef copyChild(AXUIElementRef application)
{
	CFTypeRef children = NULL;
	AXUIElementRef child = NULL;
	if (AXUIElementCopyAttributeValue(application, CFSTR("AXChildren"), &children) == kAXErrorSuccess) {
		child = CFRetain(CFArrayGetValueAtIndex(children, 0));
		CFRelease(children);
	}
	return child;
}

static void checkStrings(const char *name, AXError error, CFTypeRef value, CFStringRef first, CFStringRef second)
{
	CFArrayRef expected = strings(first, second);
	CHECK(error == kAXErrorSuccess && value != NULL && CFEqual(value, expected), "%s: error %d", name, (int) error);
	if (error == kAXErrorSuccess && value != NULL)
		CFRelease(value);
	CFRelease(expected);
}

// Every request of AXUIElement.h, to a process that answers with the functions above
static void testRequests(pid_t pid)
{
	AXUIElementRef application = AXUIElementCreateApplication(pid), child = copyChild(application), element = NULL;
	CFArrayRef array = NULL;
	CFTypeRef value = NULL;
	CFStringRef string = NULL;
	CFIndex count = 0;
	Boolean settable = false;
	AXError error;
	pid_t childPID = 0;

	CHECK(child != NULL, "no child");
	if (child == NULL)
		return;
	AXUIElementRef again = copyChild(application);
	CHECK(AXUIElementGetPid(child, &childPID) == kAXErrorSuccess && childPID == pid, "the child has the process ID %d",
		(int) childPID);
	CHECK(again != NULL && CFEqual(child, again) && CFHash(child) == CFHash(again) && !CFEqual(child, application),
		"a wrong child the second time");
	CHECK(integer(application, CFSTR("token")) == 0 && integer(child, CFSTR("token")) == kChild,
		"requests are for another object");

	error = AXUIElementCopyAttributeNames(application, &array);
	checkStrings("AXUIElementCopyAttributeNames", error, array, CFSTR("AXRole"), CFSTR("AXChildren"));
	error = AXUIElementCopyParameterizedAttributeNames(application, &array);
	checkStrings("AXUIElementCopyParameterizedAttributeNames", error, array, CFSTR("p1"), CFSTR("p2"));
	error = AXUIElementCopyActionNames(application, &array);
	checkStrings("AXUIElementCopyActionNames", error, array, CFSTR("count"), CFSTR("restart"));
	error = AXUIElementGetAttributeValueCount(application, CFSTR("AXChildren"), &count);
	CHECK(error == kAXErrorSuccess && count == 12, "AXUIElementGetAttributeValueCount: error %d", (int) error);
	CFNumberRef five = number(5), six = number(6);
	error = AXUIElementCopyAttributeValues(application, CFSTR("AXChildren"), 5, 6, &array);
	checkStrings("AXUIElementCopyAttributeValues", error, array, (CFStringRef) five, (CFStringRef) six);
	// As many as there are: a 32-bit process has to understand that too
	error = AXUIElementCopyAttributeValues(application, CFSTR("AXChildren"), 5, LONG_MAX, &array);
	int64_t maxValues = 0;
	CHECK(error == kAXErrorSuccess && CFNumberGetValue(CFArrayGetValueAtIndex(array, 1), kCFNumberSInt64Type, &maxValues) &&
		maxValues >= INT32_MAX - 5 && maxValues <= INT32_MAX, "all values from 5: error %d, %lld", (int) error, maxValues);
	error = AXUIElementCopyParameterizedAttributeValue(application, CFSTR("p1"), five, &value);
	checkStrings("AXUIElementCopyParameterizedAttributeValue", error, value, CFSTR("p1"), (CFStringRef) five);
	error = AXUIElementCopyActionDescription(application, CFSTR("count"), &string);
	CHECK(error == kAXErrorSuccess && CFEqual(string, CFSTR("does count")), "AXUIElementCopyActionDescription: error %d",
		(int) error);
	error = AXUIElementCopyElementAtPosition(application, 1.5, 8, &element);
	CHECK(error == kAXErrorSuccess && integer(element, CFSTR("token")) == kAtPosition,
		"AXUIElementCopyElementAtPosition: error %d", (int) error);
	CHECK(AXUIElementCopyElementAtPosition(application, NAN, 0, &element) == kAXErrorIllegalArgument &&
		AXUIElementCopyElementAtPosition(application, 0, -INFINITY, &element) == kAXErrorIllegalArgument,
		"a position that is not finite");
	error = AXUIElementIsAttributeSettable(application, CFSTR("stored"), &settable);
	CHECK(error == kAXErrorSuccess && settable, "AXUIElementIsAttributeSettable: error %d", (int) error);
	error = AXUIElementIsAttributeSettable(application, CFSTR("AXRole"), &settable);
	CHECK(error == kAXErrorSuccess && !settable, "AXUIElementIsAttributeSettable: error %d", (int) error);
	error = AXUIElementPerformAction(application, CFSTR("count"));
	CHECK(error == kAXErrorSuccess && integer(application, CFSTR("counter")) == 1, "AXUIElementPerformAction: error %d",
		(int) error);

	// Values, among them an element of the process
	CHECK(valueError(application, CFSTR("stored")) == kAXErrorNoValue, "no value is no error");
	error = AXUIElementSetAttributeValue(application, CFSTR("stored"), child);
	CHECK(error == kAXErrorSuccess, "AXUIElementSetAttributeValue: error %d", (int) error);
	error = AXUIElementCopyAttributeValue(application, CFSTR("stored"), &value);
	CHECK(error == kAXErrorSuccess && CFEqual(value, child), "the element does not come back: error %d", (int) error);
	error = AXUIElementCopyAttributeValue(application, CFSTR("null"), &value);
	CHECK(error == kAXErrorSuccess && value == kCFNull, "kCFNull as a value: error %d", (int) error);
	error = AXUIElementCopyAttributeValue(application, CFSTR("large"), &value);
	CHECK(error == kAXErrorSuccess && CFDataGetLength(value) == 1 << 20, "a large value: error %d", (int) error);

	// Errors of the process
	CHECK(valueError(application, CFSTR("unknown")) == kAXErrorAttributeUnsupported, "an unknown attribute");
	CHECK(AXUIElementPerformAction(application, CFSTR("unknown")) == kAXErrorActionUnsupported, "an unknown action");

	// Several values: errors are in their places
	const void *names[] = { CFSTR("token"), CFSTR("unknown"), CFSTR("null"), CFSTR("echo") };
	CFArrayRef request = CFArrayCreate(NULL, names, 4, &kCFTypeArrayCallBacks);
	error = AXUIElementCopyMultipleAttributeValues(application, request, 0, &array);
	CHECK(error == kAXErrorSuccess && CFArrayGetCount(array) == 4, "AXUIElementCopyMultipleAttributeValues: error %d",
		(int) error);
	if (error == kAXErrorSuccess) {
		AXError unknown = 0;
		CFNumberRef zero = number(0);
		CHECK(CFEqual(CFArrayGetValueAtIndex(array, 0), zero) && CFEqual(CFArrayGetValueAtIndex(array, 3), CFSTR("echo")),
			"wrong values among several");
		AXValueGetValue(CFArrayGetValueAtIndex(array, 1), kAXValueTypeAXError, &unknown);
		CHECK(unknown == kAXErrorAttributeUnsupported && CFArrayGetValueAtIndex(array, 2) == kCFNull,
			"error %d among several values", (int) unknown);
		CFRelease(zero);
	}
	error = AXUIElementCopyMultipleAttributeValues(application, request, kAXCopyMultipleAttributeOptionStopOnError, &array);
	CHECK(error == kAXErrorAttributeUnsupported, "several values with an error: %d", (int) error);
	CFRelease(request);
	CFMutableArrayRef many = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (int i = 0; i < 256; i++)
		CFArrayAppendValue(many, CFSTR("token"));
	error = AXUIElementCopyMultipleAttributeValues(application, many, 0, &array);
	CHECK(error == kAXErrorSuccess && CFArrayGetCount(array) == 256, "256 values: error %d", (int) error);
	CFArrayAppendValue(many, CFSTR("token"));
	error = AXUIElementCopyMultipleAttributeValues(application, many, 0, &array);
	CHECK(error == kAXErrorIllegalArgument, "257 values: error %d", (int) error);
	CFRelease(many);
}
