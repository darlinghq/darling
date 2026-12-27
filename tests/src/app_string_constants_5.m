// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Strings that Contacts, Calendar, Photos and Mail import. The values are those of macOS 26.7.3, where the test also passes.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void *open_library(const char *path)
{
	void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		printf("FAIL dlopen: %s\n", dlerror());
		failures++;
	}
	return library;
}

static void checkString(void *library, const char *name, NSString *expected)
{
	NSString **value = library ? dlsym(library, name) : NULL;
	if (!value || ![*value isEqualToString:expected]) {
		printf("FAIL %s: %s\n", name, value ? [*value UTF8String] : "missing");
		failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library;
	library = open_library("/System/Library/Frameworks/AddressBook.framework/AddressBook");
	checkString(library, "ABAccountConfigurationDidChangeNotification", @"ABAccountConfigurationDidChangeNotification");
	checkString(library, "ABAccountLDAPSearchBaseKey", @"searchBase");
	checkString(library, "ABAccountLDAPSearchScopeKey", @"searchScopeAsString");
	checkString(library, "ABAccountRepositoryDidChangeNotification", @"ABAccountRepositoryDidChangeNotification");
	checkString(library, "ABAccountStatusDidChangeNotification", @"ABAccountStatusDidChangeNotification");
	checkString(library, "ABAccountStatusStateKey", @"status");
	checkString(library, "ABBaseLDAPSearchScopeType", @"base");
	checkString(library, "ABCardViewAddressingGrammarsKey", @"addressingGrammars");
	checkString(library, "ABCardViewAlternateBirthdayComponentsKey", @"nonGregorianBirthday");
	checkString(library, "ABCardViewBirthdayComponentsKey", @"birthday");
	checkString(library, "ABCardViewDepartmentNameKey", @"departmentName");
	checkString(library, "ABCardViewEmailAddressesKey", @"emailAddresses");
	checkString(library, "ABCardViewInstantMessageAddressesKey", @"instantMessageAddresses");
	checkString(library, "ABCardViewJobTitleKey", @"jobTitle");
	checkString(library, "ABCardViewMaidenNameKey", @"previousFamilyName");
	checkString(library, "ABCardViewMiddleNameKey", @"middleName");
	checkString(library, "ABCardViewNameSuffixKey", @"nameSuffix");
	checkString(library, "ABCardViewNameTitleKey", @"namePrefix");
	checkString(library, "ABCardViewNicknameKey", @"nickname");
	checkString(library, "ABCardViewOtherDateComponentsKey", @"dates");
	checkString(library, "ABCardViewPhoneNumbersKey", @"phoneNumbers");
	checkString(library, "ABCardViewPhoneticCompanyNameKey", @"phoneticOrganizationName");
	checkString(library, "ABCardViewPhoneticFirstNameKey", @"phoneticGivenName");
	checkString(library, "ABCardViewPostalAddressesKey", @"postalAddresses");
	checkString(library, "ABCardViewRelatedNamesKey", @"contactRelations");
	checkString(library, "ABCardViewSocialProfilesKey", @"socialProfiles");
	checkString(library, "ABCardViewURLKey", @"urlAddresses");
	checkString(library, "ABCNAlternateBirthdayComponentsKey", @"alternateBirthdayComponents");
	checkString(library, "ABCNBirthdayComponentsKey", @"birthdayComponents");
	checkString(library, "ABCNCompanyNameKey", @"companyName");
	checkString(library, "ABCNDepartmentNameKey", @"departmentName");
	checkString(library, "ABCNEmailAddressesKey", @"emailAddresses");
	checkString(library, "ABCNInstantMessageAddressesKey", @"instantMessageAddresses");
	checkString(library, "ABCNJobTitleKey", @"jobTitle");
	checkString(library, "ABCNMaidenNameKey", @"maidenName");
	checkString(library, "ABCNNicknameKey", @"nickname");
	checkString(library, "ABCNNoteKey", @"note");
	checkString(library, "ABCNOtherDateComponentsKey", @"otherDateComponents");
	checkString(library, "ABCNPhoneNumbersKey", @"phoneNumbers");
	checkString(library, "ABCNPostalAddressesKey", @"postalAddresses");
	checkString(library, "ABCNRelatedNamesKey", @"relatedNames");
	checkString(library, "ABCNSocialProfilesKey", @"socialProfiles");
	checkString(library, "ABCNUrlAddressesKey", @"urlAddresses");
	checkString(library, "ABContactDeletionTracingMethodCutMenuItem", @"cut menu item");
	checkString(library, "ABContactDeletionTracingMethodDeleteKey", @"delete key");
	checkString(library, "ABContactDeletionTracingMethodDeleteMenuItem", @"delete menu item");
	checkString(library, "ABDefaultAccountDidChangeNotification", @"ABDefaultAccountDidChangeNotification");
	checkString(library, "ABFirstRepsonderChangedNotification", @"ABFirstRepsonderChangedNotification");
	checkString(library, "ABInformationSourceCurated", @"curated");
	checkString(library, "ABInformationSourceSuggested", @"suggested");
	checkString(library, "ABLocalAccountIdentifier", @"_local");
	checkString(library, "ABOneLevelLDAPSearchScopeType", @"one");
	checkString(library, "ABPeopleDictPboardType", @"ABPeopleDictPboardType");
	checkString(library, "ABPersonListCountCellViewIdentifier", @"ABContactCountView");
	checkString(library, "ABPersonListHeaderCellViewIdentifier", @"ABHeaderCellView");
	checkString(library, "ABPersonListNonSolariumContactCellViewIdentifier", @"ABContactCellView");
	checkString(library, "ABPersonListRowViewIdentifier", @"ABPersonListRowView");
	checkString(library, "ABPersonListSolariumContactCellViewIdentifier", @"ABAvatarContactCellView");
	checkString(library, "ABPointOfInterestAccountIdentifier", @"_pointsOfInterest");
	checkString(library, "ABRecordExternalCollectionPathProperty", @"externalCollectionPath");
	checkString(library, "ABRecordExternalFilenameProperty", @"externalFilename");
	checkString(library, "ABRecordExternalHashProperty", @"externalHash");
	checkString(library, "ABRecordExternalImageURIProperty", @"externalImageURI");
	checkString(library, "ABRecordExternalModificationTagProperty", @"externalModificationTag");
	checkString(library, "ABRecordExternalRepresentationProperty", @"externalRepresentation");
	checkString(library, "ABRecordExternalURIProperty", @"externalURI");
	checkString(library, "ABRecordExternalUUIDProperty", @"externalUUID");
	checkString(library, "ABRecordSyncStatusProperty", @"syncStatus");
	checkString(library, "ABSocialProfilesVisible", @"ABSocialProfilesVisible");
	checkString(library, "ABSubtreeLDAPSearchScopeType", @"sub");
	checkString(library, "ABUserActivityTypeCreateContact", @"com.apple.Contacts.CreateContact");
	checkString(library, "ABUserActivityTypeSearchContacts", @"com.apple.Contacts.SearchContacts");
	checkString(library, "ABUserActivityTypeViewContact", @"com.apple.Contacts.ViewingCard");
	checkString(library, "ABVCardDisplayNameType", @"com.apple.contacts.vCardDisplayName");
	checkString(library, "ABWindowAppearanceChangedNotification", @"ABWindowAppearanceChangedNotification");
	checkString(library, "kAB21vCardEncoding", @"AB21vCardEncoding");
	checkString(library, "kABAddressBookDidResetPriv", @"ABAddressBookDidResetPriv");
	checkString(library, "kABAddressBookPreferencesChangedPriv", @"ABAddressBookPreferencesChangedPriv");
	checkString(library, "kABAddressBookWillResetPriv", @"ABAddressBookWillResetPriv");
	checkString(library, "kABAddressSchoolLabel", @"_$!<School>!$_");
	checkString(library, "kABAIMInstantPropertyPriv", @"AIMInstant");
	checkString(library, "kABDaughterLabel", @"_$!<Daughter>!$_");
	checkString(library, "kABDontAutoMerge", @"ABDontAutoMerge");
	checkString(library, "kABGroupClassKey", @"ABGroupClassKey");
	checkString(library, "kABICQInstantPropertyPriv", @"ICQInstant");
	checkString(library, "kABJabberInstantPropertyPriv", @"JabberInstant");
	checkString(library, "kABLastImportShown", @"ABLastImportShown");
	checkString(library, "kABMailLastDatesProperty", @"MailLastDates");
	checkString(library, "kABMainCleanWindowIdentifier", @"ABMainCleanWindowIdentifier");
	checkString(library, "kABMainWindowSearchTerm", @"ABMainWindowSearchTerm");
	checkString(library, "kABMSNInstantPropertyPriv", @"MSNInstant");
	checkString(library, "kABPhoneAppleWatchLabel", @"Apple Watch");
	checkString(library, "kABSeparateWindowIdentifier", @"ABSeparateWindowIdentifier");
	checkString(library, "kABSeparateWindowRestorationError", @"ABSeparateWindowRestorationError");
	checkString(library, "kABSeparateWindowUID", @"ABSeparateWindowUID");
	checkString(library, "kABSonLabel", @"_$!<Son>!$_");
	checkString(library, "kABUnknownLabel", @"");
	checkString(library, "kABYahooInstantPropertyPriv", @"YahooInstant");
	checkString(library, "PHXDistributedSourcesInvalidatedNotification", @"PHXDistributedSourcesInvalidatedNotification");
	checkString(library, "PHXSourceDisplayNameKey", @"PHXSourceDisplayName");
	checkString(library, "PHXSourceUIDKey", @"sourceUID");
	library = open_library("/System/Library/Frameworks/EventKit.framework/EventKit");
	checkString(library, "EKChangedAllDay", @"EKChangedAllDay");
	checkString(library, "EKChangedAttachmentsAdded", @"EKChangedAttachmentsAdded");
	checkString(library, "EKChangedAttachmentsModified", @"EKChangedAttachmentsModified");
	checkString(library, "EKChangedAttachmentsRemoved", @"EKChangedAttachmentsRemoved");
	checkString(library, "EKChangedAttendeeAlternateTimeProposal", @"EKChangedAlternateTimeProposal");
	checkString(library, "EKChangedAttendeesAdded", @"EKChangedAttendeesAdded");
	checkString(library, "EKChangedAttendeesRemoved", @"EKChangedAttendeesRemoved");
	checkString(library, "EKChangedCalendar", @"EKChangedCalendar");
	checkString(library, "EKChangedEndDate", @"EKChangedEndDate");
	checkString(library, "EKChangedJunkStatus", @"EKChangedJunkStatus");
	checkString(library, "EKChangedParticipationStatus", @"EKChangedParticipationStatus");
	checkString(library, "EKChangedPrivacy", @"EKChangedPrivacy");
	checkString(library, "EKChangedRecurrenceRule", @"EKChangedRecurrenceRule");
	checkString(library, "EKChangedResponseComment", @"EKChangedResponseComment");
	checkString(library, "EKChangedStartDate", @"EKChangedStartDate");
	checkString(library, "EKChangedTimeZone", @"EKChangedTimeZone");
	checkString(library, "EKDirectoryRecordPrincipalPathKey", @"principalPath");
	checkString(library, "EKEventModifiedNotification", @"EKEventModifiedNotification");
	checkString(library, "EKEventStoreChangedObjectIDsUserInfoKey", @"EKEventStoreChangedObjectIDsUserInfoKey");
	checkString(library, "EKEventStoreChangeTypeUserInfoKey", @"EKEventStoreChangeTypeUserInfoKey");
	checkString(library, "EKFamilyCalendarChangedNotification", @"EKFamilyCalendarChangedNotification");
	checkString(library, "_EKNotificationChangedChangeTypeKey", @"EKNotificationChangedChangeTypeKey");
	checkString(library, "_EKNotificationsChangedNotification", @"EKNotificationsChangedNotification");
	checkString(library, "_EKNotificationsLoadedNotification", @"EKNotificationsLoadedNotification");
	checkString(library, "EKPreferences_Notification_UnselectedCalendarIdentifiersForFocusMode", @"com.apple.eventkit.preference.notification.UnselectedCalendarIdentifiersForFocusMode");
	checkString(library, "kEKAccountErrorDomain", @"kEKAccountErrorDomain");
	checkString(library, "kEKAccountErrorUserInfoAccountNameKey", @"AccountName");
	checkString(library, "kEKCalendarErrorDomain", @"kEKCalendarErrorDomain");
	checkString(library, "kEKCalendarItemErrorCalendarItemKey", @"CalendarItem");
	checkString(library, "kEKCalendarItemErrorCalendarItemNameKey", @"CalendarItemName");
	checkString(library, "kEKCalendarItemErrorCalendarNameKey", @"CalendarName");
	checkString(library, "kEKCalendarItemErrorDomain", @"kEKCalendarItemErrorDomain");
	library = open_library("/System/Library/Frameworks/Photos.framework/Photos");
	checkString(library, "PHAdjustmentDataKey", @"PHAdjustmentDataKey");
	checkString(library, "PHAssetExportRequestAssetBundleURLKey", @"PHAssetExportRequestAssetBundleURLKey");
	checkString(library, "PHAssetExportRequestErrorDomain", @"PHAssetExportRequestErrorDomain");
	checkString(library, "PHAssetExportRequestPhotoFileURLKey", @"PHAssetExportRequestPhotoFileURLKey");
	checkString(library, "PHAssetExportRequestVideoFileURLKey", @"PHAssetExportRequestVideoFileURLKey");
	checkString(library, "PHAssetFailureInfoCodecNameKey", @"CodecName");
	checkString(library, "PHAssetFailureInfoUTIKey", @"UTI");
	checkString(library, "PHAssetPropertySetCore", @"PHAssetPropertySetCore");
	checkString(library, "PHAssetPropertySetCuration", @"PHAssetPropertySetCuration");
	checkString(library, "PHAssetPropertySetGridMetadata", @"PHAssetPropertySetGridMetadata");
	checkString(library, "PHAssetPropertySetKeywords", @"PHAssetPropertySetKeywords");
	checkString(library, "PHAssetPropertySetLocalDate", @"PHAssetPropertySetLocalDate");
	checkString(library, "PHAssetPropertySetOriginalMetadata", @"PHAssetPropertySetOriginalMetadata");
	checkString(library, "PHAssetPropertySetPhotosInfoPanelExtended", @"PHAssetPropertySetPhotosInfoPanelExtended");
	checkString(library, "PHAssetPropertySetPhotosOneUp", @"PHAssetPropertySetPhotosOneUp");
	checkString(library, "PHAssetPropertySetSpatialMedia", @"PHAssetPropertySetSpatialMedia");
	checkString(library, "PHContentEditingInputErrorKey", @"PHContentEditingInputErrorKey");
	checkString(library, "PHImageFileURLKey", @"PHImageFileURLKey");
	checkString(library, "PHPersonPropertySetUserFeedback", @"PHPersonPropertySetUserFeedback");
	checkString(library, "PHPhotoLibraryUpgradeOptionsKey", @"PHPhotoLibraryUpgradeOptions");
	checkString(library, "PHSearchQueryAttributeKey", @"PHSearchQueryAttributeKey");
	library = open_library("/System/Library/Frameworks/WebKit.framework/WebKit");
	checkString(library, "WebElementImageRectKey", @"WebElementImageRect");
	checkString(library, "WebPlugInAttributesKey", @"WebPlugInAttributesKey");
	checkString(library, "WebPlugInBaseURLKey", @"WebPlugInBaseURLKey");
	checkString(library, "WebPlugInContainingElementKey", @"WebPlugInContainingElementKey");
	checkString(library, "WebViewDidChangeNotification", @"WebViewDidChangeNotification");
	checkString(library, "_WKMenuItemIdentifierCheckGrammarWithSpelling", @"WKMenuItemIdentifierCheckGrammarWithSpelling");
	checkString(library, "_WKMenuItemIdentifierCheckSpellingWhileTyping", @"WKMenuItemIdentifierCheckSpellingWhileTyping");
	checkString(library, "_WKMenuItemIdentifierOpenLink", @"WKMenuItemIdentifierOpenLink");
	checkString(library, "_WKMenuItemIdentifierOpenLinkInNewWindow", @"WKMenuItemIdentifierOpenLinkInNewWindow");
	checkString(library, "_WKMenuItemIdentifierPaste", @"WKMenuItemIdentifierPaste");
	checkString(library, "_WKMenuItemIdentifierSpellingMenu", @"WKMenuItemIdentifierSpellingMenu");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool release];
	return failures != 0;
}
