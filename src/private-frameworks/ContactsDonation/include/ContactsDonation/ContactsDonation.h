/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _CONTACTSDONATION_H_
#define _CONTACTSDONATION_H_

#import <Foundation/Foundation.h>

#define CONTACTSDONATION_EXPORT __attribute__((visibility("default")))

#ifdef __cplusplus
extern "C" {
#endif

/* 39 exported NSString constants (names from Rung 5 metadata, values from Rung 4 Darling guest probe). */
CONTACTSDONATION_EXPORT extern NSString * const CNDDonationsEnabledNotificationName;
CONTACTSDONATION_EXPORT extern NSString * const CNDDonationsEnabledPreferencesKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationAccountsBundleIdentifier;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationCoreRoutineBundleIdentifier;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationErrorDomain;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationOriginBundleIdentifierKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationOriginClusterIdentifierKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationOriginDonationDateKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationOriginDonationIdentifierKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationOriginExpirationDateKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationOriginPlistEncodingVersionKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationSIMCardBundleIdentifier;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationStoreMeCardIdentifier;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationStoreMeCardValuesDidChangeNotification;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationToolBundleIdentifier;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueEmailAddressKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueLabelKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueNameComponentsFamilyNameKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueNameComponentsGivenNameKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueNameComponentsKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueNameComponentsMiddleNameKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueNameComponentsNamePrefixKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueNameComponentsNameSuffixKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueNameComponentsNicknameKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValueOriginKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePhoneNumberKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePlistEncodingVersionKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressCityKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressCountryKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressDonationStyleAddress;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressDonationStyleKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressDonationStyleLocation;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressISOCountryCodeKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressPostalCodeKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressStateKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressStreetKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressSubAdministrativeAreaKey;
CONTACTSDONATION_EXPORT extern NSString * const CNDonationValuePostalAddressSubLocalityKey;

/* 4 presence-only GUESS globals (types, signatures, and values unknown; zero-initialized). */
CONTACTSDONATION_EXPORT extern const void * const CNDSIMCardItemIdentifierTransform;
CONTACTSDONATION_EXPORT extern const void * const CNDSIMCardItemValueTransform;
CONTACTSDONATION_EXPORT extern const double ContactsDonationVersionNumber;
CONTACTSDONATION_EXPORT extern const unsigned char ContactsDonationVersionString[];

#ifdef __cplusplus
}
#endif

/* 22 direct NSObject subclasses (including CNDonationOrigin with 5 exported ivars). */
CONTACTSDONATION_EXPORT @interface CNDCoreTelephonyServices : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDDonationPreferences : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDDonorExtension : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDDonorLoader : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDInMemoryDonationPreferences : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDSIMCardItem : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDSIMCardMonitor : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDonationAgentXPCAdapter : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDonationExtensionRequestHandler : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDonationLoggerProvider : NSObject @end

CONTACTSDONATION_EXPORT
@interface CNDonationOrigin : NSObject {
@public
	/* GUESS: ivar types unverified; pointer fields match LP64 instanceSize=48. */
	void *_bundleIdentifier;
	void *_clusterIdentifier;
	void *_donationDate;
	void *_donationIdentifier;
	void *_expirationDate;
}
@end

CONTACTSDONATION_EXPORT @interface CNDonationStore : NSObject @end
CONTACTSDONATION_EXPORT @interface CNDonationValue : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationAccountLogger : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationAgentLogger : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationAgentXPCMethodScope : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationAnalyticsLogger : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationExtensionLogger : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationManagedDuplicatesLogger : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationPreferencesLogger : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationToolLogger : NSObject @end
CONTACTSDONATION_EXPORT @interface _CNDonationValueLogger : NSObject @end

/* 1 CNDonationOrigin subclass. */
CONTACTSDONATION_EXPORT @interface CNMutableDonationOrigin : CNDonationOrigin @end

/* 5 CNDonationValue subclasses. */
CONTACTSDONATION_EXPORT @interface _CNEmailAddressDonationValue : CNDonationValue @end
CONTACTSDONATION_EXPORT @interface _CNImageDataDonationValue : CNDonationValue @end
CONTACTSDONATION_EXPORT @interface _CNNameComponentsDonationValue : CNDonationValue @end
CONTACTSDONATION_EXPORT @interface _CNPhoneNumberDonationValue : CNDonationValue @end
CONTACTSDONATION_EXPORT @interface _CNPostalAddressDonationValue : CNDonationValue @end

/* 3 NSExtensionContext hierarchy classes. */
CONTACTSDONATION_EXPORT @interface _CNDExtensionContext : NSExtensionContext @end
CONTACTSDONATION_EXPORT @interface _CNDHostExtensionContext : _CNDExtensionContext @end
CONTACTSDONATION_EXPORT @interface _CNDRemoteExtensionContext : _CNDExtensionContext @end

#endif /* _CONTACTSDONATION_H_ */
