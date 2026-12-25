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

#import <StoreKit/SKAdNetwork.h>
#import <StoreKit/SKStoreProductParameters.h>

// The values are those a Mac Catalyst process reports on macOS 26.7.3 (black-box observation); the documentation
// gives only the names. Test: tests/src/storekit-ad-network.m
NSString *const SKStoreProductParameterITunesItemIdentifier = @"id";
NSString *const SKStoreProductParameterProductIdentifier = @"offerName";
NSString *const SKStoreProductParameterCustomProductPageIdentifier = @"ppid";
NSString *const SKStoreProductParameterAffiliateToken = @"at";
NSString *const SKStoreProductParameterCampaignToken = @"ct";
NSString *const SKStoreProductParameterProviderToken = @"pt";
NSString *const SKStoreProductParameterAdvertisingPartnerToken = @"advp";
NSString *const SKStoreProductParameterAdNetworkAttributionSignature = @"adNetworkAttributionSignature";
NSString *const SKStoreProductParameterAdNetworkCampaignIdentifier = @"adNetworkCampaignId";
NSString *const SKStoreProductParameterAdNetworkIdentifier = @"adNetworkId";
NSString *const SKStoreProductParameterAdNetworkNonce = @"adNetworkNonce";
NSString *const SKStoreProductParameterAdNetworkSourceAppStoreIdentifier = @"adNetworkSourceAppStoreIdentifier";
NSString *const SKStoreProductParameterAdNetworkSourceIdentifier = @"sourceIdentifier";
NSString *const SKStoreProductParameterAdNetworkTimestamp = @"adNetworkImpressionTimestamp";
NSString *const SKStoreProductParameterAdNetworkVersion = @"adNetworkPayloadVersion";

SKAdNetworkCoarseConversionValue const SKAdNetworkCoarseConversionValueHigh = @"high";
SKAdNetworkCoarseConversionValue const SKAdNetworkCoarseConversionValueMedium = @"medium";
SKAdNetworkCoarseConversionValue const SKAdNetworkCoarseConversionValueLow = @"low";

NSErrorDomain const SKANErrorDomain = @"SKANErrorDomain";

#ifdef __OBJC2__

@implementation SKAdImpression

- (instancetype)initWithSourceAppStoreItemIdentifier:(NSNumber *)sourceAppStoreItemIdentifier
                    advertisedAppStoreItemIdentifier:(NSNumber *)advertisedAppStoreItemIdentifier
                                 adNetworkIdentifier:(NSString *)adNetworkIdentifier
                                adCampaignIdentifier:(NSNumber *)adCampaignIdentifier
                              adImpressionIdentifier:(NSString *)adImpressionIdentifier
                                           timestamp:(NSNumber *)timestamp
                                           signature:(NSString *)signature
                                             version:(NSString *)version
{
    if (!(self = [super init]))
        return nil;
    self.sourceAppStoreItemIdentifier = sourceAppStoreItemIdentifier;
    self.advertisedAppStoreItemIdentifier = advertisedAppStoreItemIdentifier;
    self.adNetworkIdentifier = adNetworkIdentifier;
    self.adCampaignIdentifier = adCampaignIdentifier;
    self.adImpressionIdentifier = adImpressionIdentifier;
    self.timestamp = timestamp;
    self.signature = signature;
    self.version = version;
    return self;
}

- (void)dealloc
{
    [_sourceAppStoreItemIdentifier release];
    [_advertisedAppStoreItemIdentifier release];
    [_adNetworkIdentifier release];
    [_adCampaignIdentifier release];
    [_sourceIdentifier release];
    [_adImpressionIdentifier release];
    [_adType release];
    [_adDescription release];
    [_adPurchaserName release];
    [_timestamp release];
    [_signature release];
    [_version release];
    [super dealloc];
}

@end

// Nothing records the values, so every update and impression succeeds. The handlers are called later, never from
// within the call.
static void completeLater(void (^completion)(NSError *))
{
    if (completion == nil)
        return;
    void (^copied)(NSError *) = [completion copy];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        copied(nil);
        [copied release];
    });
}

@implementation SKAdNetwork

+ (void)registerAppForAdNetworkAttribution
{
}

+ (void)updateConversionValue:(NSInteger)conversionValue
{
}

+ (void)updatePostbackConversionValue:(NSInteger)conversionValue completionHandler:(void (^)(NSError *))completion
{
    completeLater(completion);
}

+ (void)updatePostbackConversionValue:(NSInteger)fineValue coarseValue:(SKAdNetworkCoarseConversionValue)coarseValue
                    completionHandler:(void (^)(NSError *))completion
{
    completeLater(completion);
}

+ (void)updatePostbackConversionValue:(NSInteger)fineValue coarseValue:(SKAdNetworkCoarseConversionValue)coarseValue
                           lockWindow:(BOOL)lockWindow completionHandler:(void (^)(NSError *))completion
{
    completeLater(completion);
}

+ (void)startImpression:(SKAdImpression *)impression completionHandler:(void (^)(NSError *))completion
{
    completeLater(completion);
}

+ (void)endImpression:(SKAdImpression *)impression completionHandler:(void (^)(NSError *))completion
{
    completeLater(completion);
}

@end

#endif // __OBJC2__
