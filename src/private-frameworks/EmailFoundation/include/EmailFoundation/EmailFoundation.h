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
EMAILFOUNDATION_EXPORT @interface EFSQLConnection : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLDeleteStatement : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLFunction : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLGeneratorComparisonPredicateNode : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLGeneratorCompoundPredicateNode : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLIndexSchema : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLIndexedColumnSchema : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLInsertStatement : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLLikeEscapedExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLNotExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLObjectPropertyMapper : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLOrExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLOrderExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLPreparedStatement : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLPropertyMapper : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLQueryGenerator : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLRow : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLSchema : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLSelectStatement : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLTableRelationship : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLTableSchema : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLUpdateStatement : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLUpsertStatement : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSQLValueSource : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSandboxedURLWrapper : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFScheduler : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFSchedulerTrampoline : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFStoppableScheduler : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFStringHash : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFWatchdog : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFXPCAlarm : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFXPCAlarmEvent : NSObject @end
EMAILFOUNDATION_EXPORT @interface EFXPCAlarmScheduler : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFBackgroundProcessingAssertion : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFCombineLatestObservableSubscription : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFContentProtectionObserverWrapper : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFKeyValueObserverHandler : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFLRUCacheNode : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFMergingObservable : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFMutableIndexMapTuple : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFProtectedFile : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFSQLAliasedExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFSQLCharacterExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFSQLDistinctExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFSQLInsertStatementValue : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFSQLJoinExpression : NSObject @end
EMAILFOUNDATION_EXPORT @interface _EFURLConnectionDelegate : NSObject @end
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
EMAILFOUNDATION_EXPORT @interface EFSQLColumnValueSource : EFSQLValueSource @end
EMAILFOUNDATION_EXPORT @interface EFSQLDisqualifiedColumnExpression : EFSQLColumnExpression @end
EMAILFOUNDATION_EXPORT @interface EFSortDescriptor : NSSortDescriptor @end
EMAILFOUNDATION_EXPORT @interface _EFBlockObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFBlockObserver : EFObserver @end
EMAILFOUNDATION_EXPORT @interface _EFCancelationTokenImpl : EFInvocationToken @end
EMAILFOUNDATION_EXPORT @interface _EFCombineLatestObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFConcatenatingObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFConnectableObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFDistinctUntilChangedObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFGeneratorObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFIdealTimerObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFManualObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFReplayObservable : EFObservable @end
EMAILFOUNDATION_EXPORT @interface _EFSQLDataBinding : EFSQLBinding @end
EMAILFOUNDATION_EXPORT @interface _EFSQLDoubleBinding : EFSQLBinding @end
EMAILFOUNDATION_EXPORT @interface _EFSQLInsertStatementFirstValue : _EFSQLInsertStatementValue @end
EMAILFOUNDATION_EXPORT @interface _EFSQLInsertStatementFollowUpValue : _EFSQLInsertStatementValue @end
EMAILFOUNDATION_EXPORT @interface _EFSQLInt64Binding : EFSQLBinding @end
EMAILFOUNDATION_EXPORT @interface _EFSQLStringBinding : EFSQLBinding @end
EMAILFOUNDATION_EXPORT @interface _EFSamplingObservable : EFObservable @end

#endif
