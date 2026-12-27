// CFLAGS: -fobjc-arc -framework Foundation
// Copyright (C) 2026 Darling Developers
// Small functions and constants that Books, Find My, Freeform, Mail, Maps and Tips import. The test also passes on macOS 26.7.3.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <pwd.h>
#include <sysdir.h>
#include <unistd.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static void *symbol(const char *framework, const char *name)
{
	char path[256];
	snprintf(path, sizeof(path), "/System/Library/%s.framework/%s", framework, strrchr(framework, '/') + 1);
	void *library = dlopen(path, RTLD_NOW), *found = library ? dlsym(library, name) : NULL;
	if (!found) {
		printf("FAIL %s: %s\n", name, library ? "missing" : dlerror());
		failures++;
	}
	return found;
}

static int flag(const char *framework, const char *name)
{
	BOOL (*function)(void) = symbol(framework, name);
	return function ? function() : -1;
}

static void setGlobal(CFStringRef key, id value)
{
	CFPreferencesSetValue(key, (__bridge CFPropertyListRef)value, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	CFPreferencesSynchronize(kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
}

static void testSpringing(void)
{
	const char *framework = "PrivateFrameworks/UniversalAccess";
	double (*delay)(void) = symbol(framework, "UASystemGetSpringingDelay");
	if (!delay)
		return;
	CFStringRef enabledKey = CFSTR("com.apple.springing.enabled"), delayKey = CFSTR("com.apple.springing.delay");
	id oldEnabled = CFBridgingRelease(CFPreferencesCopyValue(enabledKey, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
	id oldDelay = CFBridgingRelease(CFPreferencesCopyValue(delayKey, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
	const struct { __unsafe_unretained id enabled, delay; BOOL isEnabled; double seconds; } rows[] = {
		{ nil, nil, YES, 0.5 }, { @NO, @0.25, NO, 0.25 }, { @YES, @0, YES, 0 }, { @YES, @-3, YES, 0 }, { @YES, @100, YES, 1 },
		{ @"NO", @"0.75", YES, 0.75 }, { @2, @"abc", YES, 0 }, { @0, @YES, NO, 0.5 }, { @0.0, @[@"1"], NO, 0.5 }, { @-1, nil, YES, 0.5 },
	};
	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
		setGlobal(enabledKey, rows[i].enabled);
		setGlobal(delayKey, rows[i].delay);
		int enabled = flag(framework, "UASystemSpringingEnabled");
		if (enabled != rows[i].isEnabled || delay() != rows[i].seconds) {
			printf("FAIL springing %zu: %d %g\n", i, enabled, delay());
			failures++;
		}
	}
	setGlobal(enabledKey, oldEnabled);
	setGlobal(delayKey, oldDelay);
	CHECK(flag(framework, "UAHeadMouseIsEnabled") == CFPreferencesGetAppBooleanValue(CFSTR("headMouseEnabled"), CFSTR("com.apple.universalaccess"), NULL));
}

typedef sysdir_search_path_enumeration_state (*Start)(sysdir_search_path_directory_t, sysdir_search_path_domain_mask_t);

static NSString *paths(Start start, int directory, unsigned int domains)
{
	NSMutableArray *found = [NSMutableArray array];
	char path[PATH_MAX];
	sysdir_search_path_enumeration_state state = start(directory, domains);
	while ((state = sysdir_get_next_search_path_enumeration(state, path)))
		[found addObject:@(path)];
	return [found componentsJoinedByString:@" "];
}

static void testDirectories(void)
{
	Start all = dlsym(RTLD_DEFAULT, "sysdir_start_search_path_enumeration_private"), public = sysdir_start_search_path_enumeration;
	CHECK(all != NULL);
	if (!all)
		return;
	NSString *home = @(getpwuid(getuid())->pw_dir);
	NSString *(^inHome)(NSString *) = ^(NSString *text) { return [text stringByReplacingOccurrencesOfString:@"~" withString:home]; };
	CHECK([paths(all, SYSDIR_DIRECTORY_LIBRARY, 0x10) isEqual:inHome(@"~/Library")]);
	CHECK([paths(all, SYSDIR_DIRECTORY_LIBRARY, 0x13) isEqual:[@"~/Library /Library " stringByAppendingString:inHome(@"~/Library")]]);
	CHECK([paths(all, SYSDIR_DIRECTORY_DOCUMENT, 0x12) isEqual:inHome(@"~/Documents")]);
	CHECK([paths(all, SYSDIR_DIRECTORY_CORESERVICE, 0x13) isEqual:@""] && [paths(all, 103, 0x10) isEqual:@""]);
	CHECK([paths(all, SYSDIR_DIRECTORY_ALL_LIBRARIES, 0x12) isEqual:[@"/Library /Developer " stringByAppendingString:inHome(@"~/Library ~/Developer")]]);
	for (int directory = 1; directory < 105; directory++) {
		CHECK([paths(all, directory, 0xf) isEqual:paths(public, directory, 0xf)]);
		CHECK([paths(public, directory, 0x1f) isEqual:paths(public, directory, 0xf)]);
	}
}

int main(void)
{
	@autoreleasepool {
		CHECK(flag("PrivateFrameworks/GraphicsServices", "GSEventIsHardwareKeyboardAttached") == NO);
		CHECK(flag("PrivateFrameworks/AssistantServices", "AFDeviceSupportsSystemAssistantExperience") == NO);
		CHECK(flag("PrivateFrameworks/AXRuntime", "AXRequestingClient") == 0);
		void (*changed)(CFStringRef, CFStringRef) = symbol("PrivateFrameworks/GraphicsServices", "GSSendAppPreferencesChanged");
		if (changed)
			changed(CFSTR("org.darlinghq.none"), CFSTR("key"));

		CFStringRef (*domain)(CFStringRef) = symbol("PrivateFrameworks/AppSupport", "CPCopySharedResourcesPreferencesDomainForDomain");
		for (NSString *name in domain ? @[@"com.apple.Maps", @"", @"a/b"] : @[])
			CHECK([CFBridgingRelease(domain((__bridge CFStringRef)name)) isEqual:[NSHomeDirectory() stringByAppendingFormat:@"/Library/Preferences/%@", name]]);

		bool (*optimized)(void *) = symbol("Frameworks/ImageIO", "CGImageSourceIsColorOptimizedForSharing");
		CHECK(optimized && !optimized(NULL));
		const int *options = symbol("PrivateFrameworks/DataDetectorsCore", "DDScannerCopyResultsOptionsForActiveUse");
		CHECK(options && *options == 0x601);
		NSString *const __unsafe_unretained *url = (NSString *const __unsafe_unretained *)symbol("Frameworks/WebKit", "WebURLPboardType");
		NSString *const __unsafe_unretained *name = (NSString *const __unsafe_unretained *)symbol("Frameworks/WebKit", "WebURLNamePboardType");
		CHECK(url && [*url isEqual:@"public.url"] && name && [*name isEqual:@"public.url-name"]);
		testSpringing();
		testDirectories();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
