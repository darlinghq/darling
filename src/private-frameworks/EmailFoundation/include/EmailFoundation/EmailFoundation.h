/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAILFOUNDATION_H
#define EMAILFOUNDATION_H

#include <stdint.h>
#import <Foundation/Foundation.h>

#ifndef EMAILFOUNDATION_EXPORT
#define EMAILFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

EMAILFOUNDATION_EXPORT extern NSString * const EFDefaultsKeyLogWithPII;
EMAILFOUNDATION_EXPORT extern NSString * const EFDirectionalLeftToRightMark;
EMAILFOUNDATION_EXPORT extern NSString * const EFDirectionalRightToLeftMark;
EMAILFOUNDATION_EXPORT extern NSString * const EFEmailMessageUTType;
EMAILFOUNDATION_EXPORT extern NSString * const EFErrorDomain;
EMAILFOUNDATION_EXPORT extern NSString * const EFHEICImageUTType;
EMAILFOUNDATION_EXPORT extern NSString * const EFPriorityDesignatorKey;
EMAILFOUNDATION_EXPORT extern NSString * const EFPublicErrorInfoKey;
EMAILFOUNDATION_EXPORT extern NSString * const EFSQLSchemaColumnNameRowID;
EMAILFOUNDATION_EXPORT extern NSString * const EFSQLSchemaDatabaseNameMain;
EMAILFOUNDATION_EXPORT extern NSString * const EFSQLiteErrorDomain;
EMAILFOUNDATION_EXPORT extern NSString * const EFSQLiteExtendedErrorCodeKey;
EMAILFOUNDATION_EXPORT extern NSString * const kEFSQLQueryGeneratorAdditionalMapperSpecialKey;

