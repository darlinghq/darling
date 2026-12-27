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

#include <Foundation/Foundation.h>

extern NSString *const kABDatabaseChangedNotification;
extern NSString *const kABDatabaseChangedExternallyNotification;

extern NSString *const kABUIDProperty;
extern NSString *const kABAddressProperty;
extern NSString *const kABBirthdayProperty;
extern NSString *const kABDepartmentProperty;
extern NSString *const kABEmailProperty;
extern NSString *const kABFirstNameProperty;
extern NSString *const kABHomePageProperty;
extern NSString *const kABInstantMessageProperty;
extern NSString *const kABJobTitleProperty;
extern NSString *const kABLastNameProperty;
extern NSString *const kABMaidenNameProperty;
extern NSString *const kABMiddleNameProperty;
extern NSString *const kABNicknameProperty;
extern NSString *const kABOrganizationProperty;
extern NSString *const kABOtherDatesProperty;
extern NSString *const kABPhoneProperty;
extern NSString *const kABTitleProperty;
extern NSString *const kABURLsProperty;
extern NSString *const kABPersonFlags;
extern NSString *const kABSuffixProperty;
extern NSString *const kABGroupNameProperty;

extern NSString *const kABHomeLabel;
extern NSString *const kABWorkLabel;
extern NSString *const kABOtherLabel;
extern NSString *const kABHomePageLabel;
extern NSString *const kABAnniversaryLabel;
extern NSString *const kABAssistantLabel;
extern NSString *const kABFatherLabel;
extern NSString *const kABMotherLabel;
extern NSString *const kABParentLabel;
extern NSString *const kABBrotherLabel;
extern NSString *const kABSisterLabel;
extern NSString *const kABChildLabel;
extern NSString *const kABFriendLabel;
extern NSString *const kABSpouseLabel;
extern NSString *const kABPartnerLabel;
extern NSString *const kABManagerLabel;
extern NSString *const kABEmailHomeLabel;
extern NSString *const kABEmailWorkLabel;
extern NSString *const kABAddressHomeLabel;
extern NSString *const kABAddressWorkLabel;
extern NSString *const kABPhoneHomeLabel;
extern NSString *const kABPhoneWorkLabel;
extern NSString *const kABPhoneMobileLabel;
extern NSString *const kABPhoneMainLabel;
extern NSString *const kABPhoneiPhoneLabel;

// Instant-message constants. macOS exports these from the private AddressBookCore and re-exports them through
// AddressBook; in Darling it is the other way round. The per-service ones are deprecated since 10.7 in favour of kABInstantMessageProperty.
extern NSString *const kABAIMInstantProperty;
extern NSString *const kABICQInstantProperty;
extern NSString *const kABJabberInstantProperty;
extern NSString *const kABMSNInstantProperty;
extern NSString *const kABYahooInstantProperty;
extern NSString *const kABAIMHomeLabel;
extern NSString *const kABAIMWorkLabel;
extern NSString *const kABICQHomeLabel;
extern NSString *const kABICQWorkLabel;
extern NSString *const kABJabberHomeLabel;
extern NSString *const kABJabberWorkLabel;
extern NSString *const kABMSNHomeLabel;
extern NSString *const kABMSNWorkLabel;
extern NSString *const kABYahooHomeLabel;
extern NSString *const kABYahooWorkLabel;
extern NSString *const kABAIMMobileMeLabel;
extern NSString *const kABInstantMessageUsernameKey;
extern NSString *const kABInstantMessageServiceKey;
extern NSString *const kABInstantMessageServiceAIM;
extern NSString *const kABInstantMessageServiceFacebook;
extern NSString *const kABInstantMessageServiceGaduGadu;
extern NSString *const kABInstantMessageServiceGoogleTalk;
extern NSString *const kABInstantMessageServiceICQ;
extern NSString *const kABInstantMessageServiceJabber;
extern NSString *const kABInstantMessageServiceMSN;
extern NSString *const kABInstantMessageServiceQQ;
extern NSString *const kABInstantMessageServiceSkype;
extern NSString *const kABInstantMessageServiceYahoo;

extern NSString *const kABDeletedRecords;
extern NSString *const kABInsertedRecords;
extern NSString *const kABUpdatedRecords;

extern NSString *ABAddressBookErrorDomain;
extern NSString *ABMultiValueIdentifiersErrorKey;
extern NSString *const ABPeoplePickerDisplayedPropertyDidChangeNotification;
extern NSString *const ABPeoplePickerGroupSelectionDidChangeNotification;
extern NSString *const ABPeoplePickerNameSelectionDidChangeNotification;
extern NSString *const ABPeoplePickerValueSelectionDidChangeNotification;
extern NSString *const kABAddressCityKey;
extern NSString *const kABAddressCountryCodeKey;
extern NSString *const kABAddressCountryKey;
extern NSString *const kABAddressStateKey;
extern NSString *const kABAddressStreetKey;
extern NSString *const kABAddressZIPKey;
extern NSString *const kABAlternateBirthdayComponentsProperty;
extern NSString *const kABBirthdayComponentsProperty;
extern NSString *const kABCalendarURIsProperty;
extern NSString *const kABCreationDateProperty;
extern NSString *const kABEmailMobileMeLabel;
extern NSString *const kABFirstNamePhoneticProperty;
extern NSString *const kABLastNamePhoneticProperty;
extern NSString *const kABMiddleNamePhoneticProperty;
extern NSString *const kABMobileMeLabel;
extern NSString *const kABModificationDateProperty;
extern NSString *const kABNoteProperty;
extern NSString *const kABOrganizationPhoneticProperty;
extern NSString *const kABOtherDateComponentsProperty;
extern NSString *const kABPhoneHomeFAXLabel;
extern NSString *const kABPhonePagerLabel;
extern NSString *const kABPhoneWorkFAXLabel;
extern NSString *const kABRelatedNamesProperty;
extern NSString *const kABSocialProfileProperty;
extern NSString *const kABSocialProfileServiceFacebook;
extern NSString *const kABSocialProfileServiceFlickr;
extern NSString *const kABSocialProfileServiceKey;
extern NSString *const kABSocialProfileServiceLinkedIn;
extern NSString *const kABSocialProfileServiceMySpace;
extern NSString *const kABSocialProfileServiceSinaWeibo;
extern NSString *const kABSocialProfileServiceTencentWeibo;
extern NSString *const kABSocialProfileServiceTwitter;
extern NSString *const kABSocialProfileServiceYelp;
extern NSString *const kABSocialProfileURLKey;
extern NSString *const kABSocialProfileUserIdentifierKey;
extern NSString *const kABSocialProfileUsernameKey;
