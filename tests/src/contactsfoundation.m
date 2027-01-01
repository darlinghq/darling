// CFLAGS: -Isrc/private-frameworks/ContactsFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework ContactsFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for ContactsFoundation.framework (MRC). */

#if !defined(__LP64__)
#error "contactsfoundation.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <ContactsFoundation/ContactsFoundation.h>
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
#error "contactsfoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/ContactsFoundation.framework/Versions/A/ContactsFoundation";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_ABImageDirectoryPathComponent", "_ABMetadataDirectoryPathComponent", "_ABSourcesDirectoryPathComponent", "_ACAccountChildAccountsPairsToAccounts",
	"_CNAbstractMethodException", "_CNAggregateComparator", "_CNAggregateObjectTest", "_CNApplicationProxyActivityTypesKey",
	"_CNApplicationProxyApplicationIdentifierKey", "_CNApplicationProxyLocalizedNameKey", "_CNApplicationProxyTeamIdentifierKey", "_CNArrayFlatten",
	"_CNBootSessionInvalidUUID", "_CNCacheMissPolicyNewMutableArray", "_CNCancelableCancel", "_CNComparatorForSortingByAuxiliaryValues",
	"_CNContactsFoundationBundle", "_CNContactsFoundationErrorDomain", "_CNContactsFoundationUnderlyingExceptionKey", "_CNCopyUserLanguage",
	"_CNCoreDelegateInfoFromACAccount", "_CNCoreDelegateInfoFromFamilyMember", "_CNCreateCollatorWithPreferredLocale", "_CNCreateSortKey",
	"_CNDatabaseDirectoryKey", "_CNDateMagicInterval", "_CNDateUnknownYear", "_CNDebugLog", "_CNDefaultsCountryCodeKey",
	"_CNDefaultsDebugDescriptionObfuscation", "_CNDefaultsFilteredAccountsAndContainersKey", "_CNDefaultsNewContactNameOrderFamilyNameFirst",
	"_CNDefaultsNewContactNameOrderGivenNameFirst", "_CNDefaultsNewContactNameOrderKey", "_CNDefaultsSortingFormatKey", "_CNDispatchSemaphoreWait",
	"_CNDowntimeWhitelistAllowed", "_CNDowntimeWhitelistDisallowed", "_CNEitherIsLeft", "_CNEitherIsRight", "_CNEitherLeft", "_CNEitherRight",
	"_CNEmailAddressExpandAliasedDomains", "_CNEmailAddressNormalize", "_CNEmailAddressSafeUserVisible", "_CNEmailAddressSanitize",
	"_CNEmptyRangeDescription", "_CNEmptyStringIfNil", "_CNEncryptionKeyPronounsLabel", "_CNEntitlementNameAvatarStoreAccess",
	"_CNEntitlementNameContactsDatabaseForceOOP", "_CNEntitlementNameContactsDatabaseInProcess", "_CNEntitlementNameContactsFrameworkSPI",
	"_CNEntitlementNameContactsInternalPrivateAccessDonor", "_CNEntitlementNameContactsNoteAccess", "_CNEntitlementNameContactsServiceProxyConfigurable",
	"_CNEntitlementNameContactsUIFrameworkSPI", "_CNEntitlementNameCoreDataDatabaseInProcess", "_CNEntitlementNameCoreDuetAccess",
	"_CNEntitlementNameDisableRemoteDatabaseAccess", "_CNEntitlementNameFindMyLocateFriendshipService", "_CNEntitlementNameGeminiInProcess",
	"_CNEntitlementNameLaunchServicesAccess", "_CNEntitlementNameSettingsPrivateAccessReset", "_CNEntitlementNameTCCAllow",
	"_CNEntitlementNameTCCAllowOrRegionalPrompt", "_CNEntitlementNameTCCAllowOrRegionalPromptOverridable", "_CNEntitlementNameTCCAllowOverridable",
	"_CNEntitlementNameTCCCoupledProcess", "_CNEntitlementNameTCCKillProcessOnAuthChange", "_CNEntitlementNameTCCUncoupledProcess", "_CNFAAgeKey",
	"_CNFAAltDSIDKey", "_CNFAAppleIdKey", "_CNFADSIDKey", "_CNFAFirstNameKey", "_CNFAHasAskToBuyEnabledKey", "_CNFAHasLinkedITunesAccountKey",
	"_CNFAHasParentalControlsEnabledKey", "_CNFAHashedDSIDKey", "_CNFAITunesAccountDSIDKey", "_CNFAITunesAccountUsernameKey", "_CNFAInviteEmailKey",
	"_CNFAIsChildAccountKey", "_CNFAIsMeKey", "_CNFAIsOrganizerKey", "_CNFAIsParentKey", "_CNFAJoinedDateKey", "_CNFALastNameKey", "_CNFAMemberTypeAdult",
	"_CNFAMemberTypeChild", "_CNFAMemberTypeDisplayStringKey", "_CNFAMemberTypeStringKey", "_CNFAMemberTypeTeen", "_CNFAMemberTypeUnknown",
	"_CNFAStatusStringKey", "_CNFamilyMemberIsAdministrativeGuardian", "_CNFamilyMemberIsDelegateChild", "_CNFloatingPointNumberSummationReducer",
	"_CNFullMethodName", "_CNFutureThrowProtocolExceptionWithReason", "_CNGetICUCollatorVersions", "_CNGetICUVersion", "_CNIdentity",
	"_CNInitializerUnavailableException", "_CNIntFromUVersionInfo", "_CNIsAddressingGrammarEmpty", "_CNIsArabicString", "_CNIsArrayEmpty",
	"_CNIsArrayNonEmpty", "_CNIsChineseJapaneseKoreanString", "_CNIsChineseString", "_CNIsDataEmpty", "_CNIsDictionaryEmpty", "_CNIsIndexSetEmpty",
	"_CNIsNotNull", "_CNIsNull", "_CNIsSetEmpty", "_CNIsStringEmpty", "_CNIsStringNonempty", "_CNJSONStringFromObject", "_CNLargestNumberReducer",
	"_CNLogicalNot", "_CNMakeErrorHelper", "_CNNameDelimiterForString", "_CNNilIfEmptyString", "_CNNilToNull", "_CNNotFoundRangeDescription",
	"_CNNullToNil", "_CNObjectEquals", "_CNObjectEquator", "_CNObjectFromJSONString", "_CNObservableAllObjects", "_CNObservableSubscribeOn",
	"_CNObservableWithBlock", "_CNObservedResultIsResultFilter", "_CNObservedResultValueTransform", "_CNObserverCancelableCompletionHandler",
	"_CNObserverCompletionHandler", "_CNObserverProtocolExceptionErrorKey", "_CNObserverProtocolExceptionNullMarker",
	"_CNObserverProtocolExceptionResultKey", "_CNObserverProtocolExceptionStateKey", "_CNObserverThrowProtocolExceptionWithReason", "_CNPairFirst",
	"_CNPairNeitherElementIsNil", "_CNPairSecond", "_CNPathComponentAddressBook", "_CNPathComponentAddressBookFilename",
	"_CNPathComponentApplicationSupport", "_CNPathComponentCardDAV", "_CNPathComponentContacts", "_CNPathComponentLogs", "_CNPathComponentSources",
	"_CNPostalAddressFormatsLocalizableCountryNameKey", "_CNPostalAddressFormatsLocalizablePhoneticCountryNameKey", "_CNPostalAddressStringTokenCity",
	"_CNPostalAddressStringTokenCountry", "_CNPostalAddressStringTokenISOCountryCode", "_CNPostalAddressStringTokenPostalCode",
	"_CNPostalAddressStringTokenState", "_CNPostalAddressStringTokenStreetAddress", "_CNPostalAddressStringTokenSubAdministrativeArea",
	"_CNPostalAddressStringTokenSublocality", "_CNPromiseBoolErrorCompletionHandler", "_CNPromiseCompletionHandler",
	"_CNPromiseCompletionHandlerWithDefaultValue", "_CNPromiseErrorOnlyCompletionHandler", "_CNRangeDividedIntoBalancedStridesOfLength",
	"_CNRangeDividedIntoStridesOfLength", "_CNRangeShortDescription", "_CNReleaseCollator", "_CNResultWithAutoreleasePool", "_CNResultWithLock",
	"_CNResultWithLocks", "_CNRunWithLock", "_CNRunWithLockCatching", "_CNRunWithLocks", "_CNRunWithQueueName", "_CNSenderProcessIDKey",
	"_CNSenderProcessNameKey", "_CNSocialProfileEquivalentValues", "_CNSocialProfileIsStandardServiceName", "_CNSocialProfileServiceFacebook",
	"_CNSocialProfileServiceFlickr", "_CNSocialProfileServiceLinkedIn", "_CNSocialProfileServiceMySpace", "_CNSocialProfileServiceSinaWeibo",
	"_CNSocialProfileServiceSkype", "_CNSocialProfileServiceTencentWeibo", "_CNSocialProfileServiceTwitter", "_CNSocialProfileServiceUsernameURLTemplate",
	"_CNSocialProfileServiceYelp", "_CNSocialProfileStandardServices", "_CNSocialProfileSyntheticURIScheme", "_CNSocialProfileURLForUserIdentifier",
	"_CNSocialProfileURLForUsername", "_CNSortKeyStringForString", "_CNStringContainsChineseJapaneseKoreanCharacters", "_CNStringContainsEmojiCharacters",
	"_CNStringContainsKoreanCharacters", "_CNStringContainsNonLatinCharacters", "_CNSubstringRangesContainingEmojiInString",
	"_CNSuspendableSchedulerConditionToString", "_CNSwizzleNilResultsDefaultsKey", "_CNThrowOnProtocolViolationsDefaultsKey", "_CNTimestampedTimestampKey",
	"_CNTimestampedValue", "_CNTimestampedValueKey", "_CNUnimplementedMethodException", "_CNUserInfoWithMyProcessInfo", "_CNUserUIDKey",
	"_CNVirtualSchedulerClockMax", "_CNVirtualSchedulerClockUnitsPerSecond", "_CNVirtualSchedulerJobTimeComparator", "_CNWatchdogEventSuggestionsTimeout",
	"_CopyViaSecureCoding", "_CopyViaSecureCodingWithAllowedClasses", "_CopyViaXPCCoding", "_CopyViaXPCCodingWithAllowedClasses",
	"_OBJC_CLASS_$_CNACAccountProvider", "_OBJC_CLASS_$_CNAbsoluteTimestamped", "_OBJC_CLASS_$_CNApplicationProxy", "_OBJC_CLASS_$_CNArchiver",
	"_OBJC_CLASS_$_CNAsynchronousCacheEntry", "_OBJC_CLASS_$_CNAsynchronousCacheEntryDelegateObservable", "_OBJC_CLASS_$_CNAtomicToggle",
	"_OBJC_CLASS_$_CNAtomicUnsignedIntegerGenerator", "_OBJC_CLASS_$_CNAuditToken", "_OBJC_CLASS_$_CNAuditTokenUtilities",
	"_OBJC_CLASS_$_CNAuthorizationContext", "_OBJC_CLASS_$_CNAuthorizationContextTestDouble", "_OBJC_CLASS_$_CNBehaviorSubject",
	"_OBJC_CLASS_$_CNBinarySemaphoreLock", "_OBJC_CLASS_$_CNBlockCountingSchedulerDecorator", "_OBJC_CLASS_$_CNBootSession", "_OBJC_CLASS_$_CNBugCapture",
	"_OBJC_CLASS_$_CNCFPreferencesPrimitiveUserDefaults", "_OBJC_CLASS_$_CNCache", "_OBJC_CLASS_$_CNCallStackRecordingSchedulerDecorator",
	"_OBJC_CLASS_$_CNCancelationToken", "_OBJC_CLASS_$_CNChildDelegateAccountsStore", "_OBJC_CLASS_$_CNClientLoggingIdentifier",
	"_OBJC_CLASS_$_CNCoalescingSchedulerDecorator", "_OBJC_CLASS_$_CNCoalescingTimer", "_OBJC_CLASS_$_CNCollation",
	"_OBJC_CLASS_$_CNCollationHeaderSection", "_OBJC_CLASS_$_CNCollationLanguage", "_OBJC_CLASS_$_CNCollationSection",
	"_OBJC_CLASS_$_CNConcatenateCancelationToken", "_OBJC_CLASS_$_CNCoreDelegateInfo", "_OBJC_CLASS_$_CNCoreMutableDelegateInfo",
	"_OBJC_CLASS_$_CNCountdownLatch", "_OBJC_CLASS_$_CNData", "_OBJC_CLASS_$_CNDate", "_OBJC_CLASS_$_CNDateComponentsFormatter",
	"_OBJC_CLASS_$_CNDateHelper", "_OBJC_CLASS_$_CNDebugHelper", "_OBJC_CLASS_$_CNDelayCancelationToken",
	"_OBJC_CLASS_$_CNDelaySubscriptionCancelationToken", "_OBJC_CLASS_$_CNDelegateInfo", "_OBJC_CLASS_$_CNDematerializeCancelationToken",
	"_OBJC_CLASS_$_CNDescriptionBuilder", "_OBJC_CLASS_$_CNDeviceFirstUnlock", "_OBJC_CLASS_$_CNDeviceFirstUnlockFuture",
	"_OBJC_CLASS_$_CNDictionaryPrimitiveUserDefaults", "_OBJC_CLASS_$_CNDispatchSource", "_OBJC_CLASS_$_CNDoNothingLock", "_OBJC_CLASS_$_CNEither",
	"_OBJC_CLASS_$_CNEmailAddressSanitizationTask", "_OBJC_CLASS_$_CNEmailAddressScanner", "_OBJC_CLASS_$_CNEmailAddressUtilities",
	"_OBJC_CLASS_$_CNEncodedFetchResponse", "_OBJC_CLASS_$_CNEncryptionHelper", "_OBJC_CLASS_$_CNEntitlementVerifier",
	"_OBJC_CLASS_$_CNEntitlementVerifierTestDouble", "_OBJC_CLASS_$_CNEnumerateObjectsUsingBlockCancelationToken", "_OBJC_CLASS_$_CNEnumerator",
	"_OBJC_CLASS_$_CNEnvironment", "_OBJC_CLASS_$_CNEnvironmentBase", "_OBJC_CLASS_$_CNEnvironmentTestDouble", "_OBJC_CLASS_$_CNEqualsBuilder",
	"_OBJC_CLASS_$_CNFamilyCircle", "_OBJC_CLASS_$_CNFamilyCircleAccountSource", "_OBJC_CLASS_$_CNFamilyCircleConfigurationUpdateTask",
	"_OBJC_CLASS_$_CNFamilyMember", "_OBJC_CLASS_$_CNFeatureFlags", "_OBJC_CLASS_$_CNFeatureFlagsTestDouble", "_OBJC_CLASS_$_CNFileManager",
	"_OBJC_CLASS_$_CNFileServices", "_OBJC_CLASS_$_CNFileUtilities", "_OBJC_CLASS_$_CNFlatMapSubscribeCancelationToken",
	"_OBJC_CLASS_$_CNFlatMapSubscribeInnerObservableCancelationToken", "_OBJC_CLASS_$_CNFoundationError", "_OBJC_CLASS_$_CNFoundationSocialProfile",
	"_OBJC_CLASS_$_CNFoundationUserDefaults", "_OBJC_CLASS_$_CNFuture", "_OBJC_CLASS_$_CNFutureCompletionBlocks", "_OBJC_CLASS_$_CNFutureResult",
	"_OBJC_CLASS_$_CNFutureTask", "_OBJC_CLASS_$_CNHandleStringClassification", "_OBJC_CLASS_$_CNHandleStringClassifier",
	"_OBJC_CLASS_$_CNHandleStringsClassificationBuilder", "_OBJC_CLASS_$_CNHashBuilder", "_OBJC_CLASS_$_CNHeap", "_OBJC_CLASS_$_CNHeapObject",
	"_OBJC_CLASS_$_CNImageCropUtilities", "_OBJC_CLASS_$_CNImmediateSchedulerCancelationToken", "_OBJC_CLASS_$_CNInhibitingSchedulerDecorator",
	"_OBJC_CLASS_$_CNInhibitor", "_OBJC_CLASS_$_CNInlineSchedulerCancelationToken", "_OBJC_CLASS_$_CNLaunchServices",
	"_OBJC_CLASS_$_CNLaunchServicesLocalAdapter", "_OBJC_CLASS_$_CNLazyArray", "_OBJC_CLASS_$_CNLocalization", "_OBJC_CLASS_$_CNLocalizationServices",
	"_OBJC_CLASS_$_CNLocalizationServicesTestDouble", "_OBJC_CLASS_$_CNLogging", "_OBJC_CLASS_$_CNMainQueueSchedulerCancelationToken",
	"_OBJC_CLASS_$_CNMainRunLoopSchedulerCancelationToken", "_OBJC_CLASS_$_CNManagedAccountsCache", "_OBJC_CLASS_$_CNManagedConfiguration",
	"_OBJC_CLASS_$_CNManagedProfileConnection", "_OBJC_CLASS_$_CNManualObservable", "_OBJC_CLASS_$_CNMapObservable", "_OBJC_CLASS_$_CNMobileKeyBag",
	"_OBJC_CLASS_$_CNMultiDictionary", "_OBJC_CLASS_$_CNMutableMultiDictionary", "_OBJC_CLASS_$_CNMutableOrderedDictionary",
	"_OBJC_CLASS_$_CNNameComponentsStringTokenizer", "_OBJC_CLASS_$_CNNameStringTokenizer", "_OBJC_CLASS_$_CNObjCClass", "_OBJC_CLASS_$_CNObjCMethod",
	"_OBJC_CLASS_$_CNObjCRuntimeAPI", "_OBJC_CLASS_$_CNObservable", "_OBJC_CLASS_$_CNObservableContractEnforcement",
	"_OBJC_CLASS_$_CNObservableContractEnforcementPreferences", "_OBJC_CLASS_$_CNObservableContractTerminationContext",
	"_OBJC_CLASS_$_CNObservableDelaySchedulerBlockObserver", "_OBJC_CLASS_$_CNObservableDematerializeBlockObserver",
	"_OBJC_CLASS_$_CNObservableDoOnCompletionBlockObserver", "_OBJC_CLASS_$_CNObservableDoOnErrorBlockObserver",
	"_OBJC_CLASS_$_CNObservableDoOnNextBlockObserver", "_OBJC_CLASS_$_CNObservableDoOnTerminateBlockObserver",
	"_OBJC_CLASS_$_CNObservableEnumerateObjectsUsingBlockBlockObserver", "_OBJC_CLASS_$_CNObservableEvent",
	"_OBJC_CLASS_$_CNObservableFilterBlockObserver", "_OBJC_CLASS_$_CNObservableIgnoreElementsBlockObserver", "_OBJC_CLASS_$_CNObservableMapBlockObserver",
	"_OBJC_CLASS_$_CNObservableMaterializeBlockObserver", "_OBJC_CLASS_$_CNObservableOnErrorHandlerBlockObserver",
	"_OBJC_CLASS_$_CNObservableOperatorConcatenateResultObserver", "_OBJC_CLASS_$_CNObservableOperatorSwitchResultObserver",
	"_OBJC_CLASS_$_CNObservableOperatorSwitchResultSequenceObserver", "_OBJC_CLASS_$_CNObservableScanScannerBlockObserver",
	"_OBJC_CLASS_$_CNObservableSkipBlockObserver", "_OBJC_CLASS_$_CNObservableSkipLastBlockObserver", "_OBJC_CLASS_$_CNObservableTakeBlockObserver",
	"_OBJC_CLASS_$_CNObservableTakeLastBlockObserver", "_OBJC_CLASS_$_CNObservableThrottleFirstSchedulerBlockObserver",
	"_OBJC_CLASS_$_CNObservableTimeIntervalWtihSchedulerBlockObserver", "_OBJC_CLASS_$_CNObservableTimeoutAfterDelayBlockObserver",
	"_OBJC_CLASS_$_CNObservableToArrayBlockObserver", "_OBJC_CLASS_$_CNObservableWithErrorCancelationToken",
	"_OBJC_CLASS_$_CNObservableWithFutureCancelationToken", "_OBJC_CLASS_$_CNObservableWithResultCancelationToken",
	"_OBJC_CLASS_$_CNObserveOnCancelationToken", "_OBJC_CLASS_$_CNObserveOnInnerObserver", "_OBJC_CLASS_$_CNObservedCompletionResult",
	"_OBJC_CLASS_$_CNObservedFailureResult", "_OBJC_CLASS_$_CNObservedResult", "_OBJC_CLASS_$_CNObserver",
	"_OBJC_CLASS_$_CNOperationQueueSchedulerCancelationToken", "_OBJC_CLASS_$_CNOrderedDictionary", "_OBJC_CLASS_$_CNPair",
	"_OBJC_CLASS_$_CNPhoneNumberHelper", "_OBJC_CLASS_$_CNPostalAddressFormats", "_OBJC_CLASS_$_CNPostalAddressStreetEquivalance",
	"_OBJC_CLASS_$_CNPostalAddressStringTokenizer", "_OBJC_CLASS_$_CNProbabilityUtility", "_OBJC_CLASS_$_CNProbabilityUtilityTestDouble",
	"_OBJC_CLASS_$_CNProcessInfo", "_OBJC_CLASS_$_CNProcessSharedLock", "_OBJC_CLASS_$_CNPromise", "_OBJC_CLASS_$_CNPropertyListSerialization",
	"_OBJC_CLASS_$_CNPublishingSubject", "_OBJC_CLASS_$_CNQualityOfServiceSchedulerDecorator", "_OBJC_CLASS_$_CNQueue",
	"_OBJC_CLASS_$_CNQueueSchedulerCancelationToken", "_OBJC_CLASS_$_CNReaderWriterScheduler", "_OBJC_CLASS_$_CNRegulatoryLogger",
	"_OBJC_CLASS_$_CNRelativeTimestamped", "_OBJC_CLASS_$_CNReplaySubject", "_OBJC_CLASS_$_CNReplaySubjectCacheEntry", "_OBJC_CLASS_$_CNResult",
	"_OBJC_CLASS_$_CNRetry", "_OBJC_CLASS_$_CNRoundRobinScheduler", "_OBJC_CLASS_$_CNScheduler", "_OBJC_CLASS_$_CNSchedulerProvider",
	"_OBJC_CLASS_$_CNSimulatedCrashReporter", "_OBJC_CLASS_$_CNSocialProfileURLParser", "_OBJC_CLASS_$_CNStack", "_OBJC_CLASS_$_CNString",
	"_OBJC_CLASS_$_CNStringRangeFinder", "_OBJC_CLASS_$_CNStringTokenizer", "_OBJC_CLASS_$_CNSuspendableSchedulerDecorator",
	"_OBJC_CLASS_$_CNSwitchWithSchedulerProviderCancelationToken", "_OBJC_CLASS_$_CNSwitchWithSchedulerProviderOuterCancelationToken",
	"_OBJC_CLASS_$_CNSwitchWithSchedulerProviderSwitchedCancelationToken", "_OBJC_CLASS_$_CNTCCAppAuthorizationRecord", "_OBJC_CLASS_$_CNTCCFactory",
	"_OBJC_CLASS_$_CNTCCVersion1", "_OBJC_CLASS_$_CNTCCVersion2", "_OBJC_CLASS_$_CNTakeCancelationToken", "_OBJC_CLASS_$_CNTakeLastCancelationToken",
	"_OBJC_CLASS_$_CNTask", "_OBJC_CLASS_$_CNTestableObserver", "_OBJC_CLASS_$_CNTimeIntervalFormatter", "_OBJC_CLASS_$_CNTimeProfilingSchedulerDecorator",
	"_OBJC_CLASS_$_CNTimeProvider", "_OBJC_CLASS_$_CNTimeoutAfterDelayCancelationToken", "_OBJC_CLASS_$_CNTimestamped", "_OBJC_CLASS_$_CNTracedLog",
	"_OBJC_CLASS_$_CNTracedLogger", "_OBJC_CLASS_$_CNURL", "_OBJC_CLASS_$_CNURLSessionFactory", "_OBJC_CLASS_$_CNUUID", "_OBJC_CLASS_$_CNUnfairLock",
	"_OBJC_CLASS_$_CNUsageReporting", "_OBJC_CLASS_$_CNUserDefaults", "_OBJC_CLASS_$_CNVirtualFileManager", "_OBJC_CLASS_$_CNVirtualReaderWriterScheduler",
	"_OBJC_CLASS_$_CNVirtualScheduler", "_OBJC_CLASS_$_CNVirtualSchedulerJob", "_OBJC_CLASS_$_CNWatchdog", "_OBJC_CLASS_$_CNWeakArray",
	"_OBJC_CLASS_$_CNWeakProxy", "_OBJC_CLASS_$_CNWrappedDictionary", "_OBJC_CLASS_$_CNWrappingCancelableToken", "_OBJC_CLASS_$_CNXPC",
	"_OBJC_CLASS_$_CNXPCListenerDelegate", "_OBJC_CLASS_$_SynchronousQueueSchedulerCancelationToken", "_OBJC_CLASS_$__CNACAccountStaticProvider",
	"_OBJC_CLASS_$__CNACAccountStoreBasedProvider", "_OBJC_CLASS_$__CNAggregateTask", "_OBJC_CLASS_$__CNAmbObservable", "_OBJC_CLASS_$__CNAmbObserver",
	"_OBJC_CLASS_$__CNAssistedDataDetectorsHandleStringClassificationStrategy", "_OBJC_CLASS_$__CNBlockFutureImpl", "_OBJC_CLASS_$__CNBlockObservable",
	"_OBJC_CLASS_$__CNBlockObserver", "_OBJC_CLASS_$__CNBlockTask", "_OBJC_CLASS_$__CNBoundedQueueingStrategy", "_OBJC_CLASS_$__CNBufferedObserver",
	"_OBJC_CLASS_$__CNBufferingObservable", "_OBJC_CLASS_$__CNBufferingObservableBlockObserver", "_OBJC_CLASS_$__CNBufferingStrategy",
	"_OBJC_CLASS_$__CNCPPhoneNumberUtilitiesFacade", "_OBJC_CLASS_$__CNCacheFixedCapacityBoundingStrategy",
	"_OBJC_CLASS_$__CNCacheFixedTTLBoundingStrategy", "_OBJC_CLASS_$__CNCombineLatestObservable", "_OBJC_CLASS_$__CNCombineLatestObservableBlockObserver",
	"_OBJC_CLASS_$__CNCombineLatestObservableCancelationToken", "_OBJC_CLASS_$__CNCombinedBufferingStrategy", "_OBJC_CLASS_$__CNCompactMapEnumerator",
	"_OBJC_CLASS_$__CNConcatenatingObservable", "_OBJC_CLASS_$__CNConstantFutureImpl", "_OBJC_CLASS_$__CNDataDetectorsHandleStringClassificationStrategy",
	"_OBJC_CLASS_$__CNDataURLSessionTaskAdapter", "_OBJC_CLASS_$__CNDefaultQueueingStrategy", "_OBJC_CLASS_$__CNDistinctObservable",
	"_OBJC_CLASS_$__CNDistinctObservableBlockObserver", "_OBJC_CLASS_$__CNDistinctUntilChangedObservable",
	"_OBJC_CLASS_$__CNDistinctUntilChangedObservableBlockObserver", "_OBJC_CLASS_$__CNDistinctUntilChangedObservableCancelationToken",
	"_OBJC_CLASS_$__CNEmptyObservable", "_OBJC_CLASS_$__CNEmptyObservableCancelationToken", "_OBJC_CLASS_$__CNFailedFutureImpl",
	"_OBJC_CLASS_$__CNFlatMapEnumerator", "_OBJC_CLASS_$__CNFlatMapInnerSubscriptionContext", "_OBJC_CLASS_$__CNFlatMapObservable",
	"_OBJC_CLASS_$__CNFlatMapObservableBlockObserver", "_OBJC_CLASS_$__CNFlatMapSubscribeInnerObservableBlockObserver",
	"_OBJC_CLASS_$__CNFlatMapSubscriptionContext", "_OBJC_CLASS_$__CNFolderLocator", "_OBJC_CLASS_$__CNForkJoinObservable",
	"_OBJC_CLASS_$__CNForkJoinObservableBlockObserver", "_OBJC_CLASS_$__CNForkJoinProgressiveResultObservationStrategy",
	"_OBJC_CLASS_$__CNForkJoinWhenCompleteResultObservationStrategy", "_OBJC_CLASS_$__CNGeneratorObservable",
	"_OBJC_CLASS_$__CNGeneratorObservableCancelationToken", "_OBJC_CLASS_$__CNImmediateScheduler", "_OBJC_CLASS_$__CNInMemoryUserDefaults",
	"_OBJC_CLASS_$__CNInlineScheduler", "_OBJC_CLASS_$__CNJumpToMainQueueScheduler", "_OBJC_CLASS_$__CNJumpToMainRunLoopScheduler",
	"_OBJC_CLASS_$__CNKeyValueObserverHandler", "_OBJC_CLASS_$__CNLazyArrayActionOnNext", "_OBJC_CLASS_$__CNLazyArrayEnumeratorSource",
	"_OBJC_CLASS_$__CNLazyArrayFastEnumerationSource", "_OBJC_CLASS_$__CNLazyArrayGeneratorSource", "_OBJC_CLASS_$__CNLazyArrayOperator",
	"_OBJC_CLASS_$__CNLazyArrayOperatorCompactMap", "_OBJC_CLASS_$__CNLazyArrayOperatorDistinct", "_OBJC_CLASS_$__CNLazyArrayOperatorFilter",
	"_OBJC_CLASS_$__CNLazyArrayOperatorFlatMap", "_OBJC_CLASS_$__CNLazyArrayOperatorMap", "_OBJC_CLASS_$__CNLazyArrayOperatorSkip",
	"_OBJC_CLASS_$__CNLazyArrayOperatorSkipLast", "_OBJC_CLASS_$__CNLazyArrayOperatorTake", "_OBJC_CLASS_$__CNLazyArrayOperatorTakeLast",
	"_OBJC_CLASS_$__CNMainThreadScheduler", "_OBJC_CLASS_$__CNNeverObservable", "_OBJC_CLASS_$__CNOSTransactionInhibitor",
	"_OBJC_CLASS_$__CNObservableCompletionEvent", "_OBJC_CLASS_$__CNObservableEventBufferingStrategy",
	"_OBJC_CLASS_$__CNObservableEventDynamicQueueBufferingStrategy", "_OBJC_CLASS_$__CNObservableEventStaticArrayBufferingStrategy",
	"_OBJC_CLASS_$__CNObservableFailureEvent", "_OBJC_CLASS_$__CNObservableResultEvent", "_OBJC_CLASS_$__CNObservableSkipUntilInputObserver",
	"_OBJC_CLASS_$__CNObservableSkipUntilOperator", "_OBJC_CLASS_$__CNObservableSkipUntilSignalObserver",
	"_OBJC_CLASS_$__CNObservableTakeUntilInputObserver", "_OBJC_CLASS_$__CNObservableTakeUntilOperator",
	"_OBJC_CLASS_$__CNObservableTakeUntilSignalObserver", "_OBJC_CLASS_$__CNOffMainThreadScheduler", "_OBJC_CLASS_$__CNOnEmptyObservable",
	"_OBJC_CLASS_$__CNOnEmptyObservableBlockObserver", "_OBJC_CLASS_$__CNOnEmptyObservableCNCancelationToken", "_OBJC_CLASS_$__CNOperationQueueScheduler",
	"_OBJC_CLASS_$__CNPriorityQueueingStrategy", "_OBJC_CLASS_$__CNQueueScheduler", "_OBJC_CLASS_$__CNRegExHandleStringClassificationStrategy",
	"_OBJC_CLASS_$__CNRunningBoardInhibitor", "_OBJC_CLASS_$__CNSamplingObservable", "_OBJC_CLASS_$__CNSamplingObservableBlockObserver",
	"_OBJC_CLASS_$__CNScheduledObservable", "_OBJC_CLASS_$__CNSortsByPositionInAuxiliaryArray", "_OBJC_CLASS_$__CNSpatialBufferingStrategy",
	"_OBJC_CLASS_$__CNSuddenTerminationInhibitor", "_OBJC_CLASS_$__CNSynchronousQueueScheduler", "_OBJC_CLASS_$__CNTemporalBufferingStrategy",
	"_OBJC_CLASS_$__CNThrottledObservable", "_OBJC_CLASS_$__CNThrottledObservableBlockObserver", "_OBJC_CLASS_$__CNTimeProfilingTask",
	"_OBJC_CLASS_$__CNTimeProfilingTaskOSLogger", "_OBJC_CLASS_$__CNVirtualFile", "_OBJC_CLASS_$__GreenTeaPostalAddressLocalizer",
	"_OBJC_CLASS_$__StandardPostalAddressLocalizer", "_OBJC_CLASS_$__TtC18ContactsFoundation10BugCapture",
	"_OBJC_CLASS_$__TtC18ContactsFoundation13CNDataEncoder", "_OBJC_CLASS_$__TtC18ContactsFoundation15CNDataEncryptor",
	"_OBJC_CLASS_$__TtC18ContactsFoundation16CNKeychainFacade", "_OBJC_CLASS_$__TtC18ContactsFoundation16CNKeychainResult",
	"_OBJC_CLASS_$__TtC18ContactsFoundation26CNKeychainFacadeTestDouble", "_OBJC_METACLASS_$_CNACAccountProvider",
	"_OBJC_METACLASS_$_CNAbsoluteTimestamped", "_OBJC_METACLASS_$_CNApplicationProxy", "_OBJC_METACLASS_$_CNArchiver",
	"_OBJC_METACLASS_$_CNAsynchronousCacheEntry", "_OBJC_METACLASS_$_CNAsynchronousCacheEntryDelegateObservable", "_OBJC_METACLASS_$_CNAtomicToggle",
	"_OBJC_METACLASS_$_CNAtomicUnsignedIntegerGenerator", "_OBJC_METACLASS_$_CNAuditToken", "_OBJC_METACLASS_$_CNAuditTokenUtilities",
	"_OBJC_METACLASS_$_CNAuthorizationContext", "_OBJC_METACLASS_$_CNAuthorizationContextTestDouble", "_OBJC_METACLASS_$_CNBehaviorSubject",
	"_OBJC_METACLASS_$_CNBinarySemaphoreLock", "_OBJC_METACLASS_$_CNBlockCountingSchedulerDecorator", "_OBJC_METACLASS_$_CNBootSession",
	"_OBJC_METACLASS_$_CNBugCapture", "_OBJC_METACLASS_$_CNCFPreferencesPrimitiveUserDefaults", "_OBJC_METACLASS_$_CNCache",
	"_OBJC_METACLASS_$_CNCallStackRecordingSchedulerDecorator", "_OBJC_METACLASS_$_CNCancelationToken", "_OBJC_METACLASS_$_CNChildDelegateAccountsStore",
	"_OBJC_METACLASS_$_CNClientLoggingIdentifier", "_OBJC_METACLASS_$_CNCoalescingSchedulerDecorator", "_OBJC_METACLASS_$_CNCoalescingTimer",
	"_OBJC_METACLASS_$_CNCollation", "_OBJC_METACLASS_$_CNCollationHeaderSection", "_OBJC_METACLASS_$_CNCollationLanguage",
	"_OBJC_METACLASS_$_CNCollationSection", "_OBJC_METACLASS_$_CNConcatenateCancelationToken", "_OBJC_METACLASS_$_CNCoreDelegateInfo",
	"_OBJC_METACLASS_$_CNCoreMutableDelegateInfo", "_OBJC_METACLASS_$_CNCountdownLatch", "_OBJC_METACLASS_$_CNData", "_OBJC_METACLASS_$_CNDate",
	"_OBJC_METACLASS_$_CNDateComponentsFormatter", "_OBJC_METACLASS_$_CNDateHelper", "_OBJC_METACLASS_$_CNDebugHelper",
	"_OBJC_METACLASS_$_CNDelayCancelationToken", "_OBJC_METACLASS_$_CNDelaySubscriptionCancelationToken", "_OBJC_METACLASS_$_CNDelegateInfo",
	"_OBJC_METACLASS_$_CNDematerializeCancelationToken", "_OBJC_METACLASS_$_CNDescriptionBuilder", "_OBJC_METACLASS_$_CNDeviceFirstUnlock",
	"_OBJC_METACLASS_$_CNDeviceFirstUnlockFuture", "_OBJC_METACLASS_$_CNDictionaryPrimitiveUserDefaults", "_OBJC_METACLASS_$_CNDispatchSource",
	"_OBJC_METACLASS_$_CNDoNothingLock", "_OBJC_METACLASS_$_CNEither", "_OBJC_METACLASS_$_CNEmailAddressSanitizationTask",
	"_OBJC_METACLASS_$_CNEmailAddressScanner", "_OBJC_METACLASS_$_CNEmailAddressUtilities", "_OBJC_METACLASS_$_CNEncodedFetchResponse",
	"_OBJC_METACLASS_$_CNEncryptionHelper", "_OBJC_METACLASS_$_CNEntitlementVerifier", "_OBJC_METACLASS_$_CNEntitlementVerifierTestDouble",
	"_OBJC_METACLASS_$_CNEnumerateObjectsUsingBlockCancelationToken", "_OBJC_METACLASS_$_CNEnumerator", "_OBJC_METACLASS_$_CNEnvironment",
	"_OBJC_METACLASS_$_CNEnvironmentBase", "_OBJC_METACLASS_$_CNEnvironmentTestDouble", "_OBJC_METACLASS_$_CNEqualsBuilder",
	"_OBJC_METACLASS_$_CNFamilyCircle", "_OBJC_METACLASS_$_CNFamilyCircleAccountSource", "_OBJC_METACLASS_$_CNFamilyCircleConfigurationUpdateTask",
	"_OBJC_METACLASS_$_CNFamilyMember", "_OBJC_METACLASS_$_CNFeatureFlags", "_OBJC_METACLASS_$_CNFeatureFlagsTestDouble",
	"_OBJC_METACLASS_$_CNFileManager", "_OBJC_METACLASS_$_CNFileServices", "_OBJC_METACLASS_$_CNFileUtilities",
	"_OBJC_METACLASS_$_CNFlatMapSubscribeCancelationToken", "_OBJC_METACLASS_$_CNFlatMapSubscribeInnerObservableCancelationToken",
	"_OBJC_METACLASS_$_CNFoundationError", "_OBJC_METACLASS_$_CNFoundationSocialProfile", "_OBJC_METACLASS_$_CNFoundationUserDefaults",
	"_OBJC_METACLASS_$_CNFuture", "_OBJC_METACLASS_$_CNFutureCompletionBlocks", "_OBJC_METACLASS_$_CNFutureResult", "_OBJC_METACLASS_$_CNFutureTask",
	"_OBJC_METACLASS_$_CNHandleStringClassification", "_OBJC_METACLASS_$_CNHandleStringClassifier",
	"_OBJC_METACLASS_$_CNHandleStringsClassificationBuilder", "_OBJC_METACLASS_$_CNHashBuilder", "_OBJC_METACLASS_$_CNHeap",
	"_OBJC_METACLASS_$_CNHeapObject", "_OBJC_METACLASS_$_CNImageCropUtilities", "_OBJC_METACLASS_$_CNImmediateSchedulerCancelationToken",
	"_OBJC_METACLASS_$_CNInhibitingSchedulerDecorator", "_OBJC_METACLASS_$_CNInhibitor", "_OBJC_METACLASS_$_CNInlineSchedulerCancelationToken",
	"_OBJC_METACLASS_$_CNLaunchServices", "_OBJC_METACLASS_$_CNLaunchServicesLocalAdapter", "_OBJC_METACLASS_$_CNLazyArray",
	"_OBJC_METACLASS_$_CNLocalization", "_OBJC_METACLASS_$_CNLocalizationServices", "_OBJC_METACLASS_$_CNLocalizationServicesTestDouble",
	"_OBJC_METACLASS_$_CNLogging", "_OBJC_METACLASS_$_CNMainQueueSchedulerCancelationToken", "_OBJC_METACLASS_$_CNMainRunLoopSchedulerCancelationToken",
	"_OBJC_METACLASS_$_CNManagedAccountsCache", "_OBJC_METACLASS_$_CNManagedConfiguration", "_OBJC_METACLASS_$_CNManagedProfileConnection",
	"_OBJC_METACLASS_$_CNManualObservable", "_OBJC_METACLASS_$_CNMapObservable", "_OBJC_METACLASS_$_CNMobileKeyBag", "_OBJC_METACLASS_$_CNMultiDictionary",
	"_OBJC_METACLASS_$_CNMutableMultiDictionary", "_OBJC_METACLASS_$_CNMutableOrderedDictionary", "_OBJC_METACLASS_$_CNNameComponentsStringTokenizer",
	"_OBJC_METACLASS_$_CNNameStringTokenizer", "_OBJC_METACLASS_$_CNObjCClass", "_OBJC_METACLASS_$_CNObjCMethod", "_OBJC_METACLASS_$_CNObjCRuntimeAPI",
	"_OBJC_METACLASS_$_CNObservable", "_OBJC_METACLASS_$_CNObservableContractEnforcement", "_OBJC_METACLASS_$_CNObservableContractEnforcementPreferences",
	"_OBJC_METACLASS_$_CNObservableContractTerminationContext", "_OBJC_METACLASS_$_CNObservableDelaySchedulerBlockObserver",
	"_OBJC_METACLASS_$_CNObservableDematerializeBlockObserver", "_OBJC_METACLASS_$_CNObservableDoOnCompletionBlockObserver",
	"_OBJC_METACLASS_$_CNObservableDoOnErrorBlockObserver", "_OBJC_METACLASS_$_CNObservableDoOnNextBlockObserver",
	"_OBJC_METACLASS_$_CNObservableDoOnTerminateBlockObserver", "_OBJC_METACLASS_$_CNObservableEnumerateObjectsUsingBlockBlockObserver",
	"_OBJC_METACLASS_$_CNObservableEvent", "_OBJC_METACLASS_$_CNObservableFilterBlockObserver",
	"_OBJC_METACLASS_$_CNObservableIgnoreElementsBlockObserver", "_OBJC_METACLASS_$_CNObservableMapBlockObserver",
	"_OBJC_METACLASS_$_CNObservableMaterializeBlockObserver", "_OBJC_METACLASS_$_CNObservableOnErrorHandlerBlockObserver",
	"_OBJC_METACLASS_$_CNObservableOperatorConcatenateResultObserver", "_OBJC_METACLASS_$_CNObservableOperatorSwitchResultObserver",
	"_OBJC_METACLASS_$_CNObservableOperatorSwitchResultSequenceObserver", "_OBJC_METACLASS_$_CNObservableScanScannerBlockObserver",
	"_OBJC_METACLASS_$_CNObservableSkipBlockObserver", "_OBJC_METACLASS_$_CNObservableSkipLastBlockObserver",
	"_OBJC_METACLASS_$_CNObservableTakeBlockObserver", "_OBJC_METACLASS_$_CNObservableTakeLastBlockObserver",
	"_OBJC_METACLASS_$_CNObservableThrottleFirstSchedulerBlockObserver", "_OBJC_METACLASS_$_CNObservableTimeIntervalWtihSchedulerBlockObserver",
	"_OBJC_METACLASS_$_CNObservableTimeoutAfterDelayBlockObserver", "_OBJC_METACLASS_$_CNObservableToArrayBlockObserver",
	"_OBJC_METACLASS_$_CNObservableWithErrorCancelationToken", "_OBJC_METACLASS_$_CNObservableWithFutureCancelationToken",
	"_OBJC_METACLASS_$_CNObservableWithResultCancelationToken", "_OBJC_METACLASS_$_CNObserveOnCancelationToken",
	"_OBJC_METACLASS_$_CNObserveOnInnerObserver", "_OBJC_METACLASS_$_CNObservedCompletionResult", "_OBJC_METACLASS_$_CNObservedFailureResult",
	"_OBJC_METACLASS_$_CNObservedResult", "_OBJC_METACLASS_$_CNObserver", "_OBJC_METACLASS_$_CNOperationQueueSchedulerCancelationToken",
	"_OBJC_METACLASS_$_CNOrderedDictionary", "_OBJC_METACLASS_$_CNPair", "_OBJC_METACLASS_$_CNPhoneNumberHelper",
	"_OBJC_METACLASS_$_CNPostalAddressFormats", "_OBJC_METACLASS_$_CNPostalAddressStreetEquivalance", "_OBJC_METACLASS_$_CNPostalAddressStringTokenizer",
	"_OBJC_METACLASS_$_CNProbabilityUtility", "_OBJC_METACLASS_$_CNProbabilityUtilityTestDouble", "_OBJC_METACLASS_$_CNProcessInfo",
	"_OBJC_METACLASS_$_CNProcessSharedLock", "_OBJC_METACLASS_$_CNPromise", "_OBJC_METACLASS_$_CNPropertyListSerialization",
	"_OBJC_METACLASS_$_CNPublishingSubject", "_OBJC_METACLASS_$_CNQualityOfServiceSchedulerDecorator", "_OBJC_METACLASS_$_CNQueue",
	"_OBJC_METACLASS_$_CNQueueSchedulerCancelationToken", "_OBJC_METACLASS_$_CNReaderWriterScheduler", "_OBJC_METACLASS_$_CNRegulatoryLogger",
	"_OBJC_METACLASS_$_CNRelativeTimestamped", "_OBJC_METACLASS_$_CNReplaySubject", "_OBJC_METACLASS_$_CNReplaySubjectCacheEntry",
	"_OBJC_METACLASS_$_CNResult", "_OBJC_METACLASS_$_CNRetry", "_OBJC_METACLASS_$_CNRoundRobinScheduler", "_OBJC_METACLASS_$_CNScheduler",
	"_OBJC_METACLASS_$_CNSchedulerProvider", "_OBJC_METACLASS_$_CNSimulatedCrashReporter", "_OBJC_METACLASS_$_CNSocialProfileURLParser",
	"_OBJC_METACLASS_$_CNStack", "_OBJC_METACLASS_$_CNString", "_OBJC_METACLASS_$_CNStringRangeFinder", "_OBJC_METACLASS_$_CNStringTokenizer",
	"_OBJC_METACLASS_$_CNSuspendableSchedulerDecorator", "_OBJC_METACLASS_$_CNSwitchWithSchedulerProviderCancelationToken",
	"_OBJC_METACLASS_$_CNSwitchWithSchedulerProviderOuterCancelationToken", "_OBJC_METACLASS_$_CNSwitchWithSchedulerProviderSwitchedCancelationToken",
	"_OBJC_METACLASS_$_CNTCCAppAuthorizationRecord", "_OBJC_METACLASS_$_CNTCCFactory", "_OBJC_METACLASS_$_CNTCCVersion1",
	"_OBJC_METACLASS_$_CNTCCVersion2", "_OBJC_METACLASS_$_CNTakeCancelationToken", "_OBJC_METACLASS_$_CNTakeLastCancelationToken",
	"_OBJC_METACLASS_$_CNTask", "_OBJC_METACLASS_$_CNTestableObserver", "_OBJC_METACLASS_$_CNTimeIntervalFormatter",
	"_OBJC_METACLASS_$_CNTimeProfilingSchedulerDecorator", "_OBJC_METACLASS_$_CNTimeProvider", "_OBJC_METACLASS_$_CNTimeoutAfterDelayCancelationToken",
	"_OBJC_METACLASS_$_CNTimestamped", "_OBJC_METACLASS_$_CNTracedLog", "_OBJC_METACLASS_$_CNTracedLogger", "_OBJC_METACLASS_$_CNURL",
	"_OBJC_METACLASS_$_CNURLSessionFactory", "_OBJC_METACLASS_$_CNUUID", "_OBJC_METACLASS_$_CNUnfairLock", "_OBJC_METACLASS_$_CNUsageReporting",
	"_OBJC_METACLASS_$_CNUserDefaults", "_OBJC_METACLASS_$_CNVirtualFileManager", "_OBJC_METACLASS_$_CNVirtualReaderWriterScheduler",
	"_OBJC_METACLASS_$_CNVirtualScheduler", "_OBJC_METACLASS_$_CNVirtualSchedulerJob", "_OBJC_METACLASS_$_CNWatchdog", "_OBJC_METACLASS_$_CNWeakArray",
	"_OBJC_METACLASS_$_CNWeakProxy", "_OBJC_METACLASS_$_CNWrappedDictionary", "_OBJC_METACLASS_$_CNWrappingCancelableToken", "_OBJC_METACLASS_$_CNXPC",
	"_OBJC_METACLASS_$_CNXPCListenerDelegate", "_OBJC_METACLASS_$_SynchronousQueueSchedulerCancelationToken",
	"_OBJC_METACLASS_$__CNACAccountStaticProvider", "_OBJC_METACLASS_$__CNACAccountStoreBasedProvider", "_OBJC_METACLASS_$__CNAggregateTask",
	"_OBJC_METACLASS_$__CNAmbObservable", "_OBJC_METACLASS_$__CNAmbObserver",
	"_OBJC_METACLASS_$__CNAssistedDataDetectorsHandleStringClassificationStrategy", "_OBJC_METACLASS_$__CNBlockFutureImpl",
	"_OBJC_METACLASS_$__CNBlockObservable", "_OBJC_METACLASS_$__CNBlockObserver", "_OBJC_METACLASS_$__CNBlockTask",
	"_OBJC_METACLASS_$__CNBoundedQueueingStrategy", "_OBJC_METACLASS_$__CNBufferedObserver", "_OBJC_METACLASS_$__CNBufferingObservable",
	"_OBJC_METACLASS_$__CNBufferingObservableBlockObserver", "_OBJC_METACLASS_$__CNBufferingStrategy", "_OBJC_METACLASS_$__CNCPPhoneNumberUtilitiesFacade",
	"_OBJC_METACLASS_$__CNCacheFixedCapacityBoundingStrategy", "_OBJC_METACLASS_$__CNCacheFixedTTLBoundingStrategy",
	"_OBJC_METACLASS_$__CNCombineLatestObservable", "_OBJC_METACLASS_$__CNCombineLatestObservableBlockObserver",
	"_OBJC_METACLASS_$__CNCombineLatestObservableCancelationToken", "_OBJC_METACLASS_$__CNCombinedBufferingStrategy",
	"_OBJC_METACLASS_$__CNCompactMapEnumerator", "_OBJC_METACLASS_$__CNConcatenatingObservable", "_OBJC_METACLASS_$__CNConstantFutureImpl",
	"_OBJC_METACLASS_$__CNDataDetectorsHandleStringClassificationStrategy", "_OBJC_METACLASS_$__CNDataURLSessionTaskAdapter",
	"_OBJC_METACLASS_$__CNDefaultQueueingStrategy", "_OBJC_METACLASS_$__CNDistinctObservable", "_OBJC_METACLASS_$__CNDistinctObservableBlockObserver",
	"_OBJC_METACLASS_$__CNDistinctUntilChangedObservable", "_OBJC_METACLASS_$__CNDistinctUntilChangedObservableBlockObserver",
	"_OBJC_METACLASS_$__CNDistinctUntilChangedObservableCancelationToken", "_OBJC_METACLASS_$__CNEmptyObservable",
	"_OBJC_METACLASS_$__CNEmptyObservableCancelationToken", "_OBJC_METACLASS_$__CNFailedFutureImpl", "_OBJC_METACLASS_$__CNFlatMapEnumerator",
	"_OBJC_METACLASS_$__CNFlatMapInnerSubscriptionContext", "_OBJC_METACLASS_$__CNFlatMapObservable",
	"_OBJC_METACLASS_$__CNFlatMapObservableBlockObserver", "_OBJC_METACLASS_$__CNFlatMapSubscribeInnerObservableBlockObserver",
	"_OBJC_METACLASS_$__CNFlatMapSubscriptionContext", "_OBJC_METACLASS_$__CNFolderLocator", "_OBJC_METACLASS_$__CNForkJoinObservable",
	"_OBJC_METACLASS_$__CNForkJoinObservableBlockObserver", "_OBJC_METACLASS_$__CNForkJoinProgressiveResultObservationStrategy",
	"_OBJC_METACLASS_$__CNForkJoinWhenCompleteResultObservationStrategy", "_OBJC_METACLASS_$__CNGeneratorObservable",
	"_OBJC_METACLASS_$__CNGeneratorObservableCancelationToken", "_OBJC_METACLASS_$__CNImmediateScheduler", "_OBJC_METACLASS_$__CNInMemoryUserDefaults",
	"_OBJC_METACLASS_$__CNInlineScheduler", "_OBJC_METACLASS_$__CNJumpToMainQueueScheduler", "_OBJC_METACLASS_$__CNJumpToMainRunLoopScheduler",
	"_OBJC_METACLASS_$__CNKeyValueObserverHandler", "_OBJC_METACLASS_$__CNLazyArrayActionOnNext", "_OBJC_METACLASS_$__CNLazyArrayEnumeratorSource",
	"_OBJC_METACLASS_$__CNLazyArrayFastEnumerationSource", "_OBJC_METACLASS_$__CNLazyArrayGeneratorSource", "_OBJC_METACLASS_$__CNLazyArrayOperator",
	"_OBJC_METACLASS_$__CNLazyArrayOperatorCompactMap", "_OBJC_METACLASS_$__CNLazyArrayOperatorDistinct", "_OBJC_METACLASS_$__CNLazyArrayOperatorFilter",
	"_OBJC_METACLASS_$__CNLazyArrayOperatorFlatMap", "_OBJC_METACLASS_$__CNLazyArrayOperatorMap", "_OBJC_METACLASS_$__CNLazyArrayOperatorSkip",
	"_OBJC_METACLASS_$__CNLazyArrayOperatorSkipLast", "_OBJC_METACLASS_$__CNLazyArrayOperatorTake", "_OBJC_METACLASS_$__CNLazyArrayOperatorTakeLast",
	"_OBJC_METACLASS_$__CNMainThreadScheduler", "_OBJC_METACLASS_$__CNNeverObservable", "_OBJC_METACLASS_$__CNOSTransactionInhibitor",
	"_OBJC_METACLASS_$__CNObservableCompletionEvent", "_OBJC_METACLASS_$__CNObservableEventBufferingStrategy",
	"_OBJC_METACLASS_$__CNObservableEventDynamicQueueBufferingStrategy", "_OBJC_METACLASS_$__CNObservableEventStaticArrayBufferingStrategy",
	"_OBJC_METACLASS_$__CNObservableFailureEvent", "_OBJC_METACLASS_$__CNObservableResultEvent", "_OBJC_METACLASS_$__CNObservableSkipUntilInputObserver",
	"_OBJC_METACLASS_$__CNObservableSkipUntilOperator", "_OBJC_METACLASS_$__CNObservableSkipUntilSignalObserver",
	"_OBJC_METACLASS_$__CNObservableTakeUntilInputObserver", "_OBJC_METACLASS_$__CNObservableTakeUntilOperator",
	"_OBJC_METACLASS_$__CNObservableTakeUntilSignalObserver", "_OBJC_METACLASS_$__CNOffMainThreadScheduler", "_OBJC_METACLASS_$__CNOnEmptyObservable",
	"_OBJC_METACLASS_$__CNOnEmptyObservableBlockObserver", "_OBJC_METACLASS_$__CNOnEmptyObservableCNCancelationToken",
	"_OBJC_METACLASS_$__CNOperationQueueScheduler", "_OBJC_METACLASS_$__CNPriorityQueueingStrategy", "_OBJC_METACLASS_$__CNQueueScheduler",
	"_OBJC_METACLASS_$__CNRegExHandleStringClassificationStrategy", "_OBJC_METACLASS_$__CNRunningBoardInhibitor",
	"_OBJC_METACLASS_$__CNSamplingObservable", "_OBJC_METACLASS_$__CNSamplingObservableBlockObserver", "_OBJC_METACLASS_$__CNScheduledObservable",
	"_OBJC_METACLASS_$__CNSortsByPositionInAuxiliaryArray", "_OBJC_METACLASS_$__CNSpatialBufferingStrategy",
	"_OBJC_METACLASS_$__CNSuddenTerminationInhibitor", "_OBJC_METACLASS_$__CNSynchronousQueueScheduler", "_OBJC_METACLASS_$__CNTemporalBufferingStrategy",
	"_OBJC_METACLASS_$__CNThrottledObservable", "_OBJC_METACLASS_$__CNThrottledObservableBlockObserver", "_OBJC_METACLASS_$__CNTimeProfilingTask",
	"_OBJC_METACLASS_$__CNTimeProfilingTaskOSLogger", "_OBJC_METACLASS_$__CNVirtualFile", "_OBJC_METACLASS_$__GreenTeaPostalAddressLocalizer",
	"_OBJC_METACLASS_$__StandardPostalAddressLocalizer", "_OBJC_METACLASS_$__TtC18ContactsFoundation10BugCapture",
	"_OBJC_METACLASS_$__TtC18ContactsFoundation13CNDataEncoder", "_OBJC_METACLASS_$__TtC18ContactsFoundation15CNDataEncryptor",
	"_OBJC_METACLASS_$__TtC18ContactsFoundation16CNKeychainFacade", "_OBJC_METACLASS_$__TtC18ContactsFoundation16CNKeychainResult",
	"_OBJC_METACLASS_$__TtC18ContactsFoundation26CNKeychainFacadeTestDouble", "__CNAggregateObjectTestFromArray", "__CNToStringFromTypeAndValue",
	"___CNDateComponentCalendarIdentifier", "___CNDateComponentDay", "___CNDateComponentEra", "___CNDateComponentMonth", "___CNDateComponentYear",
	"___CNIsLeapMonthKey", "_cn_fprintf", "_cn_objectResultWithObjectLock", "_cn_objectResultWithPropertyLock", "_cn_printf", "_cn_runWithObjectLock",
	"_cn_runWithPropertyLock", "_cn_sprintf", "_cn_vfprintf", "_cn_vprintf", "_kCNACAccountPropertyAppleAccountAppleID",
	"_kCNACAccountPropertyAppleAccountAppleIDAliases", "_kCNACAccountPropertyPrimaryAccount", "_kDAAccountPrincipalPath", "_kDACardDAVAccountAltDSID",
	"_kDACardDAVAccountAppleID", "_kDACardDAVAccountDSID", "_kRetryEDEADLKBackoff", "_kRetryEDEADMax",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"ABImageDirectoryPathComponent", "Images"}, {"ABMetadataDirectoryPathComponent", "Metadata"}, {"ABSourcesDirectoryPathComponent", "Sources"},
	{"CNApplicationProxyActivityTypesKey", "activityTypes"}, {"CNApplicationProxyApplicationIdentifierKey", "applicationIdentifier"},
	{"CNApplicationProxyLocalizedNameKey", "localizedName"}, {"CNApplicationProxyTeamIdentifierKey", "teamIdentifier"},
	{"CNBootSessionInvalidUUID", "ERROR-FETCHING-BOOT-UUID"}, {"CNContactsFoundationErrorDomain", "CNContactsFoundationErrorDomain"},
	{"CNContactsFoundationUnderlyingExceptionKey", "com.apple.contacts.underlying-exception"}, {"CNDatabaseDirectoryKey", "kABDatabaseDirectory"},
	{"CNDefaultsCountryCodeKey", "ABDefaultAddressCountryCode"}, {"CNDefaultsDebugDescriptionObfuscation", "CNDefaultsDebugDescriptionObfuscation"},
	{"CNDefaultsFilteredAccountsAndContainersKey", "CNDefaultsFilteredAccountsAndContainersKey"},
	{"CNDefaultsNewContactNameOrderKey", "ABNewContactNameDisplay"}, {"CNDefaultsSortingFormatKey", "ABNameSortingFormat"},
	{"CNDowntimeWhitelistAllowed", "true"}, {"CNDowntimeWhitelistDisallowed", "false"}, {"CNEmptyRangeDescription", "\xe2\x88\x85"},
	{"CNEncryptionKeyPronounsLabel", "com.apple.contacts.keys.pronouns"}, {"CNEntitlementNameAvatarStoreAccess", "com.apple.private.avatar.store"},
	{"CNEntitlementNameContactsDatabaseForceOOP", "com.apple.Contacts.database-deny"},
	{"CNEntitlementNameContactsDatabaseInProcess", "com.apple.Contacts.database-allow"},
	{"CNEntitlementNameContactsFrameworkSPI", "com.apple.private.contacts"},
	{"CNEntitlementNameContactsInternalPrivateAccessDonor", "com.apple.private.contacts.internal.private-access-donor"},
	{"CNEntitlementNameContactsNoteAccess", "com.apple.developer.contacts.notes"},
	{"CNEntitlementNameContactsServiceProxyConfigurable", "com.apple.contacts.internal.configurableServiceProxy"},
	{"CNEntitlementNameContactsUIFrameworkSPI", "com.apple.private.contactsui"},
	{"CNEntitlementNameCoreDataDatabaseInProcess", "com.apple.private.contacts.disable-remote-database-access"},
	{"CNEntitlementNameCoreDuetAccess", "com.apple.coreduetd.allow"},
	{"CNEntitlementNameDisableRemoteDatabaseAccess", "com.apple.private.contacts.disable-remote-database-access"},
	{"CNEntitlementNameFindMyLocateFriendshipService", "com.apple.findmy.findmylocate.friendshipservice"},
	{"CNEntitlementNameGeminiInProcess", "com.apple.private.contactsui.channel-in-process-override"},
	{"CNEntitlementNameLaunchServicesAccess", "com.apple.private.coreservices.canmaplsdatabase"},
	{"CNEntitlementNameSettingsPrivateAccessReset", "com.apple.settings.private-access-reset"},
	{"CNEntitlementNameTCCAllow", "com.apple.private.tcc.allow"},
	{"CNEntitlementNameTCCAllowOrRegionalPrompt", "com.apple.private.tcc.allow-or-regional-prompt"},
	{"CNEntitlementNameTCCAllowOrRegionalPromptOverridable", "com.apple.private.tcc.allow-or-regional-prompt.overridable"},
	{"CNEntitlementNameTCCAllowOverridable", "com.apple.private.tcc.allow.overridable"},
	{"CNEntitlementNameTCCCoupledProcess", "com.apple.private.attribution.implicitly-assumed-identity"},
	{"CNEntitlementNameTCCKillProcessOnAuthChange", "com.apple.private.tcc.kill-on-assumed-identity-authorization-change"},
	{"CNEntitlementNameTCCUncoupledProcess", "com.apple.private.attribution.explicitly-assumed-identities"}, {"CNFAAgeKey", "member-age"},
	{"CNFAAltDSIDKey", "member-altDSID"}, {"CNFAAppleIdKey", "member-apple-id"}, {"CNFADSIDKey", "member-dsid"}, {"CNFAFirstNameKey", "member-first-name"},
	{"CNFAHasAskToBuyEnabledKey", "is-ask-to-buy-enabled"}, {"CNFAHasLinkedITunesAccountKey", "is-itunes-linked"},
	{"CNFAHasParentalControlsEnabledKey", "is-parental-controls-enabled"}, {"CNFAHashedDSIDKey", "member-dsid-hash"},
	{"CNFAITunesAccountDSIDKey", "linked-itunes-account-dsid"}, {"CNFAITunesAccountUsernameKey", "linked-itunes-account-appleid"},
	{"CNFAInviteEmailKey", "member-invite-email"}, {"CNFAIsChildAccountKey", "member-is-child-account"}, {"CNFAIsMeKey", "is-me"},
	{"CNFAIsOrganizerKey", "member-is-organizer"}, {"CNFAIsParentKey", "member-is-parent-account"}, {"CNFAJoinedDateKey", "member-join-date-epoch"},
	{"CNFALastNameKey", "member-last-name"}, {"CNFAMemberTypeAdult", "ADULT"}, {"CNFAMemberTypeChild", "CHILD"},
	{"CNFAMemberTypeDisplayStringKey", "member-display-label"}, {"CNFAMemberTypeStringKey", "member-type"}, {"CNFAMemberTypeTeen", "TEEN"},
	{"CNFAMemberTypeUnknown", "UNKNOWN"}, {"CNFAStatusStringKey", "member-status"}, {"CNNotFoundRangeDescription", "\xe2\x88\x84"},
	{"CNObserverProtocolExceptionErrorKey", "error"}, {"CNObserverProtocolExceptionNullMarker", "(null)"},
	{"CNObserverProtocolExceptionResultKey", "result"}, {"CNObserverProtocolExceptionStateKey", "state"}, {"CNPathComponentAddressBook", "AddressBook"},
	{"CNPathComponentAddressBookFilename", "AddressBook-v22.abcddb"}, {"CNPathComponentApplicationSupport", "Application Support"},
	{"CNPathComponentCardDAV", "CardDAV"}, {"CNPathComponentContacts", "Contacts"}, {"CNPathComponentLogs", "Logs"}, {"CNPathComponentSources", "Sources"},
	{"CNPostalAddressFormatsLocalizableCountryNameKey", "COUNTRY"}, {"CNPostalAddressFormatsLocalizablePhoneticCountryNameKey", "PHONETIC_COUNTRY"},
	{"CNPostalAddressStringTokenCity", "city"}, {"CNPostalAddressStringTokenCountry", "country"},
	{"CNPostalAddressStringTokenISOCountryCode", "ISOCountryCode"}, {"CNPostalAddressStringTokenPostalCode", "postalCode"},
	{"CNPostalAddressStringTokenState", "state"}, {"CNPostalAddressStringTokenStreetAddress", "street"},
	{"CNPostalAddressStringTokenSubAdministrativeArea", "subAdministrativeArea"}, {"CNPostalAddressStringTokenSublocality", "subLocality"},
	{"CNSenderProcessIDKey", "ABSenderProcessID"}, {"CNSenderProcessNameKey", "ABSenderProcessName"}, {"CNSocialProfileServiceFacebook", "Facebook"},
	{"CNSocialProfileServiceFlickr", "Flickr"}, {"CNSocialProfileServiceLinkedIn", "LinkedIn"}, {"CNSocialProfileServiceMySpace", "MySpace"},
	{"CNSocialProfileServiceSinaWeibo", "SinaWeibo"}, {"CNSocialProfileServiceSkype", "Skype"}, {"CNSocialProfileServiceTencentWeibo", "TencentWeibo"},
	{"CNSocialProfileServiceTwitter", "Twitter"}, {"CNSocialProfileServiceYelp", "Yelp"}, {"CNSocialProfileSyntheticURIScheme", "x-apple"},
	{"CNSwizzleNilResultsDefaultsKey", "CNSwizzleNilResults"}, {"CNThrowOnProtocolViolationsDefaultsKey", "CNThrowOnProtocolViolations"},
	{"CNTimestampedTimestampKey", "timestamp"}, {"CNTimestampedValueKey", "value"}, {"CNUserUIDKey", "kABUserUID"},
	{"CNWatchdogEventSuggestionsTimeout", "suggestions-timeout"}, {"__CNDateComponentCalendarIdentifier", "calendarIdentifier"},
	{"__CNDateComponentDay", "day"}, {"__CNDateComponentEra", "era"}, {"__CNDateComponentMonth", "month"}, {"__CNDateComponentYear", "year"},
	{"__CNIsLeapMonthKey", "isLeapMonth"}, {"kCNACAccountPropertyAppleAccountAppleID", "appleId"},
	{"kCNACAccountPropertyAppleAccountAppleIDAliases", "appleIDAliases"}, {"kCNACAccountPropertyPrimaryAccount", "primaryAccount"},
	{"kDAAccountPrincipalPath", "DAAccountPrincipalPath"}, {"kDACardDAVAccountAltDSID", "DACardDAVAccountAltDSID"},
	{"kDACardDAVAccountAppleID", "DACardDAVAccountAppleID"}, {"kDACardDAVAccountDSID", "DACardDAVAccountDSID"},
};

