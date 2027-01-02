// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <os/log.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

#pragma mark Functions

// GUESS: switches for tests. They were off on the Mac that was measured.
EXPORT BOOL HFForceAllowAutomationCreation(void)
{
	return NO;
}

EXPORT BOOL HFForceFirstTimeOnboarding(void)
{
	return NO;
}

EXPORT BOOL HFForceNewFeaturesOnboarding(void)
{
	return NO;
}

EXPORT BOOL HFForceStoreToUseStagingURL(void)
{
	return NO;
}

EXPORT NSString *HFStoreStagingURLString(void)
{
	return nil;
}

// Stub: there are no translations. As on macOS an unknown key is its own text, and nil gives an empty one.
EXPORT NSString *HFLocalizedString(NSString *key)
{
	NSLog(@"STUB: HFLocalizedString has no translation for %@", key);
	return key ?: @"";
}

// The categories 0 to 78 have logs of their own. macOS does not check the range, here the others have none.
// GUESS: the names of the logs
EXPORT os_log_t HFLogForCategory(NSUInteger category)
{
	static os_log_t logs[79];
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		for (int i = 0; i < 79; i++) logs[i] = os_log_create("com.apple.Home", [[NSString stringWithFormat:@"%d", i] UTF8String]);
	});
	return category < 79 ? logs[category] : NULL;
}

// The text is our own. The states are not known.
EXPORT NSString *NSStringFromHMHomeManagerDataSyncState(NSUInteger state)
{
	return [NSString stringWithFormat:@"data sync state %lu", (unsigned long)state];
}

#pragma mark Texts

EXPORT NSString *const HFAnalyticsDataContextMenuTitleKey = @"contextMenuTitle";
EXPORT NSString *const HFAnalyticsDataHomeUUIDKey = @"homeUUID";
EXPORT NSString *const HFAnalyticsDataSourceViewControllerKey = @"sourceViewController";
EXPORT NSString *const HFAnalyticsDataSourceViewControllerOverrideClassNameKey = @"sourceViewControllerOverrideClassName";
EXPORT NSString *const HFAnalyticsDiscoverTabContentViewedIDKey = @"discoverTabContentViewedIDKey";
EXPORT NSString *const HFAnalyticsDiscoverTabContentViewedLocaleKey = @"discoverTabContentViewedLocaleKey";
EXPORT NSString *const HFAnalyticsDiscoverTabTapCountKey = @"discoverTabTapCountKey";
EXPORT NSString *const HFAnalyticsDiscoverThemeTapKey = @"discoverThemeTapKey";
EXPORT NSString *const HFAnalyticsEventFieldNameAccessoryTypeEnum = @"accessoryType";
EXPORT NSString *const HFAnalyticsEventFieldNameAnySymptom = @"anySymptom";
EXPORT NSString *const HFAnalyticsEventFieldNameInteractionTypeLearnMoreButton = @"interactionTypeLearnMoreButton";
EXPORT NSString *const HFAnalyticsEventFieldNameInteractionTypeTileTap = @"interactionTypeTileTap";
EXPORT NSString *const HFAnalyticsEventFieldNameInteractionTypeWifiPicker = @"interactionTypeWifiPicker";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomDHCPAcquisitionFailure = @"symptomDHCPAcquisitionFailure";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomDNSServerOutage = @"symptomDNSServerOutage";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomEnum = @"symptom";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomInternetOutageController = @"symptomInternetOutageController";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomInternetOutageHomeHub = @"symptomInternetOutageHomeHub";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomMisconfigurationDoubleNAT = @"symptomMisconfigurationDoubleNAT";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomMisconfigurationMultipleNetworks = @"symptomMisconfigurationMultipleNetworks";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomMisconfigurationPeerToPeer = @"symptomMisconfigurationPeerToPeer";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomMisconfigurationUnknown = @"symptomMisconfigurationUnknown";
EXPORT NSString *const HFAnalyticsEventFieldNameSymptomWifiDisassociation = @"symptomWifiDisassociation";
EXPORT NSString *const HFAnalyticsResumeSetupNonConfiguredAccessoryCountKey = @"resumeSetupNonConfiguredAccessoryCount";
EXPORT NSString *const HFAnalyticsResumeSetupNonConfiguredBridgeCountKey = @"resumeSetupNonConfiguredBridgeCount";
EXPORT NSString *const HFAnalyticsResumeSetupNonConfiguredBridgedCountKey = @"resumeSetupNonConfiguredBridgedCount";
EXPORT NSString *const HFAppleMusicAccountEndManualLoginNotification = @"HFAppleMusicAccountEndManualLoginNotification";
EXPORT NSString *const HFAppleMusicAccountStartManualLoginNotification = @"HFAppleMusicAccountStartManualLoginNotification";
EXPORT NSString *const HFErrorDomain = @"HFErrorDomain";
EXPORT NSString *const HFErrorUserInfoOptionsKey = @"HFErrorUserInfoOptionsKey";
EXPORT NSString *const HFErrorUserInfoRetryBlockKey = @"HFErrorUserInfoRetryBlockKey";
EXPORT NSString *const HFForcedDataSyncStateKey = @"HFForcedDataSyncState";
EXPORT NSString *const HFHomeDomain = @"com.apple.Home";
EXPORT NSString *const HFNotificationCameraClipKey = @"cameraClip";
EXPORT NSString *const HFOperationAcceptInvitation = @"HFOperationAcceptInvitation";
EXPORT NSString *const HFOperationSetupAccessory = @"HFOperationSetupAccessory";
EXPORT NSString *const HFResultDependentHomeKitObjectsKey = @"dependentHomeKitObjects";
EXPORT NSString *const HFResultDisplayReorderableActionSetItemListKey = @"reorderableActionSetItemList";
EXPORT NSString *const HFResultHiddenKey = @"hidden";
EXPORT NSString *const HFURLComponentsCameraProfile = @"HFURLComponentsCameraProfile";
EXPORT NSString *const HFURLComponentsEndDate = @"endDate";
EXPORT NSString *const HFURLComponentsFromHUIS = @"HFURLComponentsFromHUIS";
EXPORT NSString *const HFURLComponentsHome = @"HFURLComponentsHome";
EXPORT NSString *const HFURLComponentsPersonManager = @"HFURLComponentsPersonManager";
EXPORT NSString *const HFURLComponentsStartDate = @"startDate";
EXPORT NSString *const HFURLLocksOnboardingTypeParameter = @"type";
EXPORT NSString *const HOSceneDelegateNotificationsEnabledReasonBackground = @"HOSceneDelegateNotificationsEnabledReasonBackground";
EXPORT NSString *const HOSceneDelegateNotificationsEnabledReasonForeground = @"HOSceneDelegateNotificationsEnabledReasonForeground";
EXPORT NSString *const symptomItemIdentifierKey = @"symptomItemIdentifier";

