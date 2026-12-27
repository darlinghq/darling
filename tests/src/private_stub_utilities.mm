// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of ten small private frameworks that Migration Assistant, Audio MIDI Setup, Disk Utility and System Information import,
// with the results of macOS 26.7.3. Mobile_Obliterate and RestoreOperation could erase a Mac: never call them here.
// Build on a Mac: clang++ -std=c++17 -fno-objc-arc private_stub_utilities.mm -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/sysctl.h>
#include <unistd.h>

#ifndef FRAMEWORKS
#define FRAMEWORKS "/System/Library/PrivateFrameworks"
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "AboutSettings",
		"ASPlatformInfo:NSObject ASStorageInfo:NSObject ",
		"" },
	{ "ExpansionSlotSupport",
		"",
		"MatchPlatformName " },
	{ "FindMyDeviceUI",
		"FMDUIFMMController:NSObject ",
		"" },
	{ "MobileObliteration",
		"",
		"Mobile_Obliterate Mobile_Obliterate_IsSupported kObliterationTypeKey kObliterationMessageKey "
		"kObliterationTypeWipeAndBrick " },
	{ "Restore",
		"",
		"RestoreOperation " },
	{ "SPSupport",
		"SPDocument:NSDocument SPReporter:NSObject ",
		"" },
	{ "Seeding",
		"SDBuildInfo:NSObject ",
		"" },
	{ "SetupAssistantFramework",
		"SALauncher:NSObject ",
		"kSetupAssistantWindowDataKey kSetupAssistantWindowScreenNumberKey kSetupAssistantWindowXPositionKey "
		"kSetupAssistantWindowYPositionKey " },
	{ "apfs_boot_mount",
		"",
		"abm_get_isc_device_path abm_get_recovery_device_path " },
	{ "caulk",
		"",
		"_ZN5caulk8platform12process_nameEi " },
};
enum { frameworkCount = sizeof(frameworks) / sizeof(frameworks[0]) };

static void *handles[frameworkCount];
static int failures;

static void expect(bool right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

// Looks in the framework itself, because other libraries may have the same name.
static void *find(const char *framework, const char *name)
{
	for (int i = 0; i < frameworkCount; i++)
		if (!strcmp(frameworks[i][0], framework)) return dlsym(handles[i], name);
	return NULL;
}

static NSArray *words(const char *text)
{
	return [[[NSString stringWithUTF8String:text] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] componentsSeparatedByString:@" "];
}

static void testNames(int i)
{
	for (NSString *each in words(frameworks[i][1])) {
		if (![each length]) continue;
		NSArray *names = [each componentsSeparatedByString:@":"];
		Class found = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(found && [NSStringFromClass(class_getSuperclass(found)) isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		expect(found && ![found performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testKeys(void)
{
	const char *const names[] = { "kObliterationTypeKey", "kObliterationMessageKey", "kObliterationTypeWipeAndBrick" };
	NSString *const texts[] = { @"ObliterationType", @"ObliterationMessage", @"ObliterationTypeWipeAndBrick" };
	for (int i = 0; i < 3; i++) {
		NSString **key = (NSString **)find("MobileObliteration", names[i]);
		expect(key && [*key isEqualToString:texts[i]], names[i]);
	}
	NSMutableSet *keys = [NSMutableSet set];
	for (NSString *each in words("kSetupAssistantWindowDataKey kSetupAssistantWindowScreenNumberKey kSetupAssistantWindowXPositionKey kSetupAssistantWindowYPositionKey")) {
		NSString **key = (NSString **)find("SetupAssistantFramework", [each UTF8String]);
		if (key && [*key isKindOfClass:[NSString class]]) [keys addObject:*key];
	}
	expect([keys count] == 4, "four different keys for the window of the setup assistant");
}

static void testFunctions(void)
{
	std::string (*processName)(int) = (std::string (*)(int))find("caulk", "_ZN5caulk8platform12process_nameEi");
	std::string own = [[[NSProcessInfo processInfo] processName] UTF8String];
	expect(processName && own.size() > 16 && processName(getpid()) == own.substr(0, 16), "name of this process");
	expect(processName && processName(0) == "kernel_task" && processName(1).size() && processName(-1).empty() && processName(999999).empty(), "names of other processes");

	int (*match)(id) = (int (*)(id))find("ExpansionSlotSupport", "MatchPlatformName");
	char model[128] = "";
	size_t size = sizeof(model);
	sysctlbyname("hw.model", model, &size, NULL, 0);
	NSString *name = [NSString stringWithUTF8String:model];
	expect(match && [name length] && match(name) == 1, "own model");
	expect(match && !match(nil) && !match(@"") && !match([name lowercaseString]) && !match([name stringByAppendingString:@"x"]), "other models");

	BOOL (*supported)(void) = (BOOL (*)(void))find("MobileObliteration", "Mobile_Obliterate_IsSupported");
	expect(supported && !supported(), "erasing the computer is not supported");

#ifdef DARLING
	// A Mac may have such volumes, and the arguments are not known.
	int (*isc)(void) = (int (*)(void))find("apfs_boot_mount", "abm_get_isc_device_path"), (*recovery)(void) = (int (*)(void))find("apfs_boot_mount", "abm_get_recovery_device_path");
	expect(isc && isc() == ENOTSUP && recovery && recovery() == ENOTSUP, "no device");
#endif
}

int main(void)
{
	@autoreleasepool {
		for (int i = 0; i < frameworkCount; i++) {
			char path[1024];
			snprintf(path, sizeof(path), FRAMEWORKS "/%s.framework/%s", frameworks[i][0], frameworks[i][0]);
			handles[i] = dlopen(path, RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
			testNames(i);
		}
		testKeys();
		testFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
