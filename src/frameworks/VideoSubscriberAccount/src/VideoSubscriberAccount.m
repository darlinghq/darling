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

#import <VideoSubscriberAccount/VideoSubscriberAccount.h>
#import <darling-stub-forwarding.h>

NSErrorDomain const VSErrorDomain = @"VSErrorDomain";
VSCheckAccessOption const VSCheckAccessOptionPrompt = @"VSCheckAccessOptionPrompt";

// GUESS: private notification name; string value follows the symbol name.
VS_EXPORT NSNotificationName const VSAccountStoreDidChangeNotification = @"VSAccountStoreDidChangeNotification";

static NSError *VSUnsupportedError(void)
{
    return [NSError errorWithDomain:VSErrorDomain code:VSErrorCodeUnsupported userInfo:nil];
}

@implementation VSAccountManagerResult

- (void)cancel
{
    // No in-flight TV provider service exists on Darling; enqueued requests complete immediately as unsupported.
}

@end

@implementation VSAccountMetadata
@end

@implementation VSAccountMetadataRequest

- (instancetype)init
{
    if (!(self = [super init]))
        return nil;
    _supportedAccountProviderIdentifiers = @[];
    _featuredAccountProviderIdentifiers = @[];
    _attributeNames = @[];
    return self;
}

@end

@implementation VSAccountManager

- (void)checkAccessStatusWithOptions:(NSDictionary<VSCheckAccessOption, id> *)options
                   completionHandler:(void (^)(VSAccountAccessStatus, NSError *))completionHandler
{
    if (!completionHandler)
        return;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completionHandler(VSAccountAccessStatusDenied, VSUnsupportedError());
    });
}

- (VSAccountManagerResult *)enqueueAccountMetadataRequest:(VSAccountMetadataRequest *)request
                                        completionHandler:(void (^)(VSAccountMetadata *, NSError *))completionHandler
{
    VSAccountManagerResult *result = [[VSAccountManagerResult alloc] init];
    if (completionHandler) {
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
            completionHandler(nil, VSUnsupportedError());
        });
    }
    return result;
}

@end

@implementation VSSubscription

- (instancetype)init
{
    if (!(self = [super init]))
        return nil;
    _expirationDate = [NSDate distantFuture];
    _tierIdentifiers = @[];
    _billingIdentifier = @"";
    return self;
}

- (void)setExpirationDate:(NSDate *)expirationDate
{
    _expirationDate = expirationDate ? [expirationDate copy] : [NSDate distantFuture];
}

- (void)setTierIdentifiers:(NSArray<NSString *> *)tierIdentifiers
{
    _tierIdentifiers = tierIdentifiers ? [tierIdentifiers copy] : @[];
}

- (void)setBillingIdentifier:(NSString *)billingIdentifier
{
    _billingIdentifier = billingIdentifier ? [billingIdentifier copy] : @"";
}

@end

@implementation VSSubscriptionRegistrationCenter {
    VSSubscription *_currentSubscription;
}

+ (instancetype)defaultSubscriptionRegistrationCenter
{
    static VSSubscriptionRegistrationCenter *center;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        center = [[self alloc] init];
    });
    return center;
}

- (void)setCurrentSubscription:(VSSubscription *)currentSubscription
{
    @synchronized(self) {
        _currentSubscription = currentSubscription;
    }
}

@end

// GUESS: private class; members are unobserved, so unimplemented messages log and return nil.
VS_EXPORT
@interface VSAccountChannelsCenter : NSObject
@end

@implementation VSAccountChannelsCenter

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
    return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
    DarlingStubForwardInvocation(self, invocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
    return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
    DarlingStubForwardInvocation(self, invocation);
}

@end