// GUESS: the texts are the names. They are different on macOS.
#define NAME(name) EXPORT NSString *const name = @#name;
NAME(HFAnalyticsAutomationNamingTypeProportionPercentUsingConfiguredNameKey)
NAME(HFAnalyticsEventFieldNameFavoriteServicesCount)
NAME(HFAnalyticsEventFieldNameShowInHomeCamerasCount)
NAME(HFAnalyticsEventFieldNameSupportedServicesCount)
NAME(HFAnalyticsEventFieldNameUnsupportedServicesCount)
NAME(HFAnalyticsLearnTabInteractionLinkTypeKey)
NAME(HFHomeAppTabIdentifierDiscover)
NAME(HFHomeAppTabIdentifierHome)
NAME(HFHomeAppTabIdentifierTriggers)
NAME(HFHomePreferencesChangedNotification)
NAME(HFHomePrivateURLScheme)
NAME(HFHomeURLScheme)
NAME(HFURLComponentsHomeID)
NAME(HFURLComponentsUserDetails)

#pragma mark Classes

// Stubs: the methods are not known.
DARLING_STUB_CLASS(HFItemBuilder)
DARLING_STUB_SUBCLASS(HFAbstractBaseActionSetBuilder, HFItemBuilder)
DARLING_STUB_CLASS(HFItem)
DARLING_STUB_SUBCLASS(HFStatusItem, HFItem)
DARLING_STUB_SUBCLASS(HFAccessoryCategoryStatusItem, HFStatusItem)
DARLING_STUB_CLASS(HFAccessoryLikeObject)
DARLING_STUB_SUBCLASS(HFAccessoryProfileItem, HFItem)
DARLING_STUB_CLASS(HFAccessoryTypeGroup)
DARLING_STUB_SUBCLASS(HFActionBuilder, HFItemBuilder)
DARLING_STUB_SUBCLASS(HFActionSetBuilder, HFAbstractBaseActionSetBuilder)
DARLING_STUB_SUBCLASS(HFActionSetItem, HFItem)
DARLING_STUB_CLASS(HFAddAndSetupNewAccessoriesHandler)
DARLING_STUB_CLASS(HFAnalytics)
DARLING_STUB_CLASS(HFItemProvider)
DARLING_STUB_SUBCLASS(HFBridgeItemProvider, HFItemProvider)
DARLING_STUB_CLASS(HFEventBuilder)
DARLING_STUB_SUBCLASS(HFCalendarEventBuilder, HFEventBuilder)
DARLING_STUB_SUBCLASS(HFCameraItem, HFAccessoryProfileItem)
DARLING_STUB_CLASS(HFCameraUtilities)
DARLING_STUB_CLASS(HFCharacteristicNotificationManager)
DARLING_STUB_CLASS(HFEnergyAnalytics)
DARLING_STUB_CLASS(HFErrorHandler)
DARLING_STUB_SUBCLASS(HFTriggerBuilder, HFItemBuilder)
DARLING_STUB_SUBCLASS(HFEventTriggerBuilder, HFTriggerBuilder)
DARLING_STUB_CLASS(HFExecutionEnvironment)
DARLING_STUB_SUBCLASS(HFHomeBuilder, HFItemBuilder)
DARLING_STUB_SUBCLASS(HFHomeItem, HFItem)
DARLING_STUB_CLASS(HFHomeKitDispatcher)
DARLING_STUB_CLASS(HFImageIconDescriptor)
DARLING_STUB_CLASS(HFItemManager)
DARLING_STUB_CLASS(HFItemUpdateOutcome)
DARLING_STUB_SUBCLASS(HFMediaAccessoryItem, HFItem)
DARLING_STUB_CLASS(HFMediaAccessoryUtility)
DARLING_STUB_CLASS(HFOpenURLRouter)
DARLING_STUB_SUBCLASS(HFRoomBuilder, HFItemBuilder)
DARLING_STUB_SUBCLASS(HFRoomItem, HFItem)
DARLING_STUB_SUBCLASS(HFServiceItemProvider, HFItemProvider)
DARLING_STUB_CLASS(HFServiceMigrationController)
DARLING_STUB_CLASS(HFStateRestorationSettings)
// The superclass of a class of HomeUI
DARLING_STUB_SUBCLASS(HFStaticItem, HFItem)
DARLING_STUB_SUBCLASS(HFStaticItemProvider, HFItemProvider)
DARLING_STUB_CLASS(HFStoreLocaleAvailability)
DARLING_STUB_SUBCLASS(HFTriggerItem, HFItem)
DARLING_STUB_CLASS(HFURLComponents)
DARLING_STUB_CLASS(HFUserNotificationCenter)
DARLING_STUB_CLASS(HFUserNotificationServiceTopic)
DARLING_STUB_CLASS(HFUtilities)
DARLING_STUB_CLASS(HFWallpaper)
DARLING_STUB_CLASS(HFWallpaperManager)
DARLING_STUB_CLASS(HFWiFiExecutionEnvironmentObserver)

