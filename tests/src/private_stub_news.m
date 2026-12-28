// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of three private frameworks that News imports, with the results of
// macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_news.m -framework Foundation
// NewsServicesInternal opens only in a Mac Catalyst process, so add -target x86_64-apple-ios26.0-macabi and the SDK.

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <sys/sysctl.h>
#include <unistd.h>

#ifndef ROOT
#define ROOT ""
#endif

@interface PBMessage : NSObject
- (id)initWithData:(NSData *)data;
@end

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/NewsFoundation.framework/NewsFoundation",
		"NFLazy:NSObject NFPromise:NSObject NFUnfairLock:NSObject ",
		"NFDeviceHasExtendedColorDisplay NFDevicePlatform NFInternalBuild zalgo " },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/NewsServicesInternal.framework/NewsServicesInternal",
		"NSSArticleInternal:NSObject NSSArticleViewControllerInternal:UIViewController "
		"NSSUserDefaultsDataDestructionItem:NSObject ",
		"NSSHTTPSURLScheme NSSHTTPURLScheme NSSNewsForYouPathComponent NSSNewsHistoryComponent "
		"NSSNewsNotificationsPathComponent NSSNewsSavedComponent NSSNewsTagWidgetBundleID NSSNewsTagWidgetKind "
		"NSSNewsTodayWidgetBundleID NSSNewsTodayWidgetKind NSSOpenedFromPathComponent NSSSectionPathComponent "
		"NSSSecurityApplicationGroupIdentifier NSSSpotlightFeedDomainIdentifier NSSNewsFavoritePickerComponent "
		"NSSNewsWidgetNewsModeCampaignID NSSNotificationAttachmentPublisherLogoCompactKey "
		"NSSNotificationAttachmentPublisherLogoKey NSSNotificationAttachmentThumbnailKey NSSSafariSearchCampaignID "
		"NSSSpotlightArticleDomainIdentifier NSSDestroyUserDefaultsDataWithItems " },
	{ "/System/Library/PrivateFrameworks/NewsTransport.framework/NewsTransport",
		"NTPBBundleIDMapping:PBCodable NTPBPersonalizationWhitelist:PBCodable "
		"NTPBPublisherFavorabilityScores:PBCodable NTPBURLMapping:PBCodable NTPBWidgetEngagement:PBCodable ",
		"" },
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
		// Except for the lock the classes are stubs here: a message that nobody implements gives nil.
		expect(class && ([[names objectAtIndex:0] isEqualToString:@"NFUnfairLock"] || ![class performSelector:@selector(darlingTestMessage)]), [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testTexts(void)
{
	static const char *const texts[][2] = {
		{ "NSSHTTPSURLScheme", "https" },
		{ "NSSHTTPURLScheme", "http" },
		{ "NSSNewsForYouPathComponent", "foryou" },
		{ "NSSNewsHistoryComponent", "history" },
		{ "NSSNewsNotificationsPathComponent", "notifications" },
		{ "NSSNewsSavedComponent", "saved" },
		{ "NSSNewsTagWidgetBundleID", "com.apple.news.tag" },
		{ "NSSNewsTagWidgetKind", "topic" },
		{ "NSSNewsTodayWidgetBundleID", "com.apple.news.widget" },
		{ "NSSNewsTodayWidgetKind", "today" },
		{ "NSSOpenedFromPathComponent", "openedFrom" },
		{ "NSSSectionPathComponent", "section" },
		{ "NSSSecurityApplicationGroupIdentifier", "group.com.apple.news" },
		{ "NSSSpotlightFeedDomainIdentifier", "com.apple.news.feed" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testFunctions(void)
{
	NSString *(*platform)(void) = find("NFDevicePlatform");
	char machine[64] = "";
	size_t size = sizeof(machine) - 1;
	sysctlbyname("hw.machine", machine, &size, NULL, 0);
	expect([platform() isEqualToString:[NSString stringWithUTF8String:machine]] && platform() == platform(), "NFDevicePlatform");
	expect(!((BOOL (*)(void))find("NFInternalBuild"))(), "NFInternalBuild");

	dispatch_queue_t (*zalgo)(void) = find("zalgo");
	__block int running = 0, most = 0, done = 0;
	dispatch_group_t group = dispatch_group_create();
	for (int i = 0; i < 20; i++) dispatch_group_async(group, zalgo(), ^{
		int now = __sync_add_and_fetch(&running, 1);
		if (now > most) most = now;
		usleep(1000);
		__sync_sub_and_fetch(&running, 1);
		done++;
	});
	expect(!dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC)) && done == 20 && most == 1, "zalgo runs one block at a time");
	expect(zalgo() == zalgo() && zalgo() != dispatch_get_main_queue(), "zalgo is one queue");
}

#ifdef DARLING
// A stub must not claim that it has read something.
static void testMessages(void)
{
	for (NSString *each in words("NTPBBundleIDMapping NTPBPersonalizationWhitelist NTPBPublisherFavorabilityScores NTPBURLMapping NTPBWidgetEngagement")) {
		Class class = NSClassFromString(each);
		expect(class && ![(PBMessage *)[class alloc] initWithData:[NSData dataWithBytes:"\x0a\x01a" length:3]], [each UTF8String]);
	}
}
#endif

static void testLock(void)
{
	Class class = NSClassFromString(@"NFUnfairLock");
	id<NSLocking> lock = [[class alloc] init];
	expect(lock && [class conformsToProtocol:@protocol(NSLocking)], "NFUnfairLock");
	__block long count = 0;
	dispatch_apply(8, dispatch_get_global_queue(0, 0), ^(size_t i) {
		for (int k = 0; k < 2000; k++) {
			[lock lock];
			count = count + 1;
			[lock unlock];
		}
	});
	expect(count == 16000, "only one thread has the lock");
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
		// The texts are only read if all names are there.
		if (!failures) testTexts();
		if (!failures) testFunctions();
		if (!failures) testLock();
#ifdef DARLING
		if (!failures) testMessages();
#endif
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
