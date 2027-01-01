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

#ifndef _SKCloudServiceController_H_
#define _SKCloudServiceController_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Numbers: macOS SDK, StoreKit/SKCloudServiceController.h.
typedef NS_ENUM(NSInteger, SKCloudServiceAuthorizationStatus) {
    SKCloudServiceAuthorizationStatusNotDetermined = 0,
    SKCloudServiceAuthorizationStatusDenied = 1,
    SKCloudServiceAuthorizationStatusRestricted = 2,
    SKCloudServiceAuthorizationStatusAuthorized = 3,
};

// Bits: macOS SDK, StoreKit/SKCloudServiceController.h.
typedef NS_OPTIONS(NSUInteger, SKCloudServiceCapability) {
    SKCloudServiceCapabilityNone = 0,
    SKCloudServiceCapabilityMusicCatalogPlayback = 1 << 0,
    SKCloudServiceCapabilityMusicCatalogSubscriptionEligible = 1 << 1,
    SKCloudServiceCapabilityAddToCloudMusicLibrary = 1 << 8,
};

FOUNDATION_EXPORT NSNotificationName const SKStorefrontIdentifierDidChangeNotification
    API_DEPRECATED("Use MusicKit", macos(11.0, 15.0), ios(9.3, 18.0), tvos(9.3, 18.0), watchos(7.0, 11.0));
FOUNDATION_EXPORT NSNotificationName const SKCloudServiceCapabilitiesDidChangeNotification
    API_DEPRECATED("Use MusicKit", macos(11.0, 15.0), ios(9.3, 18.0), tvos(9.3, 18.0), watchos(7.0, 11.0));
FOUNDATION_EXPORT NSNotificationName const SKStorefrontCountryCodeDidChangeNotification
    API_DEPRECATED("Use MusicKit", macos(11.0, 15.0), ios(11.0, 18.0), tvos(11.0, 18.0), watchos(7.0, 11.0));

// Deprecated in macOS 15.0: use MusicKit.
@interface SKCloudServiceController : NSObject

+ (SKCloudServiceAuthorizationStatus)authorizationStatus;
+ (void)requestAuthorization:(void (^)(SKCloudServiceAuthorizationStatus authorizationStatus))completionHandler;

- (void)requestCapabilitiesWithCompletionHandler:(void (^)(SKCloudServiceCapability capabilities, NSError * _Nullable error))completionHandler;
- (void)requestStorefrontIdentifierWithCompletionHandler:(void (^)(NSString * _Nullable storefrontIdentifier, NSError * _Nullable error))completionHandler;
- (void)requestStorefrontCountryCodeWithCompletionHandler:(void (^)(NSString * _Nullable storefrontCountryCode, NSError * _Nullable error))completionHandler;
- (void)requestUserTokenForDeveloperToken:(NSString *)developerToken
                        completionHandler:(void (^)(NSString * _Nullable userToken, NSError * _Nullable error))completionHandler;

@end

NS_ASSUME_NONNULL_END

#endif
