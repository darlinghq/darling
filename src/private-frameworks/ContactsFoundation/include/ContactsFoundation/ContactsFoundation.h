/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CONTACTSFOUNDATION_H
#define CONTACTSFOUNDATION_H

#import <Foundation/Foundation.h>

#ifndef CONTACTSFOUNDATION_EXPORT
#define CONTACTSFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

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
CONTACTSFOUNDATION_EXPORT @interface CNObservable : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTask : NSObject @end
CONTACTSFOUNDATION_EXPORT @interface CNTimestamped : NSObject @end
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
CONTACTSFOUNDATION_EXPORT @interface CNEnvironmentTestDouble : CNEnvironment @end

#endif
