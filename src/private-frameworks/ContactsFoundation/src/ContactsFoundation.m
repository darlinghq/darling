/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ContactsFoundation/ContactsFoundation.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "ContactsFoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

CONTACTSFOUNDATION_EXPORT NSString * const ABImageDirectoryPathComponent = @"Images";
CONTACTSFOUNDATION_EXPORT NSString * const ABMetadataDirectoryPathComponent = @"Metadata";
CONTACTSFOUNDATION_EXPORT NSString * const ABSourcesDirectoryPathComponent = @"Sources";
CONTACTSFOUNDATION_EXPORT NSString * const CNApplicationProxyActivityTypesKey = @"activityTypes";
CONTACTSFOUNDATION_EXPORT NSString * const CNApplicationProxyApplicationIdentifierKey = @"applicationIdentifier";
CONTACTSFOUNDATION_EXPORT NSString * const CNApplicationProxyLocalizedNameKey = @"localizedName";
CONTACTSFOUNDATION_EXPORT NSString * const CNApplicationProxyTeamIdentifierKey = @"teamIdentifier";
CONTACTSFOUNDATION_EXPORT NSString * const CNBootSessionInvalidUUID = @"ERROR-FETCHING-BOOT-UUID";
CONTACTSFOUNDATION_EXPORT NSString * const CNContactsFoundationErrorDomain = @"CNContactsFoundationErrorDomain";
CONTACTSFOUNDATION_EXPORT NSString * const CNContactsFoundationUnderlyingExceptionKey = @"com.apple.contacts.underlying-exception";
CONTACTSFOUNDATION_EXPORT NSString * const CNDatabaseDirectoryKey = @"kABDatabaseDirectory";
CONTACTSFOUNDATION_EXPORT NSString * const CNDefaultsCountryCodeKey = @"ABDefaultAddressCountryCode";
CONTACTSFOUNDATION_EXPORT NSString * const CNDefaultsDebugDescriptionObfuscation = @"CNDefaultsDebugDescriptionObfuscation";
CONTACTSFOUNDATION_EXPORT NSString * const CNDefaultsFilteredAccountsAndContainersKey = @"CNDefaultsFilteredAccountsAndContainersKey";
CONTACTSFOUNDATION_EXPORT NSString * const CNDefaultsNewContactNameOrderKey = @"ABNewContactNameDisplay";
CONTACTSFOUNDATION_EXPORT NSString * const CNDefaultsSortingFormatKey = @"ABNameSortingFormat";
CONTACTSFOUNDATION_EXPORT NSString * const CNDowntimeWhitelistAllowed = @"true";
CONTACTSFOUNDATION_EXPORT NSString * const CNDowntimeWhitelistDisallowed = @"false";
CONTACTSFOUNDATION_EXPORT NSString * const CNEmptyRangeDescription = @"\xe2\x88\x85";
CONTACTSFOUNDATION_EXPORT NSString * const CNEncryptionKeyPronounsLabel = @"com.apple.contacts.keys.pronouns";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameAvatarStoreAccess = @"com.apple.private.avatar.store";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameContactsDatabaseForceOOP = @"com.apple.Contacts.database-deny";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameContactsDatabaseInProcess = @"com.apple.Contacts.database-allow";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameContactsFrameworkSPI = @"com.apple.private.contacts";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameContactsInternalPrivateAccessDonor = @"com.apple.private.contacts.internal.private-access-donor";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameContactsNoteAccess = @"com.apple.developer.contacts.notes";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameContactsServiceProxyConfigurable = @"com.apple.contacts.internal.configurableServiceProxy";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameContactsUIFrameworkSPI = @"com.apple.private.contactsui";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameCoreDataDatabaseInProcess = @"com.apple.private.contacts.disable-remote-database-access";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameCoreDuetAccess = @"com.apple.coreduetd.allow";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameDisableRemoteDatabaseAccess = @"com.apple.private.contacts.disable-remote-database-access";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameFindMyLocateFriendshipService = @"com.apple.findmy.findmylocate.friendshipservice";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameGeminiInProcess = @"com.apple.private.contactsui.channel-in-process-override";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameLaunchServicesAccess = @"com.apple.private.coreservices.canmaplsdatabase";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameSettingsPrivateAccessReset = @"com.apple.settings.private-access-reset";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameTCCAllow = @"com.apple.private.tcc.allow";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameTCCAllowOrRegionalPrompt = @"com.apple.private.tcc.allow-or-regional-prompt";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameTCCAllowOrRegionalPromptOverridable = @"com.apple.private.tcc.allow-or-regional-prompt.overridable";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameTCCAllowOverridable = @"com.apple.private.tcc.allow.overridable";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameTCCCoupledProcess = @"com.apple.private.attribution.implicitly-assumed-identity";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameTCCKillProcessOnAuthChange = @"com.apple.private.tcc.kill-on-assumed-identity-authorization-change";
CONTACTSFOUNDATION_EXPORT NSString * const CNEntitlementNameTCCUncoupledProcess = @"com.apple.private.attribution.explicitly-assumed-identities";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAAgeKey = @"member-age";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAAltDSIDKey = @"member-altDSID";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAAppleIdKey = @"member-apple-id";
CONTACTSFOUNDATION_EXPORT NSString * const CNFADSIDKey = @"member-dsid";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAFirstNameKey = @"member-first-name";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAHasAskToBuyEnabledKey = @"is-ask-to-buy-enabled";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAHasLinkedITunesAccountKey = @"is-itunes-linked";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAHasParentalControlsEnabledKey = @"is-parental-controls-enabled";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAHashedDSIDKey = @"member-dsid-hash";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAITunesAccountDSIDKey = @"linked-itunes-account-dsid";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAITunesAccountUsernameKey = @"linked-itunes-account-appleid";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAInviteEmailKey = @"member-invite-email";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAIsChildAccountKey = @"member-is-child-account";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAIsMeKey = @"is-me";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAIsOrganizerKey = @"member-is-organizer";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAIsParentKey = @"member-is-parent-account";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAJoinedDateKey = @"member-join-date-epoch";
CONTACTSFOUNDATION_EXPORT NSString * const CNFALastNameKey = @"member-last-name";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAMemberTypeAdult = @"ADULT";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAMemberTypeChild = @"CHILD";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAMemberTypeDisplayStringKey = @"member-display-label";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAMemberTypeStringKey = @"member-type";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAMemberTypeTeen = @"TEEN";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAMemberTypeUnknown = @"UNKNOWN";
CONTACTSFOUNDATION_EXPORT NSString * const CNFAStatusStringKey = @"member-status";
CONTACTSFOUNDATION_EXPORT NSString * const CNNotFoundRangeDescription = @"\xe2\x88\x84";
CONTACTSFOUNDATION_EXPORT NSString * const CNObserverProtocolExceptionErrorKey = @"error";
CONTACTSFOUNDATION_EXPORT NSString * const CNObserverProtocolExceptionNullMarker = @"(null)";
CONTACTSFOUNDATION_EXPORT NSString * const CNObserverProtocolExceptionResultKey = @"result";
CONTACTSFOUNDATION_EXPORT NSString * const CNObserverProtocolExceptionStateKey = @"state";
CONTACTSFOUNDATION_EXPORT NSString * const CNPathComponentAddressBook = @"AddressBook";
CONTACTSFOUNDATION_EXPORT NSString * const CNPathComponentAddressBookFilename = @"AddressBook-v22.abcddb";
CONTACTSFOUNDATION_EXPORT NSString * const CNPathComponentApplicationSupport = @"Application Support";
CONTACTSFOUNDATION_EXPORT NSString * const CNPathComponentCardDAV = @"CardDAV";
CONTACTSFOUNDATION_EXPORT NSString * const CNPathComponentContacts = @"Contacts";
CONTACTSFOUNDATION_EXPORT NSString * const CNPathComponentLogs = @"Logs";
CONTACTSFOUNDATION_EXPORT NSString * const CNPathComponentSources = @"Sources";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressFormatsLocalizableCountryNameKey = @"COUNTRY";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressFormatsLocalizablePhoneticCountryNameKey = @"PHONETIC_COUNTRY";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenCity = @"city";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenCountry = @"country";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenISOCountryCode = @"ISOCountryCode";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenPostalCode = @"postalCode";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenState = @"state";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenStreetAddress = @"street";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenSubAdministrativeArea = @"subAdministrativeArea";
CONTACTSFOUNDATION_EXPORT NSString * const CNPostalAddressStringTokenSublocality = @"subLocality";
CONTACTSFOUNDATION_EXPORT NSString * const CNSenderProcessIDKey = @"ABSenderProcessID";
CONTACTSFOUNDATION_EXPORT NSString * const CNSenderProcessNameKey = @"ABSenderProcessName";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceFacebook = @"Facebook";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceFlickr = @"Flickr";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceLinkedIn = @"LinkedIn";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceMySpace = @"MySpace";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceSinaWeibo = @"SinaWeibo";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceSkype = @"Skype";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceTencentWeibo = @"TencentWeibo";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceTwitter = @"Twitter";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileServiceYelp = @"Yelp";
CONTACTSFOUNDATION_EXPORT NSString * const CNSocialProfileSyntheticURIScheme = @"x-apple";
CONTACTSFOUNDATION_EXPORT NSString * const CNSwizzleNilResultsDefaultsKey = @"CNSwizzleNilResults";
CONTACTSFOUNDATION_EXPORT NSString * const CNThrowOnProtocolViolationsDefaultsKey = @"CNThrowOnProtocolViolations";
CONTACTSFOUNDATION_EXPORT NSString * const CNTimestampedTimestampKey = @"timestamp";
CONTACTSFOUNDATION_EXPORT NSString * const CNTimestampedValueKey = @"value";
CONTACTSFOUNDATION_EXPORT NSString * const CNUserUIDKey = @"kABUserUID";
CONTACTSFOUNDATION_EXPORT NSString * const CNWatchdogEventSuggestionsTimeout = @"suggestions-timeout";
CONTACTSFOUNDATION_EXPORT NSString * const __CNDateComponentCalendarIdentifier = @"calendarIdentifier";
CONTACTSFOUNDATION_EXPORT NSString * const __CNDateComponentDay = @"day";
CONTACTSFOUNDATION_EXPORT NSString * const __CNDateComponentEra = @"era";
CONTACTSFOUNDATION_EXPORT NSString * const __CNDateComponentMonth = @"month";
CONTACTSFOUNDATION_EXPORT NSString * const __CNDateComponentYear = @"year";
CONTACTSFOUNDATION_EXPORT NSString * const __CNIsLeapMonthKey = @"isLeapMonth";
CONTACTSFOUNDATION_EXPORT NSString * const kCNACAccountPropertyAppleAccountAppleID = @"appleId";
CONTACTSFOUNDATION_EXPORT NSString * const kCNACAccountPropertyAppleAccountAppleIDAliases = @"appleIDAliases";
CONTACTSFOUNDATION_EXPORT NSString * const kCNACAccountPropertyPrimaryAccount = @"primaryAccount";
CONTACTSFOUNDATION_EXPORT NSString * const kDAAccountPrincipalPath = @"DAAccountPrincipalPath";
CONTACTSFOUNDATION_EXPORT NSString * const kDACardDAVAccountAltDSID = @"DACardDAVAccountAltDSID";
CONTACTSFOUNDATION_EXPORT NSString * const kDACardDAVAccountAppleID = @"DACardDAVAccountAppleID";
CONTACTSFOUNDATION_EXPORT NSString * const kDACardDAVAccountDSID = @"DACardDAVAccountDSID";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define CONTACTSFOUNDATION_STUB_FN(fn) CONTACTSFOUNDATION_EXPORT void *fn(void) { return NULL; }
CONTACTSFOUNDATION_STUB_FN(CNAggregateComparator)
CONTACTSFOUNDATION_STUB_FN(CNAggregateObjectTest)
CONTACTSFOUNDATION_STUB_FN(CNComparatorForSortingByAuxiliaryValues)
CONTACTSFOUNDATION_STUB_FN(CNContactsFoundationBundle)
CONTACTSFOUNDATION_STUB_FN(CNCopyUserLanguage)
CONTACTSFOUNDATION_STUB_FN(CNCreateCollatorWithPreferredLocale)
CONTACTSFOUNDATION_STUB_FN(CNCreateSortKey)
CONTACTSFOUNDATION_STUB_FN(CNDebugLog)
CONTACTSFOUNDATION_STUB_FN(CNDispatchSemaphoreWait)
CONTACTSFOUNDATION_STUB_FN(CNFullMethodName)
CONTACTSFOUNDATION_STUB_FN(CNFutureThrowProtocolExceptionWithReason)
CONTACTSFOUNDATION_STUB_FN(CNGetICUCollatorVersions)
CONTACTSFOUNDATION_STUB_FN(CNGetICUVersion)
CONTACTSFOUNDATION_STUB_FN(CNIntFromUVersionInfo)
CONTACTSFOUNDATION_STUB_FN(CNIsArabicString)
CONTACTSFOUNDATION_STUB_FN(CNIsChineseJapaneseKoreanString)
CONTACTSFOUNDATION_STUB_FN(CNIsChineseString)
CONTACTSFOUNDATION_STUB_FN(CNLogicalNot)
CONTACTSFOUNDATION_STUB_FN(CNMakeErrorHelper)
CONTACTSFOUNDATION_STUB_FN(CNNameDelimiterForString)
CONTACTSFOUNDATION_STUB_FN(CNObservableAllObjects)
CONTACTSFOUNDATION_STUB_FN(CNObservableSubscribeOn)
CONTACTSFOUNDATION_STUB_FN(CNObservableWithBlock)
CONTACTSFOUNDATION_STUB_FN(CNObserverCancelableCompletionHandler)
CONTACTSFOUNDATION_STUB_FN(CNObserverCompletionHandler)
CONTACTSFOUNDATION_STUB_FN(CNObserverThrowProtocolExceptionWithReason)
CONTACTSFOUNDATION_STUB_FN(CNPromiseBoolErrorCompletionHandler)
CONTACTSFOUNDATION_STUB_FN(CNPromiseCompletionHandler)
CONTACTSFOUNDATION_STUB_FN(CNPromiseCompletionHandlerWithDefaultValue)
CONTACTSFOUNDATION_STUB_FN(CNPromiseErrorOnlyCompletionHandler)
CONTACTSFOUNDATION_STUB_FN(CNRangeDividedIntoBalancedStridesOfLength)
CONTACTSFOUNDATION_STUB_FN(CNRangeDividedIntoStridesOfLength)
CONTACTSFOUNDATION_STUB_FN(CNReleaseCollator)
CONTACTSFOUNDATION_STUB_FN(CNResultWithAutoreleasePool)
CONTACTSFOUNDATION_STUB_FN(CNResultWithLock)
CONTACTSFOUNDATION_STUB_FN(CNResultWithLocks)
CONTACTSFOUNDATION_STUB_FN(CNRunWithLock)
CONTACTSFOUNDATION_STUB_FN(CNRunWithLockCatching)
CONTACTSFOUNDATION_STUB_FN(CNRunWithLocks)
CONTACTSFOUNDATION_STUB_FN(CNRunWithQueueName)
CONTACTSFOUNDATION_STUB_FN(CNSocialProfileEquivalentValues)
CONTACTSFOUNDATION_STUB_FN(CNSocialProfileIsStandardServiceName)
CONTACTSFOUNDATION_STUB_FN(CNSocialProfileServiceUsernameURLTemplate)
CONTACTSFOUNDATION_STUB_FN(CNSocialProfileStandardServices)
CONTACTSFOUNDATION_STUB_FN(CNSocialProfileURLForUserIdentifier)
CONTACTSFOUNDATION_STUB_FN(CNSocialProfileURLForUsername)
CONTACTSFOUNDATION_STUB_FN(CNSortKeyStringForString)
CONTACTSFOUNDATION_STUB_FN(CNStringContainsChineseJapaneseKoreanCharacters)
CONTACTSFOUNDATION_STUB_FN(CNStringContainsEmojiCharacters)
CONTACTSFOUNDATION_STUB_FN(CNStringContainsKoreanCharacters)
CONTACTSFOUNDATION_STUB_FN(CNStringContainsNonLatinCharacters)
CONTACTSFOUNDATION_STUB_FN(CNSubstringRangesContainingEmojiInString)
CONTACTSFOUNDATION_STUB_FN(CNSuspendableSchedulerConditionToString)
CONTACTSFOUNDATION_STUB_FN(CNUserInfoWithMyProcessInfo)
CONTACTSFOUNDATION_STUB_FN(CopyViaSecureCoding)
CONTACTSFOUNDATION_STUB_FN(CopyViaSecureCodingWithAllowedClasses)
CONTACTSFOUNDATION_STUB_FN(CopyViaXPCCoding)
CONTACTSFOUNDATION_STUB_FN(CopyViaXPCCodingWithAllowedClasses)
CONTACTSFOUNDATION_STUB_FN(_CNAggregateObjectTestFromArray)
CONTACTSFOUNDATION_STUB_FN(_CNToStringFromTypeAndValue)
CONTACTSFOUNDATION_STUB_FN(cn_fprintf)
CONTACTSFOUNDATION_STUB_FN(cn_objectResultWithPropertyLock)
CONTACTSFOUNDATION_STUB_FN(cn_printf)
CONTACTSFOUNDATION_STUB_FN(cn_runWithObjectLock)
CONTACTSFOUNDATION_STUB_FN(cn_runWithPropertyLock)
CONTACTSFOUNDATION_STUB_FN(cn_sprintf)
CONTACTSFOUNDATION_STUB_FN(cn_vfprintf)
CONTACTSFOUNDATION_STUB_FN(cn_vprintf)

