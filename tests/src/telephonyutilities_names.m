// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The classes of TelephonyUtilities with their superclasses, the text of its string constants and the
// scheme of its settings address, as on macOS 26.7.3.
// Build on a Mac: clang telephonyutilities_names.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char *const classes[][2] = {
	{ "TUAudioDeviceController", "NSObject" },
	{ "TUCallCapabilities", "NSObject" },
	{ "TUCallCenter", "NSObject" },
	{ "TUCallDirectoryMetadataCacheDataProvider", "TUMetadataCacheDataProvider" },
	{ "TUCallHistoryController", "NSObject" },
	{ "TUCallProviderManager", "NSObject" },
	{ "TUConversationInvitationPreference", "NSObject" },
	{ "TUConversationMember", "NSObject" },
	{ "TUDialRequest", "NSObject" },
	{ "TUFeatureFlags", "NSObject" },
	{ "TUGeoLocationMetadataCacheDataProvider", "TUMetadataCacheDataProvider" },
	{ "TUHandle", "NSObject" },
	{ "TUJoinConversationRequest", "NSObject" },
	{ "TUMapsMetadataCacheDataProvider", "TUMetadataCacheDataProvider" },
	{ "TUMetadataCacheDataProvider", "NSObject" },
	{ "TUMetadataCache", "NSObject" },
	{ "TUMetadataDestinationID", "NSObject" },
	{ "TUOptionalObject", "NSObject" },
	{ "TUPhoneNumber", "NSObject" },
	{ "TUPrivacyManager", "NSObject" },
	{ "TUSubtitleProvider", "NSObject" },
	{ "TUSuggestionsMetadataCacheDataProvider", "TUMetadataCacheDataProvider" },
	{ "TUVideoDeviceController", "NSObject" },
};

static const char *const strings[][2] = {
	{ "TUBundleIdentifierMobilePhoneApplication", "com.apple.mobilephone" },
	{ "TUCallCapabilitiesThumperCallingChangedNotification", "TUCallCapabilitiesThumperCallingChangedNotification" },
	{ "TUCallCenterCallStatusChangedNotification", "TUCallCenterCallStatusChangedNotification" },
	{ "TUCallCenterVideoCallStatusChangedNotification", "TUCallCenterVideoCallStatusChangedNotification" },
	{ "TUCallHistoryControllerRecentCallsDidChangeNotification", "TUCallHistoryControllerRecentCallsDidChangeNotification" },
	{ "TUCallHistoryControllerUnreadCallCountDidChangeNotification", "TUCallHistoryControllerUnreadCallCountDidChangeNotification" },
	{ "TUCallUserActivityDestinationIDKey", "TUCallUserActivityDestinationIDKey" },
	{ "TUCallUserActivityHandleKey", "TUCallUserActivityHandleKey" },
	{ "TUCallUserActivityProviderIdentifierKey", "TUCallUserActivityProviderIdentifierKey" },
	{ "TUMetadataCacheDidFinishUpdatingNotification", "com.apple.telephonyutilities.TUMetadataCacheDidFinishUpdatingNotification" },
	{ "TUPrivacyRulesChangedNotification", "com.apple.TelephonyUtilities.TUPrivacyManager.RulesChanged" },
	{ "TUVideoDeviceControllerDeviceDidReceiveErrorErrorKey", "TUVideoDeviceControllerDeviceDidReceiveErrorError" },
	{ "TUVideoDeviceControllerReceivedFirstPreviewFrameNotification", "TUVideoDeviceControllerReceivedFirstPreviewFrame" },
};

int main(void)
{
	int failures = 0;
	void *handle = dlopen("/System/Library/PrivateFrameworks/TelephonyUtilities.framework/TelephonyUtilities", RTLD_NOW);

	if (!handle) {
		printf("FAIL: %s\n", dlerror());
		return 1;
	}
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		Class class = objc_getClass(classes[i][0]);
		const char *parent = class ? class_getName(class_getSuperclass(class)) : "missing";
		if (strcmp(parent, classes[i][1])) {
			printf("FAIL: the superclass of %s is %s\n", classes[i][0], parent);
			failures++;
		}
		// Programs bind to the symbol, which can be hidden when the class is there.
		char symbol[128];
		snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", classes[i][0]);
		if (dlsym(handle, symbol) != (__bridge void *)class) {
			printf("FAIL: %s is not exported\n", symbol);
			failures++;
		}
	}
#ifdef DARLING
	// The classes are stubs here: a message that nobody implements gives nil, also through the superclass's forwarding.
	for (NSString *name in @[@"TUHandle", @"TUMapsMetadataCacheDataProvider"]) {
		Class class = NSClassFromString(name);
		id object = [[class alloc] init];
		if (!object || [object performSelector:@selector(darlingTestMessage)] || [class performSelector:@selector(darlingTestMessage)]) {
			printf("FAIL: %s does not answer an unknown message with nil\n", name.UTF8String);
			failures++;
		}
	}
#endif
	for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
		NSString *const *value = (NSString *const *)dlsym(handle, strings[i][0]);
		const char *text = value ? [*value UTF8String] : "missing";
		if (strcmp(text, strings[i][1])) {
			printf("FAIL: %s is %s\n", strings[i][0], text);
			failures++;
		}
	}
	NSURL *(*blocklist)(void) = (NSURL *(*)(void))dlsym(handle, "TUBlocklistURL");
	NSURL *url = blocklist ? blocklist() : nil;
	if (![url isKindOfClass:[NSURL class]] || ![url.scheme isEqual:@"x-apple.systempreferences"]) {
		printf("FAIL: TUBlocklistURL is not an address of the settings\n");
		failures++;
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
