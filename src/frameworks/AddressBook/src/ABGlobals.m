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
NSString *const kABAddressProperty=@"ABAddressProperty";
NSString *const kABBirthdayProperty=@"ABBirthdayProperty";
NSString *const kABDepartmentProperty=@"ABDepartmentProperty";
NSString *const kABEmailProperty=@"ABEmailProperty";
NSString *const kABFirstNameProperty=@"ABFirstNameProperty";
// The documentation gives no string value; reading the exported constant on macOS 26.7.3 and 10.14.4 gives "HomePage".
// Test: tests/src/addressbook_homepage_property.m
NSString *const kABHomePageProperty=@"HomePage";
NSString *const kABInstantMessageProperty=@"ABInstantMessageProperty";
NSString *const kABJobTitleProperty=@"ABJobTitleProperty";
NSString *const kABLastNameProperty=@"ABLastNameProperty";
NSString *const kABMaidenNameProperty=@"ABMaidenNameProperty";
NSString *const kABMiddleNameProperty=@"ABMiddleNameProperty";
NSString *const kABNicknameProperty=@"ABNicknameProperty";
NSString *const kABOrganizationProperty=@"ABOrganizationProperty";
NSString *const kABOtherDatesProperty=@"ABOtherDatesProperty";
NSString *const kABPhoneProperty=@"ABPhoneProperty";
NSString *const kABTitleProperty=@"ABTitleProperty";
NSString *const kABURLsProperty=@"ABURLsProperty";
NSString *const kABSuffixProperty = @"Suffix";

NSString *const kABPersonFlags=@"ABPersonFlags";

NSString *const kABDeletedRecords=@"ABDeletedRecords";
NSString *const kABInsertedRecords=@"ABInsertedRecords";
NSString *const kABUpdatedRecords=@"ABUpdatedRecords";

// This one is not exported by any header but is required by libraries
NSString *const kABRestoreFromBackup=@"ABRestoreFromBackup";