#pragma mark Methods

// Stubs for class methods and one initializer that the Home application sends. There is no home data here:
// nothing makes a home, a room, an accessory, an account or a user.

#define LOG_STUB_ONCE(what) do { \
	static dispatch_once_t once; \
	const char *method = __func__; \
	dispatch_once(&once, ^{ NSLog(@"STUB: %s %s", method, what); }); \
} while (0)

// The one object of the class. It answers every other message like its class does.
#define SHARED_OBJECT(class, selector) \
	@implementation class (Shared) \
	+ (instancetype)selector \
	{ \
		LOG_STUB_ONCE("gives an object that does nothing"); \
		return DarlingStubSharedObject(self); \
	} \
	@end

SHARED_OBJECT(HFCharacteristicNotificationManager, sharedManager)
SHARED_OBJECT(HFExecutionEnvironment, sharedInstance)
SHARED_OBJECT(HFHomeKitDispatcher, sharedDispatcher)
SHARED_OBJECT(HFMediaAccessoryUtility, sharedInstance)
SHARED_OBJECT(HFOpenURLRouter, sharedInstance)
SHARED_OBJECT(HFUserNotificationCenter, sharedInstance)
SHARED_OBJECT(HFWallpaperManager, sharedInstance)

@implementation HFAccessoryTypeGroup (Methods)
+ (void)warmUp
{
	LOG_STUB_ONCE("does nothing");
}
@end

@implementation HFUtilities (Methods)
+ (void)warmUpStaticPreferences
{
	LOG_STUB_ONCE("does nothing");
}

+ (BOOL)isInternalInstall
{
	LOG_STUB_ONCE("answers NO");
	return NO;
}
@end

@implementation HFStoreLocaleAvailability (Methods)
// GUESS: no entries. The keys and values of macOS are not known.
+ (NSDictionary *)getAvailabilityDictionary
{
	LOG_STUB_ONCE("gives an empty dictionary");
	return @{};
}
@end

@implementation HFWiFiExecutionEnvironmentObserver (Methods)
// The arguments are not kept and nothing is observed.
- (instancetype)initWithExecutionEnvironment:(id)environment dispatcher:(id)dispatcher
{
	LOG_STUB_ONCE("observes nothing");
	return [super init];
}
@end
