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

#ifndef CONTACTS_CNPOSTALADDRESSFORMATTER_H
#define CONTACTS_CNPOSTALADDRESSFORMATTER_H

#import <Contacts/CNPostalAddress.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, CNPostalAddressFormatterStyle) {
	CNPostalAddressFormatterStyleMailingAddress,
} API_AVAILABLE(macos(10.11));

// Formats a postal address in the way of its country, which the ISO country code names.
API_AVAILABLE(macos(10.11))
@interface CNPostalAddressFormatter : NSFormatter

+ (NSString *)stringFromPostalAddress:(CNPostalAddress *)postalAddress style:(CNPostalAddressFormatterStyle)style;
// The text of each part has the attributes CNPostalAddressPropertyAttribute and CNPostalAddressLocalizedPropertyNameAttribute.
+ (NSAttributedString *)attributedStringFromPostalAddress:(CNPostalAddress *)postalAddress style:(CNPostalAddressFormatterStyle)style withDefaultAttributes:(NSDictionary *)attributes;

@property (NS_NONATOMIC_IOSONLY) CNPostalAddressFormatterStyle style;

- (NSString *)stringFromPostalAddress:(CNPostalAddress *)postalAddress;
- (NSAttributedString *)attributedStringFromPostalAddress:(CNPostalAddress *)postalAddress withDefaultAttributes:(NSDictionary *)attributes;

@end

NS_ASSUME_NONNULL_END

#endif
