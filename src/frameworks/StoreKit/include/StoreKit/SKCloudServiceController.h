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

// The page lists the cases but no numbers. GUESS: counted from 0 in the listed order.
// NOT TO BE MERGED before these numbers are confirmed on macOS.
typedef NS_ENUM(NSInteger, SKCloudServiceAuthorizationStatus) {
    SKCloudServiceAuthorizationStatusNotDetermined = 0,
    SKCloudServiceAuthorizationStatusDenied = 1,
    SKCloudServiceAuthorizationStatusRestricted = 2,
    SKCloudServiceAuthorizationStatusAuthorized = 3,
};

// Only the empty set is declared: the bit values of the three capabilities are not published.
// GUESS: 0 for None, which the page lists without a number.
typedef NS_OPTIONS(NSUInteger, SKCloudServiceCapability) {
    SKCloudServiceCapabilityNone = 0,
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

- (void)requestCapabilitiesWithCompletionHandler:(void (^)(SKCloudServiceCapability capabilities, NSError *error))completionHandler;
- (void)requestStorefrontIdentifierWithCompletionHandler:(void (^)(NSString *storefrontIdentifier, NSError *error))completionHandler;
- (void)requestStorefrontCountryCodeWithCompletionHandler:(void (^)(NSString *storefrontCountryCode, NSError *error))completionHandler;
- (void)requestUserTokenForDeveloperToken:(NSString *)developerToken
                        completionHandler:(void (^)(NSString *userToken, NSError *error))completionHandler;

@end

#endif
