// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of the private framework IMSharedUtilities that Messages imports, with the results of macOS 26.7.3.
// Build on a Mac, where it opens only in a Mac Catalyst process: clang -fno-objc-arc private_stub_messages.m
// -framework Foundation -target x86_64-apple-ios26.0-macabi -isysroot $(xcrun --show-sdk-path)

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <os/log.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/IMSharedUtilities.framework/IMSharedUtilities",
		"IMContactStore:NSObject IMFeatureFlags:NSObject IMFileTransfer:NSObject IMFocusStateManager:NSObject ",
		"IMBalloonPluginIdentifierDT IMBalloonPluginIdentifierHandwriting "
		"IMBalloonPluginIdentifierMessageExtension IMBalloonPluginIdentifierPhotos "
		"IMClientSetupContextPinnedChatIdentifiers IMClientTelemetryLogHandle IMIsRunningInScreenshotTesting "
		"IMIsSupportedUTIType IMLogHandleForCategory IMPrewarmXPCInterfaces "
		"IMServiceCapabilitySpamFilteringExtensions IMServiceNameiMessage IMServiceNameSMS "
		"IMSetEmbeddedTempDirectory IMSetImageSourceAllowableTypes IMSupportsUserNotifications " },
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
		{ "IMBalloonPluginIdentifierDT", "com.apple.DigitalTouchBalloonProvider" },
		{ "IMBalloonPluginIdentifierHandwriting", "com.apple.Handwriting.HandwritingProvider" },
		{ "IMBalloonPluginIdentifierMessageExtension", "com.apple.messages.MSMessageExtensionBalloonPlugin" },
		{ "IMClientSetupContextPinnedChatIdentifiers", "pinnedChatIdentifiers" },
		{ "IMServiceCapabilitySpamFilteringExtensions", "SpamFilteringExtensions" },
		{ "IMServiceNameSMS", "SMS" },
		{ "IMServiceNameiMessage", "iMessage" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testFunctions(void)
{
	BOOL (*supported)(NSString *) = find("IMIsSupportedUTIType");
	for (NSString *each in words("public.jpeg public.png public.heic public.tiff com.compuserve.gif org.webmproject.webp public.mpeg-4 com.apple.quicktime-movie public.vcard com.apple.coreaudio-format"))
		expect(supported(each), [each UTF8String]);
	for (NSString *each in words("public.image public.movie public.audio public.data com.adobe.pdf public.html public.svg-image public.avif com.apple.icns PUBLIC.JPEG no.such.type"))
		expect(!supported(each), [each UTF8String]);
	expect(!supported(nil) && !supported(@""), "no type");
	expect(!((BOOL (*)(void))find("IMIsRunningInScreenshotTesting"))(), "IMIsRunningInScreenshotTesting");
	expect(((BOOL (*)(void))find("IMSupportsUserNotifications"))(), "IMSupportsUserNotifications");

	os_log_t (*category)(const char *) = find("IMLogHandleForCategory");
	os_log_t one = category("Probe");
	expect(one && category("Probe") == one && category("Other") != one, "IMLogHandleForCategory");
	os_log_t (*telemetry)(void) = find("IMClientTelemetryLogHandle");
	expect(telemetry() && telemetry() == telemetry(), "IMClientTelemetryLogHandle");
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
