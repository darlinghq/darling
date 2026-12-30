// Copyright (C) 2026 Darling contributors
//
// A process can have accessibility elements of the Data Browser, of HIObjects, and those of the provider that AppKit is
// (HIServices/AXServer.h, Darling's own). Another process asks for all of them, whichever of them came first.
// Prints OK, or one line per failure with a non-zero exit status.

#include <Carbon/Carbon.h>
#include <HIServices/AXServer.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static int failures;
#define CHECK(condition, ...) \
	do { if (!(condition)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// --- The process that has the elements ---

static AXUIElementRef browserElement, objectElement;

// The token 0 is the application, and 1 another element
static AXError copyAttributeValue(AXServerToken token, CFStringRef attribute, CFTypeRef *value)
{
	AXUIElementRef element = CFEqual(attribute, CFSTR("browser")) ? browserElement :
		CFEqual(attribute, CFSTR("object")) ? objectElement : NULL;
	if (CFEqual(attribute, CFSTR("AXRole")))
		*value = token == 0 ? CFSTR("AXApplication") : CFSTR("AXButton");
	else if (CFEqual(attribute, CFSTR("own")))
		*value = AXServerCreateElement(1);
	else if (element != NULL)
		*value = CFRetain(element);
	else
		return kAXErrorAttributeUnsupported;
	return kAXErrorSuccess;
}

static const AXServerCallbacks callbacks = { .copyAttributeValue = copyAttributeValue };

static AXUIElementRef createBrowserElement(void)
{
	const Rect bounds = { 60, 60, 360, 460 }, box = { 8, 8, 160, 260 };
	const DataBrowserItemID item = 1;
	WindowRef window = NULL;
	ControlRef root, browser = NULL;
	CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window);
	CreateRootControl(window, &root);
	CreateDataBrowserControl(window, &box, kDataBrowserListView, &browser);
	AddDataBrowserItems(browser, kDataBrowserNoItem, 1, &item, kDataBrowserItemNoProperty);
	const DataBrowserAccessibilityItemInfo info = { .version = 0,
		.u.v0 = { kDataBrowserNoItem, item, kDataBrowserItemNoProperty, kDataBrowserPropertyEnclosingPart } };
	return AXUIElementCreateWithDataBrowserAndItemInfo(browser, &info);
}

static int serve(const char *first)
{
	if (strcmp(first, "own") == 0)
		CHECK(AXServerStart(&callbacks) == kAXErrorSuccess, "AXServerStart, first");
	browserElement = createBrowserElement();
	CHECK(browserElement != NULL, "%s first: no element of the Data Browser", first);
	HIObjectSetAuxiliaryAccessibilityAttribute(HIApplicationGetCurrent(), 7, CFSTR("AXRole"), CFSTR("AXGroup"));
	objectElement = AXUIElementCreateWithHIObjectAndIdentifier(HIApplicationGetCurrent(), 7);
	CHECK(objectElement != NULL, "%s first: no element of an HIObject", first);
	if (strcmp(first, "own") != 0)
		CHECK(AXServerStart(&callbacks) == kAXErrorSuccess, "AXServerStart, last");
	CHECK(AXServerStart(&callbacks) == kAXErrorIllegalArgument, "AXServerStart, again");
	CHECK(AXServerStartAlternate(&callbacks, 1) == kAXErrorIllegalArgument, "a wrong token bit");
	write(3, &failures, sizeof failures);
	CFRunLoopRun();
	return 0;
}

// --- The one that asks ---

static void expectRole(const char *first, const char *what, AXUIElementRef element, CFStringRef expected)
{
	CFTypeRef role = NULL;
	const AXError error = AXUIElementCopyAttributeValue(element, CFSTR("AXRole"), &role);
	CHECK(error == kAXErrorSuccess && CFEqual(role, expected), "%s first: the role of %s: error %d", first, what, (int) error);
	if (role != NULL)
		CFRelease(role);
}

static void ask(const char *program, const char *first)
{
	const struct { const char *name; CFStringRef role; } elements[] = {
		{ "own", CFSTR("AXButton") }, { "browser", CFSTR("AXRow") }, { "object", CFSTR("AXGroup") } };
	char *arguments[] = { (char *) program, (char *) first, NULL };
	posix_spawn_file_actions_t actions;
	int ready[2], failed = 1;
	pid_t pid = 0;
	pipe(ready);
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, ready[1], 3);
	posix_spawn(&pid, program, &actions, NULL, arguments, environ);
	close(ready[1]);
	CHECK(read(ready[0], &failed, sizeof failed) == sizeof failed && failed == 0, "%s first: the process has failed", first);

	AXUIElementRef application = AXUIElementCreateApplication(pid);
	expectRole(first, "the application", application, CFSTR("AXApplication"));
	for (size_t i = 0; i < sizeof elements / sizeof *elements; i++) {
		CFStringRef name = CFStringCreateWithCString(NULL, elements[i].name, kCFStringEncodingASCII);
		CFTypeRef element = NULL;
		const AXError error = AXUIElementCopyAttributeValue(application, name, &element);
		CHECK(error == kAXErrorSuccess, "%s first: the element \"%s\": error %d", first, elements[i].name, (int) error);
		if (error == kAXErrorSuccess) {
			expectRole(first, elements[i].name, element, elements[i].role);
			CFRelease(element);
		}
		CFRelease(name);
	}
	CFRelease(application);
	close(ready[0]);
	kill(pid, SIGKILL);
	waitpid(pid, NULL, 0);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);
	if (argc > 1)
		return serve(argv[1]);
	ask(argv[0], "own");
	ask(argv[0], "browser");
	if (failures == 0)
		printf("OK\n");
	return failures != 0;
}