// Results as seen in a guest probe.
// GUESS: "+" for a class; the probe used an instance.
static NSString *MethodName(id self, SEL sel)
{
	return [NSString stringWithFormat:@"%c[%@ %@]", class_isMetaClass(object_getClass(self)) ? '+' : '-', [self class], sel ? NSStringFromSelector(sel) : nil];
}

CONTACTSFOUNDATION_EXPORT NSException *CNAbstractMethodException(id self, SEL sel)
{
	return [NSException exceptionWithName:NSInvalidArgumentException
	                               reason:[NSString stringWithFormat:@"%@: must override selector sent to %p", MethodName(self, sel), self] userInfo:nil];
}
CONTACTSFOUNDATION_EXPORT NSException *CNInitializerUnavailableException(id self, SEL sel, SEL designated)
{
	return [NSException exceptionWithName:NSInternalInconsistencyException
	                               reason:[NSString stringWithFormat:@"%@: initializer unavailable; use %@ instead", MethodName(self, sel), MethodName(self, designated)] userInfo:nil];
}
CONTACTSFOUNDATION_EXPORT NSException *CNUnimplementedMethodException(id self, SEL sel)
{
	return [NSException exceptionWithName:NSInternalInconsistencyException
	                               reason:[@"selector not implemented: " stringByAppendingString:MethodName(self, sel)] userInfo:nil];
}
CONTACTSFOUNDATION_EXPORT id cn_objectResultWithObjectLock(id lock, id (^block)(void))
{
	@synchronized (lock) { return block(); }
}

CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsNull)(id) = ^BOOL(id v) { return v == [NSNull null]; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsNotNull)(id) = ^BOOL(id v) { return v != [NSNull null]; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsStringEmpty)(NSString *) = ^BOOL(NSString *v) { return [v length] == 0; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsStringNonempty)(NSString *) = ^BOOL(NSString *v) { return [v length] != 0; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsArrayEmpty)(NSArray *) = ^BOOL(NSArray *v) { return [v count] == 0; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsArrayNonEmpty)(NSArray *) = ^BOOL(NSArray *v) { return [v count] != 0; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsDictionaryEmpty)(NSDictionary *) = ^BOOL(NSDictionary *v) { return [v count] == 0; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsDataEmpty)(NSData *) = ^BOOL(NSData *v) { return [v length] == 0; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsSetEmpty)(NSSet *) = ^BOOL(NSSet *v) { return [v count] == 0; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNIsIndexSetEmpty)(NSIndexSet *) = ^BOOL(NSIndexSet *v) { return [v count] == 0; };
CONTACTSFOUNDATION_EXPORT id (^const CNIdentity)(id) = ^id(id v) { return v; };
CONTACTSFOUNDATION_EXPORT id (^const CNNilToNull)(id) = ^id(id v) { return v ? v : [NSNull null]; };
CONTACTSFOUNDATION_EXPORT id (^const CNNullToNil)(id) = ^id(id v) { return v == [NSNull null] ? nil : v; };
CONTACTSFOUNDATION_EXPORT NSString * (^const CNEmptyStringIfNil)(NSString *) = ^NSString *(NSString *v) { return v ? v : @""; };
CONTACTSFOUNDATION_EXPORT NSString * (^const CNNilIfEmptyString)(NSString *) = ^NSString *(NSString *v) { return [v length] ? v : nil; };
CONTACTSFOUNDATION_EXPORT BOOL (^const CNObjectEquals)(id, id) = ^BOOL(id a, id b) { return a == b || [a isEqual:b]; };
#undef CONTACTSFOUNDATION_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CONTACTSFOUNDATION_EXPORT id (^const ACAccountChildAccountsPairsToAccounts)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNArrayFlatten)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNCacheMissPolicyNewMutableArray)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNCancelableCancel)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNCoreDelegateInfoFromACAccount)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNCoreDelegateInfoFromFamilyMember)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT const void *CNDateMagicInterval = NULL;
CONTACTSFOUNDATION_EXPORT const void *CNDateUnknownYear = NULL;
CONTACTSFOUNDATION_EXPORT const void *CNDefaultsNewContactNameOrderFamilyNameFirst = NULL;
CONTACTSFOUNDATION_EXPORT const void *CNDefaultsNewContactNameOrderGivenNameFirst = NULL;
CONTACTSFOUNDATION_EXPORT id (^const CNEitherIsLeft)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNEitherIsRight)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNEitherLeft)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNEitherRight)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNEmailAddressExpandAliasedDomains)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNEmailAddressNormalize)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNEmailAddressSafeUserVisible)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNEmailAddressSanitize)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNFamilyMemberIsAdministrativeGuardian)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNFamilyMemberIsDelegateChild)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNFloatingPointNumberSummationReducer)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNIsAddressingGrammarEmpty)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNJSONStringFromObject)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNLargestNumberReducer)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNObjectEquator)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNObjectFromJSONString)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNObservedResultIsResultFilter)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNObservedResultValueTransform)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNPairFirst)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNPairNeitherElementIsNil)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNPairSecond)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNRangeShortDescription)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT id (^const CNTimestampedValue)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT const void *CNVirtualSchedulerClockMax = NULL;
CONTACTSFOUNDATION_EXPORT const void *CNVirtualSchedulerClockUnitsPerSecond = NULL;
CONTACTSFOUNDATION_EXPORT id (^const CNVirtualSchedulerJobTimeComparator)(void) = ^id { return nil; };
CONTACTSFOUNDATION_EXPORT const void *kRetryEDEADLKBackoff = NULL;
CONTACTSFOUNDATION_EXPORT const void *kRetryEDEADMax = NULL;

