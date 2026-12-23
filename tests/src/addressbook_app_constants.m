// CFLAGS: -framework Foundation -framework AddressBook
//
// Copyright (C) 2026 Darling developers
//
// 42 public constants: AddressBook keys, labels and notification names.
// Values are what a public-API program printed for each constant on macOS 26.7.3.
// Each constant is declared here, so the program links only if the symbol is exported.
// Prints OK, or one line per failure with a non-zero exit status.

#import <Foundation/Foundation.h>
#include <stdio.h>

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

int main(void)
{
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);

	@autoreleasepool {
		const struct { const char *name; NSString *value; NSString *expected; } rows[] = {
			{ "ABAddressBookErrorDomain", ABAddressBookErrorDomain, @"ABAddressBookErrorDomain" },
			{ "ABMultiValueIdentifiersErrorKey", ABMultiValueIdentifiersErrorKey, @"ABMultiValueIdentifiersErrorKey" },
			{ "ABPeoplePickerDisplayedPropertyDidChangeNotification", ABPeoplePickerDisplayedPropertyDidChangeNotification, @"ABPeoplePickerDisplayedPropertyDidChangeNotification" },
			{ "ABPeoplePickerGroupSelectionDidChangeNotification", ABPeoplePickerGroupSelectionDidChangeNotification, @"ABPeoplePickerGroupSelectionDidChangeNotification" },
			{ "ABPeoplePickerNameSelectionDidChangeNotification", ABPeoplePickerNameSelectionDidChangeNotification, @"ABPeoplePickerNameSelectionDidChangeNotification" },
			{ "ABPeoplePickerValueSelectionDidChangeNotification", ABPeoplePickerValueSelectionDidChangeNotification, @"ABPeoplePickerValueSelectionDidChangeNotification" },
			{ "kABAddressCityKey", kABAddressCityKey, @"City" },
			{ "kABAddressCountryCodeKey", kABAddressCountryCodeKey, @"CountryCode" },
			{ "kABAddressCountryKey", kABAddressCountryKey, @"Country" },
			{ "kABAddressStateKey", kABAddressStateKey, @"State" },
			{ "kABAddressStreetKey", kABAddressStreetKey, @"Street" },
			{ "kABAddressZIPKey", kABAddressZIPKey, @"ZIP" },
			{ "kABAlternateBirthdayComponentsProperty", kABAlternateBirthdayComponentsProperty, @"AlternateBirthdayComponents" },
			{ "kABBirthdayComponentsProperty", kABBirthdayComponentsProperty, @"BirthdayComponents" },
			{ "kABCalendarURIsProperty", kABCalendarURIsProperty, @"calendarURIs" },
			{ "kABCreationDateProperty", kABCreationDateProperty, @"Creation" },
			{ "kABEmailMobileMeLabel", kABEmailMobileMeLabel, @"MobileMe" },
			{ "kABFirstNamePhoneticProperty", kABFirstNamePhoneticProperty, @"FirstPhonetic" },
			{ "kABLastNamePhoneticProperty", kABLastNamePhoneticProperty, @"LastPhonetic" },
			{ "kABMiddleNamePhoneticProperty", kABMiddleNamePhoneticProperty, @"MiddlePhonetic" },
			{ "kABMobileMeLabel", kABMobileMeLabel, @"MobileMe" },
			{ "kABModificationDateProperty", kABModificationDateProperty, @"Modification" },
			{ "kABNoteProperty", kABNoteProperty, @"Note" },
			{ "kABOrganizationPhoneticProperty", kABOrganizationPhoneticProperty, @"OrganizationPhonetic" },
			{ "kABOtherDateComponentsProperty", kABOtherDateComponentsProperty, @"ABDateComponents" },
			{ "kABPhoneHomeFAXLabel", kABPhoneHomeFAXLabel, @"_$!<HomeFAX>!$_" },
			{ "kABPhonePagerLabel", kABPhonePagerLabel, @"_$!<Pager>!$_" },
			{ "kABPhoneWorkFAXLabel", kABPhoneWorkFAXLabel, @"_$!<WorkFAX>!$_" },
			{ "kABRelatedNamesProperty", kABRelatedNamesProperty, @"ABRelatedNames" },
			{ "kABSocialProfileProperty", kABSocialProfileProperty, @"SocialProfile" },
			{ "kABSocialProfileServiceFacebook", kABSocialProfileServiceFacebook, @"Facebook" },
			{ "kABSocialProfileServiceFlickr", kABSocialProfileServiceFlickr, @"Flickr" },
			{ "kABSocialProfileServiceKey", kABSocialProfileServiceKey, @"serviceName" },
			{ "kABSocialProfileServiceLinkedIn", kABSocialProfileServiceLinkedIn, @"LinkedIn" },
			{ "kABSocialProfileServiceMySpace", kABSocialProfileServiceMySpace, @"MySpace" },
			{ "kABSocialProfileServiceSinaWeibo", kABSocialProfileServiceSinaWeibo, @"SinaWeibo" },
			{ "kABSocialProfileServiceTencentWeibo", kABSocialProfileServiceTencentWeibo, @"TencentWeibo" },
			{ "kABSocialProfileServiceTwitter", kABSocialProfileServiceTwitter, @"Twitter" },
			{ "kABSocialProfileServiceYelp", kABSocialProfileServiceYelp, @"Yelp" },
			{ "kABSocialProfileURLKey", kABSocialProfileURLKey, @"url" },
			{ "kABSocialProfileUserIdentifierKey", kABSocialProfileUserIdentifierKey, @"userIdentifier" },
			{ "kABSocialProfileUsernameKey", kABSocialProfileUsernameKey, @"username" },
		};
		for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
			if (![rows[i].value isEqualToString: rows[i].expected]) {
				printf("FAIL: %s is %s\n", rows[i].name, [rows[i].value UTF8String]);
				failures++;
			}
		}
	}

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
