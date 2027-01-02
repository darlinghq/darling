/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <TargetConditionals.h>

typedef NS_ENUM(NSInteger, WKContentMode) {
    WKContentModeRecommended = 0,
    WKContentModeMobile = 1,
    WKContentModeDesktop = 2
};

typedef NS_ENUM(NSInteger, WKWebpagePreferencesUpgradeToHTTPSPolicy) {
    WKWebpagePreferencesUpgradeToHTTPSPolicyKeepAsRequested,
    WKWebpagePreferencesUpgradeToHTTPSPolicyAutomaticFallbackToHTTP,
    WKWebpagePreferencesUpgradeToHTTPSPolicyUserMediatedFallbackToHTTP,
    WKWebpagePreferencesUpgradeToHTTPSPolicyErrorOnFailure,
} API_AVAILABLE(macos(15.2), ios(18.2), visionos(2.2));

#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
typedef NS_ENUM(NSInteger, WKSecurityRestrictionMode) {
    WKSecurityRestrictionModeNone,
    WKSecurityRestrictionModeMaximizeCompatibility,
    WKSecurityRestrictionModeLockdown,
} API_AVAILABLE(ios(26.5)) API_UNAVAILABLE(macos);
#endif

API_AVAILABLE(macos(10.15), ios(13.0))
@interface WKWebpagePreferences : NSObject
@property (nonatomic) WKContentMode preferredContentMode;
@property (nonatomic) BOOL allowsContentJavaScript API_AVAILABLE(macos(11.0), ios(14.0));
@property (nonatomic, getter=isLockdownModeEnabled) BOOL lockdownModeEnabled API_AVAILABLE(macos(13.0), ios(16.0));
@property (nonatomic) WKWebpagePreferencesUpgradeToHTTPSPolicy preferredHTTPSNavigationPolicy API_AVAILABLE(macos(15.2), ios(18.2), visionos(2.2));
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
@property (nonatomic) WKSecurityRestrictionMode securityRestrictionMode API_AVAILABLE(ios(26.5)) API_UNAVAILABLE(macos);
#endif
@end

