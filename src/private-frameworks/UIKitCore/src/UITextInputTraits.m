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
