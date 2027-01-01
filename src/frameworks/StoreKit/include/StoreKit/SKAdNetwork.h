/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Ad network attribution (SKAdNetwork, Mac Catalyst 14). Darling has no App Store and sends no attribution
// postbacks: the values an application reports are accepted and not kept.

#ifndef _StoreKit_SKAdNetwork_H_
#define _StoreKit_SKAdNetwork_H_

#import <Foundation/Foundation.h>

typedef NSString *SKAdNetworkCoarseConversionValue NS_TYPED_ENUM;
FOUNDATION_EXPORT SKAdNetworkCoarseConversionValue const SKAdNetworkCoarseConversionValueHigh;
FOUNDATION_EXPORT SKAdNetworkCoarseConversionValue const SKAdNetworkCoarseConversionValueMedium;
FOUNDATION_EXPORT SKAdNetworkCoarseConversionValue const SKAdNetworkCoarseConversionValueLow;

FOUNDATION_EXPORT NSErrorDomain const SKANErrorDomain;

#ifdef __OBJC2__

NS_ASSUME_NONNULL_BEGIN

// The description of an ad that an application shows, signed by the ad network.
@interface SKAdImpression : NSObject

- (instancetype)initWithSourceAppStoreItemIdentifier:(NSNumber *)sourceAppStoreItemIdentifier
                    advertisedAppStoreItemIdentifier:(NSNumber *)advertisedAppStoreItemIdentifier
                                 adNetworkIdentifier:(NSString *)adNetworkIdentifier
                                adCampaignIdentifier:(NSNumber *)adCampaignIdentifier
                              adImpressionIdentifier:(NSString *)adImpressionIdentifier
                                           timestamp:(NSNumber *)timestamp
                                           signature:(NSString *)signature
                                             version:(NSString *)version;

@property (nonatomic, retain) NSNumber *sourceAppStoreItemIdentifier;
@property (nonatomic, retain) NSNumber *advertisedAppStoreItemIdentifier;
@property (nonatomic, copy) NSString *adNetworkIdentifier;
@property (nonatomic, retain) NSNumber *adCampaignIdentifier;
@property (nonatomic, retain) NSNumber *sourceIdentifier;
@property (nonatomic, copy) NSString *adImpressionIdentifier;
@property (nonatomic, copy, nullable) NSString *adType;
@property (nonatomic, copy, nullable) NSString *adDescription;
@property (nonatomic, copy, nullable) NSString *adPurchaserName;
@property (nonatomic, retain) NSNumber *timestamp;
@property (nonatomic, copy) NSString *signature;
@property (nonatomic, copy) NSString *version;

@end

@interface SKAdNetwork : NSObject

+ (void)registerAppForAdNetworkAttribution;
+ (void)updateConversionValue:(NSInteger)conversionValue;
+ (void)updatePostbackConversionValue:(NSInteger)conversionValue
                    completionHandler:(nullable void (^)(NSError *_Nullable error))completion;
+ (void)updatePostbackConversionValue:(NSInteger)fineValue
                          coarseValue:(SKAdNetworkCoarseConversionValue)coarseValue
                    completionHandler:(nullable void (^)(NSError *_Nullable error))completion;
+ (void)updatePostbackConversionValue:(NSInteger)fineValue
                          coarseValue:(SKAdNetworkCoarseConversionValue)coarseValue
                           lockWindow:(BOOL)lockWindow
                    completionHandler:(nullable void (^)(NSError *_Nullable error))completion;
+ (void)startImpression:(SKAdImpression *)impression completionHandler:(nullable void (^)(NSError *_Nullable error))completion;
+ (void)endImpression:(SKAdImpression *)impression completionHandler:(nullable void (^)(NSError *_Nullable error))completion;

@end

NS_ASSUME_NONNULL_END

#endif // __OBJC2__

#endif
