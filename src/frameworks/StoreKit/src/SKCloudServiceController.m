/*
 This file is part of Darling.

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

#import <StoreKit/SKCloudServiceController.h>
#import <StoreKit/SKError.h>
#include <dispatch/dispatch.h>

// There is no Apple Music account on Darling and no setting to allow access, so access is
// restricted: the documentation tells apps not to prompt for authorization then.

// Nothing posts these: access, capabilities and storefront never change here. The
// strings were read by calling dlsym on each constant of macOS.
// Test: tests/src/storekit_cloud_service.m
NSNotificationName const SKStorefrontIdentifierDidChangeNotification = @"SKStorefrontIdentifierDidChangeNotification";
NSNotificationName const SKCloudServiceCapabilitiesDidChangeNotification = @"SKCloudServiceCapabilitiesDidChangeNotification";
NSNotificationName const SKStorefrontCountryCodeDidChangeNotification = @"SKStorefrontCountryCodeDidChangeNotification";

// GUESS: the documentation names no queue for the handlers; a global one is used.
static void answerLater(dispatch_block_t block)
{
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), block);
}

static NSError *permissionDenied(void)
{
    return [NSError errorWithDomain:SKErrorDomain code:SKErrorCloudServicePermissionDenied userInfo:nil];
}

static void answerDenied(void (^completionHandler)(NSString *, NSError *))
{
    if (completionHandler != nil) {
        answerLater(^{ completionHandler(nil, permissionDenied()); });
    }
}

@implementation SKCloudServiceController

+ (SKCloudServiceAuthorizationStatus)authorizationStatus
{
    return SKCloudServiceAuthorizationStatusRestricted;
}

+ (void)requestAuthorization:(void (^)(SKCloudServiceAuthorizationStatus))completionHandler
{
    if (completionHandler != nil) {
        answerLater(^{ completionHandler(SKCloudServiceAuthorizationStatusRestricted); });
    }
}

- (void)requestCapabilitiesWithCompletionHandler:(void (^)(SKCloudServiceCapability, NSError *))completionHandler
{
    if (completionHandler != nil) {
        answerLater(^{ completionHandler(SKCloudServiceCapabilityNone, permissionDenied()); });
    }
}

- (void)requestStorefrontIdentifierWithCompletionHandler:(void (^)(NSString *, NSError *))completionHandler
{
    answerDenied(completionHandler);
}

- (void)requestStorefrontCountryCodeWithCompletionHandler:(void (^)(NSString *, NSError *))completionHandler
{
    answerDenied(completionHandler);
}

- (void)requestUserTokenForDeveloperToken:(NSString *)developerToken
                        completionHandler:(void (^)(NSString *, NSError *))completionHandler
{
    answerDenied(completionHandler);
}

@end
