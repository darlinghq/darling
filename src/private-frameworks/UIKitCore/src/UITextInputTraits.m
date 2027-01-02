/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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
#import "UIKitPrivate.h"
#import <UIKit/UITextInputTraits.h>
#import <objc/runtime.h>
#import "UIInputPrivate.h"

/* The autofill field names, read from a Mac Catalyst process on macOS 27.3. */
UITextContentType const UITextContentTypeName = @"name";
UITextContentType const UITextContentTypeNamePrefix = @"honorifix-prefix";
UITextContentType const UITextContentTypeGivenName = @"given-name";
UITextContentType const UITextContentTypeMiddleName = @"additional-name";
UITextContentType const UITextContentTypeFamilyName = @"family-name";
UITextContentType const UITextContentTypeNameSuffix = @"honorifix-suffix";
UITextContentType const UITextContentTypeNickname = @"nickname";
UITextContentType const UITextContentTypeJobTitle = @"organization-title";
UITextContentType const UITextContentTypeOrganizationName = @"organization";
UITextContentType const UITextContentTypeLocation = @"location";
UITextContentType const UITextContentTypeFullStreetAddress = @"street-address";
UITextContentType const UITextContentTypeStreetAddressLine1 = @"address-line1";
UITextContentType const UITextContentTypeStreetAddressLine2 = @"address-line2";
UITextContentType const UITextContentTypeAddressCity = @"address-level2";
UITextContentType const UITextContentTypeAddressState = @"address-level1";
UITextContentType const UITextContentTypeAddressCityAndState = @"address-level1+2";
UITextContentType const UITextContentTypeSublocality = @"address-level3";
UITextContentType const UITextContentTypeCountryName = @"country-name";
UITextContentType const UITextContentTypePostalCode = @"postal-code";
UITextContentType const UITextContentTypeTelephoneNumber = @"tel";
UITextContentType const UITextContentTypeEmailAddress = @"email";
UITextContentType const UITextContentTypeURL = @"url";
UITextContentType const UITextContentTypeCreditCardNumber = @"cc-number";
UITextContentType const UITextContentTypeUsername = @"username";
UITextContentType const UITextContentTypePassword = @"password";
UITextContentType const UITextContentTypeNewPassword = @"new-password";
UITextContentType const UITextContentTypeOneTimeCode = @"one-time-code";
UITextContentType const UITextContentTypeShipmentTrackingNumber = @"shipment-tracking-number";
UITextContentType const UITextContentTypeFlightNumber = @"flight-number";
UITextContentType const UITextContentTypeDateTime = @"date-time";
UITextContentType const UITextContentTypeCreditCardExpiration = @"cc-exp";
UITextContentType const UITextContentTypeCreditCardExpirationMonth = @"cc-exp-month";
UITextContentType const UITextContentTypeCreditCardExpirationYear = @"cc-exp-year";
UITextContentType const UITextContentTypeCreditCardSecurityCode = @"cc-csc";
UITextContentType const UITextContentTypeCreditCardType = @"cc-type";
UITextContentType const UITextContentTypeCreditCardName = @"cc-name";
UITextContentType const UITextContentTypeCreditCardGivenName = @"cc-given-name";
UITextContentType const UITextContentTypeCreditCardMiddleName = @"cc-additional-name";
UITextContentType const UITextContentTypeCreditCardFamilyName = @"cc-family-name";
UITextContentType const UITextContentTypeBirthdate = @"bday";
UITextContentType const UITextContentTypeBirthdateDay = @"bday-day";
UITextContentType const UITextContentTypeBirthdateMonth = @"bday-month";
UITextContentType const UITextContentTypeBirthdateYear = @"bday-year";

UITextContentType const UITextContentTypeCellularEID = @"esim-eid";
UITextContentType const UITextContentTypeCellularIMEI = @"esim-imei";

/* QUIRK: a text view, text field and search bar have the key "textInputTraits".
 * Its object has the colour of the caret, the system blue until it is set, and
 * answers for the public traits of its owner.  Not documented.  Evidence:
 * black-box observation on macOS 26.7.3 (tier 2).
 * Test: tests/src/uikit_text_input_traits_object.m */
@implementation UITextInputTraits {
	__weak UIView<UITextInputTraits> *_owner;
	__weak UIView *_caret;
	UIColor *_insertionPointColor;
	BOOL _colored;
}

- (instancetype)_initWithOwner:(UIView<UITextInputTraits> *)owner
{
	if ((self = [super init]) != nil) {
		_owner = owner;
		_insertionPointColor = [UIColor systemBlueColor];
	}
	return self;
}

- (UIColor *)insertionPointColor { return _insertionPointColor; }

- (void)setInsertionPointColor:(UIColor *)color
{
	_insertionPointColor = color;
	_colored = YES;
	[_caret setTintColor:color];
}

/* Until a colour is set the caret has the tint colour of its view. */
- (void)_colorCaret:(UIView *)caret
{
	_caret = caret;
	if (_colored)
		[caret setTintColor:_insertionPointColor];
}

/* The public traits are the owner's. */
- (id)valueForUndefinedKey:(NSString *)key
{
	struct objc_method_description trait = protocol_getMethodDescription(@protocol(UITextInputTraits), NSSelectorFromString(key), NO, YES);
	return trait.name != NULL && _owner != nil ? [_owner valueForKey:key] : [super valueForUndefinedKey:key];
}

- (void)setValue:(id)value forUndefinedKey:(NSString *)key
{
	struct objc_method_description trait = protocol_getMethodDescription(@protocol(UITextInputTraits), NSSelectorFromString(key), NO, YES);
	if (trait.name != NULL && _owner != nil)
		[_owner setValue:value forKey:key];
	else
		[super setValue:value forUndefinedKey:key];
}

@end
