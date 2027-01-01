// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of five private frameworks that App Store, Books, Find My and Podcasts import, with the results of
// macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_services.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/AppStoreDaemon.framework/AppStoreDaemon",
		"ASDApp:NSObject ASDAppLibrary:NSObject ASDAppQuery:NSObject ASDInstallApps:NSObject ASDJobResult:NSObject "
		"ASDPurchase:NSObject ASDPurchaseManager:NSObject ASDSubscriptionEntitlements:NSObject ",
		"ASDErrorDomain " },
	{ "/System/Library/PrivateFrameworks/AppStoreFoundation.framework/AppStoreFoundation",
		"ASFVolume:NSObject ASFVolumeMonitor:NSObject ",
		"ASFVolumePreferenceKeyIconPath ASFVolumePreferenceKeyName ASFVolumePreferenceKeyVolumeID " },
	{ "/System/Library/PrivateFrameworks/BookKit.framework/BookKit",
		"BKAgent:NSObject ",
		"kBKAgentLibraryUpdatedNotification kBKAgentMetadataKeyPath kBKAgentRestartedNotification "
		"kBKAgentMetadataKeyGeneratedItemId " },
	{ "/System/Library/PrivateFrameworks/FMCore.framework/FMCore",
		"FMDistanceCalculator:NSObject FMNetworkMonitor:NSObject FMRelativeDateFormatter:NSDateFormatter "
		"FMSystemInfo:NSObject ",
		"FMLocalNetworkStatusChangedNotification " },
	{ "/System/Library/PrivateFrameworks/PodcastServices.framework/PodcastServices",
		"PODContentAnchor:NSObject PODContentChange:NSObject PODContentChangeEntityData:NSObject "
		"PODContentChangeSetBuilder:NSObject PODContentEntity:NSObject PODContentService:PODService "
		"PODEpisode:PODContentEntity PODEpisodeChange:PODContentChange PODPlaylistChange:PODContentChange "
		"PODPlaylistChangeEntityData:PODContentChangeEntityData PODService:NSObject "
		"PODShowArtworkChange:PODContentChange PODShowChange:PODContentChange ",
		"PODContentDomainSyncToApp PODContentDomainSyncToDevice " },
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
		{ "ASDErrorDomain", "ASDErrorDomain" },
		{ "ASFVolumePreferenceKeyIconPath", "iconPath" },
		{ "ASFVolumePreferenceKeyName", "name" },
		{ "ASFVolumePreferenceKeyVolumeID", "volumeID" },
		{ "kBKAgentLibraryUpdatedNotification", "BKAgentLibraryUpdatedNotification" },
		{ "kBKAgentMetadataKeyPath", "path" },
		{ "kBKAgentRestartedNotification", "BKAgentRestartedNotification" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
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
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
