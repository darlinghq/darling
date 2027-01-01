// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names, texts and functions of the private Home framework that the Home application imports, as on macOS 26,
// and the stubs of ours for methods that it sends.
// On a Mac: clang -fno-objc-arc -target x86_64-apple-ios26.0-macabi -isysroot "$(xcrun --show-sdk-path)"
// home_framework.m -framework Foundation
//
// CFLAGS: -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>

// For a framework of ours that was built on a Mac: ROOT is its folder.
#ifndef ROOT
#define ROOT ""
#endif

// Classes and their superclasses
static const char *const classes[][2] = {
	{ "HFItemBuilder", "NSObject" },
	{ "HFAbstractBaseActionSetBuilder", "HFItemBuilder" },
	{ "HFItem", "NSObject" },
	{ "HFStatusItem", "HFItem" },
	{ "HFAccessoryCategoryStatusItem", "HFStatusItem" },
	{ "HFAccessoryLikeObject", "NSObject" },
	{ "HFAccessoryProfileItem", "HFItem" },
	{ "HFAccessoryTypeGroup", "NSObject" },
	{ "HFActionBuilder", "HFItemBuilder" },
	{ "HFActionSetBuilder", "HFAbstractBaseActionSetBuilder" },
	{ "HFActionSetItem", "HFItem" },
	{ "HFAddAndSetupNewAccessoriesHandler", "NSObject" },
	{ "HFAnalytics", "NSObject" },
	{ "HFItemProvider", "NSObject" },
	{ "HFBridgeItemProvider", "HFItemProvider" },
	{ "HFEventBuilder", "NSObject" },
	{ "HFCalendarEventBuilder", "HFEventBuilder" },
	{ "HFCameraItem", "HFAccessoryProfileItem" },
	{ "HFCameraUtilities", "NSObject" },
	{ "HFCharacteristicNotificationManager", "NSObject" },
	{ "HFEnergyAnalytics", "NSObject" },
	{ "HFErrorHandler", "NSObject" },
	{ "HFTriggerBuilder", "HFItemBuilder" },
	{ "HFEventTriggerBuilder", "HFTriggerBuilder" },
	{ "HFExecutionEnvironment", "NSObject" },
	{ "HFHomeBuilder", "HFItemBuilder" },
	{ "HFHomeItem", "HFItem" },
	{ "HFHomeKitDispatcher", "NSObject" },
	{ "HFImageIconDescriptor", "NSObject" },
	{ "HFItemManager", "NSObject" },
	{ "HFItemUpdateOutcome", "NSObject" },
	{ "HFMediaAccessoryItem", "HFItem" },
	{ "HFMediaAccessoryUtility", "NSObject" },
	{ "HFOpenURLRouter", "NSObject" },
	{ "HFRoomBuilder", "HFItemBuilder" },
	{ "HFRoomItem", "HFItem" },
	{ "HFServiceItemProvider", "HFItemProvider" },
	{ "HFServiceMigrationController", "NSObject" },
	{ "HFStateRestorationSettings", "NSObject" },
	{ "HFStaticItemProvider", "HFItemProvider" },
	{ "HFStoreLocaleAvailability", "NSObject" },
	{ "HFTriggerItem", "HFItem" },
	{ "HFURLComponents", "NSObject" },
	{ "HFUserNotificationCenter", "NSObject" },
	{ "HFUserNotificationServiceTopic", "NSObject" },
	{ "HFUtilities", "NSObject" },
	{ "HFWallpaper", "NSObject" },
	{ "HFWallpaperManager", "NSObject" },
	{ "HFWiFiExecutionEnvironmentObserver", "NSObject" },
};