static inline void ContactsFoundationForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CONTACTSFOUNDATION_FWD_METHODS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { ContactsFoundationForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { ContactsFoundationForwardInvocation(self, inv); }

#define CONTACTSFOUNDATION_FWD_CLASS(Cls) \
	CONTACTSFOUNDATION_EXPORT @implementation Cls \
	CONTACTSFOUNDATION_FWD_METHODS \
	@end

CONTACTSFOUNDATION_FWD_CLASS(CNACAccountProvider)
CONTACTSFOUNDATION_FWD_CLASS(CNApplicationProxy)
CONTACTSFOUNDATION_FWD_CLASS(CNArchiver)
CONTACTSFOUNDATION_FWD_CLASS(CNAsynchronousCacheEntry)
CONTACTSFOUNDATION_FWD_CLASS(CNAtomicToggle)
CONTACTSFOUNDATION_FWD_CLASS(CNAtomicUnsignedIntegerGenerator)
CONTACTSFOUNDATION_FWD_CLASS(CNAuditToken)
CONTACTSFOUNDATION_FWD_CLASS(CNAuditTokenUtilities)
CONTACTSFOUNDATION_FWD_CLASS(CNAuthorizationContext)
CONTACTSFOUNDATION_FWD_CLASS(CNAuthorizationContextTestDouble)
CONTACTSFOUNDATION_FWD_CLASS(CNBinarySemaphoreLock)
CONTACTSFOUNDATION_FWD_CLASS(CNBlockCountingSchedulerDecorator)
CONTACTSFOUNDATION_FWD_CLASS(CNBootSession)
CONTACTSFOUNDATION_FWD_CLASS(CNBugCapture)
CONTACTSFOUNDATION_FWD_CLASS(CNCFPreferencesPrimitiveUserDefaults)
CONTACTSFOUNDATION_FWD_CLASS(CNCache)
CONTACTSFOUNDATION_FWD_CLASS(CNCallStackRecordingSchedulerDecorator)
CONTACTSFOUNDATION_FWD_CLASS(CNCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNChildDelegateAccountsStore)
CONTACTSFOUNDATION_FWD_CLASS(CNClientLoggingIdentifier)
CONTACTSFOUNDATION_FWD_CLASS(CNCoalescingSchedulerDecorator)
CONTACTSFOUNDATION_FWD_CLASS(CNCoalescingTimer)
CONTACTSFOUNDATION_FWD_CLASS(CNCollation)
CONTACTSFOUNDATION_FWD_CLASS(CNCollationLanguage)
CONTACTSFOUNDATION_FWD_CLASS(CNCollationSection)
CONTACTSFOUNDATION_FWD_CLASS(CNCoreDelegateInfo)
CONTACTSFOUNDATION_FWD_CLASS(CNCountdownLatch)
CONTACTSFOUNDATION_FWD_CLASS(CNData)
CONTACTSFOUNDATION_FWD_CLASS(CNDate)
CONTACTSFOUNDATION_FWD_CLASS(CNDateHelper)
CONTACTSFOUNDATION_FWD_CLASS(CNDebugHelper)
CONTACTSFOUNDATION_FWD_CLASS(CNDescriptionBuilder)
CONTACTSFOUNDATION_FWD_CLASS(CNDeviceFirstUnlock)
CONTACTSFOUNDATION_FWD_CLASS(CNDeviceFirstUnlockFuture)
CONTACTSFOUNDATION_FWD_CLASS(CNDictionaryPrimitiveUserDefaults)
CONTACTSFOUNDATION_FWD_CLASS(CNDispatchSource)
CONTACTSFOUNDATION_FWD_CLASS(CNDoNothingLock)
CONTACTSFOUNDATION_FWD_CLASS(CNEither)
CONTACTSFOUNDATION_FWD_CLASS(CNEmailAddressScanner)
CONTACTSFOUNDATION_FWD_CLASS(CNEmailAddressUtilities)
CONTACTSFOUNDATION_FWD_CLASS(CNEncodedFetchResponse)
CONTACTSFOUNDATION_FWD_CLASS(CNEncryptionHelper)
CONTACTSFOUNDATION_FWD_CLASS(CNEntitlementVerifier)
CONTACTSFOUNDATION_FWD_CLASS(CNEntitlementVerifierTestDouble)
CONTACTSFOUNDATION_FWD_CLASS(CNEnumerator)
CONTACTSFOUNDATION_FWD_CLASS(CNEnvironmentBase)
CONTACTSFOUNDATION_FWD_CLASS(CNEqualsBuilder)
CONTACTSFOUNDATION_FWD_CLASS(CNFamilyCircle)
CONTACTSFOUNDATION_FWD_CLASS(CNFamilyCircleAccountSource)
CONTACTSFOUNDATION_FWD_CLASS(CNFamilyMember)
CONTACTSFOUNDATION_FWD_CLASS(CNFeatureFlags)
CONTACTSFOUNDATION_FWD_CLASS(CNFeatureFlagsTestDouble)
CONTACTSFOUNDATION_FWD_CLASS(CNFileManager)
CONTACTSFOUNDATION_FWD_CLASS(CNFileServices)
CONTACTSFOUNDATION_FWD_CLASS(CNFileUtilities)
CONTACTSFOUNDATION_FWD_CLASS(CNFoundationError)
CONTACTSFOUNDATION_FWD_CLASS(CNFoundationSocialProfile)
CONTACTSFOUNDATION_FWD_CLASS(CNFoundationUserDefaults)
CONTACTSFOUNDATION_FWD_CLASS(CNFuture)
CONTACTSFOUNDATION_FWD_CLASS(CNFutureCompletionBlocks)
CONTACTSFOUNDATION_FWD_CLASS(CNFutureResult)
CONTACTSFOUNDATION_FWD_CLASS(CNFutureTask)
CONTACTSFOUNDATION_FWD_CLASS(CNHandleStringClassification)
CONTACTSFOUNDATION_FWD_CLASS(CNHandleStringClassifier)
CONTACTSFOUNDATION_FWD_CLASS(CNHandleStringsClassificationBuilder)
CONTACTSFOUNDATION_FWD_CLASS(CNHashBuilder)
CONTACTSFOUNDATION_FWD_CLASS(CNHeap)
CONTACTSFOUNDATION_FWD_CLASS(CNHeapObject)
CONTACTSFOUNDATION_FWD_CLASS(CNImageCropUtilities)
CONTACTSFOUNDATION_FWD_CLASS(CNInhibitingSchedulerDecorator)
CONTACTSFOUNDATION_FWD_CLASS(CNInhibitor)
CONTACTSFOUNDATION_FWD_CLASS(CNLaunchServices)
CONTACTSFOUNDATION_FWD_CLASS(CNLaunchServicesLocalAdapter)
CONTACTSFOUNDATION_FWD_CLASS(CNLazyArray)
CONTACTSFOUNDATION_FWD_CLASS(CNLocalization)
CONTACTSFOUNDATION_FWD_CLASS(CNLocalizationServices)
CONTACTSFOUNDATION_FWD_CLASS(CNLocalizationServicesTestDouble)
CONTACTSFOUNDATION_FWD_CLASS(CNLogging)
CONTACTSFOUNDATION_FWD_CLASS(CNManagedAccountsCache)
CONTACTSFOUNDATION_FWD_CLASS(CNManagedConfiguration)
CONTACTSFOUNDATION_FWD_CLASS(CNManagedProfileConnection)
CONTACTSFOUNDATION_FWD_CLASS(CNMobileKeyBag)
CONTACTSFOUNDATION_FWD_CLASS(CNMultiDictionary)
CONTACTSFOUNDATION_FWD_CLASS(CNNameComponentsStringTokenizer)
CONTACTSFOUNDATION_FWD_CLASS(CNNameStringTokenizer)
CONTACTSFOUNDATION_FWD_CLASS(CNObjCClass)
CONTACTSFOUNDATION_FWD_CLASS(CNObjCMethod)
CONTACTSFOUNDATION_FWD_CLASS(CNObjCRuntimeAPI)
CONTACTSFOUNDATION_FWD_CLASS(CNObservable)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableContractEnforcement)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableContractEnforcementPreferences)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableContractTerminationContext)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableEvent)
CONTACTSFOUNDATION_FWD_CLASS(CNObservedResult)
CONTACTSFOUNDATION_FWD_CLASS(CNObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNOrderedDictionary)
CONTACTSFOUNDATION_FWD_CLASS(CNPair)
CONTACTSFOUNDATION_FWD_CLASS(CNPhoneNumberHelper)
CONTACTSFOUNDATION_FWD_CLASS(CNPostalAddressFormats)
CONTACTSFOUNDATION_FWD_CLASS(CNPostalAddressStreetEquivalance)
CONTACTSFOUNDATION_FWD_CLASS(CNPostalAddressStringTokenizer)
CONTACTSFOUNDATION_FWD_CLASS(CNProbabilityUtility)
CONTACTSFOUNDATION_FWD_CLASS(CNProbabilityUtilityTestDouble)
CONTACTSFOUNDATION_FWD_CLASS(CNProcessInfo)
CONTACTSFOUNDATION_FWD_CLASS(CNProcessSharedLock)
CONTACTSFOUNDATION_FWD_CLASS(CNPromise)
CONTACTSFOUNDATION_FWD_CLASS(CNPropertyListSerialization)
CONTACTSFOUNDATION_FWD_CLASS(CNQualityOfServiceSchedulerDecorator)
CONTACTSFOUNDATION_FWD_CLASS(CNQueue)
CONTACTSFOUNDATION_FWD_CLASS(CNReaderWriterScheduler)
CONTACTSFOUNDATION_FWD_CLASS(CNRegulatoryLogger)
CONTACTSFOUNDATION_FWD_CLASS(CNReplaySubjectCacheEntry)
CONTACTSFOUNDATION_FWD_CLASS(CNResult)
CONTACTSFOUNDATION_FWD_CLASS(CNRetry)
CONTACTSFOUNDATION_FWD_CLASS(CNRoundRobinScheduler)
CONTACTSFOUNDATION_FWD_CLASS(CNScheduler)
CONTACTSFOUNDATION_FWD_CLASS(CNSchedulerProvider)
CONTACTSFOUNDATION_FWD_CLASS(CNSimulatedCrashReporter)
CONTACTSFOUNDATION_FWD_CLASS(CNSocialProfileURLParser)
CONTACTSFOUNDATION_FWD_CLASS(CNStack)
CONTACTSFOUNDATION_FWD_CLASS(CNString)
CONTACTSFOUNDATION_FWD_CLASS(CNStringRangeFinder)
CONTACTSFOUNDATION_FWD_CLASS(CNStringTokenizer)
CONTACTSFOUNDATION_FWD_CLASS(CNSuspendableSchedulerDecorator)
CONTACTSFOUNDATION_FWD_CLASS(CNTCCAppAuthorizationRecord)
CONTACTSFOUNDATION_FWD_CLASS(CNTCCFactory)
CONTACTSFOUNDATION_FWD_CLASS(CNTCCVersion1)
CONTACTSFOUNDATION_FWD_CLASS(CNTCCVersion2)
CONTACTSFOUNDATION_FWD_CLASS(CNTask)
CONTACTSFOUNDATION_FWD_CLASS(CNTestableObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNTimeProfilingSchedulerDecorator)
CONTACTSFOUNDATION_FWD_CLASS(CNTimeProvider)
CONTACTSFOUNDATION_FWD_CLASS(CNTimestamped)
CONTACTSFOUNDATION_FWD_CLASS(CNTracedLog)
CONTACTSFOUNDATION_FWD_CLASS(CNTracedLogger)
CONTACTSFOUNDATION_FWD_CLASS(CNURL)
CONTACTSFOUNDATION_FWD_CLASS(CNURLSessionFactory)
CONTACTSFOUNDATION_FWD_CLASS(CNUUID)
CONTACTSFOUNDATION_FWD_CLASS(CNUnfairLock)
CONTACTSFOUNDATION_FWD_CLASS(CNUsageReporting)
CONTACTSFOUNDATION_FWD_CLASS(CNUserDefaults)
CONTACTSFOUNDATION_FWD_CLASS(CNVirtualFileManager)
CONTACTSFOUNDATION_FWD_CLASS(CNVirtualReaderWriterScheduler)
CONTACTSFOUNDATION_FWD_CLASS(CNVirtualScheduler)
CONTACTSFOUNDATION_FWD_CLASS(CNVirtualSchedulerJob)
CONTACTSFOUNDATION_FWD_CLASS(CNWatchdog)
CONTACTSFOUNDATION_FWD_CLASS(CNWeakArray)
CONTACTSFOUNDATION_FWD_CLASS(CNXPC)
CONTACTSFOUNDATION_FWD_CLASS(CNXPCListenerDelegate)
CONTACTSFOUNDATION_FWD_CLASS(_CNAmbObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNAssistedDataDetectorsHandleStringClassificationStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNBlockFutureImpl)
CONTACTSFOUNDATION_FWD_CLASS(_CNBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNBoundedQueueingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNBufferedObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNBufferingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNCPPhoneNumberUtilitiesFacade)
CONTACTSFOUNDATION_FWD_CLASS(_CNCacheFixedCapacityBoundingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNCacheFixedTTLBoundingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNCombinedBufferingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNConstantFutureImpl)
CONTACTSFOUNDATION_FWD_CLASS(_CNDataDetectorsHandleStringClassificationStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNDataURLSessionTaskAdapter)
CONTACTSFOUNDATION_FWD_CLASS(_CNDefaultQueueingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNFailedFutureImpl)
CONTACTSFOUNDATION_FWD_CLASS(_CNFlatMapInnerSubscriptionContext)
CONTACTSFOUNDATION_FWD_CLASS(_CNFlatMapSubscriptionContext)
CONTACTSFOUNDATION_FWD_CLASS(_CNFolderLocator)
CONTACTSFOUNDATION_FWD_CLASS(_CNForkJoinProgressiveResultObservationStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNForkJoinWhenCompleteResultObservationStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNImmediateScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNInlineScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNJumpToMainQueueScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNJumpToMainRunLoopScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNKeyValueObserverHandler)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayEnumeratorSource)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayFastEnumerationSource)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayGeneratorSource)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperator)
CONTACTSFOUNDATION_FWD_CLASS(_CNMainThreadScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableEventBufferingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableSkipUntilInputObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableSkipUntilSignalObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableTakeUntilInputObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableTakeUntilSignalObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNOffMainThreadScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNOperationQueueScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNPriorityQueueingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNQueueScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNRegExHandleStringClassificationStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNSortsByPositionInAuxiliaryArray)
CONTACTSFOUNDATION_FWD_CLASS(_CNSpatialBufferingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNSynchronousQueueScheduler)
CONTACTSFOUNDATION_FWD_CLASS(_CNTemporalBufferingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNTimeProfilingTaskOSLogger)
CONTACTSFOUNDATION_FWD_CLASS(_CNVirtualFile)
CONTACTSFOUNDATION_FWD_CLASS(_GreenTeaPostalAddressLocalizer)
CONTACTSFOUNDATION_FWD_CLASS(_StandardPostalAddressLocalizer)
CONTACTSFOUNDATION_FWD_CLASS(_TtC18ContactsFoundation10BugCapture)
CONTACTSFOUNDATION_FWD_CLASS(_TtC18ContactsFoundation13CNDataEncoder)
CONTACTSFOUNDATION_FWD_CLASS(_TtC18ContactsFoundation15CNDataEncryptor)
CONTACTSFOUNDATION_FWD_CLASS(_TtC18ContactsFoundation16CNKeychainFacade)
CONTACTSFOUNDATION_FWD_CLASS(_TtC18ContactsFoundation16CNKeychainResult)
CONTACTSFOUNDATION_FWD_CLASS(_TtC18ContactsFoundation26CNKeychainFacadeTestDouble)
CONTACTSFOUNDATION_FWD_CLASS(CNAbsoluteTimestamped)
CONTACTSFOUNDATION_FWD_CLASS(CNAsynchronousCacheEntryDelegateObservable)
CONTACTSFOUNDATION_FWD_CLASS(CNBehaviorSubject)
CONTACTSFOUNDATION_FWD_CLASS(CNCollationHeaderSection)
CONTACTSFOUNDATION_FWD_CLASS(CNConcatenateCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNCoreMutableDelegateInfo)
CONTACTSFOUNDATION_FWD_CLASS(CNDateComponentsFormatter)
CONTACTSFOUNDATION_FWD_CLASS(CNDelayCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNDelaySubscriptionCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNDelegateInfo)
CONTACTSFOUNDATION_FWD_CLASS(CNDematerializeCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNEmailAddressSanitizationTask)
CONTACTSFOUNDATION_FWD_CLASS(CNEnumerateObjectsUsingBlockCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNEnvironment)
CONTACTSFOUNDATION_FWD_CLASS(CNFamilyCircleConfigurationUpdateTask)
CONTACTSFOUNDATION_FWD_CLASS(CNFlatMapSubscribeCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNFlatMapSubscribeInnerObservableCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNImmediateSchedulerCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNInlineSchedulerCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNMainQueueSchedulerCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNMainRunLoopSchedulerCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNMutableMultiDictionary)
CONTACTSFOUNDATION_FWD_CLASS(CNMutableOrderedDictionary)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableDelaySchedulerBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableDematerializeBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableDoOnCompletionBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableDoOnErrorBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableDoOnNextBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableDoOnTerminateBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableEnumerateObjectsUsingBlockBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableFilterBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableIgnoreElementsBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableMapBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableMaterializeBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableOnErrorHandlerBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableOperatorConcatenateResultObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableOperatorSwitchResultObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableOperatorSwitchResultSequenceObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableScanScannerBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableSkipBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableSkipLastBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableTakeBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableTakeLastBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableThrottleFirstSchedulerBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableTimeIntervalWtihSchedulerBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableTimeoutAfterDelayBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableToArrayBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableWithErrorCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableWithFutureCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNObservableWithResultCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNObserveOnCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNObserveOnInnerObserver)
CONTACTSFOUNDATION_FWD_CLASS(CNObservedCompletionResult)
CONTACTSFOUNDATION_FWD_CLASS(CNObservedFailureResult)
CONTACTSFOUNDATION_FWD_CLASS(CNOperationQueueSchedulerCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNPublishingSubject)
CONTACTSFOUNDATION_FWD_CLASS(CNQueueSchedulerCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNRelativeTimestamped)
CONTACTSFOUNDATION_FWD_CLASS(CNReplaySubject)
CONTACTSFOUNDATION_FWD_CLASS(CNSwitchWithSchedulerProviderCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNSwitchWithSchedulerProviderOuterCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNSwitchWithSchedulerProviderSwitchedCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNTakeCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNTakeLastCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(CNTimeIntervalFormatter)
CONTACTSFOUNDATION_FWD_CLASS(CNTimeoutAfterDelayCancelationToken)
// -[NSProxy methodSignatureForSelector:] raises. NSProxy also asks for the signatures of NSObject methods that return BOOL.
CONTACTSFOUNDATION_EXPORT @implementation CNWeakProxy
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s {
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}
+ (void)forwardInvocation:(NSInvocation *)inv { ContactsFoundationForwardInvocation(self, inv); }
- (NSMethodSignature *)methodSignatureForSelector:(SEL)s {
	NSMethodSignature *sig = [NSObject instanceMethodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}
- (void)forwardInvocation:(NSInvocation *)inv { ContactsFoundationForwardInvocation(self, inv); }
@end
/* GUESS: from the class name, an immutable dictionary that keeps its contents in another one, for subclasses to derive from. */
CONTACTSFOUNDATION_EXPORT @implementation CNWrappedDictionary {
	NSDictionary *_dictionary;
}
CONTACTSFOUNDATION_FWD_METHODS

- (instancetype)initWithObjects:(const id [])objects forKeys:(const id<NSCopying> [])keys count:(NSUInteger)count
{
	if ((self = [super init])) {
		_dictionary = [[NSDictionary alloc] initWithObjects:objects forKeys:keys count:count];
		if (_dictionary == nil) {
			[self release];
			return nil;
		}
	}
	return self;
}

/* Through the initialiser a subclass may override, which the compiler does not see as NSObject's designated one. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wobjc-designated-initializers"
- (instancetype)init
{
	return [self initWithObjects:NULL forKeys:NULL count:0];
}
#pragma clang diagnostic pop

/* NSDictionary's file initialisers release the receiver and answer a plain dictionary. */
static id CNWrappedDictionaryInitWithContents(CNWrappedDictionary *self, NSDictionary *contents)
{
	if (contents == nil) {
		[self release];
		return nil;
	}
	self = [self initWithDictionary:contents];
	[contents release];
	return self;
}

- (instancetype)initWithContentsOfFile:(NSString *)path
{
	return CNWrappedDictionaryInitWithContents(self, [[NSDictionary alloc] initWithContentsOfFile:path]);
}

- (instancetype)initWithContentsOfURL:(NSURL *)url
{
	return CNWrappedDictionaryInitWithContents(self, [[NSDictionary alloc] initWithContentsOfURL:url]);
}

- (instancetype)initWithContentsOfURL:(NSURL *)url error:(NSError **)error
{
	return CNWrappedDictionaryInitWithContents(self, [[NSDictionary alloc] initWithContentsOfURL:url error:error]);
}

- (void)dealloc
{
	[_dictionary release];
	[super dealloc];
}

- (NSUInteger)count
{
	return [_dictionary count];
}

- (id)objectForKey:(id)key
{
	return [_dictionary objectForKey:key];
}

- (NSEnumerator *)keyEnumerator
{
	return [_dictionary keyEnumerator];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}
@end
CONTACTSFOUNDATION_FWD_CLASS(CNWrappingCancelableToken)
CONTACTSFOUNDATION_FWD_CLASS(SynchronousQueueSchedulerCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(_CNACAccountStaticProvider)
CONTACTSFOUNDATION_FWD_CLASS(_CNACAccountStoreBasedProvider)
CONTACTSFOUNDATION_FWD_CLASS(_CNAggregateTask)
CONTACTSFOUNDATION_FWD_CLASS(_CNAmbObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNBlockObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNBlockTask)
CONTACTSFOUNDATION_FWD_CLASS(_CNBufferingObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNBufferingObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNCombineLatestObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNCombineLatestObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNCombineLatestObservableCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(_CNCompactMapEnumerator)
CONTACTSFOUNDATION_FWD_CLASS(_CNConcatenatingObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNDistinctObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNDistinctObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNDistinctUntilChangedObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNDistinctUntilChangedObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNDistinctUntilChangedObservableCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(_CNEmptyObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNEmptyObservableCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(_CNFlatMapEnumerator)
CONTACTSFOUNDATION_FWD_CLASS(_CNFlatMapObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNFlatMapObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNFlatMapSubscribeInnerObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNForkJoinObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNForkJoinObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNGeneratorObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNGeneratorObservableCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(_CNInMemoryUserDefaults)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayActionOnNext)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorCompactMap)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorDistinct)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorFilter)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorFlatMap)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorMap)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorSkip)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorSkipLast)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorTake)
CONTACTSFOUNDATION_FWD_CLASS(_CNLazyArrayOperatorTakeLast)
CONTACTSFOUNDATION_FWD_CLASS(_CNNeverObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNOSTransactionInhibitor)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableCompletionEvent)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableEventDynamicQueueBufferingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableEventStaticArrayBufferingStrategy)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableFailureEvent)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableResultEvent)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableSkipUntilOperator)
CONTACTSFOUNDATION_FWD_CLASS(_CNObservableTakeUntilOperator)
CONTACTSFOUNDATION_FWD_CLASS(_CNOnEmptyObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNOnEmptyObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNOnEmptyObservableCNCancelationToken)
CONTACTSFOUNDATION_FWD_CLASS(_CNRunningBoardInhibitor)
CONTACTSFOUNDATION_FWD_CLASS(_CNSamplingObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNSamplingObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNScheduledObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNSuddenTerminationInhibitor)
CONTACTSFOUNDATION_FWD_CLASS(_CNThrottledObservable)
CONTACTSFOUNDATION_FWD_CLASS(_CNThrottledObservableBlockObserver)
CONTACTSFOUNDATION_FWD_CLASS(_CNTimeProfilingTask)
CONTACTSFOUNDATION_FWD_CLASS(CNEnvironmentTestDouble)
CONTACTSFOUNDATION_FWD_CLASS(CNManualObservable)
CONTACTSFOUNDATION_FWD_CLASS(CNMapObservable)

#undef CONTACTSFOUNDATION_FWD_CLASS
#undef CONTACTSFOUNDATION_FWD_METHODS
