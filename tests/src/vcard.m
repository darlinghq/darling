// CFLAGS: -Isrc/private-frameworks/vCard/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework vCard -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for vCard.framework (MRC). */

#if !defined(__LP64__)
#error "vcard.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <vCard/vCard.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "vcard.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/vCard.framework/Versions/A/vCard";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CNUseVCard21Format", "_CNVCard21Encoding", "_CNVCardABPersonFlagsProperty", "_CNVCardActivityAlertCallKey", "_CNVCardActivityAlertIgnoreMuteKey",
	"_CNVCardActivityAlertKey", "_CNVCardActivityAlertKeyCall", "_CNVCardActivityAlertKeyIgnoreMute", "_CNVCardActivityAlertKeySound",
	"_CNVCardActivityAlertKeyText", "_CNVCardActivityAlertKeyType", "_CNVCardActivityAlertKeyVibration", "_CNVCardActivityAlertSoundKey",
	"_CNVCardActivityAlertTextKey", "_CNVCardActivityAlertTypeKey", "_CNVCardActivityAlertVibrationKey", "_CNVCardAddressCityKey",
	"_CNVCardAddressCountryCodeKey", "_CNVCardAddressCountryKey", "_CNVCardAddressExtendedStreetKey", "_CNVCardAddressPostOfficeBoxKey",
	"_CNVCardAddressPostalCodeKey", "_CNVCardAddressStateKey", "_CNVCardAddressStreetKey", "_CNVCardAddressSubAdministrativeAreaKey",
	"_CNVCardAddressSubLocalityKey", "_CNVCardAlternateBirthdayComponentsKey", "_CNVCardBirthdayComponentsKey", "_CNVCardCalendarURIsKey",
	"_CNVCardCardDAVUIDKey", "_CNVCardDepartmentNameKey", "_CNVCardEmailKey", "_CNVCardFirstNameKey", "_CNVCardGuardianWhitelistAuthorizationAllowed",
	"_CNVCardGuardianWhitelistAuthorizationDisallowed", "_CNVCardGuardianWhitelistedKey", "_CNVCardGuardianWhitelistedPropertyLineFalse",
	"_CNVCardGuardianWhitelistedPropertyLineTrue", "_CNVCardHomeLabel", "_CNVCardImageHashKey", "_CNVCardImageTypeKey",
	"_CNVCardInstantMessageBundleIdentifiersKey", "_CNVCardInstantMessageKey", "_CNVCardInstantMessageKeyBundleIdentifiers",
	"_CNVCardInstantMessageKeyService", "_CNVCardInstantMessageKeyTeamIdentifier", "_CNVCardInstantMessageKeyUserIdentifier",
	"_CNVCardInstantMessageKeyUsername", "_CNVCardInstantMessageServiceAIM", "_CNVCardInstantMessageServiceFacebook",
	"_CNVCardInstantMessageServiceGaduGadu", "_CNVCardInstantMessageServiceGoogleTalk", "_CNVCardInstantMessageServiceICQ",
	"_CNVCardInstantMessageServiceJabber", "_CNVCardInstantMessageServiceKey", "_CNVCardInstantMessageServiceMSN", "_CNVCardInstantMessageServiceQQ",
	"_CNVCardInstantMessageServiceSkype", "_CNVCardInstantMessageServiceYahoo", "_CNVCardInstantMessageTeamIdentifierKey",
	"_CNVCardInstantMessageUserIdentifierKey", "_CNVCardInstantMessageUsernameKey", "_CNVCardIsPrimaryKey", "_CNVCardJobTitleKey",
	"_CNVCardKeyABPersonFlags", "_CNVCardKeyActivityAlert", "_CNVCardKeyAddressingGrammar", "_CNVCardKeyAlternateBirthdayComponents",
	"_CNVCardKeyBirthdayComponents", "_CNVCardKeyCalendarURIs", "_CNVCardKeyCardDAVUID", "_CNVCardKeyDepartmentName", "_CNVCardKeyEmail",
	"_CNVCardKeyFirstName", "_CNVCardKeyFormattedName", "_CNVCardKeyGuardianWhitelisted", "_CNVCardKeyImageBackgroundColorsData", "_CNVCardKeyImageHash",
	"_CNVCardKeyImageType", "_CNVCardKeyInstantMessage", "_CNVCardKeyJobTitle", "_CNVCardKeyLastName", "_CNVCardKeyMaidenName",
	"_CNVCardKeyMemojiMetadata", "_CNVCardKeyMiddleName", "_CNVCardKeyNameSuffix", "_CNVCardKeyNameTitle", "_CNVCardKeyNickname", "_CNVCardKeyNote",
	"_CNVCardKeyOrganizationName", "_CNVCardKeyOriginalImageData", "_CNVCardKeyOtherDateComponents", "_CNVCardKeyParentGroups", "_CNVCardKeyPhoneNumber",
	"_CNVCardKeyPhonemeData", "_CNVCardKeyPhoneticFirstName", "_CNVCardKeyPhoneticLastName", "_CNVCardKeyPhoneticMiddleName",
	"_CNVCardKeyPhoneticOrganizationName", "_CNVCardKeyPostalAddress", "_CNVCardKeyPosterIdentifier", "_CNVCardKeyPreferredApplePersonaID",
	"_CNVCardKeyPreferredLikenessSource", "_CNVCardKeyPronunciationFirstName", "_CNVCardKeyPronunciationLastName", "_CNVCardKeyRelatedNames",
	"_CNVCardKeySensitiveContentConfiguration", "_CNVCardKeySharedPhotoDisplayPreference", "_CNVCardKeySocialProfile", "_CNVCardKeyThumbnailImageData",
	"_CNVCardKeyUID", "_CNVCardKeyURLs", "_CNVCardKeyWallpaper", "_CNVCardKeyWatchWallpaperImageData", "_CNVCardLabelHome", "_CNVCardLabelKey",
	"_CNVCardLabelMobileMe", "_CNVCardLabelOther", "_CNVCardLabelPager", "_CNVCardLabelPhoneAppleWatch", "_CNVCardLabelPhoneHome",
	"_CNVCardLabelPhoneHomeFAX", "_CNVCardLabelPhoneMain", "_CNVCardLabelPhoneMobile", "_CNVCardLabelPhoneOther", "_CNVCardLabelPhoneOtherFAX",
	"_CNVCardLabelPhoneWork", "_CNVCardLabelPhoneWorkFAX", "_CNVCardLabelPhoneiPhone", "_CNVCardLabelURLHomePage", "_CNVCardLabelUnknown",
	"_CNVCardLabelWork", "_CNVCardLastNameKey", "_CNVCardLineDelimiter", "_CNVCardMaidenNameKey", "_CNVCardMiddleNameKey", "_CNVCardMobileMeLabel",
	"_CNVCardNameSuffixKey", "_CNVCardNameTitleKey", "_CNVCardNicknameKey", "_CNVCardNoteKey", "_CNVCardOrganizationNameKey",
	"_CNVCardOtherDateComponentsKey", "_CNVCardOtherLabel", "_CNVCardPhoneAppleWatchLabel", "_CNVCardPhoneHomeFAXLabel", "_CNVCardPhoneHomeLabel",
	"_CNVCardPhoneMainLabel", "_CNVCardPhoneMobileLabel", "_CNVCardPhoneNumberKey", "_CNVCardPhoneOtherFAXLabel", "_CNVCardPhoneOtherLabel",
	"_CNVCardPhonePagerLabel", "_CNVCardPhoneWorkFAXLabel", "_CNVCardPhoneWorkLabel", "_CNVCardPhoneiPhoneLabel", "_CNVCardPhonemeDataKey",
	"_CNVCardPhoneticFirstNameKey", "_CNVCardPhoneticLastNameKey", "_CNVCardPhoneticMiddleNameKey", "_CNVCardPhoneticOrganizationNameKey",
	"_CNVCardPostalAddressKey", "_CNVCardPostalAddressKeyCity", "_CNVCardPostalAddressKeyCountry", "_CNVCardPostalAddressKeyCountryCode",
	"_CNVCardPostalAddressKeyExtendedStreet", "_CNVCardPostalAddressKeyPostOfficeBox", "_CNVCardPostalAddressKeyPostalCode",
	"_CNVCardPostalAddressKeyState", "_CNVCardPostalAddressKeyStreet", "_CNVCardPostalAddressKeySubAdministrativeArea",
	"_CNVCardPostalAddressKeySubLocality", "_CNVCardPreferredApplePersonaIDKey", "_CNVCardPreferredLikenessSourceKey", "_CNVCardPronunciationFirstNameKey",
	"_CNVCardPronunciationLastNameKey", "_CNVCardPropertyNameAddressingGrammar", "_CNVCardPropertyNameEmailAddress", "_CNVCardPropertyNameFormattedName",
	"_CNVCardPropertyNameGuardianWhitelisted", "_CNVCardPropertyNameImageBackgroundColorsData", "_CNVCardPropertyNameImageHash",
	"_CNVCardPropertyNameImageType", "_CNVCardPropertyNameMemojiMetadata", "_CNVCardPropertyNameNameComponents", "_CNVCardPropertyNameOrganizationName",
	"_CNVCardPropertyNamePhoto", "_CNVCardPropertyNameTelephoneNumber", "_CNVCardPropertyNameWallpaper", "_CNVCardPropertyNameWatchWallpaperImageData",
	"_CNVCardPropertyNameXABShowAs", "_CNVCardPropertySharedPhotoDisplayPreference", "_CNVCardRelatedNamesKey",
	"_CNVCardSocialProfileBundleIdentifiersKey", "_CNVCardSocialProfileDisplayNameKey", "_CNVCardSocialProfileKey",
	"_CNVCardSocialProfileKeyBundleIdentifiers", "_CNVCardSocialProfileKeyDisplayName", "_CNVCardSocialProfileKeyService",
	"_CNVCardSocialProfileKeyTeamIdentifier", "_CNVCardSocialProfileKeyURL", "_CNVCardSocialProfileKeyUserIdentifier", "_CNVCardSocialProfileKeyUsername",
	"_CNVCardSocialProfileServiceFacebook", "_CNVCardSocialProfileServiceFlickr", "_CNVCardSocialProfileServiceKey",
	"_CNVCardSocialProfileServiceLinkedIn", "_CNVCardSocialProfileServiceMySpace", "_CNVCardSocialProfileServiceSinaWeibo",
	"_CNVCardSocialProfileServiceTwitter", "_CNVCardSocialProfileSyntheticURIScheme", "_CNVCardSocialProfileTeamIdentifierKey",
	"_CNVCardSocialProfileURLKey", "_CNVCardSocialProfileUserIdentifierKey", "_CNVCardSocialProfileUsernameKey", "_CNVCardTokenAppleWatch",
	"_CNVCardTokenCell", "_CNVCardTokenFax", "_CNVCardTokenHome", "_CNVCardTokenIPhone", "_CNVCardTokenMain", "_CNVCardTokenMobileMe",
	"_CNVCardTokenOther", "_CNVCardTokenPager", "_CNVCardTokenVoice", "_CNVCardTokenWork", "_CNVCardUIDKey", "_CNVCardURLHomePageLabel", "_CNVCardURLsKey",
	"_CNVCardUnknownLabel", "_CNVCardUnknownYear", "_CNVCardValueKey", "_CNVCardWorkLabel", "_CNVCardYearlessDateMagicInterval",
	"_OBJC_CLASS_$_CGImageRefWithFormat", "_OBJC_CLASS_$_CNMECARDParser", "_OBJC_CLASS_$_CNVCard30CardBuilder", "_OBJC_CLASS_$_CNVCard30PHOTOHelper",
	"_OBJC_CLASS_$_CNVCardADRParser", "_OBJC_CLASS_$_CNVCardActivityAlertEscapingSerializationStrategy", "_OBJC_CLASS_$_CNVCardActivityAlertLineGenerator",
	"_OBJC_CLASS_$_CNVCardActivityAlertQuotingSerializationStrategy", "_OBJC_CLASS_$_CNVCardActivityAlertScanner",
	"_OBJC_CLASS_$_CNVCardActivityAlertSerialization", "_OBJC_CLASS_$_CNVCardActivityAlertSerializer",
	"_OBJC_CLASS_$_CNVCardAlternateDateComponentsLineGenerator", "_OBJC_CLASS_$_CNVCardData", "_OBJC_CLASS_$_CNVCardDataAnalyzer",
	"_OBJC_CLASS_$_CNVCardDataStorage", "_OBJC_CLASS_$_CNVCardDateComponentsFormatter", "_OBJC_CLASS_$_CNVCardDateComponentsLineGenerator",
	"_OBJC_CLASS_$_CNVCardDateComponentsParser", "_OBJC_CLASS_$_CNVCardDateScanner", "_OBJC_CLASS_$_CNVCardDictionarySerialization",
	"_OBJC_CLASS_$_CNVCardEmailLineGenerator", "_OBJC_CLASS_$_CNVCardEncoding", "_OBJC_CLASS_$_CNVCardFilteredPerson",
	"_OBJC_CLASS_$_CNVCardFilteredPersonScope", "_OBJC_CLASS_$_CNVCardImage", "_OBJC_CLASS_$_CNVCardInstantMessageParser",
	"_OBJC_CLASS_$_CNVCardInstantMessagingLineGenerator", "_OBJC_CLASS_$_CNVCardLegacyInstantMessagingLineGenerator", "_OBJC_CLASS_$_CNVCardLexer",
	"_OBJC_CLASS_$_CNVCardLine", "_OBJC_CLASS_$_CNVCardLine21SerializationStrategy", "_OBJC_CLASS_$_CNVCardLine30SerializationStrategy",
	"_OBJC_CLASS_$_CNVCardLineFactory", "_OBJC_CLASS_$_CNVCardLineGenerator", "_OBJC_CLASS_$_CNVCardLineSerializationStrategy",
	"_OBJC_CLASS_$_CNVCardLineSerializationStrategyImpl", "_OBJC_CLASS_$_CNVCardLiteralLine", "_OBJC_CLASS_$_CNVCardLogging",
	"_OBJC_CLASS_$_CNVCardMutableImage", "_OBJC_CLASS_$_CNVCardMutableNameComponents", "_OBJC_CLASS_$_CNVCardNameComponents",
	"_OBJC_CLASS_$_CNVCardNameSerialization", "_OBJC_CLASS_$_CNVCardOptions", "_OBJC_CLASS_$_CNVCardPHOTOParser", "_OBJC_CLASS_$_CNVCardParameter",
	"_OBJC_CLASS_$_CNVCardParameterDecoder", "_OBJC_CLASS_$_CNVCardParameterEncoder", "_OBJC_CLASS_$_CNVCardParsedDictionaryResultBuilder",
	"_OBJC_CLASS_$_CNVCardParsedLine", "_OBJC_CLASS_$_CNVCardParsedParameter", "_OBJC_CLASS_$_CNVCardParsedResultBuilderFactory",
	"_OBJC_CLASS_$_CNVCardParser", "_OBJC_CLASS_$_CNVCardParsingConcurrencyStrategy", "_OBJC_CLASS_$_CNVCardPerson",
	"_OBJC_CLASS_$_CNVCardPhoneLineGenerator", "_OBJC_CLASS_$_CNVCardProdIdString", "_OBJC_CLASS_$_CNVCardPropertyItem",
	"_OBJC_CLASS_$_CNVCardRangeFinder", "_OBJC_CLASS_$_CNVCardReading", "_OBJC_CLASS_$_CNVCardReadingOptions", "_OBJC_CLASS_$_CNVCardSelectorMap",
	"_OBJC_CLASS_$_CNVCardSerializationStorage", "_OBJC_CLASS_$_CNVCardSocialProfileLineGenerator", "_OBJC_CLASS_$_CNVCardStreetAddressLineGenerator",
	"_OBJC_CLASS_$_CNVCardStringStorage", "_OBJC_CLASS_$_CNVCardTesting", "_OBJC_CLASS_$_CNVCardURLParser",
	"_OBJC_CLASS_$_CNVCardUnknownPropertyDescription", "_OBJC_CLASS_$_CNVCardUserDefaults", "_OBJC_CLASS_$_CNVCardValueEncoder",
	"_OBJC_CLASS_$_CNVCardVersionPlaceholderLine", "_OBJC_CLASS_$_CNVCardWriting", "_OBJC_CLASS_$_CNVCardWritingOptions",
	"_OBJC_CLASS_$_CNVCardXABPHOTOParser", "_OBJC_CLASS_$_CNVCardXACTIVITYALERTParser", "_OBJC_CLASS_$_CNVCardXSOCIALPROFILEParser",
	"_OBJC_CLASS_$__CNVCardParsedResultBuilderBlockFactory", "_OBJC_CLASS_$__CNVCardParsingConcurrentStrategy",
	"_OBJC_CLASS_$__CNVCardParsingSerialStrategy", "_OBJC_METACLASS_$_CGImageRefWithFormat", "_OBJC_METACLASS_$_CNMECARDParser",
	"_OBJC_METACLASS_$_CNVCard30CardBuilder", "_OBJC_METACLASS_$_CNVCard30PHOTOHelper", "_OBJC_METACLASS_$_CNVCardADRParser",
	"_OBJC_METACLASS_$_CNVCardActivityAlertEscapingSerializationStrategy", "_OBJC_METACLASS_$_CNVCardActivityAlertLineGenerator",
	"_OBJC_METACLASS_$_CNVCardActivityAlertQuotingSerializationStrategy", "_OBJC_METACLASS_$_CNVCardActivityAlertScanner",
	"_OBJC_METACLASS_$_CNVCardActivityAlertSerialization", "_OBJC_METACLASS_$_CNVCardActivityAlertSerializer",
	"_OBJC_METACLASS_$_CNVCardAlternateDateComponentsLineGenerator", "_OBJC_METACLASS_$_CNVCardData", "_OBJC_METACLASS_$_CNVCardDataAnalyzer",
	"_OBJC_METACLASS_$_CNVCardDataStorage", "_OBJC_METACLASS_$_CNVCardDateComponentsFormatter", "_OBJC_METACLASS_$_CNVCardDateComponentsLineGenerator",
	"_OBJC_METACLASS_$_CNVCardDateComponentsParser", "_OBJC_METACLASS_$_CNVCardDateScanner", "_OBJC_METACLASS_$_CNVCardDictionarySerialization",
	"_OBJC_METACLASS_$_CNVCardEmailLineGenerator", "_OBJC_METACLASS_$_CNVCardEncoding", "_OBJC_METACLASS_$_CNVCardFilteredPerson",
	"_OBJC_METACLASS_$_CNVCardFilteredPersonScope", "_OBJC_METACLASS_$_CNVCardImage", "_OBJC_METACLASS_$_CNVCardInstantMessageParser",
	"_OBJC_METACLASS_$_CNVCardInstantMessagingLineGenerator", "_OBJC_METACLASS_$_CNVCardLegacyInstantMessagingLineGenerator",
	"_OBJC_METACLASS_$_CNVCardLexer", "_OBJC_METACLASS_$_CNVCardLine", "_OBJC_METACLASS_$_CNVCardLine21SerializationStrategy",
	"_OBJC_METACLASS_$_CNVCardLine30SerializationStrategy", "_OBJC_METACLASS_$_CNVCardLineFactory", "_OBJC_METACLASS_$_CNVCardLineGenerator",
	"_OBJC_METACLASS_$_CNVCardLineSerializationStrategy", "_OBJC_METACLASS_$_CNVCardLineSerializationStrategyImpl", "_OBJC_METACLASS_$_CNVCardLiteralLine",
	"_OBJC_METACLASS_$_CNVCardLogging", "_OBJC_METACLASS_$_CNVCardMutableImage", "_OBJC_METACLASS_$_CNVCardMutableNameComponents",
	"_OBJC_METACLASS_$_CNVCardNameComponents", "_OBJC_METACLASS_$_CNVCardNameSerialization", "_OBJC_METACLASS_$_CNVCardOptions",
	"_OBJC_METACLASS_$_CNVCardPHOTOParser", "_OBJC_METACLASS_$_CNVCardParameter", "_OBJC_METACLASS_$_CNVCardParameterDecoder",
	"_OBJC_METACLASS_$_CNVCardParameterEncoder", "_OBJC_METACLASS_$_CNVCardParsedDictionaryResultBuilder", "_OBJC_METACLASS_$_CNVCardParsedLine",
	"_OBJC_METACLASS_$_CNVCardParsedParameter", "_OBJC_METACLASS_$_CNVCardParsedResultBuilderFactory", "_OBJC_METACLASS_$_CNVCardParser",
	"_OBJC_METACLASS_$_CNVCardParsingConcurrencyStrategy", "_OBJC_METACLASS_$_CNVCardPerson", "_OBJC_METACLASS_$_CNVCardPhoneLineGenerator",
	"_OBJC_METACLASS_$_CNVCardProdIdString", "_OBJC_METACLASS_$_CNVCardPropertyItem", "_OBJC_METACLASS_$_CNVCardRangeFinder",
	"_OBJC_METACLASS_$_CNVCardReading", "_OBJC_METACLASS_$_CNVCardReadingOptions", "_OBJC_METACLASS_$_CNVCardSelectorMap",
	"_OBJC_METACLASS_$_CNVCardSerializationStorage", "_OBJC_METACLASS_$_CNVCardSocialProfileLineGenerator",
	"_OBJC_METACLASS_$_CNVCardStreetAddressLineGenerator", "_OBJC_METACLASS_$_CNVCardStringStorage", "_OBJC_METACLASS_$_CNVCardTesting",
	"_OBJC_METACLASS_$_CNVCardURLParser", "_OBJC_METACLASS_$_CNVCardUnknownPropertyDescription", "_OBJC_METACLASS_$_CNVCardUserDefaults",
	"_OBJC_METACLASS_$_CNVCardValueEncoder", "_OBJC_METACLASS_$_CNVCardVersionPlaceholderLine", "_OBJC_METACLASS_$_CNVCardWriting",
	"_OBJC_METACLASS_$_CNVCardWritingOptions", "_OBJC_METACLASS_$_CNVCardXABPHOTOParser", "_OBJC_METACLASS_$_CNVCardXACTIVITYALERTParser",
	"_OBJC_METACLASS_$_CNVCardXSOCIALPROFILEParser", "_OBJC_METACLASS_$__CNVCardParsedResultBuilderBlockFactory",
	"_OBJC_METACLASS_$__CNVCardParsingConcurrentStrategy", "_OBJC_METACLASS_$__CNVCardParsingSerialStrategy", "_byteBufferWithCapacity",
	"_sFilterIMPPsForService",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CNUseVCard21Format", "ABUse21vCardFormat"}, {"CNVCard21Encoding", "AB21vCardEncoding"}, {"CNVCardABPersonFlagsProperty", "ABPersonFlags"},
	{"CNVCardActivityAlertCallKey", "com.apple.activityalert.call"}, {"CNVCardActivityAlertIgnoreMuteKey", "ignoreMute"},
	{"CNVCardActivityAlertKey", "ActivityAlert"}, {"CNVCardActivityAlertKeyCall", "com.apple.activityalert.call"},
	{"CNVCardActivityAlertKeyIgnoreMute", "ignoreMute"}, {"CNVCardActivityAlertKeySound", "sound"},
	{"CNVCardActivityAlertKeyText", "com.apple.activityalert.text"}, {"CNVCardActivityAlertKeyType", "type"},
	{"CNVCardActivityAlertKeyVibration", "vibration"}, {"CNVCardActivityAlertSoundKey", "sound"},
	{"CNVCardActivityAlertTextKey", "com.apple.activityalert.text"}, {"CNVCardActivityAlertTypeKey", "type"},
	{"CNVCardActivityAlertVibrationKey", "vibration"}, {"CNVCardAddressCityKey", "city"}, {"CNVCardAddressCountryCodeKey", "ISOCountryCode"},
	{"CNVCardAddressCountryKey", "country"}, {"CNVCardAddressExtendedStreetKey", "extendedStreet"}, {"CNVCardAddressPostOfficeBoxKey", "postOfficeBox"},
	{"CNVCardAddressPostalCodeKey", "postalCode"}, {"CNVCardAddressStateKey", "state"}, {"CNVCardAddressStreetKey", "street"},
	{"CNVCardAddressSubAdministrativeAreaKey", "subAdministrativeArea"}, {"CNVCardAddressSubLocalityKey", "subLocality"},
	{"CNVCardAlternateBirthdayComponentsKey", "AlternateBirthdayComponents"}, {"CNVCardBirthdayComponentsKey", "BirthdayComponents"},
	{"CNVCardCalendarURIsKey", "calendarURIs"}, {"CNVCardCardDAVUIDKey", "externalUUID"}, {"CNVCardDepartmentNameKey", "ABDepartment"},
	{"CNVCardEmailKey", "Email"}, {"CNVCardFirstNameKey", "First"}, {"CNVCardGuardianWhitelistAuthorizationAllowed", "true"},
	{"CNVCardGuardianWhitelistAuthorizationDisallowed", "false"}, {"CNVCardGuardianWhitelistedKey", "GuardianWhitelisted"},
	{"CNVCardGuardianWhitelistedPropertyLineFalse", "X-APPLE-GUARDIAN-WHITELISTED:false"},
	{"CNVCardGuardianWhitelistedPropertyLineTrue", "X-APPLE-GUARDIAN-WHITELISTED:true"}, {"CNVCardHomeLabel", "_$!<Home>!$_"},
	{"CNVCardImageHashKey", "imageHash"}, {"CNVCardImageTypeKey", "imageType"}, {"CNVCardInstantMessageBundleIdentifiersKey", "bundleIdentifiers"},
	{"CNVCardInstantMessageKey", "InstantMessage"}, {"CNVCardInstantMessageKeyBundleIdentifiers", "bundleIdentifiers"},
	{"CNVCardInstantMessageKeyService", "service"}, {"CNVCardInstantMessageKeyTeamIdentifier", "teamIdentifier"},
	{"CNVCardInstantMessageKeyUserIdentifier", "userIdentifier"}, {"CNVCardInstantMessageKeyUsername", "username"},
	{"CNVCardInstantMessageServiceAIM", "AIMInstant"}, {"CNVCardInstantMessageServiceFacebook", "FacebookInstant"},
	{"CNVCardInstantMessageServiceGaduGadu", "GaduGaduInstant"}, {"CNVCardInstantMessageServiceGoogleTalk", "GoogleTalkInstant"},
	{"CNVCardInstantMessageServiceICQ", "ICQInstant"}, {"CNVCardInstantMessageServiceJabber", "JabberInstant"},
	{"CNVCardInstantMessageServiceKey", "service"}, {"CNVCardInstantMessageServiceMSN", "MSNInstant"}, {"CNVCardInstantMessageServiceQQ", "QQInstant"},
	{"CNVCardInstantMessageServiceSkype", "SkypeInstant"}, {"CNVCardInstantMessageServiceYahoo", "YahooInstant"},
	{"CNVCardInstantMessageTeamIdentifierKey", "teamIdentifier"}, {"CNVCardInstantMessageUserIdentifierKey", "userIdentifier"},
	{"CNVCardInstantMessageUsernameKey", "username"}, {"CNVCardIsPrimaryKey", "isPrimary"}, {"CNVCardJobTitleKey", "JobTitle"},
	{"CNVCardKeyABPersonFlags", "ABPersonFlags"}, {"CNVCardKeyActivityAlert", "ActivityAlert"}, {"CNVCardKeyAddressingGrammar", "AddressingGrammar"},
	{"CNVCardKeyAlternateBirthdayComponents", "AlternateBirthdayComponents"}, {"CNVCardKeyBirthdayComponents", "BirthdayComponents"},
	{"CNVCardKeyCalendarURIs", "calendarURIs"}, {"CNVCardKeyCardDAVUID", "externalUUID"}, {"CNVCardKeyDepartmentName", "ABDepartment"},
	{"CNVCardKeyEmail", "Email"}, {"CNVCardKeyFirstName", "First"}, {"CNVCardKeyFormattedName", "Formatted Name"},
	{"CNVCardKeyGuardianWhitelisted", "GuardianWhitelisted"}, {"CNVCardKeyImageBackgroundColorsData", "imageBackgroundColorsData"},
	{"CNVCardKeyImageHash", "imageHash"}, {"CNVCardKeyImageType", "imageType"}, {"CNVCardKeyInstantMessage", "InstantMessage"},
	{"CNVCardKeyJobTitle", "JobTitle"}, {"CNVCardKeyLastName", "Last"}, {"CNVCardKeyMaidenName", "MaidenName"},
	{"CNVCardKeyMemojiMetadata", "memojiMetadata"}, {"CNVCardKeyMiddleName", "Middle"}, {"CNVCardKeyNameSuffix", "Suffix"},
	{"CNVCardKeyNameTitle", "Title"}, {"CNVCardKeyNickname", "Nickname"}, {"CNVCardKeyNote", "Note"}, {"CNVCardKeyOrganizationName", "Organization"},
	{"CNVCardKeyOriginalImageData", "com.apple.image.original"}, {"CNVCardKeyOtherDateComponents", "ABDateComponents"},
	{"CNVCardKeyParentGroups", "ABParentGroups"}, {"CNVCardKeyPhoneNumber", "Phone"}, {"CNVCardKeyPhonemeData", "PhonemeData"},
	{"CNVCardKeyPhoneticFirstName", "FirstPhonetic"}, {"CNVCardKeyPhoneticLastName", "LastPhonetic"}, {"CNVCardKeyPhoneticMiddleName", "MiddlePhonetic"},
	{"CNVCardKeyPhoneticOrganizationName", "OrganizationPhonetic"}, {"CNVCardKeyPostalAddress", "Address"},
	{"CNVCardKeyPosterIdentifier", "posterIdentifier"}, {"CNVCardKeyPreferredApplePersonaID", "PreferredApplePersonaIdentifier"},
	{"CNVCardKeyPreferredLikenessSource", "PreferredLikenessSource"}, {"CNVCardKeyPronunciationFirstName", "FirstPronunciation"},
	{"CNVCardKeyPronunciationLastName", "LastPronunciation"}, {"CNVCardKeyRelatedNames", "ABRelatedNames"},
	{"CNVCardKeySensitiveContentConfiguration", "sensitiveContentConfiguration"},
	{"CNVCardKeySharedPhotoDisplayPreference", "sharedPhotoDisplayPreference"}, {"CNVCardKeySocialProfile", "SocialProfile"},
	{"CNVCardKeyThumbnailImageData", "com.apple.image.thumbnail"}, {"CNVCardKeyUID", "UID"}, {"CNVCardKeyURLs", "URLs"},
	{"CNVCardKeyWallpaper", "wallpaper"}, {"CNVCardKeyWatchWallpaperImageData", "watchWallpaperImageData"}, {"CNVCardLabelHome", "_$!<Home>!$_"},
	{"CNVCardLabelKey", "label"}, {"CNVCardLabelMobileMe", "MobileMe"}, {"CNVCardLabelOther", "_$!<Other>!$_"}, {"CNVCardLabelPager", "_$!<Pager>!$_"},
	{"CNVCardLabelPhoneAppleWatch", "Apple Watch"}, {"CNVCardLabelPhoneHome", "_$!<Home>!$_"}, {"CNVCardLabelPhoneHomeFAX", "_$!<HomeFAX>!$_"},
	{"CNVCardLabelPhoneMain", "_$!<Main>!$_"}, {"CNVCardLabelPhoneMobile", "_$!<Mobile>!$_"}, {"CNVCardLabelPhoneOther", "_$!<Other>!$_"},
	{"CNVCardLabelPhoneOtherFAX", "_$!<OtherFAX>!$_"}, {"CNVCardLabelPhoneWork", "_$!<Work>!$_"}, {"CNVCardLabelPhoneWorkFAX", "_$!<WorkFAX>!$_"},
	{"CNVCardLabelPhoneiPhone", "iPhone"}, {"CNVCardLabelURLHomePage", "_$!<HomePage>!$_"}, {"CNVCardLabelUnknown", ""},
	{"CNVCardLabelWork", "_$!<Work>!$_"}, {"CNVCardLastNameKey", "Last"}, {"CNVCardLineDelimiter", "\r\n"}, {"CNVCardMaidenNameKey", "MaidenName"},
	{"CNVCardMiddleNameKey", "Middle"}, {"CNVCardMobileMeLabel", "MobileMe"}, {"CNVCardNameSuffixKey", "Suffix"}, {"CNVCardNameTitleKey", "Title"},
	{"CNVCardNicknameKey", "Nickname"}, {"CNVCardNoteKey", "Note"}, {"CNVCardOrganizationNameKey", "Organization"},
	{"CNVCardOtherDateComponentsKey", "ABDateComponents"}, {"CNVCardOtherLabel", "_$!<Other>!$_"}, {"CNVCardPhoneAppleWatchLabel", "Apple Watch"},
	{"CNVCardPhoneHomeFAXLabel", "_$!<HomeFAX>!$_"}, {"CNVCardPhoneHomeLabel", "_$!<Home>!$_"}, {"CNVCardPhoneMainLabel", "_$!<Main>!$_"},
	{"CNVCardPhoneMobileLabel", "_$!<Mobile>!$_"}, {"CNVCardPhoneNumberKey", "Phone"}, {"CNVCardPhoneOtherFAXLabel", "_$!<OtherFAX>!$_"},
	{"CNVCardPhoneOtherLabel", "_$!<Other>!$_"}, {"CNVCardPhonePagerLabel", "_$!<Pager>!$_"}, {"CNVCardPhoneWorkFAXLabel", "_$!<WorkFAX>!$_"},
	{"CNVCardPhoneWorkLabel", "_$!<Work>!$_"}, {"CNVCardPhoneiPhoneLabel", "iPhone"}, {"CNVCardPhonemeDataKey", "PhonemeData"},
	{"CNVCardPhoneticFirstNameKey", "FirstPhonetic"}, {"CNVCardPhoneticLastNameKey", "LastPhonetic"}, {"CNVCardPhoneticMiddleNameKey", "MiddlePhonetic"},
	{"CNVCardPhoneticOrganizationNameKey", "OrganizationPhonetic"}, {"CNVCardPostalAddressKey", "Address"}, {"CNVCardPostalAddressKeyCity", "city"},
	{"CNVCardPostalAddressKeyCountry", "country"}, {"CNVCardPostalAddressKeyCountryCode", "ISOCountryCode"},
	{"CNVCardPostalAddressKeyExtendedStreet", "extendedStreet"}, {"CNVCardPostalAddressKeyPostOfficeBox", "postOfficeBox"},
	{"CNVCardPostalAddressKeyPostalCode", "postalCode"}, {"CNVCardPostalAddressKeyState", "state"}, {"CNVCardPostalAddressKeyStreet", "street"},
	{"CNVCardPostalAddressKeySubAdministrativeArea", "subAdministrativeArea"}, {"CNVCardPostalAddressKeySubLocality", "subLocality"},
	{"CNVCardPreferredApplePersonaIDKey", "PreferredApplePersonaIdentifier"}, {"CNVCardPreferredLikenessSourceKey", "PreferredLikenessSource"},
	{"CNVCardPronunciationFirstNameKey", "FirstPronunciation"}, {"CNVCardPronunciationLastNameKey", "LastPronunciation"},
	{"CNVCardPropertyNameAddressingGrammar", "X-ADDRESSING-GRAMMAR"}, {"CNVCardPropertyNameEmailAddress", "EMAIL"},
	{"CNVCardPropertyNameFormattedName", "FN"}, {"CNVCardPropertyNameGuardianWhitelisted", "X-APPLE-GUARDIAN-WHITELISTED"},
	{"CNVCardPropertyNameImageBackgroundColorsData", "X-IMAGE-BACKGROUND-COLORS-DATA"}, {"CNVCardPropertyNameImageHash", "X-IMAGEHASH"},
	{"CNVCardPropertyNameImageType", "X-IMAGETYPE"}, {"CNVCardPropertyNameMemojiMetadata", "X-APPLE-MEMOJI-METADATA"},
	{"CNVCardPropertyNameNameComponents", "N"}, {"CNVCardPropertyNameOrganizationName", "ORG"}, {"CNVCardPropertyNamePhoto", "PHOTO"},
	{"CNVCardPropertyNameTelephoneNumber", "TEL"}, {"CNVCardPropertyNameWallpaper", "X-WALLPAPER"},
	{"CNVCardPropertyNameWatchWallpaperImageData", "X-WATCH-WALLPAPER-IMAGE-DATA"}, {"CNVCardPropertyNameXABShowAs", "X-ABShowAs"},
	{"CNVCardPropertySharedPhotoDisplayPreference", "X-SHARED-PHOTO-DISPLAY-PREF"}, {"CNVCardRelatedNamesKey", "ABRelatedNames"},
	{"CNVCardSocialProfileBundleIdentifiersKey", "bundleIdentifiers"}, {"CNVCardSocialProfileDisplayNameKey", "displayname"},
	{"CNVCardSocialProfileKey", "SocialProfile"}, {"CNVCardSocialProfileKeyBundleIdentifiers", "bundleIdentifiers"},
	{"CNVCardSocialProfileKeyDisplayName", "displayname"}, {"CNVCardSocialProfileKeyService", "service"},
	{"CNVCardSocialProfileKeyTeamIdentifier", "teamIdentifier"}, {"CNVCardSocialProfileKeyURL", "urlString"},
	{"CNVCardSocialProfileKeyUserIdentifier", "userIdentifier"}, {"CNVCardSocialProfileKeyUsername", "username"},
	{"CNVCardSocialProfileServiceFacebook", "Facebook"}, {"CNVCardSocialProfileServiceFlickr", "Flickr"}, {"CNVCardSocialProfileServiceKey", "service"},
	{"CNVCardSocialProfileServiceLinkedIn", "LinkedIn"}, {"CNVCardSocialProfileServiceMySpace", "MySpace"},
	{"CNVCardSocialProfileServiceSinaWeibo", "SinaWeibo"}, {"CNVCardSocialProfileServiceTwitter", "Twitter"},
	{"CNVCardSocialProfileSyntheticURIScheme", "x-apple"}, {"CNVCardSocialProfileTeamIdentifierKey", "teamIdentifier"},
	{"CNVCardSocialProfileURLKey", "urlString"}, {"CNVCardSocialProfileUserIdentifierKey", "userIdentifier"},
	{"CNVCardSocialProfileUsernameKey", "username"}, {"CNVCardTokenAppleWatch", "APPLEWATCH"}, {"CNVCardTokenCell", "CELL"}, {"CNVCardTokenFax", "FAX"},
	{"CNVCardTokenHome", "HOME"}, {"CNVCardTokenIPhone", "IPHONE"}, {"CNVCardTokenMain", "MAIN"}, {"CNVCardTokenMobileMe", "MOBILEME"},
	{"CNVCardTokenOther", "OTHER"}, {"CNVCardTokenPager", "PAGER"}, {"CNVCardTokenVoice", "VOICE"}, {"CNVCardTokenWork", "WORK"}, {"CNVCardUIDKey", "UID"},
	{"CNVCardURLHomePageLabel", "_$!<HomePage>!$_"}, {"CNVCardURLsKey", "URLs"}, {"CNVCardUnknownLabel", ""}, {"CNVCardValueKey", "value"},
	{"CNVCardWorkLabel", "_$!<Work>!$_"},
};