// NULL if the text is not known
static const char *const texts[][2] = {
	{ "HFAnalyticsDataContextMenuTitleKey", "contextMenuTitle" },
	{ "HFAnalyticsDataHomeUUIDKey", "homeUUID" },
	{ "HFAnalyticsDataSourceViewControllerKey", "sourceViewController" },
	{ "HFAnalyticsDataSourceViewControllerOverrideClassNameKey", "sourceViewControllerOverrideClassName" },
	{ "HFAnalyticsDiscoverTabContentViewedIDKey", "discoverTabContentViewedIDKey" },
	{ "HFAnalyticsDiscoverTabContentViewedLocaleKey", "discoverTabContentViewedLocaleKey" },
	{ "HFAnalyticsDiscoverTabTapCountKey", "discoverTabTapCountKey" },
	{ "HFAnalyticsDiscoverThemeTapKey", "discoverThemeTapKey" },
	{ "HFAnalyticsEventFieldNameAccessoryTypeEnum", "accessoryType" },
	{ "HFAnalyticsEventFieldNameAnySymptom", "anySymptom" },
	{ "HFAnalyticsEventFieldNameInteractionTypeLearnMoreButton", "interactionTypeLearnMoreButton" },
	{ "HFAnalyticsEventFieldNameInteractionTypeTileTap", "interactionTypeTileTap" },
	{ "HFAnalyticsEventFieldNameInteractionTypeWifiPicker", "interactionTypeWifiPicker" },
	{ "HFAnalyticsEventFieldNameSymptomDHCPAcquisitionFailure", "symptomDHCPAcquisitionFailure" },
	{ "HFAnalyticsEventFieldNameSymptomDNSServerOutage", "symptomDNSServerOutage" },
	{ "HFAnalyticsEventFieldNameSymptomEnum", "symptom" },
	{ "HFAnalyticsEventFieldNameSymptomInternetOutageController", "symptomInternetOutageController" },
	{ "HFAnalyticsEventFieldNameSymptomInternetOutageHomeHub", "symptomInternetOutageHomeHub" },
	{ "HFAnalyticsEventFieldNameSymptomMisconfigurationDoubleNAT", "symptomMisconfigurationDoubleNAT" },
	{ "HFAnalyticsEventFieldNameSymptomMisconfigurationMultipleNetworks", "symptomMisconfigurationMultipleNetworks" },
	{ "HFAnalyticsEventFieldNameSymptomMisconfigurationPeerToPeer", "symptomMisconfigurationPeerToPeer" },
	{ "HFAnalyticsEventFieldNameSymptomMisconfigurationUnknown", "symptomMisconfigurationUnknown" },
	{ "HFAnalyticsEventFieldNameSymptomWifiDisassociation", "symptomWifiDisassociation" },
	{ "HFAnalyticsResumeSetupNonConfiguredAccessoryCountKey", "resumeSetupNonConfiguredAccessoryCount" },
	{ "HFAnalyticsResumeSetupNonConfiguredBridgeCountKey", "resumeSetupNonConfiguredBridgeCount" },
	{ "HFAnalyticsResumeSetupNonConfiguredBridgedCountKey", "resumeSetupNonConfiguredBridgedCount" },
	{ "HFAppleMusicAccountEndManualLoginNotification", "HFAppleMusicAccountEndManualLoginNotification" },
	{ "HFAppleMusicAccountStartManualLoginNotification", "HFAppleMusicAccountStartManualLoginNotification" },
	{ "HFErrorDomain", "HFErrorDomain" },
	{ "HFErrorUserInfoOptionsKey", "HFErrorUserInfoOptionsKey" },
	{ "HFErrorUserInfoRetryBlockKey", "HFErrorUserInfoRetryBlockKey" },
	{ "HFForcedDataSyncStateKey", "HFForcedDataSyncState" },
	{ "HFHomeDomain", "com.apple.Home" },
	{ "HFNotificationCameraClipKey", "cameraClip" },
	{ "HFOperationAcceptInvitation", "HFOperationAcceptInvitation" },
	{ "HFOperationSetupAccessory", "HFOperationSetupAccessory" },
	{ "HFResultDependentHomeKitObjectsKey", "dependentHomeKitObjects" },
	{ "HFResultDisplayReorderableActionSetItemListKey", "reorderableActionSetItemList" },
	{ "HFResultHiddenKey", "hidden" },
	{ "HFURLComponentsCameraProfile", "HFURLComponentsCameraProfile" },
	{ "HFURLComponentsEndDate", "endDate" },
	{ "HFURLComponentsFromHUIS", "HFURLComponentsFromHUIS" },
	{ "HFURLComponentsHome", "HFURLComponentsHome" },
	{ "HFURLComponentsPersonManager", "HFURLComponentsPersonManager" },
	{ "HFURLComponentsStartDate", "startDate" },
	{ "HFURLLocksOnboardingTypeParameter", "type" },
	{ "HOSceneDelegateNotificationsEnabledReasonBackground", "HOSceneDelegateNotificationsEnabledReasonBackground" },
	{ "HOSceneDelegateNotificationsEnabledReasonForeground", "HOSceneDelegateNotificationsEnabledReasonForeground" },
	{ "symptomItemIdentifierKey", "symptomItemIdentifier" },
	{ "HFAnalyticsAutomationNamingTypeProportionPercentUsingConfiguredNameKey", NULL },
	{ "HFAnalyticsEventFieldNameFavoriteServicesCount", NULL },
	{ "HFAnalyticsEventFieldNameShowInHomeCamerasCount", NULL },
	{ "HFAnalyticsEventFieldNameSupportedServicesCount", NULL },
	{ "HFAnalyticsEventFieldNameUnsupportedServicesCount", NULL },
	{ "HFAnalyticsLearnTabInteractionLinkTypeKey", NULL },
	{ "HFHomeAppTabIdentifierDiscover", NULL },
	{ "HFHomeAppTabIdentifierHome", NULL },
	{ "HFHomeAppTabIdentifierTriggers", NULL },
	{ "HFHomePreferencesChangedNotification", NULL },
	{ "HFHomePrivateURLScheme", NULL },
	{ "HFHomeURLScheme", NULL },
	{ "HFURLComponentsHomeID", NULL },
	{ "HFURLComponentsUserDetails", NULL },
};

