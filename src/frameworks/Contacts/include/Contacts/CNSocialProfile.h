/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#ifndef CONTACTS_CNSOCIALPROFILE_H
#define CONTACTS_CNSOCIALPROFILE_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

extern NSString * const CNSocialProfileServiceFacebook API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceFlickr API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceGameCenter API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceKey API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceLinkedIn API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceMySpace API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceSinaWeibo API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceTencentWeibo API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceTwitter API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileServiceYelp API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileURLStringKey API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileUserIdentifierKey API_AVAILABLE(macos(10.11));
extern NSString * const CNSocialProfileUsernameKey API_AVAILABLE(macos(10.11));

// The account of a contact at a social network.
API_AVAILABLE(macos(10.11))
@interface CNSocialProfile : NSObject <NSCopying, NSSecureCoding>

@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *urlString;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *username;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *userIdentifier;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *service;

- (instancetype)initWithUrlString:(nullable NSString *)urlString username:(nullable NSString *)username userIdentifier:(nullable NSString *)userIdentifier service:(nullable NSString *)service;

+ (NSString *)localizedStringForKey:(NSString *)key;
+ (NSString *)localizedStringForService:(NSString *)service;

@end

NS_ASSUME_NONNULL_END

#endif
