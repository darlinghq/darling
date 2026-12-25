/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// 42 public constants. Darling's AddressBook is a stub: there are no records,
// and nothing posts the notifications. Values are those of macOS 26.7.3.
// Test: tests/src/addressbook_app_constants.m

#import <Foundation/Foundation.h>
#import <AddressBook/ABGlobals.h>

NSString *ABAddressBookErrorDomain = @"ABAddressBookErrorDomain";
NSString *ABMultiValueIdentifiersErrorKey = @"ABMultiValueIdentifiersErrorKey";
NSString *const ABPeoplePickerDisplayedPropertyDidChangeNotification = @"ABPeoplePickerDisplayedPropertyDidChangeNotification";
NSString *const ABPeoplePickerGroupSelectionDidChangeNotification = @"ABPeoplePickerGroupSelectionDidChangeNotification";
NSString *const ABPeoplePickerNameSelectionDidChangeNotification = @"ABPeoplePickerNameSelectionDidChangeNotification";
NSString *const ABPeoplePickerValueSelectionDidChangeNotification = @"ABPeoplePickerValueSelectionDidChangeNotification";
NSString *const kABAddressCityKey = @"City";
NSString *const kABAddressCountryCodeKey = @"CountryCode";
NSString *const kABAddressCountryKey = @"Country";
NSString *const kABAddressStateKey = @"State";
NSString *const kABAddressStreetKey = @"Street";
NSString *const kABAddressZIPKey = @"ZIP";
NSString *const kABAlternateBirthdayComponentsProperty = @"AlternateBirthdayComponents";
NSString *const kABBirthdayComponentsProperty = @"BirthdayComponents";
NSString *const kABCalendarURIsProperty = @"calendarURIs";
NSString *const kABCreationDateProperty = @"Creation";
NSString *const kABEmailMobileMeLabel = @"MobileMe";
NSString *const kABFirstNamePhoneticProperty = @"FirstPhonetic";
NSString *const kABLastNamePhoneticProperty = @"LastPhonetic";
NSString *const kABMiddleNamePhoneticProperty = @"MiddlePhonetic";
NSString *const kABMobileMeLabel = @"MobileMe";
NSString *const kABModificationDateProperty = @"Modification";
NSString *const kABNoteProperty = @"Note";
NSString *const kABOrganizationPhoneticProperty = @"OrganizationPhonetic";
NSString *const kABOtherDateComponentsProperty = @"ABDateComponents";
NSString *const kABPhoneHomeFAXLabel = @"_$!<HomeFAX>!$_";
NSString *const kABPhonePagerLabel = @"_$!<Pager>!$_";
NSString *const kABPhoneWorkFAXLabel = @"_$!<WorkFAX>!$_";
NSString *const kABRelatedNamesProperty = @"ABRelatedNames";
NSString *const kABSocialProfileProperty = @"SocialProfile";
NSString *const kABSocialProfileServiceFacebook = @"Facebook";
NSString *const kABSocialProfileServiceFlickr = @"Flickr";
NSString *const kABSocialProfileServiceKey = @"serviceName";
NSString *const kABSocialProfileServiceLinkedIn = @"LinkedIn";
NSString *const kABSocialProfileServiceMySpace = @"MySpace";
NSString *const kABSocialProfileServiceSinaWeibo = @"SinaWeibo";
NSString *const kABSocialProfileServiceTencentWeibo = @"TencentWeibo";
NSString *const kABSocialProfileServiceTwitter = @"Twitter";
NSString *const kABSocialProfileServiceYelp = @"Yelp";
NSString *const kABSocialProfileURLKey = @"url";
NSString *const kABSocialProfileUserIdentifierKey = @"userIdentifier";
NSString *const kABSocialProfileUsernameKey = @"username";
