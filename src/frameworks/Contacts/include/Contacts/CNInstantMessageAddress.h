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

#ifndef CONTACTS_CNINSTANTMESSAGEADDRESS_H
#define CONTACTS_CNINSTANTMESSAGEADDRESS_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

extern NSString * const CNInstantMessageAddressServiceKey API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageAddressUsernameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceAIM API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceFacebook API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceGaduGadu API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceGoogleTalk API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceICQ API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceJabber API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceMSN API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceQQ API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceSkype API_AVAILABLE(macos(10.11));
extern NSString * const CNInstantMessageServiceYahoo API_AVAILABLE(macos(10.11));

// The address of a contact at an instant message service.
API_AVAILABLE(macos(10.11))
@interface CNInstantMessageAddress : NSObject <NSCopying, NSSecureCoding>

@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *username;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *service;

- (instancetype)initWithUsername:(NSString *)username service:(NSString *)service;

+ (NSString *)localizedStringForKey:(NSString *)key;
+ (NSString *)localizedStringForService:(NSString *)service;

@end

NS_ASSUME_NONNULL_END

#endif
