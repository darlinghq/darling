// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_REMOTECONFIGURATION_H
#define DARLING_REMOTECONFIGURATION_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

#define RC_EXPORT __attribute__((visibility("default")))

// GUESS: bitmask/options enum identifying remote configuration environments.
typedef NS_OPTIONS(NSUInteger, RCEndpointConfigEnvironment) {
	RCEndpointConfigEnvironmentUnknown = 0,
	RCEndpointConfigEnvironmentProduction = 1 << 0,
	RCEndpointConfigEnvironmentStaging = 1 << 1,
	RCEndpointConfigEnvironmentDevel = 1 << 3,
	RCEndpointConfigEnvironmentTest = 1 << 4,
};

// GUESS: cache policy wrapper for RemoteConfiguration requests.
RC_EXPORT
@interface RCCachePolicy : NSObject
+ (instancetype)defaultCachePolicy;
+ (instancetype)ignoreCachePolicy;
@property (nonatomic, assign) NSUInteger requestCachePolicy;
@end

// GUESS: endpoint URL set for a remote configuration environment.
RC_EXPORT
@interface RCEndpointConfig : NSObject
@property (nonatomic, assign) RCEndpointConfigEnvironment environment;
@property (nonatomic, copy, nullable) NSURL *productionURL;
@property (nonatomic, copy, nullable) NSURL *stagingURL;
@property (nonatomic, copy, nullable) NSURL *qaURL;
@property (nonatomic, copy, nullable) NSURL *develURL;
@property (nonatomic, copy, nullable) NSURL *testURL;
@end

// GUESS: per-request descriptor for RemoteConfiguration fetches.
RC_EXPORT
@interface RCRequestInfo : NSObject
@property (nonatomic, copy, nullable) NSString *requestKey;
@property (nonatomic, copy, nullable) NSString *responseKey;
@property (nonatomic, copy, nullable) NSURL *fallbackURL;
@property (nonatomic, assign) NSUInteger requestType;
@property (nonatomic, copy, nullable) NSArray<NSString *> *additionalChangeTags;
@property (nonatomic, strong, nullable) RCCachePolicy *cachePolicy;
@end

// GUESS: device metadata attached to RCConfigurationSettings.
RC_EXPORT
@interface RCDeviceInfo : NSObject
+ (instancetype)defaultDeviceInfo;
@property (nonatomic, copy) NSArray<NSString *> *preferredLanguages;
@property (nonatomic, copy, nullable) NSString *deviceType;
@property (nonatomic, assign) NSInteger utcOffset;
@property (nonatomic, assign) NSInteger dstOffset;
@property (nonatomic, copy, nullable) NSString *appVersion;
@property (nonatomic, copy, nullable) NSString *osVersion;
@property (nonatomic, copy, nullable) NSString *countryCode;
@end

// GUESS: debug override flags and segment overrides for RemoteConfiguration.
RC_EXPORT
@interface RCDebugOverrides : NSObject
+ (instancetype)defaultDebugOverrides;
@property (nonatomic, assign) BOOL disableAbTesting;
@property (nonatomic, copy, nullable) NSArray<NSNumber *> *overrideSegmentSetIDs;
@property (nonatomic, copy, nullable) NSArray<NSNumber *> *additionalSegmentSetIDs;
@property (nonatomic, assign) NSUInteger configurationSource;
@property (nonatomic, assign) NSUInteger debugEnvironment;
@property (nonatomic, assign) BOOL ignoreCache;
@end

// GUESS: request settings passed to RCConfigurationManager.
RC_EXPORT
@interface RCConfigurationSettings : NSObject
@property (nonatomic, copy) NSArray<RCRequestInfo *> *requestInfos;
@property (nonatomic, copy, nullable) NSString *userID;
@property (nonatomic, copy, nullable) NSString *storefrontID;
@property (nonatomic, copy, nullable) NSString *bundleID;
@property (nonatomic, strong, nullable) RCDeviceInfo *deviceInfo;
@property (nonatomic, strong, nullable) RCDebugOverrides *debugOverrides;
@property (nonatomic, assign) BOOL useBackgroundRefreshRate;
@end

// GUESS: network activity token passed via closure to fetchSingleConfiguration.
RC_EXPORT
@interface RCNetworkActivity : NSObject
+ (instancetype)activityWithDomain:(uint32_t)domain label:(uint32_t)label parentToken:(nullable NSData *)parentToken;
@property (nonatomic, assign) uint32_t domain;
@property (nonatomic, assign) uint32_t label;
- (void)startActivity;
- (void)completeActivityWithSuccess:(BOOL)success;
@end

// GUESS: configuration manager coordinating RemoteConfiguration fetches.
RC_EXPORT
@interface RCConfigurationManager : NSObject
+ (instancetype)sharedManager;
@property (atomic, copy, nullable) NSData *fallbackConfigurationData;
@end

NS_ASSUME_NONNULL_END

#endif