static const char *const kFunctions[] = {
	"byteBufferWithCapacity",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 79,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"CNVCardActivityAlertLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardAlternateDateComponentsLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardDateComponentsFormatter", "NSFormatter"},
	{"CNVCardDateComponentsLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardEmailLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardInstantMessagingLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardLegacyInstantMessagingLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardLine21SerializationStrategy", "CNVCardLineSerializationStrategyImpl"},
	{"CNVCardLine30SerializationStrategy", "CNVCardLineSerializationStrategyImpl"},
	{"CNVCardLiteralLine", "CNVCardLine"},
	{"CNVCardMutableImage", "CNVCardImage"},
	{"CNVCardMutableNameComponents", "CNVCardNameComponents"},
	{"CNVCardOptions", "CNVCardWritingOptions"},
	{"CNVCardPhoneLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardSocialProfileLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardStreetAddressLineGenerator", "CNVCardLineGenerator"},
	{"CNVCardVersionPlaceholderLine", "CNVCardLine"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"cnvPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"cnvPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"cnvPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"cnvPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"cnvClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"cnvClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"cnvClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"cnvClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		if (CNVCardUnknownYear != 1604 || CNVCardYearlessDateMagicInterval != -12513873600.0 || sFilterIMPPsForService() != nil) { fprintf(stderr, "FAIL C constants\n"); ++f; }
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL vcard_test: %d\n", f); return 1; }
		printf("PASS: vcard_test\n");
		return 0;
	}
}