static const char *const kFunctions[] = {
	"CNAggregateComparator", "CNAggregateObjectTest", "CNComparatorForSortingByAuxiliaryValues", "CNContactsFoundationBundle", "CNCopyUserLanguage",
	"CNCreateCollatorWithPreferredLocale", "CNCreateSortKey", "CNDebugLog", "CNDispatchSemaphoreWait", "CNFullMethodName",
	"CNFutureThrowProtocolExceptionWithReason", "CNGetICUCollatorVersions", "CNGetICUVersion", "CNIntFromUVersionInfo", "CNIsArabicString",
	"CNIsChineseJapaneseKoreanString", "CNIsChineseString", "CNLogicalNot", "CNMakeErrorHelper", "CNNameDelimiterForString", "CNObservableAllObjects",
	"CNObservableSubscribeOn", "CNObservableWithBlock", "CNObserverCancelableCompletionHandler", "CNObserverCompletionHandler",
	"CNObserverThrowProtocolExceptionWithReason", "CNPromiseBoolErrorCompletionHandler", "CNPromiseCompletionHandler",
	"CNPromiseCompletionHandlerWithDefaultValue", "CNPromiseErrorOnlyCompletionHandler", "CNRangeDividedIntoBalancedStridesOfLength",
	"CNRangeDividedIntoStridesOfLength", "CNReleaseCollator", "CNResultWithAutoreleasePool", "CNResultWithLock", "CNResultWithLocks", "CNRunWithLock",
	"CNRunWithLockCatching", "CNRunWithLocks", "CNRunWithQueueName", "CNSocialProfileEquivalentValues", "CNSocialProfileIsStandardServiceName",
	"CNSocialProfileServiceUsernameURLTemplate", "CNSocialProfileStandardServices", "CNSocialProfileURLForUserIdentifier",
	"CNSocialProfileURLForUsername", "CNSortKeyStringForString", "CNStringContainsChineseJapaneseKoreanCharacters", "CNStringContainsEmojiCharacters",
	"CNStringContainsKoreanCharacters", "CNStringContainsNonLatinCharacters", "CNSubstringRangesContainingEmojiInString",
	"CNSuspendableSchedulerConditionToString", "CNUserInfoWithMyProcessInfo", "CopyViaSecureCoding", "CopyViaSecureCodingWithAllowedClasses",
	"CopyViaXPCCoding", "CopyViaXPCCodingWithAllowedClasses", "_CNAggregateObjectTestFromArray", "_CNToStringFromTypeAndValue", "cn_fprintf",
	"cn_objectResultWithPropertyLock", "cn_printf", "cn_runWithObjectLock", "cn_runWithPropertyLock", "cn_sprintf", "cn_vfprintf", "cn_vprintf",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 336,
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
	{"CNAbsoluteTimestamped", "CNTimestamped"},
	{"CNAsynchronousCacheEntryDelegateObservable", "CNObservable"},
	{"CNBehaviorSubject", "CNObservable"},
	{"CNCollationHeaderSection", "CNCollationSection"},
	{"CNConcatenateCancelationToken", "CNCancelationToken"},
	{"CNCoreMutableDelegateInfo", "CNCoreDelegateInfo"},
	{"CNDateComponentsFormatter", "NSFormatter"},
	{"CNDelayCancelationToken", "CNCancelationToken"},
	{"CNDelaySubscriptionCancelationToken", "CNCancelationToken"},
	{"CNDelegateInfo", "CNCoreDelegateInfo"},
	{"CNDematerializeCancelationToken", "CNCancelationToken"},
	{"CNEmailAddressSanitizationTask", "CNTask"},
	{"CNEnumerateObjectsUsingBlockCancelationToken", "CNCancelationToken"},
	{"CNEnvironment", "CNEnvironmentBase"},
	{"CNEnvironmentTestDouble", "CNEnvironment"},
	{"CNFamilyCircleConfigurationUpdateTask", "CNTask"},
	{"CNFlatMapSubscribeCancelationToken", "CNCancelationToken"},
	{"CNFlatMapSubscribeInnerObservableCancelationToken", "CNCancelationToken"},
	{"CNImmediateSchedulerCancelationToken", "CNCancelationToken"},
	{"CNInlineSchedulerCancelationToken", "CNCancelationToken"},
	{"CNMainQueueSchedulerCancelationToken", "CNCancelationToken"},
	{"CNMainRunLoopSchedulerCancelationToken", "CNCancelationToken"},
	{"CNManualObservable", "CNPublishingSubject"},
	{"CNMapObservable", "_CNBlockObservable"},
	{"CNMutableMultiDictionary", "CNMultiDictionary"},
	{"CNMutableOrderedDictionary", "CNOrderedDictionary"},
	{"CNObservableDelaySchedulerBlockObserver", "_CNBlockObserver"},
	{"CNObservableDematerializeBlockObserver", "_CNBlockObserver"},
	{"CNObservableDoOnCompletionBlockObserver", "_CNBlockObserver"},
	{"CNObservableDoOnErrorBlockObserver", "_CNBlockObserver"},
	{"CNObservableDoOnNextBlockObserver", "_CNBlockObserver"},
	{"CNObservableDoOnTerminateBlockObserver", "_CNBlockObserver"},
	{"CNObservableEnumerateObjectsUsingBlockBlockObserver", "_CNBlockObserver"},
	{"CNObservableFilterBlockObserver", "_CNBlockObserver"},
	{"CNObservableIgnoreElementsBlockObserver", "_CNBlockObserver"},
	{"CNObservableMapBlockObserver", "_CNBlockObserver"},
	{"CNObservableMaterializeBlockObserver", "_CNBlockObserver"},
	{"CNObservableOnErrorHandlerBlockObserver", "_CNBlockObserver"},
	{"CNObservableOperatorConcatenateResultObserver", "_CNBlockObserver"},
	{"CNObservableOperatorSwitchResultObserver", "_CNBlockObserver"},
	{"CNObservableOperatorSwitchResultSequenceObserver", "_CNBlockObserver"},
	{"CNObservableScanScannerBlockObserver", "_CNBlockObserver"},
	{"CNObservableSkipBlockObserver", "_CNBlockObserver"},
	{"CNObservableSkipLastBlockObserver", "_CNBlockObserver"},
	{"CNObservableTakeBlockObserver", "_CNBlockObserver"},
	{"CNObservableTakeLastBlockObserver", "_CNBlockObserver"},
	{"CNObservableThrottleFirstSchedulerBlockObserver", "_CNBlockObserver"},
	{"CNObservableTimeIntervalWtihSchedulerBlockObserver", "_CNBlockObserver"},
	{"CNObservableTimeoutAfterDelayBlockObserver", "_CNBlockObserver"},
	{"CNObservableToArrayBlockObserver", "_CNBlockObserver"},
	{"CNObservableWithErrorCancelationToken", "CNCancelationToken"},
	{"CNObservableWithFutureCancelationToken", "CNCancelationToken"},
	{"CNObservableWithResultCancelationToken", "CNCancelationToken"},
	{"CNObserveOnCancelationToken", "CNCancelationToken"},
	{"CNObserveOnInnerObserver", "_CNBlockObserver"},
	{"CNObservedCompletionResult", "CNObservedResult"},
	{"CNObservedFailureResult", "CNObservedResult"},
	{"CNOperationQueueSchedulerCancelationToken", "CNCancelationToken"},
	{"CNPublishingSubject", "CNObservable"},
	{"CNQueueSchedulerCancelationToken", "CNCancelationToken"},
	{"CNRelativeTimestamped", "CNTimestamped"},
	{"CNReplaySubject", "CNObservable"},
	{"CNSwitchWithSchedulerProviderCancelationToken", "CNCancelationToken"},
	{"CNSwitchWithSchedulerProviderOuterCancelationToken", "CNCancelationToken"},
	{"CNSwitchWithSchedulerProviderSwitchedCancelationToken", "CNCancelationToken"},
	{"CNTakeCancelationToken", "CNCancelationToken"},
	{"CNTakeLastCancelationToken", "CNCancelationToken"},
	{"CNTimeIntervalFormatter", "NSFormatter"},
	{"CNTimeoutAfterDelayCancelationToken", "CNCancelationToken"},
	{"CNWeakProxy", "NSProxy"},
	{"CNWrappedDictionary", "NSDictionary"},
	{"CNWrappingCancelableToken", "CNCancelationToken"},
	{"SynchronousQueueSchedulerCancelationToken", "CNCancelationToken"},
	{"_CNACAccountStaticProvider", "CNACAccountProvider"},
	{"_CNACAccountStoreBasedProvider", "CNACAccountProvider"},
	{"_CNAggregateTask", "CNTask"},
	{"_CNAmbObservable", "CNObservable"},
	{"_CNBlockObservable", "CNObservable"},
	{"_CNBlockTask", "CNTask"},
	{"_CNBufferingObservable", "CNObservable"},
	{"_CNBufferingObservableBlockObserver", "_CNBlockObserver"},
	{"_CNCombineLatestObservable", "CNObservable"},
	{"_CNCombineLatestObservableBlockObserver", "_CNBlockObserver"},
	{"_CNCombineLatestObservableCancelationToken", "CNCancelationToken"},
	{"_CNCompactMapEnumerator", "NSEnumerator"},
	{"_CNConcatenatingObservable", "CNObservable"},
	{"_CNDistinctObservable", "CNObservable"},
	{"_CNDistinctObservableBlockObserver", "_CNBlockObserver"},
	{"_CNDistinctUntilChangedObservable", "CNObservable"},
	{"_CNDistinctUntilChangedObservableBlockObserver", "_CNBlockObserver"},
	{"_CNDistinctUntilChangedObservableCancelationToken", "CNCancelationToken"},
	{"_CNEmptyObservable", "CNObservable"},
	{"_CNEmptyObservableCancelationToken", "CNCancelationToken"},
	{"_CNFlatMapEnumerator", "NSEnumerator"},
	{"_CNFlatMapObservable", "CNObservable"},
	{"_CNFlatMapObservableBlockObserver", "_CNBlockObserver"},
	{"_CNFlatMapSubscribeInnerObservableBlockObserver", "_CNBlockObserver"},
	{"_CNForkJoinObservable", "CNObservable"},
	{"_CNForkJoinObservableBlockObserver", "_CNBlockObserver"},
	{"_CNGeneratorObservable", "CNObservable"},
	{"_CNGeneratorObservableCancelationToken", "CNCancelationToken"},
	{"_CNInMemoryUserDefaults", "CNUserDefaults"},
	{"_CNLazyArrayActionOnNext", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorCompactMap", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorDistinct", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorFilter", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorFlatMap", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorMap", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorSkip", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorSkipLast", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorTake", "_CNLazyArrayOperator"},
	{"_CNLazyArrayOperatorTakeLast", "_CNLazyArrayOperator"},
	{"_CNNeverObservable", "CNObservable"},
	{"_CNOSTransactionInhibitor", "CNInhibitor"},
	{"_CNObservableCompletionEvent", "CNObservableEvent"},
	{"_CNObservableEventDynamicQueueBufferingStrategy", "_CNObservableEventBufferingStrategy"},
	{"_CNObservableEventStaticArrayBufferingStrategy", "_CNObservableEventBufferingStrategy"},
	{"_CNObservableFailureEvent", "CNObservableEvent"},
	{"_CNObservableResultEvent", "CNObservableEvent"},
	{"_CNObservableSkipUntilOperator", "CNObservable"},
	{"_CNObservableTakeUntilOperator", "CNObservable"},
	{"_CNOnEmptyObservable", "CNObservable"},
	{"_CNOnEmptyObservableBlockObserver", "_CNBlockObserver"},
	{"_CNOnEmptyObservableCNCancelationToken", "CNCancelationToken"},
	{"_CNRunningBoardInhibitor", "CNInhibitor"},
	{"_CNSamplingObservable", "CNObservable"},
	{"_CNSamplingObservableBlockObserver", "_CNBlockObserver"},
	{"_CNScheduledObservable", "CNObservable"},
	{"_CNSuddenTerminationInhibitor", "CNInhibitor"},
	{"_CNThrottledObservable", "CNObservable"},
	{"_CNThrottledObservableBlockObserver", "_CNBlockObserver"},
	{"_CNTimeProfilingTask", "CNTask"},
};

