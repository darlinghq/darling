/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CONTACTSFOUNDATION_H
#define CONTACTSFOUNDATION_H

#import <Foundation/Foundation.h>

#ifndef CONTACTSFOUNDATION_EXPORT
#define CONTACTSFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

CONTACTSFOUNDATION_EXPORT extern NSString * const ABImageDirectoryPathComponent;
CONTACTSFOUNDATION_EXPORT extern NSString * const ABMetadataDirectoryPathComponent;
CONTACTSFOUNDATION_EXPORT extern NSString * const ABSourcesDirectoryPathComponent;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNApplicationProxyActivityTypesKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNApplicationProxyApplicationIdentifierKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNApplicationProxyLocalizedNameKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNApplicationProxyTeamIdentifierKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNBootSessionInvalidUUID;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNContactsFoundationErrorDomain;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNContactsFoundationUnderlyingExceptionKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDatabaseDirectoryKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDefaultsCountryCodeKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDefaultsDebugDescriptionObfuscation;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDefaultsFilteredAccountsAndContainersKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDefaultsNewContactNameOrderKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDefaultsSortingFormatKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDowntimeWhitelistAllowed;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNDowntimeWhitelistDisallowed;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEmptyRangeDescription;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEncryptionKeyPronounsLabel;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameAvatarStoreAccess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameContactsDatabaseForceOOP;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameContactsDatabaseInProcess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameContactsFrameworkSPI;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameContactsInternalPrivateAccessDonor;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameContactsNoteAccess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameContactsServiceProxyConfigurable;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameContactsUIFrameworkSPI;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameCoreDataDatabaseInProcess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameCoreDuetAccess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameDisableRemoteDatabaseAccess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameFindMyLocateFriendshipService;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameGeminiInProcess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameLaunchServicesAccess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameSettingsPrivateAccessReset;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameTCCAllow;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameTCCAllowOrRegionalPrompt;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameTCCAllowOrRegionalPromptOverridable;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameTCCAllowOverridable;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameTCCCoupledProcess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameTCCKillProcessOnAuthChange;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNEntitlementNameTCCUncoupledProcess;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAAgeKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAAltDSIDKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAAppleIdKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFADSIDKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAFirstNameKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAHasAskToBuyEnabledKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAHasLinkedITunesAccountKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAHasParentalControlsEnabledKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAHashedDSIDKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAITunesAccountDSIDKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAITunesAccountUsernameKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAInviteEmailKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAIsChildAccountKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAIsMeKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAIsOrganizerKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAIsParentKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAJoinedDateKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFALastNameKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAMemberTypeAdult;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAMemberTypeChild;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAMemberTypeDisplayStringKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAMemberTypeStringKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAMemberTypeTeen;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAMemberTypeUnknown;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNFAStatusStringKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNNotFoundRangeDescription;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNObserverProtocolExceptionErrorKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNObserverProtocolExceptionNullMarker;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNObserverProtocolExceptionResultKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNObserverProtocolExceptionStateKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPathComponentAddressBook;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPathComponentAddressBookFilename;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPathComponentApplicationSupport;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPathComponentCardDAV;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPathComponentContacts;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPathComponentLogs;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPathComponentSources;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressFormatsLocalizableCountryNameKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressFormatsLocalizablePhoneticCountryNameKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenCity;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenCountry;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenISOCountryCode;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenPostalCode;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenState;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenStreetAddress;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenSubAdministrativeArea;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNPostalAddressStringTokenSublocality;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSenderProcessIDKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSenderProcessNameKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceFacebook;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceFlickr;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceLinkedIn;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceMySpace;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceSinaWeibo;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceSkype;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceTencentWeibo;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceTwitter;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileServiceYelp;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSocialProfileSyntheticURIScheme;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNSwizzleNilResultsDefaultsKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNThrowOnProtocolViolationsDefaultsKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNTimestampedTimestampKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNTimestampedValueKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNUserUIDKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const CNWatchdogEventSuggestionsTimeout;
CONTACTSFOUNDATION_EXPORT extern NSString * const __CNDateComponentCalendarIdentifier;
CONTACTSFOUNDATION_EXPORT extern NSString * const __CNDateComponentDay;
CONTACTSFOUNDATION_EXPORT extern NSString * const __CNDateComponentEra;
CONTACTSFOUNDATION_EXPORT extern NSString * const __CNDateComponentMonth;
CONTACTSFOUNDATION_EXPORT extern NSString * const __CNDateComponentYear;
CONTACTSFOUNDATION_EXPORT extern NSString * const __CNIsLeapMonthKey;
CONTACTSFOUNDATION_EXPORT extern NSString * const kCNACAccountPropertyAppleAccountAppleID;
CONTACTSFOUNDATION_EXPORT extern NSString * const kCNACAccountPropertyAppleAccountAppleIDAliases;
CONTACTSFOUNDATION_EXPORT extern NSString * const kCNACAccountPropertyPrimaryAccount;
CONTACTSFOUNDATION_EXPORT extern NSString * const kDAAccountPrincipalPath;
CONTACTSFOUNDATION_EXPORT extern NSString * const kDACardDAVAccountAltDSID;
CONTACTSFOUNDATION_EXPORT extern NSString * const kDACardDAVAccountAppleID;
CONTACTSFOUNDATION_EXPORT extern NSString * const kDACardDAVAccountDSID;

