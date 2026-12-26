/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _CONTACTSDONATION_SYMS_H_
#define _CONTACTSDONATION_SYMS_H_

#define CD_EXPECTED_EXPORTS 110U

#define CD_CLASSES(X) \
	X(CNDCoreTelephonyServices, NSObject) \
	X(CNDDonationPreferences, NSObject) \
	X(CNDDonorExtension, NSObject) \
	X(CNDDonorLoader, NSObject) \
	X(CNDInMemoryDonationPreferences, NSObject) \
	X(CNDSIMCardItem, NSObject) \
	X(CNDSIMCardMonitor, NSObject) \
	X(CNDonationAgentXPCAdapter, NSObject) \
	X(CNDonationExtensionRequestHandler, NSObject) \
	X(CNDonationLoggerProvider, NSObject) \
	X(CNDonationOrigin, NSObject) \
	X(CNDonationStore, NSObject) \
	X(CNDonationValue, NSObject) \
	X(_CNDonationAccountLogger, NSObject) \
	X(_CNDonationAgentLogger, NSObject) \
	X(_CNDonationAgentXPCMethodScope, NSObject) \
	X(_CNDonationAnalyticsLogger, NSObject) \
	X(_CNDonationExtensionLogger, NSObject) \
	X(_CNDonationManagedDuplicatesLogger, NSObject) \
	X(_CNDonationPreferencesLogger, NSObject) \
	X(_CNDonationToolLogger, NSObject) \
	X(_CNDonationValueLogger, NSObject) \
	X(CNMutableDonationOrigin, CNDonationOrigin) \
	X(_CNEmailAddressDonationValue, CNDonationValue) \
	X(_CNImageDataDonationValue, CNDonationValue) \
	X(_CNNameComponentsDonationValue, CNDonationValue) \
	X(_CNPhoneNumberDonationValue, CNDonationValue) \
	X(_CNPostalAddressDonationValue, CNDonationValue) \
	X(_CNDExtensionContext, NSExtensionContext) \
	X(_CNDHostExtensionContext, _CNDExtensionContext) \
	X(_CNDRemoteExtensionContext, _CNDExtensionContext)

#define CD_STRINGS(X) \
	X(CNDDonationsEnabledNotificationName, "CNDDonationsEnabledPreferencesKey") \
	X(CNDDonationsEnabledPreferencesKey, "CNDDonationsEnabledPreferencesKey") \
	X(CNDonationAccountsBundleIdentifier, "com.apple.contacts.donation.accounts") \
	X(CNDonationCoreRoutineBundleIdentifier, "com.apple.routined") \
	X(CNDonationErrorDomain, "CNDonationErrorDomain") \
	X(CNDonationOriginBundleIdentifierKey, "bundle-identifier") \
	X(CNDonationOriginClusterIdentifierKey, "cluster-identifier") \
	X(CNDonationOriginDonationDateKey, "donation-date") \
	X(CNDonationOriginDonationIdentifierKey, "donation-identifier") \
	X(CNDonationOriginExpirationDateKey, "expiration-date") \
	X(CNDonationOriginPlistEncodingVersionKey, "version") \
	X(CNDonationSIMCardBundleIdentifier, "com.apple.contacts.donation.phonenumber") \
	X(CNDonationStoreMeCardIdentifier, "2D0447ED-BB88-45F9-909B-EB36C6920675") \
	X(CNDonationStoreMeCardValuesDidChangeNotification, "CNDonationStoreMeCardValuesDidChangeNotification") \
	X(CNDonationToolBundleIdentifier, "com.apple.contacts.donationtool") \
	X(CNDonationValueEmailAddressKey, "email-address") \
	X(CNDonationValueLabelKey, "label") \
	X(CNDonationValueNameComponentsFamilyNameKey, "familyName") \
	X(CNDonationValueNameComponentsGivenNameKey, "givenName") \
	X(CNDonationValueNameComponentsKey, "name-components") \
	X(CNDonationValueNameComponentsMiddleNameKey, "middleName") \
	X(CNDonationValueNameComponentsNamePrefixKey, "namePrefix") \
	X(CNDonationValueNameComponentsNameSuffixKey, "nameSuffix") \
	X(CNDonationValueNameComponentsNicknameKey, "nickname") \
	X(CNDonationValueOriginKey, "origin") \
	X(CNDonationValuePhoneNumberKey, "phone-number") \
	X(CNDonationValuePlistEncodingVersionKey, "version") \
	X(CNDonationValuePostalAddressCityKey, "city") \
	X(CNDonationValuePostalAddressCountryKey, "country") \
	X(CNDonationValuePostalAddressDonationStyleAddress, "donation-address") \
	X(CNDonationValuePostalAddressDonationStyleKey, "donation-style") \
	X(CNDonationValuePostalAddressDonationStyleLocation, "donation-location") \
	X(CNDonationValuePostalAddressISOCountryCodeKey, "isoCountryCode") \
	X(CNDonationValuePostalAddressKey, "postal-address") \
	X(CNDonationValuePostalAddressPostalCodeKey, "postalCode") \
	X(CNDonationValuePostalAddressStateKey, "state") \
	X(CNDonationValuePostalAddressStreetKey, "street") \
	X(CNDonationValuePostalAddressSubAdministrativeAreaKey, "subAdministrativeArea") \
	X(CNDonationValuePostalAddressSubLocalityKey, "subLocality")

#define EXP_CLASS(c, s) "_OBJC_CLASS_$_" #c, "_OBJC_METACLASS_$_" #c,
#define EXP_STR(sym, val) "_" #sym,
static const char *const kExpectedExports[] = {
	CD_CLASSES(EXP_CLASS)
	"_OBJC_IVAR_$_CNDonationOrigin._bundleIdentifier",
	"_OBJC_IVAR_$_CNDonationOrigin._clusterIdentifier",
	"_OBJC_IVAR_$_CNDonationOrigin._donationDate",
	"_OBJC_IVAR_$_CNDonationOrigin._donationIdentifier",
	"_OBJC_IVAR_$_CNDonationOrigin._expirationDate",
	CD_STRINGS(EXP_STR)
	"_CNDSIMCardItemIdentifierTransform",
	"_CNDSIMCardItemValueTransform",
	"_ContactsDonationVersionNumber",
	"_ContactsDonationVersionString",
};
#undef EXP_CLASS
#undef EXP_STR

static const char *const kAllowedIvars[] = {
	"_OBJC_IVAR_$_CNDonationOrigin._bundleIdentifier",
	"_OBJC_IVAR_$_CNDonationOrigin._clusterIdentifier",
	"_OBJC_IVAR_$_CNDonationOrigin._donationDate",
	"_OBJC_IVAR_$_CNDonationOrigin._donationIdentifier",
	"_OBJC_IVAR_$_CNDonationOrigin._expirationDate",
};

#endif /* _CONTACTSDONATION_SYMS_H_ */
