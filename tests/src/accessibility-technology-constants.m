// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Clean-room regression test for 8 Accessibility AXTechnology constants (macOS 26, arm64e).
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

static void check_const(void *handle, const char *name, const char *expected_utf8)
{
	dlerror();
	void *sym = dlsym(handle, name);
	if (!sym) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: missing symbol %s (%s)\n", name, err ? err : "not found");
		g_failures++;
		return;
	}
	static const char k_suffix[] = "/Accessibility.framework/Versions/A/Accessibility";
	Dl_info info = { 0 };
	size_t fname_len = 0;
	size_t suffix_len = sizeof(k_suffix) - 1;
	if (!dladdr(sym, &info) || !info.dli_fname ||
	    (fname_len = strlen(info.dli_fname)) < suffix_len ||
	    strcmp(info.dli_fname + fname_len - suffix_len, k_suffix) != 0) {
		fprintf(stderr, "FAIL: %s unexpected image: %s\n",
			name, info.dli_fname ? info.dli_fname : "(null)");
		g_failures++;
		return;
	}
	NSString *value = *(NSString *const *)sym;
	NSString *expected = [NSString stringWithUTF8String:expected_utf8];
	if (value == nil) {
		fprintf(stderr, "FAIL: %s is nil (expected \"%s\")\n", name, expected_utf8);
		g_failures++;
	} else if (![value isKindOfClass:[NSString class]]) {
		fprintf(stderr, "FAIL: %s is not an NSString (%s)\n", name, class_getName([value class]));
		g_failures++;
	} else if (![value isEqualToString:expected]) {
		const char *actual = [value UTF8String];
		fprintf(stderr, "FAIL: %s = \"%s\" (expected \"%s\")\n",
			name, actual ? actual : "(non-utf8)", expected_utf8);
		g_failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/Frameworks/Accessibility.framework/Versions/A/Accessibility", RTLD_NOW);
	if (!handle) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen Accessibility failed: %s\n", err ? err : "(null)");
		[pool release];
		return 1;
	}
	static const struct {
		const char *name;
		const char *value;
	} k_consts[] = {
		{ "AXTechnologyAutomation", "Automation" },
		{ "AXTechnologyFullKeyboardAccess", "FullKeyboardAccess" },
		{ "AXTechnologyHoverText", "HoverText" },
		{ "AXTechnologySpeakScreen", "SpeakScreen" },
		{ "AXTechnologySwitchControl", "SwitchControl" },
		{ "AXTechnologyVoiceControl", "VoiceControl" },
		{ "AXTechnologyVoiceOver", "VoiceOver" },
		{ "AXTechnologyZoom", "Zoom" },
	};
	for (size_t i = 0; i < sizeof(k_consts) / sizeof(k_consts[0]); i++)
		check_const(handle, k_consts[i].name, k_consts[i].value);
	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
