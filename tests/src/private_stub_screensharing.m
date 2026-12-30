// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of the private framework ScreenSharing that Screen Sharing imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_screensharing.m -framework AppKit

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/ScreenSharing.framework/ScreenSharing",
		"RDSemaphore:NSObject SSAddress:NSObject SSAddressResolver:NSObject SSBonjourBrowser:NSObject "
		"SSCallWindowController:NSWindowController SSConnectionOptions:NSObject SSCredentials:NSObject "
		"SSCredentialsManager:NSObject SSDevicesAndContacts:NSObject SSDisplaySegmentedControl:NSSegmentedControl "
		"SSEventHelperManager:NSObject SSFileTransferWindowController:NSWindowController SSInputEvent:NSObject "
		"SSInputEventSourceCoordinator:NSObject SSKerberosCredentials:SSCredentials SSKeyboardEvent:SSInputEvent "
		"SSSessionView:NSView SSUsernameCredentials:SSCredentials SSUsernamePasswordCredentials:SSCredentials ",
		"_ardlog2_noasl ardlog_enable_extra_info ardlog_open_dlc_logfile ardlog_open_logfile "
		"ardlog_set_cutoff_level ardlog_should_oslog AskToCancelFileActiveFileTransfers gSSZoomTable "
		"kSSDeviceInfoDeviceEnclosureColor kSSDeviceInfoDeviceEnclosureRGBColor kSSDeviceInfoDeviceHousingColor "
		"kSSDeviceInfoDeviceIdentifier setupTimebase SSGetScreenSharingApplicationSupportFolder SSIsInternalBuild "
		"SSSetRFBPacketLogging TSPreferencesCopyAppValue TSPreferencesCopyValue " },
};
enum { frameworkCount = sizeof(frameworks) / sizeof(frameworks[0]) };

static void *handles[frameworkCount];
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	for (int i = 0; i < frameworkCount; i++) {
		char wanted[128];
		snprintf(wanted, sizeof(wanted), "%s ", name);
		if (strstr(frameworks[i][2], wanted)) return dlsym(handles[i], name);
	}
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
		Class class = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(class && [NSStringFromClass(class_getSuperclass(class)) isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testTexts(void)
{
	static const char *const texts[][2] = {
		{ "kSSDeviceInfoDeviceEnclosureColor", "DeviceEnclosureColor" },
		{ "kSSDeviceInfoDeviceHousingColor", "DeviceHousingColor" },
		{ "kSSDeviceInfoDeviceIdentifier", "DeviceIdentifier" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testFunctions(void)
{
	expect(!((BOOL (*)(void))find("SSIsInternalBuild"))(), "SSIsInternalBuild");
	NSString *folder = ((NSString *(*)(void))find("SSGetScreenSharingApplicationSupportFolder"))();
	expect([folder isKindOfClass:[NSString class]] && [folder isAbsolutePath], "SSGetScreenSharingApplicationSupportFolder");
	((void (*)(void))find("setupTimebase"))();
}

int main(void)
{
	@autoreleasepool {
		for (int i = 0; i < frameworkCount; i++) {
			char path[1024];
			snprintf(path, sizeof(path), ROOT "%s", frameworks[i][0]);
			handles[i] = dlopen(path, RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
			testNames(i);
		}
		// The names are only used if all names are there.
		if (!failures) testTexts();
		if (!failures) testFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
