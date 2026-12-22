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
	{ROW(CNLabelContactRelationCousin, @"_$!<Cousin>!$_")},
	{ROW(CNLabelContactRelationCousinFathersBrothersDaughter, @"_$!<CousinFathersBrothersDaughter>!$_")},
	{ROW(CNLabelContactRelationCousinFathersBrothersSon, @"_$!<CousinFathersBrothersSon>!$_")},
	{ROW(CNLabelContactRelationCousinFathersSistersDaughter, @"_$!<CousinFathersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationCousinFathersSistersSon, @"_$!<CousinFathersSistersSon>!$_")},
	{ROW(CNLabelContactRelationCousinGrandparentsSiblingsChild, @"_$!<CousinGrandparentsSiblingsChild>!$_")},
	{ROW(CNLabelContactRelationCousinGrandparentsSiblingsDaughter, @"_$!<CousinGrandparentsSiblingsDaughter>!$_")},
	{ROW(CNLabelContactRelationCousinGrandparentsSiblingsSon, @"_$!<CousinGrandparentsSiblingsSon>!$_")},
	{ROW(CNLabelContactRelationCousinMothersBrothersDaughter, @"_$!<CousinMothersBrothersDaughter>!$_")},
	{ROW(CNLabelContactRelationCousinMothersBrothersSon, @"_$!<CousinMothersBrothersSon>!$_")},
	{ROW(CNLabelContactRelationCousinMothersSistersDaughter, @"_$!<CousinMothersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationCousinMothersSistersSon, @"_$!<CousinMothersSistersSon>!$_")},
	{ROW(CNLabelContactRelationCousinOrSiblingsChild, @"_$!<CousinOrSiblingsChild>!$_")},
	{ROW(CNLabelContactRelationCousinParentsSiblingsChild, @"_$!<CousinParentsSiblingsChild>!$_")},
	{ROW(CNLabelContactRelationCousinParentsSiblingsDaughter, @"_$!<CousinParentsSiblingsDaughter>!$_")},
	{ROW(CNLabelContactRelationCousinParentsSiblingsSon, @"_$!<CousinParentsSiblingsSon>!$_")},
	{ROW(CNLabelContactRelationElderCousin, @"_$!<ElderCousin>!$_")},
	{ROW(CNLabelContactRelationElderCousinFathersBrothersDaughter, @"_$!<ElderCousinFathersBrothersDaughter>!$_")},
	{ROW(CNLabelContactRelationElderCousinFathersBrothersSon, @"_$!<ElderCousinFathersBrothersSon>!$_")},
	{ROW(CNLabelContactRelationElderCousinFathersSistersDaughter, @"_$!<ElderCousinFathersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationElderCousinFathersSistersSon, @"_$!<ElderCousinFathersSistersSon>!$_")},
	{ROW(CNLabelContactRelationElderCousinMothersBrothersDaughter, @"_$!<ElderCousinMothersBrothersDaughter>!$_")},
	{ROW(CNLabelContactRelationElderCousinMothersBrothersSon, @"_$!<ElderCousinMothersBrothersSon>!$_")},
	{ROW(CNLabelContactRelationElderCousinMothersSiblingsDaughterOrFathersSistersDaughter, @"_$!<ElderCousinMothersSiblingsDaughterOrFathersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationElderCousinMothersSiblingsSonOrFathersSistersSon, @"_$!<ElderCousinMothersSiblingsSonOrFathersSistersSon>!$_")},
	{ROW(CNLabelContactRelationElderCousinMothersSistersDaughter, @"_$!<ElderCousinMothersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationElderCousinMothersSistersSon, @"_$!<ElderCousinMothersSistersSon>!$_")},
	{ROW(CNLabelContactRelationElderCousinParentsSiblingsDaughter, @"_$!<ElderCousinParentsSiblingsDaughter>!$_")},
	{ROW(CNLabelContactRelationElderCousinParentsSiblingsSon, @"_$!<ElderCousinParentsSiblingsSon>!$_")},
	{ROW(CNLabelContactRelationYoungerCousin, @"_$!<YoungerCousin>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinFathersBrothersDaughter, @"_$!<YoungerCousinFathersBrothersDaughter>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinFathersBrothersSon, @"_$!<YoungerCousinFathersBrothersSon>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinFathersSistersDaughter, @"_$!<YoungerCousinFathersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinFathersSistersSon, @"_$!<YoungerCousinFathersSistersSon>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinMothersBrothersDaughter, @"_$!<YoungerCousinMothersBrothersDaughter>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinMothersBrothersSon, @"_$!<YoungerCousinMothersBrothersSon>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinMothersSiblingsDaughterOrFathersSistersDaughter, @"_$!<YoungerCousinMothersSiblingsDaughterOrFathersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinMothersSiblingsSonOrFathersSistersSon, @"_$!<YoungerCousinMothersSiblingsSonOrFathersSistersSon>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinMothersSistersDaughter, @"_$!<YoungerCousinMothersSistersDaughter>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinMothersSistersSon, @"_$!<YoungerCousinMothersSistersSon>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinParentsSiblingsDaughter, @"_$!<YoungerCousinParentsSiblingsDaughter>!$_")},
	{ROW(CNLabelContactRelationYoungerCousinParentsSiblingsSon, @"_$!<YoungerCousinParentsSiblingsSon>!$_")},
	{ROW(CNLabelContactRelationGrandaunt, @"_$!<Grandaunt>!$_")},
	{ROW(CNLabelContactRelationGrandchild, @"_$!<Grandchild>!$_")},
	{ROW(CNLabelContactRelationGrandchildOrSiblingsChild, @"_$!<GrandchildOrSiblingsChild>!$_")},
	{ROW(CNLabelContactRelationGranddaughter, @"_$!<Granddaughter>!$_")},
	{ROW(CNLabelContactRelationGranddaughterDaughtersDaughter, @"_$!<GranddaughterDaughtersDaughter>!$_")},
	{ROW(CNLabelContactRelationGranddaughterOrNiece, @"_$!<GranddaughterOrNiece>!$_")},
	{ROW(CNLabelContactRelationGranddaughterSonsDaughter, @"_$!<GranddaughterSonsDaughter>!$_")},
	{ROW(CNLabelContactRelationGrandfather, @"_$!<Grandfather>!$_")},
	{ROW(CNLabelContactRelationGrandfatherFathersFather, @"_$!<GrandfatherFathersFather>!$_")},
	{ROW(CNLabelContactRelationGrandfatherMothersFather, @"_$!<GrandfatherMothersFather>!$_")},
	{ROW(CNLabelContactRelationGrandmother, @"_$!<Grandmother>!$_")},
	{ROW(CNLabelContactRelationGrandmotherFathersMother, @"_$!<GrandmotherFathersMother>!$_")},
	{ROW(CNLabelContactRelationGrandmotherMothersMother, @"_$!<GrandmotherMothersMother>!$_")},
	{ROW(CNLabelContactRelationGrandnephew, @"_$!<Grandnephew>!$_")},
	{ROW(CNLabelContactRelationGrandnephewBrothersGrandson, @"_$!<GrandnephewBrothersGrandson>!$_")},
	{ROW(CNLabelContactRelationGrandnephewSistersGrandson, @"_$!<GrandnephewSistersGrandson>!$_")},
	{ROW(CNLabelContactRelationGrandniece, @"_$!<Grandniece>!$_")},
	{ROW(CNLabelContactRelationGrandnieceBrothersGranddaughter, @"_$!<GrandnieceBrothersGranddaughter>!$_")},
	{ROW(CNLabelContactRelationGrandnieceSistersGranddaughter, @"_$!<GrandnieceSistersGranddaughter>!$_")},
	{ROW(CNLabelContactRelationGrandparent, @"_$!<Grandparent>!$_")},
	{ROW(CNLabelContactRelationGrandson, @"_$!<Grandson>!$_")},
	{ROW(CNLabelContactRelationGrandsonDaughtersSon, @"_$!<GrandsonDaughtersSon>!$_")},
	{ROW(CNLabelContactRelationGrandsonOrNephew, @"_$!<GrandsonOrNephew>!$_")},
	{ROW(CNLabelContactRelationGrandsonSonsSon, @"_$!<GrandsonSonsSon>!$_")},
	{ROW(CNLabelContactRelationGranduncle, @"_$!<Granduncle>!$_")},
	{ROW(CNLabelContactRelationGreatGrandchild, @"_$!<GreatGrandchild>!$_")},
	{ROW(CNLabelContactRelationGreatGrandchildOrSiblingsGrandchild, @"_$!<GreatGrandchildOrSiblingsGrandchild>!$_")},
	{ROW(CNLabelContactRelationGreatGranddaughter, @"_$!<GreatGranddaughter>!$_")},
	{ROW(CNLabelContactRelationGreatGrandfather, @"_$!<GreatGrandfather>!$_")},
	{ROW(CNLabelContactRelationGreatGrandmother, @"_$!<GreatGrandmother>!$_")},
	{ROW(CNLabelContactRelationGreatGrandparent, @"_$!<GreatGrandparent>!$_")},
	{ROW(CNLabelContactRelationGreatGrandson, @"_$!<GreatGrandson>!$_")},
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
