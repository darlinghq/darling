// CFLAGS: -framework Foundation -framework Contacts
// Copyright (C) 2026 Darling developers
//
// Contacts string constants: the strings are the ones Apple's library holds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <Contacts/Contacts.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	NSString *const *constant;
	NSString *expected;
} rows[] = {
	{ROW(CNContactPropertyAttribute, @"contactProperty")},
	{ROW(CNContainerIdentifierKey, @"identifier")},
	{ROW(CNContainerNameKey, @"name")},
	{ROW(CNContainerTypeKey, @"type")},
	{ROW(CNErrorUserInfoValidationErrorsKey, @"CNValidationErrors")},
	{ROW(CNGroupIdentifierKey, @"identifier")},
	{ROW(CNGroupNameKey, @"name")},
	{ROW(CNInstantMessageAddressServiceKey, @"service")},
	{ROW(CNInstantMessageAddressUsernameKey, @"username")},
	{ROW(CNInstantMessageServiceAIM, @"AIM")},
	{ROW(CNInstantMessageServiceFacebook, @"Facebook")},
	{ROW(CNInstantMessageServiceGaduGadu, @"GaduGadu")},
	{ROW(CNInstantMessageServiceGoogleTalk, @"GoogleTalk")},
	{ROW(CNInstantMessageServiceICQ, @"ICQ")},
	{ROW(CNInstantMessageServiceJabber, @"Jabber")},
	{ROW(CNInstantMessageServiceMSN, @"MSN")},
	{ROW(CNInstantMessageServiceQQ, @"QQ")},
	{ROW(CNInstantMessageServiceSkype, @"Skype")},
	{ROW(CNInstantMessageServiceYahoo, @"Yahoo")},
	{ROW(CNPostalAddressCityKey, @"city")},
	{ROW(CNPostalAddressCountryKey, @"country")},
	{ROW(CNPostalAddressISOCountryCodeKey, @"ISOCountryCode")},
	{ROW(CNPostalAddressLocalizedPropertyNameAttribute, @"postalAddressLocalizedPropertyName")},
	{ROW(CNPostalAddressPostalCodeKey, @"postalCode")},
	{ROW(CNPostalAddressPropertyAttribute, @"postalAddressProperty")},
	{ROW(CNPostalAddressStateKey, @"state")},
	{ROW(CNPostalAddressStreetKey, @"street")},
	{ROW(CNPostalAddressSubAdministrativeAreaKey, @"subAdministrativeArea")},
	{ROW(CNPostalAddressSubLocalityKey, @"subLocality")},
	{ROW(CNSocialProfileServiceFacebook, @"Facebook")},
	{ROW(CNSocialProfileServiceFlickr, @"Flickr")},
	{ROW(CNSocialProfileServiceGameCenter, @"Game Center")},
	{ROW(CNSocialProfileServiceKey, @"service")},
	{ROW(CNSocialProfileServiceLinkedIn, @"LinkedIn")},
	{ROW(CNSocialProfileServiceMySpace, @"MySpace")},
	{ROW(CNSocialProfileServiceSinaWeibo, @"SinaWeibo")},
	{ROW(CNSocialProfileServiceTencentWeibo, @"TencentWeibo")},
	{ROW(CNSocialProfileServiceTwitter, @"Twitter")},
	{ROW(CNSocialProfileServiceYelp, @"Yelp")},
	{ROW(CNSocialProfileURLStringKey, @"urlString")},
	{ROW(CNSocialProfileUserIdentifierKey, @"userIdentifier")},
	{ROW(CNSocialProfileUsernameKey, @"username")},
	{ROW(CNLabelDateAnniversary, @"_$!<Anniversary>!$_")},
	{ROW(CNLabelEmailiCloud, @"iCloud")},
	{ROW(CNLabelHome, @"_$!<Home>!$_")},
	{ROW(CNLabelOther, @"_$!<Other>!$_")},
	{ROW(CNLabelPhoneNumberAppleWatch, @"Apple Watch")},
	{ROW(CNLabelPhoneNumberHomeFax, @"_$!<HomeFAX>!$_")},
	{ROW(CNLabelPhoneNumberMain, @"_$!<Main>!$_")},
	{ROW(CNLabelPhoneNumberMobile, @"_$!<Mobile>!$_")},
	{ROW(CNLabelPhoneNumberOtherFax, @"_$!<OtherFAX>!$_")},
	{ROW(CNLabelPhoneNumberPager, @"_$!<Pager>!$_")},
	{ROW(CNLabelPhoneNumberWorkFax, @"_$!<WorkFAX>!$_")},
	{ROW(CNLabelPhoneNumberiPhone, @"iPhone")},
	{ROW(CNLabelSchool, @"_$!<School>!$_")},
	{ROW(CNLabelURLAddressHomePage, @"_$!<HomePage>!$_")},
	{ROW(CNLabelWork, @"_$!<Work>!$_")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
			NSString *value = *rows[i].constant;
			if (![value isEqualToString:rows[i].expected]) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", rows[i].name, [value UTF8String] ?: "(nil)", [rows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
