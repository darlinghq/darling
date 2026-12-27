// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of a private framework that Phone and FaceTime import, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_callhistory.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/CallHistory.framework/CallHistory",
		"CHHandle:NSObject CHRecentCall:NSObject CHManager:CHSynchronizedLoggable ",
		"kCHCallOccurrenceCallStatusKey kCHCallOccurrenceCallTypeKey kCHCallOccurrenceDataUsageKey "
		"kCHCallOccurrenceDateKey kCHCallOccurrenceDurationKey kCHCallOccurrenceEmergencyImagesCountKey "
		"kCHCallOccurrenceEmergencyVideosCountKey kCHCallOccurrenceUniqueIdKey "
		"kCHCallOccurrenceVerificationStatusKey kCHCoalescingStrategyCollapseIfEqual kCHCoalescingStrategyRecents "
		"kCHServiceProviderFaceTime kCHServiceProviderTelephony kCHCallStatusUnknown "
		"kCHCallStatusConnectedIncoming kCHCallStatusConnectedOutgoing kCHCallStatusAnsweredElsewhere "
		"kCHCallStatusConnected kCHCallStatusMissed kCHCallStatusCancelled kCHCallTypeUnknown kCHCallTypeTelephony "
		"kCHCallTypeFaceTimeVideo kCHCallTypeFaceTimeAudio CHCallScreenSharingTypeScreenShareOrRemoteControl " },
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

static void testConstants(void)
{
	static const char *const texts[][2] = {
		{ "kCHCallOccurrenceCallStatusKey", "kCHCallOccurrenceCallStatusKey" },
		{ "kCHCallOccurrenceCallTypeKey", "kCHCallOccurrenceCallTypeKey" },
		{ "kCHCallOccurrenceDataUsageKey", "kCHCallOccurrenceDataUsageKey" },
		{ "kCHCallOccurrenceDateKey", "kCHCallOccurrenceDateKey" },
		{ "kCHCallOccurrenceDurationKey", "kCHCallOccurrenceDurationKey" },
		{ "kCHCallOccurrenceEmergencyImagesCountKey", "kCHCallOccurrenceEmergencyImagesCountKey" },
		{ "kCHCallOccurrenceEmergencyVideosCountKey", "kCHCallOccurrenceEmergencyVideosCountKey" },
		{ "kCHCallOccurrenceUniqueIdKey", "kCHCallOccurrenceUniqueIdKey" },
		{ "kCHCallOccurrenceVerificationStatusKey", "kCHCallOccurrenceVerificationStatusKey" },
		{ "kCHCoalescingStrategyCollapseIfEqual", "kCHCoalescingStrategyCollapseIfEqual" },
		{ "kCHCoalescingStrategyRecents", "kCHCoalescingStrategyRecents" },
		{ "kCHServiceProviderFaceTime", "com.apple.FaceTime" },
		{ "kCHServiceProviderTelephony", "com.apple.Telephony" },
	};
	for (int i = 0; i < 13; i++) {
		NSString **text = find(texts[i][0]);
		expect(text && [*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
	static const struct { const char *name; int32_t value; } numbers[] = {
		{ "kCHCallStatusUnknown", 0 },
		{ "kCHCallStatusConnectedIncoming", 1 },
		{ "kCHCallStatusConnectedOutgoing", 2 },
		{ "kCHCallStatusAnsweredElsewhere", 4 },
		{ "kCHCallStatusConnected", 7 },
		{ "kCHCallStatusMissed", 8 },
		{ "kCHCallStatusCancelled", 16 },
		{ "kCHCallTypeUnknown", INT32_MIN },
		{ "kCHCallTypeTelephony", 7 },
		{ "kCHCallTypeFaceTimeVideo", 8 },
		{ "kCHCallTypeFaceTimeAudio", 16 },
	};
	for (int i = 0; i < 11; i++) {
		const int32_t *number = find(numbers[i].name);
		expect(number && *number == numbers[i].value, numbers[i].name);
	}
	const NSInteger *type = find("CHCallScreenSharingTypeScreenShareOrRemoteControl");
	expect(type && *type == 3, "type of screen sharing");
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
		testConstants();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