/* GUESS: signatures unknown. */
CONTACTSFOUNDATION_EXPORT NSException *CNAbstractMethodException(id self, SEL sel);
CONTACTSFOUNDATION_EXPORT void *CNAggregateComparator(void);
CONTACTSFOUNDATION_EXPORT void *CNAggregateObjectTest(void);
CONTACTSFOUNDATION_EXPORT void *CNComparatorForSortingByAuxiliaryValues(void);
CONTACTSFOUNDATION_EXPORT void *CNContactsFoundationBundle(void);
CONTACTSFOUNDATION_EXPORT void *CNCopyUserLanguage(void);
CONTACTSFOUNDATION_EXPORT void *CNCreateCollatorWithPreferredLocale(void);
CONTACTSFOUNDATION_EXPORT void *CNCreateSortKey(void);
CONTACTSFOUNDATION_EXPORT void *CNDebugLog(void);
CONTACTSFOUNDATION_EXPORT void *CNDispatchSemaphoreWait(void);
CONTACTSFOUNDATION_EXPORT void *CNFullMethodName(void);
CONTACTSFOUNDATION_EXPORT void *CNFutureThrowProtocolExceptionWithReason(void);
CONTACTSFOUNDATION_EXPORT void *CNGetICUCollatorVersions(void);
CONTACTSFOUNDATION_EXPORT void *CNGetICUVersion(void);
CONTACTSFOUNDATION_EXPORT NSException *CNInitializerUnavailableException(id self, SEL sel, SEL designated);
CONTACTSFOUNDATION_EXPORT void *CNIntFromUVersionInfo(void);
CONTACTSFOUNDATION_EXPORT void *CNIsArabicString(void);
CONTACTSFOUNDATION_EXPORT void *CNIsChineseJapaneseKoreanString(void);
CONTACTSFOUNDATION_EXPORT void *CNIsChineseString(void);
CONTACTSFOUNDATION_EXPORT void *CNLogicalNot(void);
CONTACTSFOUNDATION_EXPORT void *CNMakeErrorHelper(void);
CONTACTSFOUNDATION_EXPORT void *CNNameDelimiterForString(void);
CONTACTSFOUNDATION_EXPORT void *CNObservableAllObjects(void);
CONTACTSFOUNDATION_EXPORT void *CNObservableSubscribeOn(void);
CONTACTSFOUNDATION_EXPORT void *CNObservableWithBlock(void);
CONTACTSFOUNDATION_EXPORT void *CNObserverCancelableCompletionHandler(void);
CONTACTSFOUNDATION_EXPORT void *CNObserverCompletionHandler(void);
CONTACTSFOUNDATION_EXPORT void *CNObserverThrowProtocolExceptionWithReason(void);
CONTACTSFOUNDATION_EXPORT void *CNPromiseBoolErrorCompletionHandler(void);
CONTACTSFOUNDATION_EXPORT void *CNPromiseCompletionHandler(void);
CONTACTSFOUNDATION_EXPORT void *CNPromiseCompletionHandlerWithDefaultValue(void);
CONTACTSFOUNDATION_EXPORT void *CNPromiseErrorOnlyCompletionHandler(void);
CONTACTSFOUNDATION_EXPORT void *CNRangeDividedIntoBalancedStridesOfLength(void);
CONTACTSFOUNDATION_EXPORT void *CNRangeDividedIntoStridesOfLength(void);
CONTACTSFOUNDATION_EXPORT void *CNReleaseCollator(void);
CONTACTSFOUNDATION_EXPORT void *CNResultWithAutoreleasePool(void);
CONTACTSFOUNDATION_EXPORT void *CNResultWithLock(void);
CONTACTSFOUNDATION_EXPORT void *CNResultWithLocks(void);
CONTACTSFOUNDATION_EXPORT void *CNRunWithLock(void);
CONTACTSFOUNDATION_EXPORT void *CNRunWithLockCatching(void);
CONTACTSFOUNDATION_EXPORT void *CNRunWithLocks(void);
CONTACTSFOUNDATION_EXPORT void *CNRunWithQueueName(void);
CONTACTSFOUNDATION_EXPORT void *CNSocialProfileEquivalentValues(void);
CONTACTSFOUNDATION_EXPORT void *CNSocialProfileIsStandardServiceName(void);
CONTACTSFOUNDATION_EXPORT void *CNSocialProfileServiceUsernameURLTemplate(void);
CONTACTSFOUNDATION_EXPORT void *CNSocialProfileStandardServices(void);
CONTACTSFOUNDATION_EXPORT void *CNSocialProfileURLForUserIdentifier(void);
CONTACTSFOUNDATION_EXPORT void *CNSocialProfileURLForUsername(void);
CONTACTSFOUNDATION_EXPORT void *CNSortKeyStringForString(void);
CONTACTSFOUNDATION_EXPORT void *CNStringContainsChineseJapaneseKoreanCharacters(void);
CONTACTSFOUNDATION_EXPORT void *CNStringContainsEmojiCharacters(void);
CONTACTSFOUNDATION_EXPORT void *CNStringContainsKoreanCharacters(void);
CONTACTSFOUNDATION_EXPORT void *CNStringContainsNonLatinCharacters(void);
CONTACTSFOUNDATION_EXPORT void *CNSubstringRangesContainingEmojiInString(void);
CONTACTSFOUNDATION_EXPORT void *CNSuspendableSchedulerConditionToString(void);
CONTACTSFOUNDATION_EXPORT NSException *CNUnimplementedMethodException(id self, SEL sel);
CONTACTSFOUNDATION_EXPORT void *CNUserInfoWithMyProcessInfo(void);
CONTACTSFOUNDATION_EXPORT void *CopyViaSecureCoding(void);
CONTACTSFOUNDATION_EXPORT void *CopyViaSecureCodingWithAllowedClasses(void);
CONTACTSFOUNDATION_EXPORT void *CopyViaXPCCoding(void);
CONTACTSFOUNDATION_EXPORT void *CopyViaXPCCodingWithAllowedClasses(void);
CONTACTSFOUNDATION_EXPORT void *_CNAggregateObjectTestFromArray(void);
CONTACTSFOUNDATION_EXPORT void *_CNToStringFromTypeAndValue(void);
CONTACTSFOUNDATION_EXPORT void *cn_fprintf(void);
CONTACTSFOUNDATION_EXPORT id cn_objectResultWithObjectLock(id lock, id (^block)(void));
CONTACTSFOUNDATION_EXPORT void *cn_objectResultWithPropertyLock(void);
CONTACTSFOUNDATION_EXPORT void *cn_printf(void);
CONTACTSFOUNDATION_EXPORT void *cn_runWithObjectLock(void);
CONTACTSFOUNDATION_EXPORT void *cn_runWithPropertyLock(void);
CONTACTSFOUNDATION_EXPORT void *cn_sprintf(void);
CONTACTSFOUNDATION_EXPORT void *cn_vfprintf(void);
CONTACTSFOUNDATION_EXPORT void *cn_vprintf(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CONTACTSFOUNDATION_EXPORT extern id (^const ACAccountChildAccountsPairsToAccounts)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNArrayFlatten)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNCacheMissPolicyNewMutableArray)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNCancelableCancel)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNCoreDelegateInfoFromACAccount)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNCoreDelegateInfoFromFamilyMember)(void);
CONTACTSFOUNDATION_EXPORT extern const void *CNDateMagicInterval;
CONTACTSFOUNDATION_EXPORT extern const void *CNDateUnknownYear;
CONTACTSFOUNDATION_EXPORT extern const void *CNDefaultsNewContactNameOrderFamilyNameFirst;
CONTACTSFOUNDATION_EXPORT extern const void *CNDefaultsNewContactNameOrderGivenNameFirst;
CONTACTSFOUNDATION_EXPORT extern id (^const CNEitherIsLeft)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNEitherIsRight)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNEitherLeft)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNEitherRight)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNEmailAddressExpandAliasedDomains)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNEmailAddressNormalize)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNEmailAddressSafeUserVisible)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNEmailAddressSanitize)(void);
CONTACTSFOUNDATION_EXPORT extern NSString * (^const CNEmptyStringIfNil)(NSString *);
CONTACTSFOUNDATION_EXPORT extern id (^const CNFamilyMemberIsAdministrativeGuardian)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNFamilyMemberIsDelegateChild)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNFloatingPointNumberSummationReducer)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNIdentity)(id);
CONTACTSFOUNDATION_EXPORT extern id (^const CNIsAddressingGrammarEmpty)(void);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsArrayEmpty)(NSArray *);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsArrayNonEmpty)(NSArray *);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsDataEmpty)(NSData *);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsDictionaryEmpty)(NSDictionary *);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsIndexSetEmpty)(NSIndexSet *);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsNotNull)(id);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsNull)(id);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsSetEmpty)(NSSet *);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsStringEmpty)(NSString *);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNIsStringNonempty)(NSString *);
CONTACTSFOUNDATION_EXPORT extern id (^const CNJSONStringFromObject)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNLargestNumberReducer)(void);
CONTACTSFOUNDATION_EXPORT extern NSString * (^const CNNilIfEmptyString)(NSString *);
CONTACTSFOUNDATION_EXPORT extern id (^const CNNilToNull)(id);
CONTACTSFOUNDATION_EXPORT extern id (^const CNNullToNil)(id);
CONTACTSFOUNDATION_EXPORT extern BOOL (^const CNObjectEquals)(id, id);
CONTACTSFOUNDATION_EXPORT extern id (^const CNObjectEquator)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNObjectFromJSONString)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNObservedResultIsResultFilter)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNObservedResultValueTransform)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNPairFirst)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNPairNeitherElementIsNil)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNPairSecond)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNRangeShortDescription)(void);
CONTACTSFOUNDATION_EXPORT extern id (^const CNTimestampedValue)(void);
CONTACTSFOUNDATION_EXPORT extern const void *CNVirtualSchedulerClockMax;
CONTACTSFOUNDATION_EXPORT extern const void *CNVirtualSchedulerClockUnitsPerSecond;
CONTACTSFOUNDATION_EXPORT extern id (^const CNVirtualSchedulerJobTimeComparator)(void);
CONTACTSFOUNDATION_EXPORT extern const void *kRetryEDEADLKBackoff;
CONTACTSFOUNDATION_EXPORT extern const void *kRetryEDEADMax;

