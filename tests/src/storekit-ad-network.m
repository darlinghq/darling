// CFLAGS: -framework Foundation -framework StoreKit
// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: StoreKit's product parameter keys and ad network constants have the values a Mac Catalyst process
// reports on macOS 26.7.3 (black-box observation). An SKAdImpression starts with every property nil and keeps
// what its initializer is given. SKAdNetwork's updates and impressions call their handlers without an error,
// since Darling sends no attribution postbacks.
#import <Foundation/Foundation.h>
#import <StoreKit/StoreKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *label)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}
static void same(NSString *value, NSString *expected, const char *label)
{
    expect([value isEqualToString:expected], label);
}

int main(void)
{
    @autoreleasepool {
        same(SKStoreProductParameterITunesItemIdentifier, @"id", "ITunesItemIdentifier");
        same(SKStoreProductParameterProductIdentifier, @"offerName", "ProductIdentifier");
        same(SKStoreProductParameterCustomProductPageIdentifier, @"ppid", "CustomProductPageIdentifier");
        same(SKStoreProductParameterAffiliateToken, @"at", "AffiliateToken");
        same(SKStoreProductParameterCampaignToken, @"ct", "CampaignToken");
        same(SKStoreProductParameterProviderToken, @"pt", "ProviderToken");
        same(SKStoreProductParameterAdvertisingPartnerToken, @"advp", "AdvertisingPartnerToken");
        same(SKStoreProductParameterAdNetworkAttributionSignature, @"adNetworkAttributionSignature", "AdNetworkAttributionSignature");
        same(SKStoreProductParameterAdNetworkCampaignIdentifier, @"adNetworkCampaignId", "AdNetworkCampaignIdentifier");
        same(SKStoreProductParameterAdNetworkIdentifier, @"adNetworkId", "AdNetworkIdentifier");
        same(SKStoreProductParameterAdNetworkNonce, @"adNetworkNonce", "AdNetworkNonce");
        same(SKStoreProductParameterAdNetworkSourceAppStoreIdentifier, @"adNetworkSourceAppStoreIdentifier", "AdNetworkSourceAppStoreIdentifier");
        same(SKStoreProductParameterAdNetworkSourceIdentifier, @"sourceIdentifier", "AdNetworkSourceIdentifier");
        same(SKStoreProductParameterAdNetworkTimestamp, @"adNetworkImpressionTimestamp", "AdNetworkTimestamp");
        same(SKStoreProductParameterAdNetworkVersion, @"adNetworkPayloadVersion", "AdNetworkVersion");
        same(SKAdNetworkCoarseConversionValueHigh, @"high", "coarse high");
        same(SKAdNetworkCoarseConversionValueMedium, @"medium", "coarse medium");
        same(SKAdNetworkCoarseConversionValueLow, @"low", "coarse low");
        same(SKANErrorDomain, @"SKANErrorDomain", "SKANErrorDomain");

        SKAdImpression *empty = [[SKAdImpression alloc] init];
        expect(empty.version == nil && empty.timestamp == nil && empty.adType == nil && empty.signature == nil, "a new impression has nil properties");
        SKAdImpression *impression = [[SKAdImpression alloc] initWithSourceAppStoreItemIdentifier:@1 advertisedAppStoreItemIdentifier:@2
            adNetworkIdentifier:@"net" adCampaignIdentifier:@3 adImpressionIdentifier:@"imp" timestamp:@4 signature:@"sig" version:@"4.0"];
        expect([impression.advertisedAppStoreItemIdentifier isEqual:@2] && [impression.adNetworkIdentifier isEqualToString:@"net"]
            && [impression.version isEqualToString:@"4.0"] && [impression.timestamp isEqual:@4], "the initializer keeps its values");

        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        __block BOOL error = NO;
        void (^handler)(NSError *) = ^(NSError *e) {
            error |= e != nil;
            dispatch_semaphore_signal(done);
        };
        [SKAdNetwork updatePostbackConversionValue:5 completionHandler:handler];
        [SKAdNetwork updatePostbackConversionValue:5 coarseValue:SKAdNetworkCoarseConversionValueHigh lockWindow:YES completionHandler:handler];
        [SKAdNetwork startImpression:impression completionHandler:handler];
        [SKAdNetwork endImpression:impression completionHandler:handler];
        int calls = 0;
        while (calls < 4 && dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0)
            calls++;
        expect(calls == 4, "every handler is called");
        expect(!error, "without an error");
        [SKAdNetwork updatePostbackConversionValue:1 completionHandler:nil];
        [SKAdNetwork registerAppForAdNetworkAttribution];
        [SKAdNetwork updateConversionValue:1];
        expect(YES, "a nil handler and the older calls are accepted");
    }
    return failures ? 1 : 0;
}
