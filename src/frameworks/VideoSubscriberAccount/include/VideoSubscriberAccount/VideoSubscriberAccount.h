/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _VIDEOSUBSCRIBERACCOUNT_H_
#define _VIDEOSUBSCRIBERACCOUNT_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

#ifdef __cplusplus
#define VS_EXTERN extern "C" __attribute__((visibility("default")))
#else
#define VS_EXTERN extern __attribute__((visibility("default")))
#endif
#define VS_EXPORT __attribute__((visibility("default")))

VS_EXTERN NSErrorDomain const VSErrorDomain;

typedef NS_ERROR_ENUM(VSErrorDomain, VSErrorCode) {
    VSErrorCodeAccessNotGranted = 0,
    VSErrorCodeUnsupportedProvider = 1,
    VSErrorCodeUserCancelled = 2,
    VSErrorCodeServiceTemporarilyUnavailable = 3,
    VSErrorCodeProviderRejected = 4,
    VSErrorCodeInvalidVerificationToken = 5,
    VSErrorCodeRejected = 6,
    VSErrorCodeUnsupported = 7,
};

typedef NS_ENUM(NSInteger, VSAccountAccessStatus) {
    VSAccountAccessStatusNotDetermined = 0,
    VSAccountAccessStatusRestricted = 1,
    VSAccountAccessStatusDenied = 2,
    VSAccountAccessStatusGranted = 3,
};

typedef NSString *VSCheckAccessOption NS_TYPED_ENUM;
VS_EXTERN VSCheckAccessOption const VSCheckAccessOptionPrompt;

@class VSAccountManager, VSAccountManagerResult, VSAccountMetadata, VSAccountMetadataRequest;

@protocol VSAccountManagerDelegate <NSObject>
@optional
- (BOOL)accountManager:(VSAccountManager *)accountManager shouldAuthenticateAccountProviderWithIdentifier:(NSString *)accountProviderIdentifier;
@end

VS_EXPORT
@interface VSAccountManagerResult : NSObject
- (void)cancel;
@end

VS_EXPORT
@interface VSAccountMetadata : NSObject
@property (nonatomic, readonly, copy, nullable) NSString *accountProviderIdentifier;
@property (nonatomic, readonly, copy, nullable) NSDate *authenticationExpirationDate;
@property (nonatomic, readonly, copy, nullable) NSData *verificationData;
@property (nonatomic, readonly, copy, nullable) NSString *SAMLAttributeQueryResponse;
@end

VS_EXPORT
@interface VSAccountMetadataRequest : NSObject
@property (nonatomic, copy, nullable) NSString *channelIdentifier;
@property (nonatomic, copy) NSArray<NSString *> *supportedAccountProviderIdentifiers;
@property (nonatomic, copy) NSArray<NSString *> *featuredAccountProviderIdentifiers;
@property (nonatomic, copy, nullable) NSString *verificationToken;
@property (nonatomic) BOOL includeAccountProviderIdentifier;
@property (nonatomic) BOOL includeAuthenticationExpirationDate;
@property (nonatomic, copy, nullable) NSString *localizedVideoTitle;
@property (nonatomic, getter=isInterruptionAllowed) BOOL interruptionAllowed;
@property (nonatomic) BOOL forceAuthentication;
@property (nonatomic, copy) NSArray<NSString *> *attributeNames;
@property (nonatomic, copy, nullable) NSArray<NSString *> *supportedAuthenticationSchemes;
@property (nonatomic, copy, nullable) NSString *accountProviderAuthenticationToken;
@end

VS_EXPORT
@interface VSAccountManager : NSObject
@property (nonatomic, weak, nullable) id<VSAccountManagerDelegate> delegate;
- (void)checkAccessStatusWithOptions:(NSDictionary<VSCheckAccessOption, id> *)options
                   completionHandler:(void (^)(VSAccountAccessStatus accessStatus, NSError * _Nullable error))completionHandler;
- (VSAccountManagerResult *)enqueueAccountMetadataRequest:(VSAccountMetadataRequest *)request
                                        completionHandler:(void (^)(VSAccountMetadata * _Nullable metadata, NSError * _Nullable error))completionHandler;
@end

typedef NS_ENUM(NSInteger, VSSubscriptionAccessLevel) {
    VSSubscriptionAccessLevelUnknown = 0,
    VSSubscriptionAccessLevelFreeWithAccount = 1,
    VSSubscriptionAccessLevelPaid = 2,
};

VS_EXPORT
@interface VSSubscription : NSObject
@property (nonatomic, copy, null_resettable) NSDate *expirationDate;
@property (nonatomic) VSSubscriptionAccessLevel accessLevel;
@property (nonatomic, copy, null_resettable) NSArray<NSString *> *tierIdentifiers;
@property (nonatomic, copy, null_resettable) NSString *billingIdentifier;
@end

VS_EXPORT
@interface VSSubscriptionRegistrationCenter : NSObject
+ (instancetype)defaultSubscriptionRegistrationCenter;
- (void)setCurrentSubscription:(nullable VSSubscription *)currentSubscription;
@end

NS_ASSUME_NONNULL_END

#endif