CONTACTSFOUNDATION_EXPORT @interface CNACAccountProvider : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNApplicationProxy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNArchiver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAsynchronousCacheEntry : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAtomicToggle : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAtomicUnsignedIntegerGenerator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAuditToken : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAuditTokenUtilities : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAuthorizationContext : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAuthorizationContextTestDouble : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNBinarySemaphoreLock : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNBlockCountingSchedulerDecorator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNBootSession : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNBugCapture : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCFPreferencesPrimitiveUserDefaults : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCache : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCallStackRecordingSchedulerDecorator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCancelationToken : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNChildDelegateAccountsStore : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNClientLoggingIdentifier : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCoalescingSchedulerDecorator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCoalescingTimer : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCollation : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCollationLanguage : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCollationSection : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCoreDelegateInfo : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNCountdownLatch : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNData : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDate : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDateHelper : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDebugHelper : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDescriptionBuilder : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDeviceFirstUnlock : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDeviceFirstUnlockFuture : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDictionaryPrimitiveUserDefaults : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDispatchSource : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNDoNothingLock : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEither : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEmailAddressScanner : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEmailAddressUtilities : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEncodedFetchResponse : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEncryptionHelper : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEntitlementVerifier : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEntitlementVerifierTestDouble : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEnumerator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEnvironmentBase : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNEqualsBuilder : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFamilyCircle : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFamilyCircleAccountSource : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFamilyMember : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFeatureFlags : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFeatureFlagsTestDouble : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFileManager : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFileServices : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFileUtilities : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFoundationError : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFoundationSocialProfile : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFoundationUserDefaults : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFuture : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFutureCompletionBlocks : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFutureResult : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNFutureTask : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNHandleStringClassification : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNHandleStringClassifier : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNHandleStringsClassificationBuilder : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNHashBuilder : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNHeap : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNHeapObject : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNImageCropUtilities : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNInhibitingSchedulerDecorator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNInhibitor : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNLaunchServices : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNLaunchServicesLocalAdapter : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNLazyArray : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNLocalization : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNLocalizationServices : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNLocalizationServicesTestDouble : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNLogging : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNManagedAccountsCache : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNManagedConfiguration : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNManagedProfileConnection : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNMobileKeyBag : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNMultiDictionary : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNNameComponentsStringTokenizer : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNNameStringTokenizer : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObjCClass : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObjCMethod : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObjCRuntimeAPI : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObservable : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableContractEnforcement : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableContractEnforcementPreferences : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableContractTerminationContext : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableEvent : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObservedResult : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNOrderedDictionary : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNPair : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNPhoneNumberHelper : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNPostalAddressFormats : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNPostalAddressStreetEquivalance : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNPostalAddressStringTokenizer : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNProbabilityUtility : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNProbabilityUtilityTestDouble : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNProcessInfo : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNProcessSharedLock : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNPromise : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNPropertyListSerialization : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNQualityOfServiceSchedulerDecorator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNQueue : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNReaderWriterScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNRegulatoryLogger : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNReplaySubjectCacheEntry : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNResult : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNRetry : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNRoundRobinScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNSchedulerProvider : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNSimulatedCrashReporter : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNSocialProfileURLParser : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNStack : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNString : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNStringRangeFinder : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNStringTokenizer : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNSuspendableSchedulerDecorator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTCCAppAuthorizationRecord : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTCCFactory : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTCCVersion1 : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTCCVersion2 : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTask : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTestableObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTimeProfilingSchedulerDecorator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTimeProvider : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTimestamped : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTracedLog : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTracedLogger : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNURL : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNURLSessionFactory : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNUUID : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNUnfairLock : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNUsageReporting : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNUserDefaults : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNVirtualFileManager : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNVirtualReaderWriterScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNVirtualScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNVirtualSchedulerJob : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNWatchdog : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNWeakArray : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNXPC : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNXPCListenerDelegate : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNAmbObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNAssistedDataDetectorsHandleStringClassificationStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNBlockFutureImpl : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNBlockObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNBoundedQueueingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNBufferedObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNBufferingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNCPPhoneNumberUtilitiesFacade : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNCacheFixedCapacityBoundingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNCacheFixedTTLBoundingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNCombinedBufferingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNConstantFutureImpl : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNDataDetectorsHandleStringClassificationStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNDataURLSessionTaskAdapter : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNDefaultQueueingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNFailedFutureImpl : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNFlatMapInnerSubscriptionContext : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNFlatMapSubscriptionContext : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNFolderLocator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNForkJoinProgressiveResultObservationStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNForkJoinWhenCompleteResultObservationStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNImmediateScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNInlineScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNJumpToMainQueueScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNJumpToMainRunLoopScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNKeyValueObserverHandler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayEnumeratorSource : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayFastEnumerationSource : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayGeneratorSource : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperator : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNMainThreadScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableEventBufferingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableSkipUntilInputObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableSkipUntilSignalObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableTakeUntilInputObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableTakeUntilSignalObserver : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNOffMainThreadScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNOperationQueueScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNPriorityQueueingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNQueueScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNRegExHandleStringClassificationStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNSortsByPositionInAuxiliaryArray : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNSpatialBufferingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNSynchronousQueueScheduler : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNTemporalBufferingStrategy : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNTimeProfilingTaskOSLogger : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _CNVirtualFile : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _GreenTeaPostalAddressLocalizer : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _StandardPostalAddressLocalizer : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _TtC18ContactsFoundation10BugCapture : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _TtC18ContactsFoundation13CNDataEncoder : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _TtC18ContactsFoundation15CNDataEncryptor : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _TtC18ContactsFoundation16CNKeychainFacade : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _TtC18ContactsFoundation16CNKeychainResult : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface _TtC18ContactsFoundation26CNKeychainFacadeTestDouble : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNAbsoluteTimestamped : CNTimestamped @end
CONTACTSFOUNDATION_EXPORT @interface CNAsynchronousCacheEntryDelegateObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface CNBehaviorSubject : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface CNCollationHeaderSection : CNCollationSection @end
CONTACTSFOUNDATION_EXPORT @interface CNConcatenateCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNCoreMutableDelegateInfo : CNCoreDelegateInfo @end
CONTACTSFOUNDATION_EXPORT @interface CNDateComponentsFormatter : NSFormatter @end
CONTACTSFOUNDATION_EXPORT @interface CNDelayCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNDelaySubscriptionCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNDelegateInfo : CNCoreDelegateInfo @end
CONTACTSFOUNDATION_EXPORT @interface CNDematerializeCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNEmailAddressSanitizationTask : CNTask @end
CONTACTSFOUNDATION_EXPORT @interface CNEnumerateObjectsUsingBlockCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNEnvironment : CNEnvironmentBase @end
CONTACTSFOUNDATION_EXPORT @interface CNFamilyCircleConfigurationUpdateTask : CNTask @end
CONTACTSFOUNDATION_EXPORT @interface CNFlatMapSubscribeCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNFlatMapSubscribeInnerObservableCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNImmediateSchedulerCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNInlineSchedulerCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNMainQueueSchedulerCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNMainRunLoopSchedulerCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNMutableMultiDictionary : CNMultiDictionary @end
CONTACTSFOUNDATION_EXPORT @interface CNMutableOrderedDictionary : CNOrderedDictionary @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableDelaySchedulerBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableDematerializeBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableDoOnCompletionBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableDoOnErrorBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableDoOnNextBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableDoOnTerminateBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableEnumerateObjectsUsingBlockBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableFilterBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableIgnoreElementsBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableMapBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableMaterializeBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableOnErrorHandlerBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableOperatorConcatenateResultObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableOperatorSwitchResultObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableOperatorSwitchResultSequenceObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableScanScannerBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableSkipBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableSkipLastBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableTakeBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableTakeLastBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableThrottleFirstSchedulerBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableTimeIntervalWtihSchedulerBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableTimeoutAfterDelayBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableToArrayBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableWithErrorCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableWithFutureCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNObservableWithResultCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNObserveOnCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNObserveOnInnerObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface CNObservedCompletionResult : CNObservedResult @end
CONTACTSFOUNDATION_EXPORT @interface CNObservedFailureResult : CNObservedResult @end
CONTACTSFOUNDATION_EXPORT @interface CNOperationQueueSchedulerCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNPublishingSubject : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface CNQueueSchedulerCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNRelativeTimestamped : CNTimestamped @end
CONTACTSFOUNDATION_EXPORT @interface CNReplaySubject : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface CNSwitchWithSchedulerProviderCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNSwitchWithSchedulerProviderOuterCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNSwitchWithSchedulerProviderSwitchedCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNTakeCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNTakeLastCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNTimeIntervalFormatter : NSFormatter @end
CONTACTSFOUNDATION_EXPORT @interface CNTimeoutAfterDelayCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface CNWeakProxy : NSProxy @end
CONTACTSFOUNDATION_EXPORT @interface CNWrappedDictionary : NSDictionary @end
CONTACTSFOUNDATION_EXPORT @interface CNWrappingCancelableToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface SynchronousQueueSchedulerCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface _CNACAccountStaticProvider : CNACAccountProvider @end
CONTACTSFOUNDATION_EXPORT @interface _CNACAccountStoreBasedProvider : CNACAccountProvider @end
CONTACTSFOUNDATION_EXPORT @interface _CNAggregateTask : CNTask @end
CONTACTSFOUNDATION_EXPORT @interface _CNAmbObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNBlockObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNBlockTask : CNTask @end
CONTACTSFOUNDATION_EXPORT @interface _CNBufferingObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNBufferingObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNCombineLatestObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNCombineLatestObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNCombineLatestObservableCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface _CNCompactMapEnumerator : NSEnumerator @end
CONTACTSFOUNDATION_EXPORT @interface _CNConcatenatingObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNDistinctObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNDistinctObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNDistinctUntilChangedObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNDistinctUntilChangedObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNDistinctUntilChangedObservableCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface _CNEmptyObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNEmptyObservableCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface _CNFlatMapEnumerator : NSEnumerator @end
CONTACTSFOUNDATION_EXPORT @interface _CNFlatMapObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNFlatMapObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNFlatMapSubscribeInnerObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNForkJoinObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNForkJoinObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNGeneratorObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNGeneratorObservableCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface _CNInMemoryUserDefaults : CNUserDefaults @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayActionOnNext : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorCompactMap : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorDistinct : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorFilter : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorFlatMap : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorMap : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorSkip : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorSkipLast : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorTake : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNLazyArrayOperatorTakeLast : _CNLazyArrayOperator @end
CONTACTSFOUNDATION_EXPORT @interface _CNNeverObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNOSTransactionInhibitor : CNInhibitor @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableCompletionEvent : CNObservableEvent @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableEventDynamicQueueBufferingStrategy : _CNObservableEventBufferingStrategy @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableEventStaticArrayBufferingStrategy : _CNObservableEventBufferingStrategy @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableFailureEvent : CNObservableEvent @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableResultEvent : CNObservableEvent @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableSkipUntilOperator : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNObservableTakeUntilOperator : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNOnEmptyObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNOnEmptyObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNOnEmptyObservableCNCancelationToken : CNCancelationToken @end
CONTACTSFOUNDATION_EXPORT @interface _CNRunningBoardInhibitor : CNInhibitor @end
CONTACTSFOUNDATION_EXPORT @interface _CNSamplingObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNSamplingObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNScheduledObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNSuddenTerminationInhibitor : CNInhibitor @end
CONTACTSFOUNDATION_EXPORT @interface _CNThrottledObservable : CNObservable @end
CONTACTSFOUNDATION_EXPORT @interface _CNThrottledObservableBlockObserver : _CNBlockObserver @end
CONTACTSFOUNDATION_EXPORT @interface _CNTimeProfilingTask : CNTask @end
CONTACTSFOUNDATION_EXPORT @interface CNEnvironmentTestDouble : CNEnvironment @end
CONTACTSFOUNDATION_EXPORT @interface CNManualObservable : CNPublishingSubject @end
CONTACTSFOUNDATION_EXPORT @interface CNMapObservable : _CNBlockObservable @end

#endif