static int check_implemented(void)
{
	int f = 0;
	id null = [NSNull null], abc = @"abc";
#define WANT(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL %s\n", #__VA_ARGS__); ++f; } } while (0)
	WANT(!CNIsNull(nil) && CNIsNull(null) && !CNIsNull(@"") && !CNIsNull(@[]));
	WANT(CNIsNotNull(nil) && !CNIsNotNull(null) && CNIsNotNull(@"") && CNIsNotNull(@[]));
	WANT(CNIsStringEmpty(nil) && CNIsStringEmpty(@"") && !CNIsStringEmpty(@" ") && !CNIsStringEmpty(abc));
	WANT(!CNIsStringNonempty(nil) && !CNIsStringNonempty(@"") && CNIsStringNonempty(@" ") && CNIsStringNonempty(abc));
	WANT(CNIsArrayEmpty(nil) && CNIsArrayEmpty(@[]) && !CNIsArrayEmpty(@[abc]));
	WANT(!CNIsArrayNonEmpty(nil) && !CNIsArrayNonEmpty(@[]) && CNIsArrayNonEmpty(@[abc]));
	WANT(CNIsDictionaryEmpty(nil) && CNIsDictionaryEmpty(@{}) && !CNIsDictionaryEmpty(@{abc: abc}));
	WANT(CNIsDataEmpty(nil) && CNIsDataEmpty([NSData data]) && !CNIsDataEmpty([abc dataUsingEncoding:NSUTF8StringEncoding]));
	WANT(CNIsSetEmpty(nil) && CNIsSetEmpty([NSSet set]) && !CNIsSetEmpty([NSSet setWithObject:abc]));
	WANT(CNIsIndexSetEmpty(nil) && CNIsIndexSetEmpty([NSIndexSet indexSet]) && !CNIsIndexSetEmpty([NSIndexSet indexSetWithIndex:1]));
	WANT(CNIdentity(nil) == nil && CNIdentity(null) == null && CNIdentity(abc) == abc);
	WANT(CNNilToNull(nil) == null && CNNilToNull(null) == null && CNNilToNull(abc) == abc);
	WANT(CNNullToNil(nil) == nil && CNNullToNil(null) == nil && CNNullToNil(abc) == abc);
	WANT([CNEmptyStringIfNil(nil) isEqual:@""] && [CNEmptyStringIfNil(@" ") isEqual:@" "] && CNEmptyStringIfNil(abc) == abc);
	WANT(CNNilIfEmptyString(nil) == nil && CNNilIfEmptyString(@"") == nil && [CNNilIfEmptyString(@" ") isEqual:@" "]);
	WANT(CNObjectEquals(nil, nil) && !CNObjectEquals(nil, abc) && !CNObjectEquals(abc, nil) && !CNObjectEquals(abc, @""));
	WANT(CNObjectEquals(abc, [NSMutableString stringWithString:abc]));
	NSObject *o = [[[NSObject alloc] init] autorelease];
	NSException *e = CNAbstractMethodException(o, @selector(length));
	WANT([[e name] isEqual:NSInvalidArgumentException]);
	WANT([[e reason] isEqual:[NSString stringWithFormat:@"-[NSObject length]: must override selector sent to %p", o]]);
	e = CNInitializerUnavailableException(o, @selector(length), NULL);
	WANT([[e name] isEqual:NSInternalInconsistencyException]);
	WANT([[e reason] isEqual:@"-[NSObject length]: initializer unavailable; use -[NSObject (null)] instead"]);
	e = CNUnimplementedMethodException(o, @selector(length));
	WANT([[e name] isEqual:NSInternalInconsistencyException] && [[e reason] isEqual:@"selector not implemented: -[NSObject length]"]);
	WANT([cn_objectResultWithObjectLock(o, ^id { return @"result"; }) isEqual:@"result"]);
	id proxy = [CNWeakProxy alloc];
	SEL sel = @selector(respondsToSelector:);
	WANT([[proxy methodSignatureForSelector:sel] methodReturnLength] == sizeof(BOOL));
	WANT(![proxy respondsToSelector:@selector(length)] && ![proxy conformsToProtocol:@protocol(NSCopying)]);
	WANT(![proxy isKindOfClass:[NSString class]] && ![proxy isMemberOfClass:[NSString class]]);
	[proxy release];
	id (^const *defaults[])(void) = { // blocks without known behaviour
		&ACAccountChildAccountsPairsToAccounts, &CNArrayFlatten, &CNCacheMissPolicyNewMutableArray, &CNCancelableCancel, &CNCoreDelegateInfoFromACAccount,
		&CNCoreDelegateInfoFromFamilyMember, &CNEitherIsLeft, &CNEitherIsRight, &CNEitherLeft, &CNEitherRight, &CNEmailAddressExpandAliasedDomains,
		&CNEmailAddressNormalize, &CNEmailAddressSafeUserVisible, &CNEmailAddressSanitize, &CNFamilyMemberIsAdministrativeGuardian,
		&CNFamilyMemberIsDelegateChild, &CNFloatingPointNumberSummationReducer, &CNIsAddressingGrammarEmpty, &CNJSONStringFromObject,
		&CNLargestNumberReducer, &CNObjectEquator, &CNObjectFromJSONString, &CNObservedResultIsResultFilter, &CNObservedResultValueTransform, &CNPairFirst,
		&CNPairNeitherElementIsNil, &CNPairSecond, &CNRangeShortDescription, &CNTimestampedValue, &CNVirtualSchedulerJobTimeComparator,
	};
	for (size_t i = 0; i < sizeof(defaults) / sizeof(defaults[0]); ++i)
		if (!*defaults[i] || (*defaults[i])()) { fprintf(stderr, "FAIL default block %zu\n", i); ++f; }
	return f;
}

