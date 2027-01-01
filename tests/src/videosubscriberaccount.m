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

#import <Foundation/Foundation.h>
#import <VideoSubscriberAccount/VideoSubscriberAccount.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures = 0;

static void expect(BOOL cond, const char *what)
{
    printf("%s %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond)
        failures++;
}

int main(void)
{
    setbuf(stdout, NULL);

    @autoreleasepool {
        const char *syms[] = {
            "OBJC_CLASS_$_VSAccountChannelsCenter",
            "VSAccountStoreDidChangeNotification",
            "VSErrorDomain",
            "VSCheckAccessOptionPrompt",
            "OBJC_CLASS_$_VSAccountManager",
            "OBJC_CLASS_$_VSAccountManagerResult",
            "OBJC_CLASS_$_VSAccountMetadata",
            "OBJC_CLASS_$_VSAccountMetadataRequest",
            "OBJC_CLASS_$_VSSubscription",
            "OBJC_CLASS_$_VSSubscriptionRegistrationCenter",
        };
        for (size_t i = 0; i < sizeof(syms) / sizeof(syms[0]); i++) {
            char msg[128];
            snprintf(msg, sizeof(msg), "export %s", syms[i]);
            expect(dlsym(RTLD_DEFAULT, syms[i]) != NULL, msg);
        }

        expect([VSErrorDomain isEqualToString:@"VSErrorDomain"], "VSErrorDomain value");
        expect([VSCheckAccessOptionPrompt isEqualToString:@"VSCheckAccessOptionPrompt"], "VSCheckAccessOptionPrompt value");

        NSNotificationName const *notifPtr = (NSNotificationName const *)dlsym(RTLD_DEFAULT, "VSAccountStoreDidChangeNotification");
        expect(notifPtr != NULL && *notifPtr != nil && (*notifPtr).length > 0, "VSAccountStoreDidChangeNotification resolves to non-empty string");

        // VSAccountManager checkAccessStatusWithOptions: (including nil completionHandler)
        VSAccountManager *mgr = [[VSAccountManager alloc] init];
        void (^nilAccessHandler)(VSAccountAccessStatus, NSError *) = nil;
        [mgr checkAccessStatusWithOptions:@{} completionHandler:nilAccessHandler];
        expect(YES, "checkAccessStatus tolerates nil completionHandler");

        dispatch_semaphore_t sema1 = dispatch_semaphore_create(0);
        __block VSAccountAccessStatus gotStatus = VSAccountAccessStatusGranted;
        __block NSError *gotError1 = nil;
        [mgr checkAccessStatusWithOptions:@{VSCheckAccessOptionPrompt: @NO}
                        completionHandler:^(VSAccountAccessStatus status, NSError *error) {
                            gotStatus = status;
                            gotError1 = error;
                            dispatch_semaphore_signal(sema1);
                        }];
        long waited1 = dispatch_semaphore_wait(sema1, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        expect(waited1 == 0, "checkAccessStatus completion fired");
        expect(gotStatus == VSAccountAccessStatusDenied, "checkAccessStatus reports Denied");
        expect([gotError1.domain isEqualToString:VSErrorDomain] && gotError1.code == VSErrorCodeUnsupported, "checkAccessStatus reports VSErrorCodeUnsupported");

        // VSAccountMetadataRequest defaults and enqueueAccountMetadataRequest:
        VSAccountMetadataRequest *req = [[VSAccountMetadataRequest alloc] init];
        expect(req.supportedAccountProviderIdentifiers != nil && req.supportedAccountProviderIdentifiers.count == 0, "VSAccountMetadataRequest defaults supportedAccountProviderIdentifiers to empty array");
        expect(req.attributeNames != nil && req.attributeNames.count == 0, "VSAccountMetadataRequest defaults attributeNames to empty array");
        req.channelIdentifier = @"ch-1";
        req.includeAccountProviderIdentifier = YES;
        expect([req.channelIdentifier isEqualToString:@"ch-1"] && req.includeAccountProviderIdentifier, "VSAccountMetadataRequest stores properties");

        void (^nilMetaHandler)(VSAccountMetadata *, NSError *) = nil;
        VSAccountManagerResult *nilHandlerRes = [mgr enqueueAccountMetadataRequest:req completionHandler:nilMetaHandler];
        expect(nilHandlerRes != nil, "enqueueAccountMetadataRequest tolerates nil completionHandler");

        dispatch_semaphore_t sema2 = dispatch_semaphore_create(0);
        __block VSAccountMetadata *gotMeta = (id)[NSNull null];
        __block NSError *gotError2 = nil;
        VSAccountManagerResult *result = [mgr enqueueAccountMetadataRequest:req
                                                          completionHandler:^(VSAccountMetadata *meta, NSError *error) {
                                                              gotMeta = meta;
                                                              gotError2 = error;
                                                              dispatch_semaphore_signal(sema2);
                                                          }];
        expect(result != nil, "enqueueAccountMetadataRequest returns VSAccountManagerResult");
        [result cancel];
        long waited2 = dispatch_semaphore_wait(sema2, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        expect(waited2 == 0, "enqueueAccountMetadataRequest completion fired");
        expect(gotMeta == nil, "enqueueAccountMetadataRequest returns nil metadata");
        expect([gotError2.domain isEqualToString:VSErrorDomain] && gotError2.code == VSErrorCodeUnsupported, "enqueueAccountMetadataRequest reports VSErrorCodeUnsupported");

        // VSSubscription null_resettable properties: set mutable non-nil values, verify copy, then reset with nil
        VSSubscription *sub = [[VSSubscription alloc] init];
        expect([sub.expirationDate isEqualToDate:[NSDate distantFuture]], "VSSubscription defaults expirationDate to distantFuture");
        expect(sub.tierIdentifiers != nil && sub.tierIdentifiers.count == 0, "VSSubscription defaults tierIdentifiers to empty array");
        expect([sub.billingIdentifier isEqualToString:@""], "VSSubscription defaults billingIdentifier to empty string");

        NSDate *customDate = [NSDate dateWithTimeIntervalSince1970:1700000000];
        NSMutableArray<NSString *> *mutTiers = [NSMutableArray arrayWithObject:@"tier-a"];
        NSMutableString *mutBilling = [NSMutableString stringWithString:@"bill-1"];
        sub.expirationDate = customDate;
        sub.tierIdentifiers = mutTiers;
        sub.billingIdentifier = mutBilling;
        [mutTiers addObject:@"tier-b"];
        [mutBilling appendString:@"-mut"];
        expect([sub.expirationDate isEqualToDate:customDate], "VSSubscription stores non-nil expirationDate");
        expect([sub.tierIdentifiers isEqualToArray:@[@"tier-a"]], "VSSubscription copies mutable tierIdentifiers");
        expect([sub.billingIdentifier isEqualToString:@"bill-1"], "VSSubscription copies mutable billingIdentifier");

        sub.expirationDate = nil;
        sub.tierIdentifiers = nil;
        sub.billingIdentifier = nil;
        expect([sub.expirationDate isEqualToDate:[NSDate distantFuture]], "VSSubscription resets expirationDate to distantFuture on nil");
        expect(sub.tierIdentifiers != nil && sub.tierIdentifiers.count == 0, "VSSubscription resets tierIdentifiers to empty array on nil");
        expect([sub.billingIdentifier isEqualToString:@""], "VSSubscription resets billingIdentifier to empty string on nil");

        VSSubscriptionRegistrationCenter *c1 = [VSSubscriptionRegistrationCenter defaultSubscriptionRegistrationCenter];
        VSSubscriptionRegistrationCenter *c2 = [VSSubscriptionRegistrationCenter defaultSubscriptionRegistrationCenter];
        expect(c1 != nil && c1 == c2, "defaultSubscriptionRegistrationCenter returns singleton");
        [c1 setCurrentSubscription:sub];
        [c1 setCurrentSubscription:nil];
        expect(YES, "setCurrentSubscription accepts subscription and nil");

        // VSAccountChannelsCenter placeholder forwarding (class, zero-arg, and colon-bearing selectors)
        Class channelsClass = NSClassFromString(@"VSAccountChannelsCenter");
        expect(channelsClass != Nil, "VSAccountChannelsCenter resolves via NSClassFromString");
        id channelsCenter = [[channelsClass alloc] init];
        expect(channelsCenter != nil, "VSAccountChannelsCenter allocates");
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warc-performSelector-leaks"
        id sharedRes = [channelsClass performSelector:NSSelectorFromString(@"sharedCenter")];
        id instRes = [channelsCenter performSelector:NSSelectorFromString(@"identityProviderFetchAllAccountParameters")];
        id argRes = [channelsCenter performSelector:NSSelectorFromString(@"fetchAccountChannelsWithCompletionHandler:") withObject:nil];
#pragma clang diagnostic pop
        expect(sharedRes == nil && instRes == nil && argRes == nil, "VSAccountChannelsCenter unimplemented selectors answer nil");
    }

    printf("%s\n", failures == 0 ? "PASS all" : "FAIL");
    return failures == 0 ? 0 : 1;
}
