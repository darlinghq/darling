/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ContactsDonation/ContactsDonation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stddef.h>

#if __has_feature(objc_arc)
#error "ContactsDonation.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* Both notification name and preferences key hold the identical value observed in the Darling guest probe. */
CONTACTSDONATION_EXPORT NSString * const CNDDonationsEnabledNotificationName = @"CNDDonationsEnabledPreferencesKey";
CONTACTSDONATION_EXPORT NSString * const CNDDonationsEnabledPreferencesKey = @"CNDDonationsEnabledPreferencesKey";
CONTACTSDONATION_EXPORT NSString * const CNDonationAccountsBundleIdentifier = @"com.apple.contacts.donation.accounts";
CONTACTSDONATION_EXPORT NSString * const CNDonationCoreRoutineBundleIdentifier = @"com.apple.routined";
CONTACTSDONATION_EXPORT NSString * const CNDonationErrorDomain = @"CNDonationErrorDomain";
CONTACTSDONATION_EXPORT NSString * const CNDonationOriginBundleIdentifierKey = @"bundle-identifier";
CONTACTSDONATION_EXPORT NSString * const CNDonationOriginClusterIdentifierKey = @"cluster-identifier";
CONTACTSDONATION_EXPORT NSString * const CNDonationOriginDonationDateKey = @"donation-date";
CONTACTSDONATION_EXPORT NSString * const CNDonationOriginDonationIdentifierKey = @"donation-identifier";
CONTACTSDONATION_EXPORT NSString * const CNDonationOriginExpirationDateKey = @"expiration-date";
CONTACTSDONATION_EXPORT NSString * const CNDonationOriginPlistEncodingVersionKey = @"version";
CONTACTSDONATION_EXPORT NSString * const CNDonationSIMCardBundleIdentifier = @"com.apple.contacts.donation.phonenumber";
CONTACTSDONATION_EXPORT NSString * const CNDonationStoreMeCardIdentifier = @"2D0447ED-BB88-45F9-909B-EB36C6920675";
CONTACTSDONATION_EXPORT NSString * const CNDonationStoreMeCardValuesDidChangeNotification = @"CNDonationStoreMeCardValuesDidChangeNotification";
CONTACTSDONATION_EXPORT NSString * const CNDonationToolBundleIdentifier = @"com.apple.contacts.donationtool";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueEmailAddressKey = @"email-address";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueLabelKey = @"label";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueNameComponentsFamilyNameKey = @"familyName";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueNameComponentsGivenNameKey = @"givenName";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueNameComponentsKey = @"name-components";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueNameComponentsMiddleNameKey = @"middleName";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueNameComponentsNamePrefixKey = @"namePrefix";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueNameComponentsNameSuffixKey = @"nameSuffix";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueNameComponentsNicknameKey = @"nickname";
CONTACTSDONATION_EXPORT NSString * const CNDonationValueOriginKey = @"origin";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePhoneNumberKey = @"phone-number";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePlistEncodingVersionKey = @"version";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressCityKey = @"city";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressCountryKey = @"country";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressDonationStyleAddress = @"donation-address";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressDonationStyleKey = @"donation-style";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressDonationStyleLocation = @"donation-location";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressISOCountryCodeKey = @"isoCountryCode";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressKey = @"postal-address";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressPostalCodeKey = @"postalCode";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressStateKey = @"state";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressStreetKey = @"street";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressSubAdministrativeAreaKey = @"subAdministrativeArea";
CONTACTSDONATION_EXPORT NSString * const CNDonationValuePostalAddressSubLocalityKey = @"subLocality";

/* GUESS: types, signatures, and values unknown; minimal zero-initialized presence stubs. */
CONTACTSDONATION_EXPORT const void * const CNDSIMCardItemIdentifierTransform = NULL;
CONTACTSDONATION_EXPORT const void * const CNDSIMCardItemValueTransform = NULL;
CONTACTSDONATION_EXPORT const double ContactsDonationVersionNumber = 0.0;
CONTACTSDONATION_EXPORT const unsigned char ContactsDonationVersionString[] = { 0 };

static inline void cd_forward_invocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CD_FWD_CLASS(Cls) \
	CONTACTSDONATION_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { \
		cd_forward_invocation(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { \
		cd_forward_invocation(self, inv); \
	} \
	@end

/* 22 direct NSObject subclasses. */
CD_FWD_CLASS(CNDCoreTelephonyServices)
CD_FWD_CLASS(CNDDonationPreferences)
CD_FWD_CLASS(CNDDonorExtension)
CD_FWD_CLASS(CNDDonorLoader)
CD_FWD_CLASS(CNDInMemoryDonationPreferences)
CD_FWD_CLASS(CNDSIMCardItem)
CD_FWD_CLASS(CNDSIMCardMonitor)
CD_FWD_CLASS(CNDonationAgentXPCAdapter)
CD_FWD_CLASS(CNDonationExtensionRequestHandler)
CD_FWD_CLASS(CNDonationLoggerProvider)
CD_FWD_CLASS(CNDonationOrigin)
CD_FWD_CLASS(CNDonationStore)
CD_FWD_CLASS(CNDonationValue)
CD_FWD_CLASS(_CNDonationAccountLogger)
CD_FWD_CLASS(_CNDonationAgentLogger)
CD_FWD_CLASS(_CNDonationAgentXPCMethodScope)
CD_FWD_CLASS(_CNDonationAnalyticsLogger)
CD_FWD_CLASS(_CNDonationExtensionLogger)
CD_FWD_CLASS(_CNDonationManagedDuplicatesLogger)
CD_FWD_CLASS(_CNDonationPreferencesLogger)
CD_FWD_CLASS(_CNDonationToolLogger)
CD_FWD_CLASS(_CNDonationValueLogger)

/* 1 CNDonationOrigin subclass. */
CD_FWD_CLASS(CNMutableDonationOrigin)

/* 5 CNDonationValue subclasses. */
CD_FWD_CLASS(_CNEmailAddressDonationValue)
CD_FWD_CLASS(_CNImageDataDonationValue)
CD_FWD_CLASS(_CNNameComponentsDonationValue)
CD_FWD_CLASS(_CNPhoneNumberDonationValue)
CD_FWD_CLASS(_CNPostalAddressDonationValue)

/* 3 NSExtensionContext hierarchy classes. */
CD_FWD_CLASS(_CNDExtensionContext)
CD_FWD_CLASS(_CNDHostExtensionContext)
CD_FWD_CLASS(_CNDRemoteExtensionContext)

#undef CD_FWD_CLASS
