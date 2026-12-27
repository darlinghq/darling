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

// Strings that Contacts and Mail import, with the values that dlsym finds on macOS 26.7.3.
// Test: tests/src/app_string_constants_5.m

#import <Foundation/Foundation.h>

NSString *const ABAccountConfigurationDidChangeNotification = @"ABAccountConfigurationDidChangeNotification";
NSString *const ABAccountLDAPSearchBaseKey = @"searchBase";
NSString *const ABAccountLDAPSearchScopeKey = @"searchScopeAsString";
NSString *const ABAccountRepositoryDidChangeNotification = @"ABAccountRepositoryDidChangeNotification";
NSString *const ABAccountStatusDidChangeNotification = @"ABAccountStatusDidChangeNotification";
NSString *const ABAccountStatusStateKey = @"status";
NSString *const ABBaseLDAPSearchScopeType = @"base";
NSString *const ABCardViewAddressingGrammarsKey = @"addressingGrammars";
NSString *const ABCardViewAlternateBirthdayComponentsKey = @"nonGregorianBirthday";
NSString *const ABCardViewBirthdayComponentsKey = @"birthday";
NSString *const ABCardViewDepartmentNameKey = @"departmentName";
NSString *const ABCardViewEmailAddressesKey = @"emailAddresses";
NSString *const ABCardViewInstantMessageAddressesKey = @"instantMessageAddresses";
NSString *const ABCardViewJobTitleKey = @"jobTitle";
NSString *const ABCardViewMaidenNameKey = @"previousFamilyName";
NSString *const ABCardViewMiddleNameKey = @"middleName";
NSString *const ABCardViewNameSuffixKey = @"nameSuffix";
NSString *const ABCardViewNameTitleKey = @"namePrefix";
NSString *const ABCardViewNicknameKey = @"nickname";
NSString *const ABCardViewOtherDateComponentsKey = @"dates";
NSString *const ABCardViewPhoneNumbersKey = @"phoneNumbers";
NSString *const ABCardViewPhoneticCompanyNameKey = @"phoneticOrganizationName";
NSString *const ABCardViewPhoneticFirstNameKey = @"phoneticGivenName";
NSString *const ABCardViewPostalAddressesKey = @"postalAddresses";
NSString *const ABCardViewRelatedNamesKey = @"contactRelations";
NSString *const ABCardViewSocialProfilesKey = @"socialProfiles";
NSString *const ABCardViewURLKey = @"urlAddresses";
NSString *const ABCNAlternateBirthdayComponentsKey = @"alternateBirthdayComponents";
NSString *const ABCNBirthdayComponentsKey = @"birthdayComponents";
NSString *const ABCNCompanyNameKey = @"companyName";
NSString *const ABCNDepartmentNameKey = @"departmentName";
NSString *const ABCNEmailAddressesKey = @"emailAddresses";
NSString *const ABCNInstantMessageAddressesKey = @"instantMessageAddresses";
NSString *const ABCNJobTitleKey = @"jobTitle";
NSString *const ABCNMaidenNameKey = @"maidenName";
NSString *const ABCNNicknameKey = @"nickname";
NSString *const ABCNNoteKey = @"note";
NSString *const ABCNOtherDateComponentsKey = @"otherDateComponents";
NSString *const ABCNPhoneNumbersKey = @"phoneNumbers";
NSString *const ABCNPostalAddressesKey = @"postalAddresses";
NSString *const ABCNRelatedNamesKey = @"relatedNames";
NSString *const ABCNSocialProfilesKey = @"socialProfiles";
NSString *const ABCNUrlAddressesKey = @"urlAddresses";
NSString *const ABContactDeletionTracingMethodCutMenuItem = @"cut menu item";
NSString *const ABContactDeletionTracingMethodDeleteKey = @"delete key";
NSString *const ABContactDeletionTracingMethodDeleteMenuItem = @"delete menu item";
NSString *const ABDefaultAccountDidChangeNotification = @"ABDefaultAccountDidChangeNotification";
NSString *const ABFirstRepsonderChangedNotification = @"ABFirstRepsonderChangedNotification";
NSString *const ABInformationSourceCurated = @"curated";
NSString *const ABInformationSourceSuggested = @"suggested";
NSString *const ABLocalAccountIdentifier = @"_local";
NSString *const ABOneLevelLDAPSearchScopeType = @"one";
NSString *const ABPeopleDictPboardType = @"ABPeopleDictPboardType";
NSString *const ABPersonListCountCellViewIdentifier = @"ABContactCountView";
NSString *const ABPersonListHeaderCellViewIdentifier = @"ABHeaderCellView";
NSString *const ABPersonListNonSolariumContactCellViewIdentifier = @"ABContactCellView";
NSString *const ABPersonListRowViewIdentifier = @"ABPersonListRowView";
NSString *const ABPersonListSolariumContactCellViewIdentifier = @"ABAvatarContactCellView";
NSString *const ABPointOfInterestAccountIdentifier = @"_pointsOfInterest";
NSString *const ABRecordExternalCollectionPathProperty = @"externalCollectionPath";
NSString *const ABRecordExternalFilenameProperty = @"externalFilename";
NSString *const ABRecordExternalHashProperty = @"externalHash";
NSString *const ABRecordExternalImageURIProperty = @"externalImageURI";
NSString *const ABRecordExternalModificationTagProperty = @"externalModificationTag";
NSString *const ABRecordExternalRepresentationProperty = @"externalRepresentation";
NSString *const ABRecordExternalURIProperty = @"externalURI";
NSString *const ABRecordExternalUUIDProperty = @"externalUUID";
NSString *const ABRecordSyncStatusProperty = @"syncStatus";
NSString *const ABSocialProfilesVisible = @"ABSocialProfilesVisible";
NSString *const ABSubtreeLDAPSearchScopeType = @"sub";
NSString *const ABUserActivityTypeCreateContact = @"com.apple.Contacts.CreateContact";
NSString *const ABUserActivityTypeSearchContacts = @"com.apple.Contacts.SearchContacts";
NSString *const ABUserActivityTypeViewContact = @"com.apple.Contacts.ViewingCard";
NSString *const ABVCardDisplayNameType = @"com.apple.contacts.vCardDisplayName";
NSString *const ABWindowAppearanceChangedNotification = @"ABWindowAppearanceChangedNotification";
NSString *const kAB21vCardEncoding = @"AB21vCardEncoding";
NSString *const kABAddressBookDidResetPriv = @"ABAddressBookDidResetPriv";
NSString *const kABAddressBookPreferencesChangedPriv = @"ABAddressBookPreferencesChangedPriv";
NSString *const kABAddressBookWillResetPriv = @"ABAddressBookWillResetPriv";
NSString *const kABAddressSchoolLabel = @"_$!<School>!$_";
NSString *const kABAIMInstantPropertyPriv = @"AIMInstant";
NSString *const kABDaughterLabel = @"_$!<Daughter>!$_";
NSString *const kABDontAutoMerge = @"ABDontAutoMerge";
NSString *const kABGroupClassKey = @"ABGroupClassKey";
NSString *const kABICQInstantPropertyPriv = @"ICQInstant";
NSString *const kABJabberInstantPropertyPriv = @"JabberInstant";
NSString *const kABLastImportShown = @"ABLastImportShown";
NSString *const kABMailLastDatesProperty = @"MailLastDates";
NSString *const kABMainCleanWindowIdentifier = @"ABMainCleanWindowIdentifier";
NSString *const kABMainWindowSearchTerm = @"ABMainWindowSearchTerm";
NSString *const kABMSNInstantPropertyPriv = @"MSNInstant";
NSString *const kABPhoneAppleWatchLabel = @"Apple Watch";
NSString *const kABSeparateWindowIdentifier = @"ABSeparateWindowIdentifier";
NSString *const kABSeparateWindowRestorationError = @"ABSeparateWindowRestorationError";
NSString *const kABSeparateWindowUID = @"ABSeparateWindowUID";
NSString *const kABSonLabel = @"_$!<Son>!$_";
NSString *const kABUnknownLabel = @"";
NSString *const kABYahooInstantPropertyPriv = @"YahooInstant";
NSString *const PHXDistributedSourcesInvalidatedNotification = @"PHXDistributedSourcesInvalidatedNotification";
NSString *const PHXSourceDisplayNameKey = @"PHXSourceDisplayName";
NSString *const PHXSourceUIDKey = @"sourceUID";
