/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <AddressBook/ABGlobals.h>

NSString *const kABDatabaseChangedNotification=@"ABDatabaseChangedNotification";
NSString *const kABDatabaseChangedExternallyNotification=@"ABDatabaseChangedExternallyNotification";

NSString *const kABUIDProperty=@"UID";
// The documentation gives no string value; reading the exported constant on macOS 26.7.3 and 10.14.4 gives "GroupName".
// Test: tests/src/addressbook_group_name_property.m
NSString *const kABGroupNameProperty=@"GroupName";
// The documentation gives no string values for the person property constants; reading the exported constants on macOS
// 26.7.3 and 10.14.4 gives the strings below (the department and the other dates keep an "AB" prefix there, the rest do not).
// Test: tests/src/addressbook_property_strings.m
NSString *const kABAddressProperty=@"Address";
NSString *const kABBirthdayProperty=@"Birthday";
NSString *const kABDepartmentProperty=@"ABDepartment";
NSString *const kABEmailProperty=@"Email";
NSString *const kABFirstNameProperty=@"First";
// The documentation gives no string value; reading the exported constant on macOS 26.7.3 and 10.14.4 gives "HomePage".
// Test: tests/src/addressbook_homepage_property.m
NSString *const kABHomePageProperty=@"HomePage";
NSString *const kABInstantMessageProperty=@"InstantMessage";
NSString *const kABJobTitleProperty=@"JobTitle";
NSString *const kABLastNameProperty=@"Last";
NSString *const kABMaidenNameProperty=@"MaidenName";
NSString *const kABMiddleNameProperty=@"Middle";
NSString *const kABNicknameProperty=@"Nickname";
NSString *const kABOrganizationProperty=@"Organization";
NSString *const kABOtherDatesProperty=@"ABDate";
NSString *const kABPhoneProperty=@"Phone";
NSString *const kABTitleProperty=@"Title";
NSString *const kABURLsProperty=@"URLs";
NSString *const kABSuffixProperty = @"Suffix";

// Label strings from a black-box probe on macOS 26.1 (public symbols, dlsym/NSLog).
// Test: tests/src/addressbook_label_constants.m
NSString *const kABHomeLabel=@"_$!<Home>!$_";
NSString *const kABWorkLabel=@"_$!<Work>!$_";
NSString *const kABOtherLabel=@"_$!<Other>!$_";
NSString *const kABHomePageLabel=@"_$!<HomePage>!$_";
NSString *const kABAnniversaryLabel=@"_$!<Anniversary>!$_";
NSString *const kABAssistantLabel=@"_$!<Assistant>!$_";
NSString *const kABFatherLabel=@"_$!<Father>!$_";
NSString *const kABMotherLabel=@"_$!<Mother>!$_";
NSString *const kABParentLabel=@"_$!<Parent>!$_";
NSString *const kABBrotherLabel=@"_$!<Brother>!$_";
NSString *const kABSisterLabel=@"_$!<Sister>!$_";
NSString *const kABChildLabel=@"_$!<Child>!$_";
NSString *const kABFriendLabel=@"_$!<Friend>!$_";
NSString *const kABSpouseLabel=@"_$!<Spouse>!$_";
NSString *const kABPartnerLabel=@"_$!<Partner>!$_";
NSString *const kABManagerLabel=@"_$!<Manager>!$_";
NSString *const kABEmailHomeLabel=@"_$!<Home>!$_";
NSString *const kABEmailWorkLabel=@"_$!<Work>!$_";
NSString *const kABAddressHomeLabel=@"_$!<Home>!$_";
NSString *const kABAddressWorkLabel=@"_$!<Work>!$_";
NSString *const kABPhoneHomeLabel=@"_$!<Home>!$_";
NSString *const kABPhoneWorkLabel=@"_$!<Work>!$_";
NSString *const kABPhoneMobileLabel=@"_$!<Mobile>!$_";
NSString *const kABPhoneMainLabel=@"_$!<Main>!$_";
NSString *const kABPhoneiPhoneLabel=@"iPhone";

// Values from a black-box probe on macOS 26.1 (arm64 and x86_64 under Rosetta identical), read with dlsym through AddressBook.
// Test: tests/addressbook-instant-message-constants.m
NSString *const kABAIMInstantProperty=@"AIMInstant";
NSString *const kABICQInstantProperty=@"ICQInstant";
NSString *const kABJabberInstantProperty=@"JabberInstant";
NSString *const kABMSNInstantProperty=@"MSNInstant";
NSString *const kABYahooInstantProperty=@"YahooInstant";
NSString *const kABAIMHomeLabel=@"_$!<Home>!$_";
NSString *const kABAIMWorkLabel=@"_$!<Work>!$_";
NSString *const kABICQHomeLabel=@"_$!<Home>!$_";
NSString *const kABICQWorkLabel=@"_$!<Work>!$_";
NSString *const kABJabberHomeLabel=@"_$!<Home>!$_";
NSString *const kABJabberWorkLabel=@"_$!<Work>!$_";
NSString *const kABMSNHomeLabel=@"_$!<Home>!$_";
NSString *const kABMSNWorkLabel=@"_$!<Work>!$_";
NSString *const kABYahooHomeLabel=@"_$!<Home>!$_";
NSString *const kABYahooWorkLabel=@"_$!<Work>!$_";
NSString *const kABAIMMobileMeLabel=@"MobileMe";
NSString *const kABInstantMessageUsernameKey=@"InstantMessageUsername";
NSString *const kABInstantMessageServiceKey=@"InstantMessageService";
NSString *const kABInstantMessageServiceAIM=@"AIMInstant";
NSString *const kABInstantMessageServiceFacebook=@"FacebookInstant";
NSString *const kABInstantMessageServiceGaduGadu=@"GaduGaduInstant";
NSString *const kABInstantMessageServiceGoogleTalk=@"GoogleTalkInstant";
NSString *const kABInstantMessageServiceICQ=@"ICQInstant";
NSString *const kABInstantMessageServiceJabber=@"JabberInstant";
NSString *const kABInstantMessageServiceMSN=@"MSNInstant";
NSString *const kABInstantMessageServiceQQ=@"QQInstant";
NSString *const kABInstantMessageServiceSkype=@"SkypeInstant";
NSString *const kABInstantMessageServiceYahoo=@"YahooInstant";

NSString *const kABPersonFlags=@"ABPersonFlags";

NSString *const kABDeletedRecords=@"ABDeletedRecords";
NSString *const kABInsertedRecords=@"ABInsertedRecords";
NSString *const kABUpdatedRecords=@"ABUpdatedRecords";

// This one is not exported by any header but is required by libraries
NSString *const kABRestoreFromBackup=@"ABRestoreFromBackup";
