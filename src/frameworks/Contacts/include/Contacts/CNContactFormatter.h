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

#ifndef CONTACTS_CNCONTACTFORMATTER_H
#define CONTACTS_CNCONTACTFORMATTER_H

#import <Contacts/CNContact.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, CNContactFormatterStyle) {
	CNContactFormatterStyleFullName,
	CNContactFormatterStylePhoneticFullName,
} API_AVAILABLE(macos(10.11));

typedef NS_ENUM(NSInteger, CNContactDisplayNameOrder) {
	CNContactDisplayNameOrderUserDefault,
	CNContactDisplayNameOrderGivenNameFirst,
	CNContactDisplayNameOrderFamilyNameFirst,
} API_AVAILABLE(macos(10.11));

// Formats the name of a contact. The methods give nil for a contact without a name.
API_AVAILABLE(macos(10.11))
@interface CNContactFormatter : NSFormatter <NSSecureCoding>

+ (id<CNKeyDescriptor>)descriptorForRequiredKeysForStyle:(CNContactFormatterStyle)style;
@property (class, readonly, copy, NS_NONATOMIC_IOSONLY) id<CNKeyDescriptor> descriptorForRequiredKeysForNameOrder API_AVAILABLE(macos(10.11));
@property (class, readonly, copy, NS_NONATOMIC_IOSONLY) id<CNKeyDescriptor> descriptorForRequiredKeysForDelimiter API_AVAILABLE(macos(10.11));

+ (nullable NSString *)stringFromContact:(CNContact *)contact style:(CNContactFormatterStyle)style;
+ (nullable NSAttributedString *)attributedStringFromContact:(CNContact *)contact style:(CNContactFormatterStyle)style defaultAttributes:(nullable NSDictionary *)attributes;

+ (CNContactDisplayNameOrder)nameOrderForContact:(CNContact *)contact;
+ (NSString *)delimiterForContact:(CNContact *)contact;

@property (NS_NONATOMIC_IOSONLY) CNContactFormatterStyle style;

- (nullable NSString *)stringFromContact:(CNContact *)contact;
- (nullable NSAttributedString *)attributedStringFromContact:(CNContact *)contact defaultAttributes:(nullable NSDictionary *)attributes;

@end

NS_ASSUME_NONNULL_END

#endif
