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
VCARD_EXPORT NSString * const CNVCardKeyUID = @"UID";
VCARD_EXPORT NSString * const CNVCardKeyURLs = @"URLs";
VCARD_EXPORT NSString * const CNVCardKeyWallpaper = @"wallpaper";
VCARD_EXPORT NSString * const CNVCardKeyWatchWallpaperImageData = @"watchWallpaperImageData";
VCARD_EXPORT NSString * const CNVCardLabelHome = @"_$!<Home>!$_";
VCARD_EXPORT NSString * const CNVCardLabelKey = @"label";
VCARD_EXPORT NSString * const CNVCardLabelMobileMe = @"MobileMe";
VCARD_EXPORT NSString * const CNVCardLabelOther = @"_$!<Other>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPager = @"_$!<Pager>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneAppleWatch = @"Apple Watch";
VCARD_EXPORT NSString * const CNVCardLabelPhoneHome = @"_$!<Home>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneHomeFAX = @"_$!<HomeFAX>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneMain = @"_$!<Main>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneMobile = @"_$!<Mobile>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneOther = @"_$!<Other>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneOtherFAX = @"_$!<OtherFAX>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneWork = @"_$!<Work>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneWorkFAX = @"_$!<WorkFAX>!$_";
VCARD_EXPORT NSString * const CNVCardLabelPhoneiPhone = @"iPhone";
VCARD_EXPORT NSString * const CNVCardLabelURLHomePage = @"_$!<HomePage>!$_";
VCARD_EXPORT NSString * const CNVCardLabelUnknown = @"";
VCARD_EXPORT NSString * const CNVCardLabelWork = @"_$!<Work>!$_";
VCARD_EXPORT NSString * const CNVCardLastNameKey = @"Last";
VCARD_EXPORT NSString * const CNVCardLineDelimiter = @"\r\n";
VCARD_EXPORT NSString * const CNVCardMaidenNameKey = @"MaidenName";
VCARD_EXPORT NSString * const CNVCardMiddleNameKey = @"Middle";
VCARD_EXPORT NSString * const CNVCardMobileMeLabel = @"MobileMe";
VCARD_EXPORT NSString * const CNVCardNameSuffixKey = @"Suffix";
VCARD_EXPORT NSString * const CNVCardNameTitleKey = @"Title";
VCARD_EXPORT NSString * const CNVCardNicknameKey = @"Nickname";
VCARD_EXPORT NSString * const CNVCardNoteKey = @"Note";
VCARD_EXPORT NSString * const CNVCardOrganizationNameKey = @"Organization";
VCARD_EXPORT NSString * const CNVCardOtherDateComponentsKey = @"ABDateComponents";
VCARD_EXPORT NSString * const CNVCardOtherLabel = @"_$!<Other>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneAppleWatchLabel = @"Apple Watch";
VCARD_EXPORT NSString * const CNVCardPhoneHomeFAXLabel = @"_$!<HomeFAX>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneHomeLabel = @"_$!<Home>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneMainLabel = @"_$!<Main>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneMobileLabel = @"_$!<Mobile>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneNumberKey = @"Phone";
VCARD_EXPORT NSString * const CNVCardPhoneOtherFAXLabel = @"_$!<OtherFAX>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneOtherLabel = @"_$!<Other>!$_";
VCARD_EXPORT NSString * const CNVCardPhonePagerLabel = @"_$!<Pager>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneWorkFAXLabel = @"_$!<WorkFAX>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneWorkLabel = @"_$!<Work>!$_";
VCARD_EXPORT NSString * const CNVCardPhoneiPhoneLabel = @"iPhone";
VCARD_EXPORT NSString * const CNVCardPhonemeDataKey = @"PhonemeData";
VCARD_EXPORT NSString * const CNVCardPhoneticFirstNameKey = @"FirstPhonetic";
VCARD_EXPORT NSString * const CNVCardPhoneticLastNameKey = @"LastPhonetic";
VCARD_EXPORT NSString * const CNVCardPhoneticMiddleNameKey = @"MiddlePhonetic";
VCARD_EXPORT NSString * const CNVCardPhoneticOrganizationNameKey = @"OrganizationPhonetic";
VCARD_EXPORT NSString * const CNVCardPostalAddressKey = @"Address";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyCity = @"city";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyCountry = @"country";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyCountryCode = @"ISOCountryCode";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyExtendedStreet = @"extendedStreet";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyPostOfficeBox = @"postOfficeBox";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyPostalCode = @"postalCode";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyState = @"state";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeyStreet = @"street";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeySubAdministrativeArea = @"subAdministrativeArea";
VCARD_EXPORT NSString * const CNVCardPostalAddressKeySubLocality = @"subLocality";
VCARD_EXPORT NSString * const CNVCardPreferredApplePersonaIDKey = @"PreferredApplePersonaIdentifier";
VCARD_EXPORT NSString * const CNVCardPreferredLikenessSourceKey = @"PreferredLikenessSource";
VCARD_EXPORT NSString * const CNVCardPronunciationFirstNameKey = @"FirstPronunciation";
VCARD_EXPORT NSString * const CNVCardPronunciationLastNameKey = @"LastPronunciation";
VCARD_EXPORT NSString * const CNVCardPropertyNameAddressingGrammar = @"X-ADDRESSING-GRAMMAR";
VCARD_EXPORT NSString * const CNVCardPropertyNameEmailAddress = @"EMAIL";
VCARD_EXPORT NSString * const CNVCardPropertyNameFormattedName = @"FN";
VCARD_EXPORT NSString * const CNVCardPropertyNameGuardianWhitelisted = @"X-APPLE-GUARDIAN-WHITELISTED";
VCARD_EXPORT NSString * const CNVCardPropertyNameImageBackgroundColorsData = @"X-IMAGE-BACKGROUND-COLORS-DATA";
VCARD_EXPORT NSString * const CNVCardPropertyNameImageHash = @"X-IMAGEHASH";
VCARD_EXPORT NSString * const CNVCardPropertyNameImageType = @"X-IMAGETYPE";
VCARD_EXPORT NSString * const CNVCardPropertyNameMemojiMetadata = @"X-APPLE-MEMOJI-METADATA";
VCARD_EXPORT NSString * const CNVCardPropertyNameNameComponents = @"N";
VCARD_EXPORT NSString * const CNVCardPropertyNameOrganizationName = @"ORG";
VCARD_EXPORT NSString * const CNVCardPropertyNamePhoto = @"PHOTO";
VCARD_EXPORT NSString * const CNVCardPropertyNameTelephoneNumber = @"TEL";
VCARD_EXPORT NSString * const CNVCardPropertyNameWallpaper = @"X-WALLPAPER";
VCARD_EXPORT NSString * const CNVCardPropertyNameWatchWallpaperImageData = @"X-WATCH-WALLPAPER-IMAGE-DATA";
VCARD_EXPORT NSString * const CNVCardPropertyNameXABShowAs = @"X-ABShowAs";
VCARD_EXPORT NSString * const CNVCardPropertySharedPhotoDisplayPreference = @"X-SHARED-PHOTO-DISPLAY-PREF";
VCARD_EXPORT NSString * const CNVCardRelatedNamesKey = @"ABRelatedNames";
VCARD_EXPORT NSString * const CNVCardSocialProfileBundleIdentifiersKey = @"bundleIdentifiers";
VCARD_EXPORT NSString * const CNVCardSocialProfileDisplayNameKey = @"displayname";
VCARD_EXPORT NSString * const CNVCardSocialProfileKey = @"SocialProfile";
VCARD_EXPORT NSString * const CNVCardSocialProfileKeyBundleIdentifiers = @"bundleIdentifiers";
VCARD_EXPORT NSString * const CNVCardSocialProfileKeyDisplayName = @"displayname";
VCARD_EXPORT NSString * const CNVCardSocialProfileKeyService = @"service";
VCARD_EXPORT NSString * const CNVCardSocialProfileKeyTeamIdentifier = @"teamIdentifier";
VCARD_EXPORT NSString * const CNVCardSocialProfileKeyURL = @"urlString";
VCARD_EXPORT NSString * const CNVCardSocialProfileKeyUserIdentifier = @"userIdentifier";
VCARD_EXPORT NSString * const CNVCardSocialProfileKeyUsername = @"username";
VCARD_EXPORT NSString * const CNVCardSocialProfileServiceFacebook = @"Facebook";
VCARD_EXPORT NSString * const CNVCardSocialProfileServiceFlickr = @"Flickr";
VCARD_EXPORT NSString * const CNVCardSocialProfileServiceKey = @"service";
VCARD_EXPORT NSString * const CNVCardSocialProfileServiceLinkedIn = @"LinkedIn";
VCARD_EXPORT NSString * const CNVCardSocialProfileServiceMySpace = @"MySpace";
VCARD_EXPORT NSString * const CNVCardSocialProfileServiceSinaWeibo = @"SinaWeibo";
VCARD_EXPORT NSString * const CNVCardSocialProfileServiceTwitter = @"Twitter";
VCARD_EXPORT NSString * const CNVCardSocialProfileSyntheticURIScheme = @"x-apple";
VCARD_EXPORT NSString * const CNVCardSocialProfileTeamIdentifierKey = @"teamIdentifier";
VCARD_EXPORT NSString * const CNVCardSocialProfileURLKey = @"urlString";
VCARD_EXPORT NSString * const CNVCardSocialProfileUserIdentifierKey = @"userIdentifier";
VCARD_EXPORT NSString * const CNVCardSocialProfileUsernameKey = @"username";
VCARD_EXPORT NSString * const CNVCardTokenAppleWatch = @"APPLEWATCH";
VCARD_EXPORT NSString * const CNVCardTokenCell = @"CELL";
VCARD_EXPORT NSString * const CNVCardTokenFax = @"FAX";
VCARD_EXPORT NSString * const CNVCardTokenHome = @"HOME";
VCARD_EXPORT NSString * const CNVCardTokenIPhone = @"IPHONE";
VCARD_EXPORT NSString * const CNVCardTokenMain = @"MAIN";
VCARD_EXPORT NSString * const CNVCardTokenMobileMe = @"MOBILEME";
VCARD_EXPORT NSString * const CNVCardTokenOther = @"OTHER";
VCARD_EXPORT NSString * const CNVCardTokenPager = @"PAGER";
VCARD_EXPORT NSString * const CNVCardTokenVoice = @"VOICE";
VCARD_EXPORT NSString * const CNVCardTokenWork = @"WORK";
VCARD_EXPORT NSString * const CNVCardUIDKey = @"UID";
VCARD_EXPORT NSString * const CNVCardURLHomePageLabel = @"_$!<HomePage>!$_";
VCARD_EXPORT NSString * const CNVCardURLsKey = @"URLs";
VCARD_EXPORT NSString * const CNVCardUnknownLabel = @"";
VCARD_EXPORT NSString * const CNVCardValueKey = @"value";
VCARD_EXPORT NSString * const CNVCardWorkLabel = @"_$!<Work>!$_";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define VCARD_STUB_FN(fn) VCARD_EXPORT void *fn(void) { return NULL; }
VCARD_STUB_FN(byteBufferWithCapacity)
#undef VCARD_STUB_FN

/* The year is from a guest probe (Rung 4), the interval is worked out from one. GUESS: the types, and the result of the block (see PROVENANCE.md). */
VCARD_EXPORT const long CNVCardUnknownYear = 1604;
VCARD_EXPORT const double CNVCardYearlessDateMagicInterval = -12513873600.0;
VCARD_EXPORT id (^const sFilterIMPPsForService)(void) = ^id { return nil; };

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