@interface NSArray (ContactsFoundationUnderTest)
- (void)_cn_each:(void (^)(id object))block;
- (NSArray *)_cn_map:(id (^)(id object))transform;
- (NSArray *)_cn_compactMap:(id (^)(id object))transform;
- (NSArray *)_cn_filter:(BOOL (^)(id object))test;
@end

static int check_array_helpers(void)
{
	int f = 0;
	NSArray *abc = @[@"a", @"b", @"c"], *ac = @[@"a", @"c"];
	NSMutableArray *seen = [NSMutableArray array];
	[abc _cn_each:^(id object) { [seen addObject:object]; }];
	WANT([seen isEqual:abc]);
	id (^twice)(id) = ^id(id object) { return [object stringByAppendingString:object]; };
	id (^notB)(id) = ^id(id object) { return [object isEqual:@"b"] ? nil : object; };
	BOOL (^isNotB)(id) = ^BOOL(id object) { return ![object isEqual:@"b"]; };
	WANT([[abc _cn_map:twice] isEqual:(@[@"aa", @"bb", @"cc"])]);
	WANT([[abc _cn_map:notB] isEqual:(@[@"a", [NSNull null], @"c"])]);
	WANT([[abc _cn_compactMap:notB] isEqual:ac]);
	WANT([[abc _cn_filter:isNotB] isEqual:ac]);
	WANT([[[NSMutableArray arrayWithArray:abc] _cn_filter:isNotB] isEqual:ac]);
	WANT([[@[] _cn_map:twice] isEqual:@[]] && [[@[] _cn_compactMap:notB] isEqual:@[]] && [[@[] _cn_filter:isNotB] isEqual:@[]]);
	return f;
}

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
	if (ivc != (strcmp(name, "CNWrappedDictionary") == 0 ? 1 : 0)) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [cls alloc];
	if (strcmp(super, "NSProxy") != 0) inst = [inst init]; // NSProxy has no init
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"cnfPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"cnfPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"cnfPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"cnfPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"cnfClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"cnfClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"cnfClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"cnfClosedInstIndSel"), 0, name);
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
		f += check_implemented();
		f += check_array_helpers();
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL contactsfoundation_test: %d\n", f); return 1; }
		printf("PASS: contactsfoundation_test\n");
		return 0;
	}
}
