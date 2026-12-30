// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <RemoteConfiguration/RemoteConfiguration.h>
#import <darling-stub-forwarding.h>

// Forward unknown private selectors safely with zero/nil return instead of crashing.
#define RC_STUB_FORWARDING \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
		if (DarlingStubIsInitializer([invocation selector])) { \
			id made = [self init]; \
			[invocation setReturnValue:&made]; \
		} \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	}

__attribute__((visibility("default")))
@implementation RCCachePolicy

+ (instancetype)defaultCachePolicy
{
	RCCachePolicy *policy = [[self alloc] init];
	policy.requestCachePolicy = 0;
	return [policy autorelease];
}

+ (instancetype)ignoreCachePolicy
{
	RCCachePolicy *policy = [[self alloc] init];
	policy.requestCachePolicy = 1;
	return [policy autorelease];
}

RC_STUB_FORWARDING
@end

__attribute__((visibility("default")))
@implementation RCEndpointConfig

- (void)dealloc
{
	[_productionURL release];
	[_stagingURL release];
	[_qaURL release];
	[_develURL release];
	[_testURL release];
	[super dealloc];
}

RC_STUB_FORWARDING
@end

__attribute__((visibility("default")))
@implementation RCRequestInfo

- (void)dealloc
{
	[_requestKey release];
	[_responseKey release];
	[_fallbackURL release];
	[_additionalChangeTags release];
	[_cachePolicy release];
	[super dealloc];
}

RC_STUB_FORWARDING
@end

__attribute__((visibility("default")))
@implementation RCDeviceInfo

+ (instancetype)defaultDeviceInfo
{
	RCDeviceInfo *info = [[self alloc] init];
	info.preferredLanguages = [NSLocale preferredLanguages] ?: @[];
	info.deviceType = @"Mac";
	NSTimeZone *tz = [NSTimeZone localTimeZone];
	info.utcOffset = [tz secondsFromGMT];
	info.dstOffset = (NSInteger)[tz daylightSavingTimeOffset];
	info.osVersion = [[NSProcessInfo processInfo] operatingSystemVersionString];
	return [info autorelease];
}

- (instancetype)init
{
	self = [super init];
	if (self) {
		_preferredLanguages = [@[] copy];
	}
	return self;
}

- (void)dealloc
{
	[_preferredLanguages release];
	[_deviceType release];
	[_appVersion release];
	[_osVersion release];
	[_countryCode release];
	[super dealloc];
}

RC_STUB_FORWARDING
@end

__attribute__((visibility("default")))
@implementation RCDebugOverrides

+ (instancetype)defaultDebugOverrides
{
	return [[[self alloc] init] autorelease];
}

- (void)dealloc
{
	[_overrideSegmentSetIDs release];
	[_additionalSegmentSetIDs release];
	[super dealloc];
}

RC_STUB_FORWARDING
@end

__attribute__((visibility("default")))
@implementation RCConfigurationSettings

- (instancetype)init
{
	self = [super init];
	if (self) {
		_requestInfos = [@[] copy];
	}
	return self;
}

- (void)dealloc
{
	[_requestInfos release];
	[_userID release];
	[_storefrontID release];
	[_bundleID release];
	[_deviceInfo release];
	[_debugOverrides release];
	[super dealloc];
}

RC_STUB_FORWARDING
@end

__attribute__((visibility("default")))
@implementation RCNetworkActivity

+ (instancetype)activityWithDomain:(uint32_t)domain label:(uint32_t)label parentToken:(NSData *)parentToken
{
	(void)parentToken;
	RCNetworkActivity *activity = [[self alloc] init];
	activity.domain = domain;
	activity.label = label;
	return [activity autorelease];
}

- (void)startActivity
{
}

- (void)completeActivityWithSuccess:(BOOL)success
{
	(void)success;
}

RC_STUB_FORWARDING
@end

__attribute__((visibility("default")))
@implementation RCConfigurationManager

+ (instancetype)sharedManager
{
	static RCConfigurationManager *shared = nil;
	static dispatch_once_t onceToken;
	dispatch_once(&onceToken, ^{
		shared = [[self alloc] init];
	});
	return shared;
}

- (void)dealloc
{
	[_fallbackConfigurationData release];
	[super dealloc];
}

RC_STUB_FORWARDING
@end
