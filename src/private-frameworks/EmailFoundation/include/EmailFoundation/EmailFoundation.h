/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAILFOUNDATION_H
#define EMAILFOUNDATION_H

#import <Foundation/Foundation.h>

#ifndef EMAILFOUNDATION_EXPORT
#define EMAILFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

EMAILFOUNDATION_EXPORT @interface EFAutoBugCaptureReporter : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFBloomFilter : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFByteSet : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFCancelationToken : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFCoalescer : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFDebouncer : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFDevice : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFFileCompression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFFileLogger : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFFuture : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFHTMLUtilities : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFImmediateScheduler : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFInt64Set : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFInvocationToken : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFLRUCache : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFLazyCache : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFLinearFunction : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFListStateCapturer : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFLocked : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFManualCancelationToken : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFMeasuredObject : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFMutableIndexMap : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFNSSetDifference : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFNetworkDomainUtilities : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFNetworkStatus : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFObservable : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFObserver : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFOperationQueueScheduler : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFOrderedCollectionGroupedInsertion : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFOrderedCollectionGroupedInsertionByObject : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFOrderedDictionary : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFPair : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFParenthesizedSQLExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFPathComponent : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFPriorityDesignator : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFPrivacy : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFProcessTransaction : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFPromise : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFProtectedFile : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFProtectedFileGroup : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFQueryLogger : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFQueryStatistics : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFQueue : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFQueueScheduler : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFResource : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFResourcePool : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLAggregateFunction : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLAndExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLBinaryExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLBinding : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLBitExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLCaseExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLColumn : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLColumnExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLColumnSchema : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLValueSource : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFDeallocInvocationToken : EFInvocationToken @end
EMAILFOUNDATION_EXPORT @interface EFFileWrapper : NSFileWrapper @end
EMAILFOUNDATION_EXPORT @interface EFLazyFuture : EFFuture @end
EMAILFOUNDATION_EXPORT @interface EFMainThreadScheduler : EFQueueScheduler @end
EMAILFOUNDATION_EXPORT @interface EFMutableBloomFilter : EFBloomFilter @end
EMAILFOUNDATION_EXPORT @interface EFMutableByteSet : EFByteSet @end
EMAILFOUNDATION_EXPORT @interface EFMutableInt64Set : EFInt64Set @end
EMAILFOUNDATION_EXPORT @interface EFMutableOrderedDictionary : EFOrderedDictionary @end
EMAILFOUNDATION_EXPORT @interface EFSQLBetweenExpression : EFPair @end
EMAILFOUNDATION_EXPORT @interface EFSQLBlockValueSource : EFSQLValueSource @end

#endif