static int failures;
static void *handle;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	void *address = dlsym(handle, name);
	expect(address != NULL, name);
	return address;
}

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
		Class class = objc_getClass(classes[i][0]);
		expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][1]), classes[i][0]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		Class stub = dlsym(handle, [[NSString stringWithFormat:@"OBJC_CLASS_$_%s", classes[i][0]] UTF8String]);
		expect(stub && ![stub performSelector:@selector(darlingTestMessage)], classes[i][0]);
#endif
	}
	for (size_t i = 0; i < sizeof(texts) / sizeof(*texts); i++) {
		NSString *const *text = find(texts[i][0]);
		if (text) expect(texts[i][1] ? [*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]] : [*text length] > 0, texts[i][0]);
	}
}

static void testFunctions(void)
{
	static const char *const switches[] = { "HFForceAllowAutomationCreation", "HFForceFirstTimeOnboarding", "HFForceNewFeaturesOnboarding", "HFForceStoreToUseStagingURL" };
	for (int i = 0; i < 4; i++) {
		BOOL (*enabled)(void) = find(switches[i]);
		if (enabled) expect(!enabled(), switches[i]);
	}
	NSString *(*staging)(void) = find("HFStoreStagingURLString");
	if (staging) expect(!staging(), "HFStoreStagingURLString");
	NSString *(*localized)(NSString *) = find("HFLocalizedString");
	if (localized) expect([localized(@"org.darlinghq.unknown") isEqualToString:@"org.darlinghq.unknown"] && [localized(nil) isEqualToString:@""], "HFLocalizedString");
	id (*log)(NSUInteger) = find("HFLogForCategory");
	if (log) {
		id logs[79];
		for (int i = 0; i < 79; i++) {
			logs[i] = log(i);
			expect([logs[i] isKindOfClass:objc_getClass("OS_os_log")] && log(i) == logs[i], "HFLogForCategory");
			for (int j = 0; j < i; j++) expect(logs[i] != logs[j], "a log of its own for each category");
		}
#ifdef DARLING
		// macOS does not check the range and can crash.
		expect(!log(79) && !log(1000), "HFLogForCategory of an unknown category");
#endif
	}
	NSString *(*describe)(NSUInteger) = find("NSStringFromHMHomeManagerDataSyncState");
	for (NSUInteger state = 0; describe && state < 10; state++) expect([describe(state) length] > 0, "NSStringFromHMHomeManagerDataSyncState");
}