/* GUESS: signatures unknown. */
EMAILFOUNDATION_EXPORT void *EFARC4NormallyDistributedRandomDouble(void);
EMAILFOUNDATION_EXPORT void *EFARC4NormallyDistributedRandomDoubleInRange(void);
EMAILFOUNDATION_EXPORT void *EFARC4NormallyDistributedRandomDoubleWithMinimum(void);
EMAILFOUNDATION_EXPORT BOOL EFArraysAreEqual(NSArray *a, NSArray *b);
EMAILFOUNDATION_EXPORT void *EFAtomicObjectLoad(void);
EMAILFOUNDATION_EXPORT void *EFAtomicObjectRelease(void);
EMAILFOUNDATION_EXPORT void *EFAtomicObjectReleaseIfIdentical(void);
EMAILFOUNDATION_EXPORT void *EFAtomicObjectSetIfIdentical(void);
EMAILFOUNDATION_EXPORT void *EFAtomicObjectSetIfNil(void);
EMAILFOUNDATION_EXPORT void *EFAtomicSetOnceObjectLoad(void);
EMAILFOUNDATION_EXPORT void *EFAtomicSetOnceObjectRelease(void);
EMAILFOUNDATION_EXPORT void *EFAttributedStringsAreEqual(void);
EMAILFOUNDATION_EXPORT void *EFBundleIdentifierForXPCConnection(void);
EMAILFOUNDATION_EXPORT void *EFComparatorFromSortDescriptors(void);
EMAILFOUNDATION_EXPORT void *EFContentProtectionDumpDiagnosticState(void);
EMAILFOUNDATION_EXPORT void *EFContentProtectionGetDeviceLockState(void);
EMAILFOUNDATION_EXPORT void *EFContentProtectionGetObservedState(void);
EMAILFOUNDATION_EXPORT void *EFContentProtectionSimulateState(void);
EMAILFOUNDATION_EXPORT void *EFContentProtectionStateDescription(void);
EMAILFOUNDATION_EXPORT void *EFContentProtectionValidateObservedStateIsUnlocked(void);
EMAILFOUNDATION_EXPORT void *EFCopyResponseDataForURLRequest(void);
EMAILFOUNDATION_EXPORT void *EFDataAreEqual(void);
EMAILFOUNDATION_EXPORT void *EFDecodeCacheableInstance(void);
EMAILFOUNDATION_EXPORT void *EFDeviceUnlockedSinceBoot(void);
EMAILFOUNDATION_EXPORT void *EFDictionarysAreEqual(void);
EMAILFOUNDATION_EXPORT void *EFEncodeCacheableInstance(void);
EMAILFOUNDATION_EXPORT void *EFFetchSignpostLog(void);
EMAILFOUNDATION_EXPORT void *EFFrameworkVersion(void);
EMAILFOUNDATION_EXPORT void *EFGetFileIsPurgeableFD(void);
EMAILFOUNDATION_EXPORT extern const int64_t EFInt64RangeMax;
EMAILFOUNDATION_EXPORT void *EFIsCustomerBuild(void);
EMAILFOUNDATION_EXPORT void *EFIsRunningUnitTests(void);
EMAILFOUNDATION_EXPORT void *EFIsSeedBuild(void);
EMAILFOUNDATION_EXPORT void *EFLogRegisterStateCaptureBlock(void);
EMAILFOUNDATION_EXPORT void *EFMarkFileAsPurgeable(void);
EMAILFOUNDATION_EXPORT void *EFMarkFileAsPurgeableFD(void);
EMAILFOUNDATION_EXPORT void *EFMurmurHash3Data(void);
EMAILFOUNDATION_EXPORT void *EFMurmurHash3Mix(void);
EMAILFOUNDATION_EXPORT void *EFMurmurHash3String(void);
EMAILFOUNDATION_EXPORT NSURL *EFNonContainerizedHomeDirectory(void);
EMAILFOUNDATION_EXPORT void *EFNumbersAreEqual(void);
EMAILFOUNDATION_EXPORT BOOL EFObjectsAreEqual(id a, id b);
EMAILFOUNDATION_EXPORT void *EFPostUTF8FormData(void);
EMAILFOUNDATION_EXPORT void *EFProductName(void);
EMAILFOUNDATION_EXPORT void *EFProtectedDataAvailable(void);
EMAILFOUNDATION_EXPORT void *EFProtectedDataAvailableInState(void);
EMAILFOUNDATION_EXPORT void *EFRegisterContentProtectionObserver(void);
EMAILFOUNDATION_EXPORT void *EFRoundUnsignedInteger(void);
EMAILFOUNDATION_EXPORT void *EFSQLStringForCollation(void);
EMAILFOUNDATION_EXPORT void *EFSQLStringForConflictResolution(void);
EMAILFOUNDATION_EXPORT void *EFSQLStringForOrderDirection(void);
EMAILFOUNDATION_EXPORT void *EFSQLVerboseDebugLoggingEnabled(void);
EMAILFOUNDATION_EXPORT void *EFSaveTailspin(void);
EMAILFOUNDATION_EXPORT void *EFSetsAreEqual(void);
EMAILFOUNDATION_EXPORT void *EFStringWithInt(void);
EMAILFOUNDATION_EXPORT void *EFStringWithInt64(void);
EMAILFOUNDATION_EXPORT void *EFStringWithUInt64(void);
EMAILFOUNDATION_EXPORT void *EFStringWithUnsignedInteger(void);
EMAILFOUNDATION_EXPORT BOOL EFStringsAreEqual(NSString *a, NSString *b);
EMAILFOUNDATION_EXPORT void *EFSystemBuildVersion(void);
EMAILFOUNDATION_EXPORT void *EFSystemVersion(void);
EMAILFOUNDATION_EXPORT void *EFUnregisterContentProtectionObserver(void);
EMAILFOUNDATION_EXPORT void *EFVerboseVersion(void);
EMAILFOUNDATION_EXPORT void *EFVerifyFileProtectionType(void);
EMAILFOUNDATION_EXPORT void *_DiagnosticStateDictionary(void);
EMAILFOUNDATION_EXPORT void *_EFARC4NormallyDistributedRandomDouble(void);
EMAILFOUNDATION_EXPORT NSString *_EFLocalizedString(NSString *key);
EMAILFOUNDATION_EXPORT NSString *_EFLocalizedStringFromTable(NSString *key);
EMAILFOUNDATION_EXPORT void *_EFRepairString(void);
EMAILFOUNDATION_EXPORT void *_ef_log_EFNetworkStatus(void);
EMAILFOUNDATION_EXPORT void *_ef_log_EFObservable(void);
EMAILFOUNDATION_EXPORT void *_ef_log_EFProtectedFile(void);
EMAILFOUNDATION_EXPORT void *_ef_log_EFSQLQueryGenerator(void);
EMAILFOUNDATION_EXPORT void *_ef_xpc_activity_register(void);
EMAILFOUNDATION_EXPORT void *describableObjectForExpression(void);
EMAILFOUNDATION_EXPORT void *ef_xpc_activity_register(void);
EMAILFOUNDATION_EXPORT void *ef_xpc_activity_register_withcriteria(void);
EMAILFOUNDATION_EXPORT void *ef_xpc_activity_run_if_necessary(void);
EMAILFOUNDATION_EXPORT void *operatorDescriptionForPredicate(void);
EMAILFOUNDATION_EXPORT void *test_setUse32BitMurmurHash3(void);
EMAILFOUNDATION_EXPORT void *test_unsetUse32BitMurmurHash3(void);

