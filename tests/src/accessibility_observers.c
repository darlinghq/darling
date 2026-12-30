// Copyright (C) 2026 Darling contributors
//
// What a process that posts accessibility notifications (HIServices/AXServer.h, Darling's own) can tell and ask: user
// info, whether a notification is observed, and that an element is gone; and what an AXObserver answers and calls. The
// observed process is this program again.
// The errors of the arguments, the calls and the empty user info are those of macOS 26.7.3 for a process that observes
// itself.
// "accessibility_observers <program>" observes the other slice of this test.
// Prints OK, or one line per failure with a non-zero exit status.

#include <ApplicationServices/ApplicationServices.h>
#include <HIServices/AXServer.h>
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

static const CFStringRef kValue = CFSTR("AXValueChanged"), kDestroyed = CFSTR("AXUIElementDestroyed");

// --- The process that is observed: it has the elements 1 and 2 ---

static Boolean gone[4];

static AXError copyAttributeNames(AXServerToken token, CFArrayRef *names)
{
	*names = NULL;
	return gone[token] ? kAXErrorInvalidUIElement : kAXErrorNoValue;
}

// The attributes are "1" and "2" for the elements, and "observed"
static AXError copyAttributeValue(AXServerToken token, CFStringRef attribute, CFTypeRef *value)
{
	if (CFEqual(attribute, CFSTR("observed")))
		*value = CFRetain(AXServerIsObserved(kValue) ? kCFBooleanTrue : kCFBooleanFalse);
	else
		*value = AXServerCreateElement(CFStringGetIntValue(attribute));
	return kAXErrorSuccess;
}

// The actions are "post", "info", "unsendable" and "destroy" for the element
static AXError performAction(AXServerToken token, CFStringRef action)
{
	AXUIElementRef element = AXServerCreateElement(token), other = AXServerCreateElement(2);
	if (CFEqual(action, CFSTR("post"))) {
		AXServerPostNotification(element, kValue);
	} else if (CFEqual(action, CFSTR("info"))) {
		const void *keys[] = { CFSTR("text"), CFSTR("element") }, *values[] = { CFSTR("hello"), other };
		CFDictionaryRef info = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		AXServerPostNotificationWithUserInfo(element, kValue, info);
		CFRelease(info);
	} else if (CFEqual(action, CFSTR("unsendable"))) {
		// A set is no value of an attribute
		const void *key = CFSTR("set"), *value = CFSetCreate(NULL, NULL, 0, &kCFTypeSetCallBacks);
		CFDictionaryRef info = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		AXServerPostNotification(element, kValue);
		AXServerPostNotificationWithUserInfo(element, kValue, info);
		CFRelease(info);
		CFRelease(value);
	} else {
		gone[token] = true;
		AXServerElementDestroyed(token);
	}
	CFRelease(element);
	CFRelease(other);
	return kAXErrorSuccess;
}

static const AXServerCallbacks callbacks = { .copyAttributeNames = copyAttributeNames,
	.copyAttributeValue = copyAttributeValue, .performAction = performAction };

// --- The observer ---

static struct {
	int calls;
	AXUIElementRef element; // the last one
	CFStringRef name;
	CFDictionaryRef info;
	void *refcon;
} seen;

static void callback(AXObserverRef observer, AXUIElementRef element, CFStringRef name, CFDictionaryRef info, void *refcon)
{
	seen.calls++;
	seen.element = CFRetain(element);
	seen.name = CFRetain(name);
	seen.info = info != NULL ? CFRetain(info) : NULL;
	seen.refcon = refcon;
}

// The callback is called for the last action, that often
static void expectCalls(const char *what, int calls, AXUIElementRef element, CFStringRef name, long refcon)
{
	for (int i = 0; i < 100 && seen.calls < calls; i++)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.6, false); // to see whether there are more
	CHECK(seen.calls == calls, "%s: %d calls, not %d", what, seen.calls, calls);
	if (calls > 0 && seen.calls > 0)
		CHECK(CFEqual(seen.element, element) && CFEqual(seen.name, name) && seen.refcon == (void *) refcon,
			"%s: another element, name or refcon", what);
	seen.calls = 0;
}

static Boolean isObserved(AXUIElementRef application)
{
	CFTypeRef value = NULL;
	const AXError error = AXUIElementCopyAttributeValue(application, CFSTR("observed"), &value);
	CHECK(error == kAXErrorSuccess, "observed: error %d", (int) error);
	return value == kCFBooleanTrue;
}

