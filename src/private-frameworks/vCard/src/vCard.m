/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <vCard/vCard.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "vCard.m must be compiled with MRC (-fno-objc-arc)"
#endif

VCARD_EXPORT NSString * const CNUseVCard21Format = @"ABUse21vCardFormat";
VCARD_EXPORT NSString * const CNVCard21Encoding = @"AB21vCardEncoding";
VCARD_EXPORT NSString * const CNVCardABPersonFlagsProperty = @"ABPersonFlags";
VCARD_EXPORT NSString * const CNVCardActivityAlertCallKey = @"com.apple.activityalert.call";
VCARD_EXPORT NSString * const CNVCardActivityAlertIgnoreMuteKey = @"ignoreMute";
VCARD_EXPORT NSString * const CNVCardActivityAlertKey = @"ActivityAlert";
VCARD_EXPORT NSString * const CNVCardActivityAlertKeyCall = @"com.apple.activityalert.call";
VCARD_EXPORT NSString * const CNVCardActivityAlertKeyIgnoreMute = @"ignoreMute";
VCARD_EXPORT NSString * const CNVCardActivityAlertKeySound = @"sound";
VCARD_EXPORT NSString * const CNVCardActivityAlertKeyText = @"com.apple.activityalert.text";
VCARD_EXPORT NSString * const CNVCardActivityAlertKeyType = @"type";
VCARD_EXPORT NSString * const CNVCardActivityAlertKeyVibration = @"vibration";
VCARD_EXPORT NSString * const CNVCardActivityAlertSoundKey = @"sound";
VCARD_EXPORT NSString * const CNVCardActivityAlertTextKey = @"com.apple.activityalert.text";
VCARD_EXPORT NSString * const CNVCardActivityAlertTypeKey = @"type";
VCARD_EXPORT NSString * const CNVCardActivityAlertVibrationKey = @"vibration";
VCARD_EXPORT NSString * const CNVCardAddressCityKey = @"city";
VCARD_EXPORT NSString * const CNVCardAddressCountryCodeKey = @"ISOCountryCode";
VCARD_EXPORT NSString * const CNVCardAddressCountryKey = @"country";
VCARD_EXPORT NSString * const CNVCardAddressExtendedStreetKey = @"extendedStreet";
VCARD_EXPORT NSString * const CNVCardAddressPostOfficeBoxKey = @"postOfficeBox";
VCARD_EXPORT NSString * const CNVCardAddressPostalCodeKey = @"postalCode";
VCARD_EXPORT NSString * const CNVCardAddressStateKey = @"state";
VCARD_EXPORT NSString * const CNVCardAddressStreetKey = @"street";
VCARD_EXPORT NSString * const CNVCardAddressSubAdministrativeAreaKey = @"subAdministrativeArea";
VCARD_EXPORT NSString * const CNVCardAddressSubLocalityKey = @"subLocality";
VCARD_EXPORT NSString * const CNVCardAlternateBirthdayComponentsKey = @"AlternateBirthdayComponents";
VCARD_EXPORT NSString * const CNVCardBirthdayComponentsKey = @"BirthdayComponents";
VCARD_EXPORT NSString * const CNVCardCalendarURIsKey = @"calendarURIs";
VCARD_EXPORT NSString * const CNVCardCardDAVUIDKey = @"externalUUID";
VCARD_EXPORT NSString * const CNVCardDepartmentNameKey = @"ABDepartment";
VCARD_EXPORT NSString * const CNVCardEmailKey = @"Email";
VCARD_EXPORT NSString * const CNVCardFirstNameKey = @"First";
VCARD_EXPORT NSString * const CNVCardGuardianWhitelistAuthorizationAllowed = @"true";
VCARD_EXPORT NSString * const CNVCardGuardianWhitelistAuthorizationDisallowed = @"false";
VCARD_EXPORT NSString * const CNVCardGuardianWhitelistedKey = @"GuardianWhitelisted";
VCARD_EXPORT NSString * const CNVCardGuardianWhitelistedPropertyLineFalse = @"X-APPLE-GUARDIAN-WHITELISTED:false";
VCARD_EXPORT NSString * const CNVCardGuardianWhitelistedPropertyLineTrue = @"X-APPLE-GUARDIAN-WHITELISTED:true";
VCARD_EXPORT NSString * const CNVCardHomeLabel = @"_$!<Home>!$_";
VCARD_EXPORT NSString * const CNVCardImageHashKey = @"imageHash";
VCARD_EXPORT NSString * const CNVCardImageTypeKey = @"imageType";
VCARD_EXPORT NSString * const CNVCardInstantMessageBundleIdentifiersKey = @"bundleIdentifiers";
VCARD_EXPORT NSString * const CNVCardInstantMessageKey = @"InstantMessage";
VCARD_EXPORT NSString * const CNVCardInstantMessageKeyBundleIdentifiers = @"bundleIdentifiers";
VCARD_EXPORT NSString * const CNVCardInstantMessageKeyService = @"service";
VCARD_EXPORT NSString * const CNVCardInstantMessageKeyTeamIdentifier = @"teamIdentifier";
VCARD_EXPORT NSString * const CNVCardInstantMessageKeyUserIdentifier = @"userIdentifier";
VCARD_EXPORT NSString * const CNVCardInstantMessageKeyUsername = @"username";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceAIM = @"AIMInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceFacebook = @"FacebookInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceGaduGadu = @"GaduGaduInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceGoogleTalk = @"GoogleTalkInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceICQ = @"ICQInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceJabber = @"JabberInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceKey = @"service";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceMSN = @"MSNInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceQQ = @"QQInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceSkype = @"SkypeInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageServiceYahoo = @"YahooInstant";
VCARD_EXPORT NSString * const CNVCardInstantMessageTeamIdentifierKey = @"teamIdentifier";
VCARD_EXPORT NSString * const CNVCardInstantMessageUserIdentifierKey = @"userIdentifier";
VCARD_EXPORT NSString * const CNVCardInstantMessageUsernameKey = @"username";
VCARD_EXPORT NSString * const CNVCardIsPrimaryKey = @"isPrimary";
VCARD_EXPORT NSString * const CNVCardJobTitleKey = @"JobTitle";
VCARD_EXPORT NSString * const CNVCardKeyABPersonFlags = @"ABPersonFlags";
VCARD_EXPORT NSString * const CNVCardKeyActivityAlert = @"ActivityAlert";
VCARD_EXPORT NSString * const CNVCardKeyAddressingGrammar = @"AddressingGrammar";
VCARD_EXPORT NSString * const CNVCardKeyAlternateBirthdayComponents = @"AlternateBirthdayComponents";
VCARD_EXPORT NSString * const CNVCardKeyBirthdayComponents = @"BirthdayComponents";
VCARD_EXPORT NSString * const CNVCardKeyCalendarURIs = @"calendarURIs";
VCARD_EXPORT NSString * const CNVCardKeyCardDAVUID = @"externalUUID";
VCARD_EXPORT NSString * const CNVCardKeyDepartmentName = @"ABDepartment";
VCARD_EXPORT NSString * const CNVCardKeyEmail = @"Email";
VCARD_EXPORT NSString * const CNVCardKeyFirstName = @"First";
VCARD_EXPORT NSString * const CNVCardKeyFormattedName = @"Formatted Name";
VCARD_EXPORT NSString * const CNVCardKeyGuardianWhitelisted = @"GuardianWhitelisted";
VCARD_EXPORT NSString * const CNVCardKeyImageBackgroundColorsData = @"imageBackgroundColorsData";
VCARD_EXPORT NSString * const CNVCardKeyImageHash = @"imageHash";
VCARD_EXPORT NSString * const CNVCardKeyImageType = @"imageType";
VCARD_EXPORT NSString * const CNVCardKeyInstantMessage = @"InstantMessage";
VCARD_EXPORT NSString * const CNVCardKeyJobTitle = @"JobTitle";
VCARD_EXPORT NSString * const CNVCardKeyLastName = @"Last";
VCARD_EXPORT NSString * const CNVCardKeyMaidenName = @"MaidenName";
VCARD_EXPORT NSString * const CNVCardKeyMemojiMetadata = @"memojiMetadata";
VCARD_EXPORT NSString * const CNVCardKeyMiddleName = @"Middle";
VCARD_EXPORT NSString * const CNVCardKeyNameSuffix = @"Suffix";
VCARD_EXPORT NSString * const CNVCardKeyNameTitle = @"Title";
VCARD_EXPORT NSString * const CNVCardKeyNickname = @"Nickname";
VCARD_EXPORT NSString * const CNVCardKeyNote = @"Note";
VCARD_EXPORT NSString * const CNVCardKeyOrganizationName = @"Organization";
VCARD_EXPORT NSString * const CNVCardKeyOriginalImageData = @"com.apple.image.original";
VCARD_EXPORT NSString * const CNVCardKeyOtherDateComponents = @"ABDateComponents";
VCARD_EXPORT NSString * const CNVCardKeyParentGroups = @"ABParentGroups";
VCARD_EXPORT NSString * const CNVCardKeyPhoneNumber = @"Phone";
VCARD_EXPORT NSString * const CNVCardKeyPhonemeData = @"PhonemeData";
VCARD_EXPORT NSString * const CNVCardKeyPhoneticFirstName = @"FirstPhonetic";
VCARD_EXPORT NSString * const CNVCardKeyPhoneticLastName = @"LastPhonetic";
VCARD_EXPORT NSString * const CNVCardKeyPhoneticMiddleName = @"MiddlePhonetic";
VCARD_EXPORT NSString * const CNVCardKeyPhoneticOrganizationName = @"OrganizationPhonetic";
VCARD_EXPORT NSString * const CNVCardKeyPostalAddress = @"Address";
VCARD_EXPORT NSString * const CNVCardKeyPosterIdentifier = @"posterIdentifier";
VCARD_EXPORT NSString * const CNVCardKeyPreferredApplePersonaID = @"PreferredApplePersonaIdentifier";
VCARD_EXPORT NSString * const CNVCardKeyPreferredLikenessSource = @"PreferredLikenessSource";
VCARD_EXPORT NSString * const CNVCardKeyPronunciationFirstName = @"FirstPronunciation";
VCARD_EXPORT NSString * const CNVCardKeyPronunciationLastName = @"LastPronunciation";
VCARD_EXPORT NSString * const CNVCardKeyRelatedNames = @"ABRelatedNames";
VCARD_EXPORT NSString * const CNVCardKeySensitiveContentConfiguration = @"sensitiveContentConfiguration";
VCARD_EXPORT NSString * const CNVCardKeySharedPhotoDisplayPreference = @"sharedPhotoDisplayPreference";
VCARD_EXPORT NSString * const CNVCardKeySocialProfile = @"SocialProfile";
VCARD_EXPORT NSString * const CNVCardKeyThumbnailImageData = @"com.apple.image.thumbnail";