/* Rung 4: blocks, by a guest probe. GUESS: their signatures and results (see PROVENANCE.md). */
EMAILFOUNDATION_EXPORT extern BOOL (^const EFIsNotNull)(id object);
EMAILFOUNDATION_EXPORT extern BOOL (^const EFIsNull)(id object);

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

@interface EFCancelationToken (Cancelables)
- (void)addCancelable:(id)cancelable;
- (void)cancel;
@end

@interface EFLocked (Object)
- (instancetype)initWithObject:(id)object;
- (id)getObject;
- (void)performWhileLocked:(void (^)(id object))block;
@end

@interface EFScheduler (Queues)
+ (EFScheduler *)mainThreadScheduler;
+ (EFScheduler *)globalAsyncScheduler;
+ (EFScheduler *)dispatchQueueSchedulerWithQueue:(dispatch_queue_t)queue;
+ (EFScheduler *)serialDispatchQueueSchedulerWithName:(NSString *)name;
+ (EFScheduler *)serialDispatchQueueSchedulerWithName:(NSString *)name qualityOfService:(NSQualityOfService)qualityOfService;
- (void)performBlock:(dispatch_block_t)block;
- (void)performSyncBlock:(dispatch_block_t)block;
@end

@interface EFDevice (Current)
+ (EFDevice *)currentDevice;
- (BOOL)isInternal;
- (BOOL)isRunningNative;
@end

@interface EFObserver (Observers)
+ (id)observerWithResultBlock:(void (^)(id result))resultBlock;
+ (id)observerWithResultBlock:(void (^)(id result))resultBlock completionBlock:(void (^)(void))completionBlock failureBlock:(void (^)(NSError *error))failureBlock;
- (void)observerDidReceiveResult:(id)result;
- (void)observerDidComplete;
- (void)observerDidFailWithError:(NSError *)error;
@end

@interface EFObservable (Observables)
+ (id)observableObserver;
- (EFCancelationToken *)subscribe:(id)observer;
@end

@interface _EFManualObservable (Observers)
- (void)observerDidReceiveResult:(id)result;
- (void)observerDidComplete;
- (void)observerDidFailWithError:(NSError *)error;
@end

@interface NSObject (EmailFoundationAdditions)
- (EFCancelationToken *)ef_observeKeyPath:(NSString *)keyPath options:(NSKeyValueObservingOptions)options autoCancelToken:(BOOL)autoCancel usingBlock:(void (^)(NSDictionary *change))block;
@end

@interface NSError (EmailFoundationAdditions)
@property (readonly) BOOL (^ef_match)(NSString *domain, NSInteger code);
@end

@interface NSArray (EmailFoundationAdditions)
- (BOOL)ef_all:(BOOL (^)(id object))test;
- (BOOL)ef_any:(BOOL (^)(id object))test;
- (id)ef_firstObjectPassingTest:(BOOL (^)(id object))test;
- (NSArray *)ef_filter:(BOOL (^)(id object))test;
- (NSArray *)ef_map:(id (^)(id object))map;
- (NSArray *)ef_compactMap:(id (^)(id object))map;
- (NSArray *)ef_arrayByAddingAbsentObjectsFromArray:(NSArray *)otherArray;
- (NSString *)ef_shortDescriptionStringWithLimit:(NSUInteger)limit;
@end

@interface NSMutableArray (EmailFoundationAdditions)
- (BOOL)ef_addObjectIfAbsent:(id)object;
- (void)ef_addOptionalObject:(id)object;
@end

@interface NSMutableDictionary (EmailFoundationAdditions)
- (void)ef_setOptionalObject:(id)object forKey:(id<NSCopying>)key;
@end

@interface NSSet (EmailFoundationAdditions)
- (NSSet *)ef_filter:(BOOL (^)(id object))test;
@end

@interface NSMutableSet (EmailFoundationAdditions)
- (void)ef_removeObjectsInArray:(NSArray *)array;
@end

// GUESS: the types of both categories (see PROVENANCE.md).
@interface EFDebouncer (Debounce)
- (instancetype)initWithTimeInterval:(NSTimeInterval)interval scheduler:(id)scheduler startAfter:(BOOL)startAfter block:(void (^)(id result))block;
- (void)debounceResult:(id)result;
@end

@interface _EFManualObservable (Replay)
- (id)replay:(NSUInteger)count;
@end

#endif
