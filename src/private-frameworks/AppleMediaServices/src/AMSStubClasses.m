/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Placeholders. The superclasses and the NSSecureCoding and NSCopying conformances are those of macOS 26.
// Test: tests/src/applemediaservices_symbols.m

#define STUB_FORWARDING \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	}

// Nothing is encoded, so decoding fails.
#define STUB_SECURE_CODING \
	+ (BOOL)supportsSecureCoding \
	{ \
		return YES; \
	} \
	- (void)encodeWithCoder:(NSCoder *)coder \
	{ \
	} \
	- (instancetype)initWithCoder:(NSCoder *)coder \
	{ \
		return nil; \
	}

#define STUB_COPYING \
	- (id)copyWithZone:(NSZone *)zone \
	{ \
		return self; \
	}

#define STUB_SUBCLASS(name, superclass) \
	__attribute__((visibility("default"))) \
	@interface name : superclass \
	@end \
	@implementation name \
	@end

#define STUB_CLASS(name) \
	__attribute__((visibility("default"))) \
	@interface name : NSObject \
	@end \
	@implementation name \
	STUB_FORWARDING \
	@end

STUB_CLASS(AMSTask)
STUB_CLASS(AMSURLProtocolHandler)
STUB_CLASS(AMSDefaults)
STUB_CLASS(AMSDevice)
STUB_CLASS(AMSEngagement)
STUB_CLASS(AMSEngagementMessageEvent)
STUB_CLASS(AMSEngagementMessageEventServiceResponse)
STUB_CLASS(AMSEngagementMessageRequest)
STUB_CLASS(AMSEphemeralDefaults)
STUB_CLASS(AMSFamilyMember)
STUB_CLASS(AMSMediaRequestEncoder)
STUB_CLASS(AMSMediaTokenService)
STUB_CLASS(AMSMescal)
STUB_CLASS(AMSMetrics)
STUB_CLASS(AMSMetricsIdentifierStore)
STUB_CLASS(AMSNetworkConstraints)
STUB_CLASS(AMSPromiseResult)
STUB_CLASS(AMSRestrictions)
STUB_CLASS(AMSSharedStoreReview)
STUB_CLASS(AMSURLParser)
STUB_CLASS(AMSURLRequestEncoder)
STUB_CLASS(AMSURLResult)
STUB_CLASS(AMSURLSession)
STUB_CLASS(AMSUserAgent)
STUB_CLASS(AMSUserNotification)

__attribute__((visibility("default")))
@interface AMSAuthenticateOptions : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSAuthenticateOptions
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSAuthenticateRequest : NSObject <NSSecureCoding>
@end
@implementation AMSAuthenticateRequest
STUB_FORWARDING
STUB_SECURE_CODING
@end

__attribute__((visibility("default")))
@interface AMSBagKeySet : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSBagKeySet
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSDialogAction : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSDialogAction
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSDialogRequest : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSDialogRequest
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSFraudReportOptions : NSObject <NSSecureCoding>
@end
@implementation AMSFraudReportOptions
STUB_FORWARDING
STUB_SECURE_CODING
@end

__attribute__((visibility("default")))
@interface AMSLogConfig : NSObject <NSCopying>
@end
@implementation AMSLogConfig
STUB_FORWARDING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSMetricsEvent : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSMetricsEvent
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSProcessInfo : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSProcessInfo
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

STUB_SUBCLASS(AMSAcknowledgePrivacyTask, AMSTask)
STUB_SUBCLASS(AMSAuthorizeMachineTask, AMSTask)
STUB_SUBCLASS(AMSFraudReportTask, AMSTask)
STUB_SUBCLASS(AMSLookup, AMSTask)
STUB_SUBCLASS(AMSMediaProtocolHandler, AMSURLProtocolHandler)
STUB_SUBCLASS(AMSMediaTask, AMSTask)
STUB_SUBCLASS(AMSMutableBagKeySet, AMSBagKeySet)
STUB_SUBCLASS(AMSMutableLogConfig, AMSLogConfig)
STUB_SUBCLASS(AMSUserNotificationAuthorizationTask, AMSTask)

// Only the names, superclasses and conformances are known (macOS 26): these exist so that apps load, and do not
// work. Like the placeholders above, they answer unknown messages with nil.
// Test: tests/src/applemediaservices_store_classes.m
STUB_SUBCLASS(AMSAuthenticateTask, AMSTask)
STUB_SUBCLASS(AMSBiometricsTokenUpdateTask, AMSTask)
STUB_SUBCLASS(AMSDeviceOfferRegistrationTask, AMSTask)
STUB_SUBCLASS(AMSMarketingItemTask, AMSTask)
STUB_CLASS(AMSBiometrics)
STUB_CLASS(AMSFeatureFlagITFE)
STUB_CLASS(AMSSnapshotBagBuilder)

__attribute__((visibility("default")))
@interface AMSBuyParams : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSBuyParams
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSKeychainOptions : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSKeychainOptions
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end

__attribute__((visibility("default")))
@interface AMSPurchase : NSObject <NSSecureCoding, NSCopying>
@end
@implementation AMSPurchase
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end
