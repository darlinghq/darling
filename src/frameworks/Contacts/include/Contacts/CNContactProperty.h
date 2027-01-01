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

#import <Foundation/Foundation.h>

@class CNContact;

NS_ASSUME_NONNULL_BEGIN

// One value of a contact: the contact, the key and the value, and for a labeled value its label and identifier.
API_AVAILABLE(macos(10.11))
@interface CNContactProperty : NSObject <NSCopying, NSSecureCoding>

@property (readonly, copy, NS_NONATOMIC_IOSONLY) CNContact *contact;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *key;
@property (readonly, nullable, NS_NONATOMIC_IOSONLY) id value;
@property (readonly, copy, nullable, NS_NONATOMIC_IOSONLY) NSString *identifier;
@property (readonly, copy, nullable, NS_NONATOMIC_IOSONLY) NSString *label;

@end

NS_ASSUME_NONNULL_END