#ifdef DARLING
// Stubs of ours: macOS answers these with objects that work.
static void testStubMethods(void)
{
	static const char *const shared[][2] = {
		{ "HFCharacteristicNotificationManager", "sharedManager" },
		{ "HFExecutionEnvironment", "sharedInstance" },
		{ "HFHomeKitDispatcher", "sharedDispatcher" },
		{ "HFMediaAccessoryUtility", "sharedInstance" },
		{ "HFOpenURLRouter", "sharedInstance" },
		{ "HFUserNotificationCenter", "sharedInstance" },
		{ "HFWallpaperManager", "sharedInstance" },
	};
	// Forwarding would answer the calls below with 0 as well, so look for the methods themselves.
	static const char *const methods[][2] = {
		{ "HFAccessoryTypeGroup", "warmUp" },
		{ "HFStoreLocaleAvailability", "getAvailabilityDictionary" },
		{ "HFUtilities", "isInternalInstall" },
		{ "HFUtilities", "warmUpStaticPreferences" },
	};
	for (size_t i = 0; i < sizeof(methods) / sizeof(*methods); i++)
		expect(class_getClassMethod(objc_getClass(methods[i][0]), sel_registerName(methods[i][1])) != NULL, methods[i][1]);
	expect(class_getInstanceMethod(objc_getClass("HFWiFiExecutionEnvironmentObserver"),
		sel_registerName("initWithExecutionEnvironment:dispatcher:")) != NULL, "initWithExecutionEnvironment:dispatcher:");
	for (size_t i = 0; i < sizeof(shared) / sizeof(*shared); i++) {
		Class class = objc_getClass(shared[i][0]);
		SEL selector = sel_registerName(shared[i][1]);
		expect(class_getClassMethod(class, selector) != NULL, shared[i][0]);
		id object = [class performSelector:selector];
		expect([object isMemberOfClass:class] && [class performSelector:selector] == object, shared[i][0]);
		// A message that nobody implements gives nil and does not raise.
		expect(![object performSelector:@selector(darlingTestMessage)], shared[i][0]);
	}
	[objc_getClass("HFAccessoryTypeGroup") performSelector:@selector(warmUp)];
	[objc_getClass("HFUtilities") performSelector:@selector(warmUpStaticPreferences)];
	BOOL (*isInternal)(Class, SEL) = (BOOL (*)(Class, SEL))objc_msgSend;
	expect(!isInternal(objc_getClass("HFUtilities"), sel_registerName("isInternalInstall")), "isInternalInstall");
	NSDictionary *available = [objc_getClass("HFStoreLocaleAvailability") performSelector:sel_registerName("getAvailabilityDictionary")];
	expect([available isKindOfClass:[NSDictionary class]] && available.count == 0, "getAvailabilityDictionary");
	Class observer = objc_getClass("HFWiFiExecutionEnvironmentObserver");
	id made = [[observer alloc] performSelector:sel_registerName("initWithExecutionEnvironment:dispatcher:") withObject:nil withObject:nil];
	expect([made isMemberOfClass:observer], "initWithExecutionEnvironment:dispatcher:");
	[made release];
}
#endif

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		handle = dlopen(ROOT "/System/iOSSupport/System/Library/PrivateFrameworks/Home.framework/Home", RTLD_NOW);
		if (!handle) {
			printf("FAIL: %s\nFAILED\n", dlerror());
			return 1;
		}
		testNames();
		testFunctions();
#ifdef DARLING
		testStubMethods();
#endif
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