static inline void vCardForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define VCARD_FWD_CLASS(Cls) \
	VCARD_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { vCardForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { vCardForwardInvocation(self, inv); } \
	@end

VCARD_FWD_CLASS(CGImageRefWithFormat)
VCARD_FWD_CLASS(CNMECARDParser)
VCARD_FWD_CLASS(CNVCard30CardBuilder)
VCARD_FWD_CLASS(CNVCard30PHOTOHelper)
VCARD_FWD_CLASS(CNVCardADRParser)
VCARD_FWD_CLASS(CNVCardActivityAlertEscapingSerializationStrategy)
VCARD_FWD_CLASS(CNVCardActivityAlertQuotingSerializationStrategy)
VCARD_FWD_CLASS(CNVCardActivityAlertScanner)
VCARD_FWD_CLASS(CNVCardActivityAlertSerialization)
VCARD_FWD_CLASS(CNVCardActivityAlertSerializer)
VCARD_FWD_CLASS(CNVCardData)
VCARD_FWD_CLASS(CNVCardDataAnalyzer)
VCARD_FWD_CLASS(CNVCardDataStorage)
VCARD_FWD_CLASS(CNVCardDateComponentsParser)
VCARD_FWD_CLASS(CNVCardDateScanner)
VCARD_FWD_CLASS(CNVCardDictionarySerialization)
VCARD_FWD_CLASS(CNVCardEncoding)
VCARD_FWD_CLASS(CNVCardFilteredPerson)
VCARD_FWD_CLASS(CNVCardFilteredPersonScope)
VCARD_FWD_CLASS(CNVCardImage)
VCARD_FWD_CLASS(CNVCardInstantMessageParser)
VCARD_FWD_CLASS(CNVCardLexer)
VCARD_FWD_CLASS(CNVCardLine)
VCARD_FWD_CLASS(CNVCardLineFactory)
VCARD_FWD_CLASS(CNVCardLineGenerator)
VCARD_FWD_CLASS(CNVCardLineSerializationStrategy)
VCARD_FWD_CLASS(CNVCardLineSerializationStrategyImpl)
VCARD_FWD_CLASS(CNVCardLogging)
VCARD_FWD_CLASS(CNVCardNameComponents)
VCARD_FWD_CLASS(CNVCardNameSerialization)
VCARD_FWD_CLASS(CNVCardPHOTOParser)
VCARD_FWD_CLASS(CNVCardParameter)
VCARD_FWD_CLASS(CNVCardParameterDecoder)
VCARD_FWD_CLASS(CNVCardParameterEncoder)
VCARD_FWD_CLASS(CNVCardParsedDictionaryResultBuilder)
VCARD_FWD_CLASS(CNVCardParsedLine)
VCARD_FWD_CLASS(CNVCardParsedParameter)
VCARD_FWD_CLASS(CNVCardParsedResultBuilderFactory)
VCARD_FWD_CLASS(CNVCardParser)
VCARD_FWD_CLASS(CNVCardParsingConcurrencyStrategy)
VCARD_FWD_CLASS(CNVCardPerson)
VCARD_FWD_CLASS(CNVCardProdIdString)
VCARD_FWD_CLASS(CNVCardPropertyItem)
VCARD_FWD_CLASS(CNVCardRangeFinder)
VCARD_FWD_CLASS(CNVCardReading)
VCARD_FWD_CLASS(CNVCardReadingOptions)
VCARD_FWD_CLASS(CNVCardSelectorMap)
VCARD_FWD_CLASS(CNVCardSerializationStorage)
VCARD_FWD_CLASS(CNVCardStringStorage)
VCARD_FWD_CLASS(CNVCardTesting)
VCARD_FWD_CLASS(CNVCardURLParser)
VCARD_FWD_CLASS(CNVCardUnknownPropertyDescription)
VCARD_FWD_CLASS(CNVCardUserDefaults)
VCARD_FWD_CLASS(CNVCardValueEncoder)
VCARD_FWD_CLASS(CNVCardWriting)
VCARD_FWD_CLASS(CNVCardWritingOptions)
VCARD_FWD_CLASS(CNVCardXABPHOTOParser)
VCARD_FWD_CLASS(CNVCardXACTIVITYALERTParser)
VCARD_FWD_CLASS(CNVCardXSOCIALPROFILEParser)
VCARD_FWD_CLASS(_CNVCardParsedResultBuilderBlockFactory)
VCARD_FWD_CLASS(_CNVCardParsingConcurrentStrategy)
VCARD_FWD_CLASS(_CNVCardParsingSerialStrategy)
VCARD_FWD_CLASS(CNVCardActivityAlertLineGenerator)
VCARD_FWD_CLASS(CNVCardAlternateDateComponentsLineGenerator)
VCARD_FWD_CLASS(CNVCardDateComponentsFormatter)
VCARD_FWD_CLASS(CNVCardDateComponentsLineGenerator)
VCARD_FWD_CLASS(CNVCardEmailLineGenerator)
VCARD_FWD_CLASS(CNVCardInstantMessagingLineGenerator)
VCARD_FWD_CLASS(CNVCardLegacyInstantMessagingLineGenerator)
VCARD_FWD_CLASS(CNVCardLine21SerializationStrategy)
VCARD_FWD_CLASS(CNVCardLine30SerializationStrategy)
VCARD_FWD_CLASS(CNVCardLiteralLine)
VCARD_FWD_CLASS(CNVCardMutableImage)
VCARD_FWD_CLASS(CNVCardMutableNameComponents)
VCARD_FWD_CLASS(CNVCardOptions)
VCARD_FWD_CLASS(CNVCardPhoneLineGenerator)
VCARD_FWD_CLASS(CNVCardSocialProfileLineGenerator)
VCARD_FWD_CLASS(CNVCardStreetAddressLineGenerator)
VCARD_FWD_CLASS(CNVCardVersionPlaceholderLine)

#undef VCARD_FWD_CLASS