static pid_t start(const char *program)
{
	char *arguments[] = { (char *) program, "server", NULL }, byte;
	posix_spawn_file_actions_t actions;
	int ready[2];
	pid_t pid = 0;
	pipe(ready);
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, ready[1], 3);
	const int error = posix_spawn(&pid, program, &actions, NULL, arguments, environ);
	close(ready[1]);
	if (error != 0 || read(ready[0], &byte, 1) != 1) {
		printf("FAIL: the process does not start\n");
		exit(1);
	}
	close(ready[0]);
	return pid;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);
	if (argc > 1 && strcmp(argv[1], "server") == 0) {
		if (AXServerStart(&callbacks) != kAXErrorSuccess || AXServerIsObserved(kValue))
			return 1;
		write(3, "r", 1);
		CFRunLoopRun();
		return 0;
	}

	const pid_t pid = start(argc > 1 ? argv[1] : argv[0]);
	AXUIElementRef application = AXUIElementCreateApplication(pid), one = NULL, two = NULL;
	AXObserverRef observer = NULL;
	AXUIElementCopyAttributeValue(application, CFSTR("1"), (CFTypeRef *) &one);
	AXUIElementCopyAttributeValue(application, CFSTR("2"), (CFTypeRef *) &two);
	AXObserverCreateWithInfoCallback(pid, callback, &observer);
	if (one == NULL || two == NULL || observer == NULL) {
		printf("FAIL: no elements or no observer\n");
		return 1;
	}
	CFRunLoopAddSource(CFRunLoopGetCurrent(), AXObserverGetRunLoopSource(observer), kCFRunLoopDefaultMode);

	// Whether it is observed
	CHECK(AXObserverAddNotification(observer, one, kDestroyed, (void *) 1) == kAXErrorSuccess, "add destroyed");
	CHECK(!isObserved(application), "observed, but it is another notification");
	CHECK(AXObserverAddNotification(observer, one, kValue, (void *) 2) == kAXErrorSuccess, "add");
	CHECK(isObserved(application), "not observed");
	CHECK(AXObserverRemoveNotification(observer, one, kValue) == kAXErrorSuccess, "remove");
	CHECK(!isObserved(application), "observed after it was removed");
	CHECK(AXObserverAddNotification(observer, one, kValue, (void *) 3) == kAXErrorSuccess, "add it again");

	// User info
	AXUIElementPerformAction(one, CFSTR("info"));
	expectCalls("with user info", 1, one, kValue, 3);
	CHECK(seen.info != NULL && CFDictionaryGetCount(seen.info) == 2 &&
		CFEqual(CFDictionaryGetValue(seen.info, CFSTR("text")), CFSTR("hello")) &&
		CFEqual(CFDictionaryGetValue(seen.info, CFSTR("element")), two), "another user info");
	AXUIElementPerformAction(one, CFSTR("post"));
	expectCalls("without user info", 1, one, kValue, 3);
	CHECK(seen.info != NULL && CFDictionaryGetCount(seen.info) == 0, "without user info: not an empty dictionary");

	// The application too: both registrations get a call, that of the application last
	CHECK(AXObserverAddNotification(observer, application, kValue, (void *) 5) == kAXErrorSuccess, "add the application");
	AXUIElementPerformAction(one, CFSTR("post"));
	expectCalls("the element and the application are observed", 2, one, kValue, 5);
	AXUIElementPerformAction(two, CFSTR("post"));
	expectCalls("only the application is observed", 1, two, kValue, 5);
	CHECK(AXObserverRemoveNotification(observer, application, kValue) == kAXErrorSuccess, "remove the application");

	// Arguments
	AXUIElementRef systemWide = AXUIElementCreateSystemWide();
	CHECK(AXObserverAddNotification(NULL, one, kValue, NULL) == kAXErrorIllegalArgument, "add: no observer");
	CHECK(AXObserverRemoveNotification(NULL, one, kValue) == kAXErrorIllegalArgument, "remove: no observer");
	CHECK(AXObserverAddNotification(observer, NULL, kValue, NULL) == kAXErrorIllegalArgument, "add: no element");
	CHECK(AXObserverAddNotification(observer, one, NULL, NULL) == kAXErrorIllegalArgument, "add: no name");
	CHECK(AXObserverAddNotification(observer, (AXUIElementRef) kValue, kValue, NULL) == kAXErrorInvalidUIElement,
		"add: a string as the element");
	CHECK(AXObserverAddNotification(observer, systemWide, kValue, NULL) == kAXErrorInvalidUIElement, "add: system-wide");
	CFRelease(systemWide);
	AXUIElementPerformAction(one, CFSTR("unsendable"));
	expectCalls("user info that cannot be sent", 2, one, kValue, 3);

	// An element that is destroyed: its observers get to know it, and nobody observes it any more
	CHECK(AXObserverAddNotification(observer, two, kDestroyed, (void *) 4) == kAXErrorSuccess, "add to the other element");
	AXUIElementPerformAction(one, CFSTR("destroy"));
	CHECK(!isObserved(application), "observed after its element was destroyed");
	expectCalls("destroyed", 1, one, kDestroyed, 1);
	CHECK(AXObserverRemoveNotification(observer, one, kValue) == kAXErrorNotificationNotRegistered,
		"registered after its element was destroyed");
	CHECK(AXObserverAddNotification(observer, one, kValue, NULL) == kAXErrorInvalidUIElement, "add to a destroyed element");
	AXUIElementPerformAction(two, CFSTR("destroy"));
	expectCalls("the last observed element is destroyed", 1, two, kDestroyed, 4);

	kill(pid, SIGKILL);
	waitpid(pid, NULL, 0);
	if (failures == 0)
		printf("OK\n");
	return failures != 0;
}
