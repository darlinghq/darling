/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailFoundation/EmailFoundation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "EmailFoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void EmailFoundationForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EMAILFOUNDATION_FWD_CLASS(Cls) \
	EMAILFOUNDATION_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EmailFoundationForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EmailFoundationForwardInvocation(self, inv); } \
	@end

EMAILFOUNDATION_FWD_CLASS(EFAutoBugCaptureReporter)
EMAILFOUNDATION_FWD_CLASS(EFBloomFilter)
EMAILFOUNDATION_FWD_CLASS(EFByteSet)
EMAILFOUNDATION_FWD_CLASS(EFCancelationToken)
EMAILFOUNDATION_FWD_CLASS(EFCoalescer)
EMAILFOUNDATION_FWD_CLASS(EFDebouncer)
EMAILFOUNDATION_FWD_CLASS(EFDevice)
EMAILFOUNDATION_FWD_CLASS(EFFileCompression)
EMAILFOUNDATION_FWD_CLASS(EFFileLogger)
EMAILFOUNDATION_FWD_CLASS(EFFuture)
EMAILFOUNDATION_FWD_CLASS(EFHTMLUtilities)
EMAILFOUNDATION_FWD_CLASS(EFImmediateScheduler)
EMAILFOUNDATION_FWD_CLASS(EFInt64Set)
EMAILFOUNDATION_FWD_CLASS(EFInvocationToken)
EMAILFOUNDATION_FWD_CLASS(EFLRUCache)
EMAILFOUNDATION_FWD_CLASS(EFLazyCache)
EMAILFOUNDATION_FWD_CLASS(EFLinearFunction)
EMAILFOUNDATION_FWD_CLASS(EFListStateCapturer)
EMAILFOUNDATION_FWD_CLASS(EFLocked)
EMAILFOUNDATION_FWD_CLASS(EFManualCancelationToken)
EMAILFOUNDATION_FWD_CLASS(EFMeasuredObject)
EMAILFOUNDATION_FWD_CLASS(EFMutableIndexMap)
EMAILFOUNDATION_FWD_CLASS(EFNSSetDifference)
EMAILFOUNDATION_FWD_CLASS(EFNetworkDomainUtilities)
EMAILFOUNDATION_FWD_CLASS(EFNetworkStatus)
EMAILFOUNDATION_FWD_CLASS(EFObservable)
EMAILFOUNDATION_FWD_CLASS(EFObserver)
EMAILFOUNDATION_FWD_CLASS(EFOperationQueueScheduler)
EMAILFOUNDATION_FWD_CLASS(EFOrderedCollectionGroupedInsertion)
EMAILFOUNDATION_FWD_CLASS(EFOrderedCollectionGroupedInsertionByObject)
EMAILFOUNDATION_FWD_CLASS(EFOrderedDictionary)
EMAILFOUNDATION_FWD_CLASS(EFPair)
EMAILFOUNDATION_FWD_CLASS(EFParenthesizedSQLExpression)
EMAILFOUNDATION_FWD_CLASS(EFPathComponent)
EMAILFOUNDATION_FWD_CLASS(EFPriorityDesignator)
EMAILFOUNDATION_FWD_CLASS(EFPrivacy)
EMAILFOUNDATION_FWD_CLASS(EFProcessTransaction)
EMAILFOUNDATION_FWD_CLASS(EFPromise)
EMAILFOUNDATION_FWD_CLASS(EFProtectedFile)
EMAILFOUNDATION_FWD_CLASS(EFProtectedFileGroup)
EMAILFOUNDATION_FWD_CLASS(EFQueryLogger)
EMAILFOUNDATION_FWD_CLASS(EFQueryStatistics)
EMAILFOUNDATION_FWD_CLASS(EFQueue)
EMAILFOUNDATION_FWD_CLASS(EFQueueScheduler)
EMAILFOUNDATION_FWD_CLASS(EFResource)
EMAILFOUNDATION_FWD_CLASS(EFResourcePool)
EMAILFOUNDATION_FWD_CLASS(EFSQLAggregateFunction)
EMAILFOUNDATION_FWD_CLASS(EFSQLAndExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLBinaryExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLBinding)
EMAILFOUNDATION_FWD_CLASS(EFSQLBitExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLCaseExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLColumn)
EMAILFOUNDATION_FWD_CLASS(EFSQLColumnExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLColumnSchema)
EMAILFOUNDATION_FWD_CLASS(EFSQLValueSource)
EMAILFOUNDATION_FWD_CLASS(EFDeallocInvocationToken)
EMAILFOUNDATION_FWD_CLASS(EFFileWrapper)
EMAILFOUNDATION_FWD_CLASS(EFLazyFuture)
EMAILFOUNDATION_FWD_CLASS(EFMainThreadScheduler)
EMAILFOUNDATION_FWD_CLASS(EFMutableBloomFilter)
EMAILFOUNDATION_FWD_CLASS(EFMutableByteSet)
EMAILFOUNDATION_FWD_CLASS(EFMutableInt64Set)
EMAILFOUNDATION_FWD_CLASS(EFMutableOrderedDictionary)
EMAILFOUNDATION_FWD_CLASS(EFSQLBetweenExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLBlockValueSource)

#undef EMAILFOUNDATION_FWD_CLASS
