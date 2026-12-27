// CFLAGS: -framework CoreFoundation
//
// Settings of libAccessibility that applications read and change. Leaves the default values behind.
// Expects a user who never changed them. Also passes on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures, local, darwin;

static void check(int condition, const char *what)
{
	printf("%s: %s\n", condition ? "ok" : "FAIL", what);
	failures += !condition;
}

static void observer(CFNotificationCenterRef center, void *count, CFNotificationName name, const void *object, CFDictionaryRef info)
{
	(void)center; (void)name; (void)object; (void)info;
	++*(int *)count;
}

static void observe(CFStringRef name)
{
	CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), &local, observer, name, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterAddObserver(CFNotificationCenterGetDarwinNotifyCenter(), &darwin, observer, name, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
}

// Both notifications come, but not before the setter has returned. How often they come is not checked.
static int posted(void)
{
	int early = local;
	for (int i = 0; i < 100 && !(local && darwin); i++)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
	int result = !early && local && darwin;
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.5, false); // for more of them
	local = darwin = 0;
	return result;
}

static int silent(void)
{
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.7, false);
	return !local && !darwin;
}

static void *library;
static int get(const char *name)
{
	Boolean (*function)(void) = (Boolean (*)(void))dlsym(library, name);
	return function ? function() : -1;
}

static void set(const char *name, Boolean value)
{
	void (*function)(Boolean) = (void (*)(Boolean))dlsym(library, name);
	if (function)
		function(value);
}

int main(void)
{
	library = dlopen("/usr/lib/libAccessibility.dylib", RTLD_NOW);
	const CFStringRef *subtitles = dlsym(library, "kAXSAutomaticSubtitlesShowWhenLanguageMismatchEnabledNotification");
	const CFStringRef *application = dlsym(library, "kAXSApplicationAccessibilityEnabledNotification");
	if (!subtitles || !application) {
		puts("FAIL: a notification is missing");
		return 1;
	}
	check(CFEqual(*subtitles, CFSTR("com.apple.accessibility.automatic.subtitles.language.mismatch")), "the name of the notification");
	check(get("_AXSAccessibilityEnabled") == 0 && get("_AXSApplicationAccessibilityEnabled") == 0 && get("_AXSAutomationEnabled") == 0
		&& get("_AXSCommandAndControlEnabled") == 0, "accessibility, automation and voice control are off");
	check(get("_AXSAutomaticSubtitlesShowWhenLanguageMismatch") == 1, "subtitles for foreign languages are on");

	observe(*subtitles);
	set("_AXSSetAutomaticSubtitlesShowWhenLanguageMismatch", 0);
	check(get("_AXSAutomaticSubtitlesShowWhenLanguageMismatch") == 0, "subtitles off");
	check(posted() == 1, "a change is announced");
	set("_AXSSetAutomaticSubtitlesShowWhenLanguageMismatch", 0);
	check(silent(), "no change, no notification");
	set("_AXSSetAutomaticSubtitlesShowWhenLanguageMismatch", 1);
	check(get("_AXSAutomaticSubtitlesShowWhenLanguageMismatch") == 1 && posted() == 1, "subtitles on again");

	observe(*application);
	set("_AXSSetAutomationEnabled", 1);
	check(get("_AXSAutomationEnabled") == 1 && get("_AXSApplicationAccessibilityEnabled") == 1 && get("_AXSAccessibilityEnabled") == 1,
		"automation turns accessibility on");
	check(posted() == 1, "automation is announced");
	set("_AXSSetAutomationEnabled", 1);
	check(posted() == 1, "even if nothing changes");
	set("_AXSSetAutomationEnabled", 0);
	check(get("_AXSAutomationEnabled") == 0 && get("_AXSApplicationAccessibilityEnabled") == 0 && get("_AXSAccessibilityEnabled") == 0,
		"and off");
	check(posted() == 1, "that too");
	if (failures == 0)
		puts("PASS");
	return failures != 0;
}
