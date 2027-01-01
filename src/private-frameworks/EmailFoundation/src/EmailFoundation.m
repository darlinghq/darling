/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailFoundation/EmailFoundation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <objc/runtime.h>

#if __has_feature(objc_arc)
#error "EmailFoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

EMAILFOUNDATION_EXPORT NSString * const EFDefaultsKeyLogWithPII = @"LogWithPII";
EMAILFOUNDATION_EXPORT NSString * const EFDirectionalLeftToRightMark = @"\xe2\x80\x8e";
EMAILFOUNDATION_EXPORT NSString * const EFDirectionalRightToLeftMark = @"\xe2\x80\x8f";
EMAILFOUNDATION_EXPORT NSString * const EFEmailMessageUTType = @"com.apple.mail.email";
EMAILFOUNDATION_EXPORT NSString * const EFErrorDomain = @"EFErrorDomain";
EMAILFOUNDATION_EXPORT NSString * const EFHEICImageUTType = @"public.heic";
EMAILFOUNDATION_EXPORT NSString * const EFPriorityDesignatorKey = @"EFThreadPriorityDesignator";
EMAILFOUNDATION_EXPORT NSString * const EFPublicErrorInfoKey = @"EFPublicErrorInfoKey";
EMAILFOUNDATION_EXPORT NSString * const EFSQLSchemaColumnNameRowID = @"ROWID";
EMAILFOUNDATION_EXPORT NSString * const EFSQLSchemaDatabaseNameMain = @"main";
EMAILFOUNDATION_EXPORT NSString * const EFSQLiteErrorDomain = @"EFSQLiteErrorDomain";
EMAILFOUNDATION_EXPORT NSString * const EFSQLiteExtendedErrorCodeKey = @"EFSQLiteExtendedErrorCodeKey";
EMAILFOUNDATION_EXPORT NSString * const kEFSQLQueryGeneratorAdditionalMapperSpecialKey = @"additionalMapper";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define EMAILFOUNDATION_STUB_FN(fn) EMAILFOUNDATION_EXPORT void *fn(void) { return NULL; }
EMAILFOUNDATION_STUB_FN(EFARC4NormallyDistributedRandomDouble)
EMAILFOUNDATION_STUB_FN(EFARC4NormallyDistributedRandomDoubleInRange)
EMAILFOUNDATION_STUB_FN(EFARC4NormallyDistributedRandomDoubleWithMinimum)
EMAILFOUNDATION_STUB_FN(EFAtomicObjectLoad)
EMAILFOUNDATION_STUB_FN(EFAtomicObjectRelease)
EMAILFOUNDATION_STUB_FN(EFAtomicObjectReleaseIfIdentical)
EMAILFOUNDATION_STUB_FN(EFAtomicObjectSetIfIdentical)
EMAILFOUNDATION_STUB_FN(EFAtomicObjectSetIfNil)
EMAILFOUNDATION_STUB_FN(EFAtomicSetOnceObjectLoad)
EMAILFOUNDATION_STUB_FN(EFAtomicSetOnceObjectRelease)
EMAILFOUNDATION_STUB_FN(EFAttributedStringsAreEqual)
EMAILFOUNDATION_STUB_FN(EFBundleIdentifierForXPCConnection)
EMAILFOUNDATION_STUB_FN(EFComparatorFromSortDescriptors)
EMAILFOUNDATION_STUB_FN(EFContentProtectionDumpDiagnosticState)
EMAILFOUNDATION_STUB_FN(EFContentProtectionGetDeviceLockState)
EMAILFOUNDATION_STUB_FN(EFContentProtectionGetObservedState)
EMAILFOUNDATION_STUB_FN(EFContentProtectionSimulateState)
EMAILFOUNDATION_STUB_FN(EFContentProtectionStateDescription)
EMAILFOUNDATION_STUB_FN(EFContentProtectionValidateObservedStateIsUnlocked)
EMAILFOUNDATION_STUB_FN(EFCopyResponseDataForURLRequest)
EMAILFOUNDATION_STUB_FN(EFDataAreEqual)
EMAILFOUNDATION_STUB_FN(EFDecodeCacheableInstance)
EMAILFOUNDATION_STUB_FN(EFDeviceUnlockedSinceBoot)
EMAILFOUNDATION_STUB_FN(EFDictionarysAreEqual)
EMAILFOUNDATION_STUB_FN(EFEncodeCacheableInstance)
EMAILFOUNDATION_STUB_FN(EFFetchSignpostLog)
EMAILFOUNDATION_STUB_FN(EFFrameworkVersion)
EMAILFOUNDATION_STUB_FN(EFGetFileIsPurgeableFD)
EMAILFOUNDATION_EXPORT const int64_t EFInt64RangeMax = INT64_MIN;
EMAILFOUNDATION_STUB_FN(EFIsCustomerBuild)
EMAILFOUNDATION_STUB_FN(EFIsRunningUnitTests)
EMAILFOUNDATION_STUB_FN(EFIsSeedBuild)
EMAILFOUNDATION_STUB_FN(EFLogRegisterStateCaptureBlock)
EMAILFOUNDATION_STUB_FN(EFMarkFileAsPurgeable)
EMAILFOUNDATION_STUB_FN(EFMarkFileAsPurgeableFD)
EMAILFOUNDATION_STUB_FN(EFMurmurHash3Data)
EMAILFOUNDATION_STUB_FN(EFMurmurHash3Mix)
EMAILFOUNDATION_STUB_FN(EFMurmurHash3String)
EMAILFOUNDATION_STUB_FN(EFNumbersAreEqual)
EMAILFOUNDATION_STUB_FN(EFPostUTF8FormData)
EMAILFOUNDATION_STUB_FN(EFProductName)
EMAILFOUNDATION_STUB_FN(EFProtectedDataAvailable)
EMAILFOUNDATION_STUB_FN(EFProtectedDataAvailableInState)
EMAILFOUNDATION_STUB_FN(EFRegisterContentProtectionObserver)
EMAILFOUNDATION_STUB_FN(EFRoundUnsignedInteger)
EMAILFOUNDATION_STUB_FN(EFSQLStringForCollation)
EMAILFOUNDATION_STUB_FN(EFSQLStringForConflictResolution)
EMAILFOUNDATION_STUB_FN(EFSQLStringForOrderDirection)
EMAILFOUNDATION_STUB_FN(EFSQLVerboseDebugLoggingEnabled)
EMAILFOUNDATION_STUB_FN(EFSaveTailspin)
EMAILFOUNDATION_STUB_FN(EFSetsAreEqual)
EMAILFOUNDATION_STUB_FN(EFStringWithInt)
EMAILFOUNDATION_STUB_FN(EFStringWithInt64)
EMAILFOUNDATION_STUB_FN(EFStringWithUInt64)
EMAILFOUNDATION_STUB_FN(EFStringWithUnsignedInteger)
EMAILFOUNDATION_STUB_FN(EFSystemBuildVersion)
EMAILFOUNDATION_STUB_FN(EFSystemVersion)
EMAILFOUNDATION_STUB_FN(EFUnregisterContentProtectionObserver)
EMAILFOUNDATION_STUB_FN(EFVerboseVersion)
EMAILFOUNDATION_STUB_FN(EFVerifyFileProtectionType)
EMAILFOUNDATION_STUB_FN(_DiagnosticStateDictionary)
EMAILFOUNDATION_STUB_FN(_EFARC4NormallyDistributedRandomDouble)
EMAILFOUNDATION_STUB_FN(_EFRepairString)
EMAILFOUNDATION_STUB_FN(_ef_log_EFNetworkStatus)
EMAILFOUNDATION_STUB_FN(_ef_log_EFObservable)
EMAILFOUNDATION_STUB_FN(_ef_log_EFProtectedFile)
EMAILFOUNDATION_STUB_FN(_ef_log_EFSQLQueryGenerator)
EMAILFOUNDATION_STUB_FN(_ef_xpc_activity_register)
EMAILFOUNDATION_STUB_FN(describableObjectForExpression)
EMAILFOUNDATION_STUB_FN(ef_xpc_activity_register)
EMAILFOUNDATION_STUB_FN(ef_xpc_activity_register_withcriteria)
EMAILFOUNDATION_STUB_FN(ef_xpc_activity_run_if_necessary)
EMAILFOUNDATION_STUB_FN(operatorDescriptionForPredicate)
EMAILFOUNDATION_STUB_FN(test_setUse32BitMurmurHash3)
EMAILFOUNDATION_STUB_FN(test_unsetUse32BitMurmurHash3)
#undef EMAILFOUNDATION_STUB_FN

// GUESS: PROVENANCE.md says why.
BOOL EFArraysAreEqual(NSArray *a, NSArray *b) { return EFObjectsAreEqual(a, b); }
BOOL EFObjectsAreEqual(id a, id b) { return a == b || [a isEqual:b]; }
BOOL EFStringsAreEqual(NSString *a, NSString *b) { return EFObjectsAreEqual(a, b); }
NSURL *EFNonContainerizedHomeDirectory(void) { return [NSURL fileURLWithPath:NSHomeDirectory() isDirectory:YES]; }
NSString *_EFLocalizedString(NSString *key) { return key; }
NSString *_EFLocalizedStringFromTable(NSString *key) { return key; }

/* Rung 4: blocks, by a guest probe. GUESS: their signatures and results (see PROVENANCE.md). */
BOOL (^const EFIsNotNull)(id) = ^BOOL(id object) { return object && object != NSNull.null; };
BOOL (^const EFIsNull)(id) = ^BOOL(id object) { return !object || object == NSNull.null; };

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
	- (void)forwardInvocation:(NSInvocation *)inv { \
		EmailFoundationForwardInvocation(self, inv); \
		if (DarlingStubIsInitializer(inv.selector)) { id made = [super init]; [inv setReturnValue:&made]; } \
	} \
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
EMAILFOUNDATION_FWD_CLASS(EFSQLConnection)
EMAILFOUNDATION_FWD_CLASS(EFSQLDeleteStatement)
EMAILFOUNDATION_FWD_CLASS(EFSQLFunction)
EMAILFOUNDATION_FWD_CLASS(EFSQLGeneratorComparisonPredicateNode)
EMAILFOUNDATION_FWD_CLASS(EFSQLGeneratorCompoundPredicateNode)
EMAILFOUNDATION_FWD_CLASS(EFSQLIndexSchema)
EMAILFOUNDATION_FWD_CLASS(EFSQLIndexedColumnSchema)
EMAILFOUNDATION_FWD_CLASS(EFSQLInsertStatement)
EMAILFOUNDATION_FWD_CLASS(EFSQLLikeEscapedExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLNotExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLObjectPropertyMapper)
EMAILFOUNDATION_FWD_CLASS(EFSQLOrExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLOrderExpression)
EMAILFOUNDATION_FWD_CLASS(EFSQLPreparedStatement)
EMAILFOUNDATION_FWD_CLASS(EFSQLPropertyMapper)
EMAILFOUNDATION_FWD_CLASS(EFSQLQueryGenerator)
EMAILFOUNDATION_FWD_CLASS(EFSQLRow)
EMAILFOUNDATION_FWD_CLASS(EFSQLSchema)
EMAILFOUNDATION_FWD_CLASS(EFSQLSelectStatement)
EMAILFOUNDATION_FWD_CLASS(EFSQLTableRelationship)
EMAILFOUNDATION_FWD_CLASS(EFSQLTableSchema)
EMAILFOUNDATION_FWD_CLASS(EFSQLUpdateStatement)
EMAILFOUNDATION_FWD_CLASS(EFSQLUpsertStatement)
EMAILFOUNDATION_FWD_CLASS(EFSQLValueSource)
EMAILFOUNDATION_FWD_CLASS(EFSandboxedURLWrapper)
EMAILFOUNDATION_FWD_CLASS(EFScheduler)
EMAILFOUNDATION_FWD_CLASS(EFSchedulerTrampoline)
EMAILFOUNDATION_FWD_CLASS(EFStoppableScheduler)
EMAILFOUNDATION_FWD_CLASS(EFStringHash)
EMAILFOUNDATION_FWD_CLASS(EFWatchdog)
EMAILFOUNDATION_FWD_CLASS(EFXPCAlarm)
EMAILFOUNDATION_FWD_CLASS(EFXPCAlarmEvent)
EMAILFOUNDATION_FWD_CLASS(EFXPCAlarmScheduler)
EMAILFOUNDATION_FWD_CLASS(_EFBackgroundProcessingAssertion)
EMAILFOUNDATION_FWD_CLASS(_EFCombineLatestObservableSubscription)
EMAILFOUNDATION_FWD_CLASS(_EFContentProtectionObserverWrapper)
EMAILFOUNDATION_FWD_CLASS(_EFKeyValueObserverHandler)
EMAILFOUNDATION_FWD_CLASS(_EFLRUCacheNode)
EMAILFOUNDATION_FWD_CLASS(_EFMergingObservable)
EMAILFOUNDATION_FWD_CLASS(_EFMutableIndexMapTuple)
EMAILFOUNDATION_FWD_CLASS(_EFProtectedFile)
EMAILFOUNDATION_FWD_CLASS(_EFSQLAliasedExpression)
EMAILFOUNDATION_FWD_CLASS(_EFSQLCharacterExpression)
EMAILFOUNDATION_FWD_CLASS(_EFSQLDistinctExpression)
EMAILFOUNDATION_FWD_CLASS(_EFSQLInsertStatementValue)
EMAILFOUNDATION_FWD_CLASS(_EFSQLJoinExpression)
EMAILFOUNDATION_FWD_CLASS(_EFURLConnectionDelegate)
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
EMAILFOUNDATION_FWD_CLASS(EFSQLColumnValueSource)
EMAILFOUNDATION_FWD_CLASS(EFSQLDisqualifiedColumnExpression)
EMAILFOUNDATION_FWD_CLASS(EFSortDescriptor)
EMAILFOUNDATION_FWD_CLASS(_EFBlockObservable)
EMAILFOUNDATION_FWD_CLASS(_EFBlockObserver)
EMAILFOUNDATION_FWD_CLASS(_EFCancelationTokenImpl)
EMAILFOUNDATION_FWD_CLASS(_EFCombineLatestObservable)
EMAILFOUNDATION_FWD_CLASS(_EFConcatenatingObservable)
EMAILFOUNDATION_FWD_CLASS(_EFConnectableObservable)
EMAILFOUNDATION_FWD_CLASS(_EFDistinctUntilChangedObservable)
EMAILFOUNDATION_FWD_CLASS(_EFGeneratorObservable)
EMAILFOUNDATION_FWD_CLASS(_EFIdealTimerObservable)
EMAILFOUNDATION_FWD_CLASS(_EFManualObservable)
EMAILFOUNDATION_FWD_CLASS(_EFReplayObservable)
EMAILFOUNDATION_FWD_CLASS(_EFSQLDataBinding)
EMAILFOUNDATION_FWD_CLASS(_EFSQLDoubleBinding)
EMAILFOUNDATION_FWD_CLASS(_EFSQLInsertStatementFirstValue)
EMAILFOUNDATION_FWD_CLASS(_EFSQLInsertStatementFollowUpValue)
EMAILFOUNDATION_FWD_CLASS(_EFSQLInt64Binding)
EMAILFOUNDATION_FWD_CLASS(_EFSQLStringBinding)
EMAILFOUNDATION_FWD_CLASS(_EFSamplingObservable)

#undef EMAILFOUNDATION_FWD_CLASS

// GUESS: PROVENANCE.md says why.
@implementation EFCancelationToken (Cancelables)
- (void)addCancelable:(id)cancelable
{
	if (!cancelable) return;
	@autoreleasepool { @synchronized (self) { // the pool: what was added must go with this token
		NSMutableArray *all = objc_getAssociatedObject(self, @selector(addCancelable:));
		if (!all) objc_setAssociatedObject(self, @selector(addCancelable:), all = [NSMutableArray array], OBJC_ASSOCIATION_RETAIN);
		[all addObject:cancelable];
	} }
}
- (void)cancel
{
	NSArray *all;
	@synchronized (self) {
		all = [[objc_getAssociatedObject(self, @selector(addCancelable:)) retain] autorelease];
		objc_setAssociatedObject(self, @selector(addCancelable:), nil, OBJC_ASSOCIATION_RETAIN);
	}
	[all makeObjectsPerformSelector:@selector(cancel)];
}
@end

// GUESS: PROVENANCE.md says why.
@implementation EFLocked (Object)
- (instancetype)initWithObject:(id)object
{
	if ((self = [super init])) objc_setAssociatedObject(self, @selector(getObject), object, OBJC_ASSOCIATION_RETAIN);
	return self;
}
- (id)getObject
{
	@synchronized (self) { return objc_getAssociatedObject(self, @selector(getObject)); }
}
- (void)performWhileLocked:(void (^)(id object))block
{
	@synchronized (self) { block(objc_getAssociatedObject(self, @selector(getObject))); }
}
@end

// GUESS: PROVENANCE.md says why.
@implementation EFScheduler (Queues)
+ (EFScheduler *)dispatchQueueSchedulerWithQueue:(dispatch_queue_t)queue
{
	EFScheduler *scheduler = [[self new] autorelease];
	objc_setAssociatedObject(scheduler, @selector(performBlock:), queue, OBJC_ASSOCIATION_RETAIN);
	return scheduler;
}
+ (EFScheduler *)mainThreadScheduler { return [self dispatchQueueSchedulerWithQueue:dispatch_get_main_queue()]; }
+ (EFScheduler *)globalAsyncScheduler { return [self dispatchQueueSchedulerWithQueue:dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0)]; }
+ (EFScheduler *)serialDispatchQueueSchedulerWithName:(NSString *)name
{
	return [self serialDispatchQueueSchedulerWithName:name qualityOfService:NSQualityOfServiceDefault];
}
+ (EFScheduler *)serialDispatchQueueSchedulerWithName:(NSString *)name qualityOfService:(NSQualityOfService)qualityOfService
{
	qos_class_t qos = qualityOfService == NSQualityOfServiceDefault ? QOS_CLASS_DEFAULT : (qos_class_t)qualityOfService; // the other values are the same
	dispatch_queue_t queue = dispatch_queue_create(name.UTF8String, dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, qos, 0));
	EFScheduler *scheduler = [self dispatchQueueSchedulerWithQueue:queue];
	dispatch_release(queue);
	return scheduler;
}
- (void)performBlock:(dispatch_block_t)block { dispatch_async(objc_getAssociatedObject(self, @selector(performBlock:)), block); }
- (void)performSyncBlock:(dispatch_block_t)block
{
	dispatch_queue_t queue = objc_getAssociatedObject(self, @selector(performBlock:));
	if (queue == dispatch_get_main_queue() && NSThread.isMainThread) block();
	else dispatch_sync(queue, block);
}
@end

// GUESS: PROVENANCE.md says why.
@implementation EFDevice (Current)
+ (EFDevice *)currentDevice
{
	static EFDevice *device;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ device = [self new]; });
	return device;
}
- (BOOL)isInternal { return NO; }
- (BOOL)isRunningNative { return YES; }
@end

__attribute__((visibility("hidden"))) @interface DarlingEFBlockObserverState : NSObject {
@public
	void (^_resultBlock)(id);
	void (^_completionBlock)(void);
	void (^_failureBlock)(NSError *);
	BOOL _terminated;
}
@end

@implementation DarlingEFBlockObserverState
- (void)dealloc
{
	[_resultBlock release];
	[_completionBlock release];
	[_failureBlock release];
	[super dealloc];
}
@end

static DarlingEFBlockObserverState *ef_block_observer_state_retain(id self)
{
	DarlingEFBlockObserverState *state = nil;
	@autoreleasepool {
		state = [objc_getAssociatedObject(self, @selector(observerDidReceiveResult:)) retain];
	}
	return state;
}

static void ef_block_observer_terminate(id self, BOOL isFailure, NSError *error)
{
	DarlingEFBlockObserverState *state = ef_block_observer_state_retain(self);
	if (!state) return;
	void (^resultBlock)(id) = nil;
	void (^completionBlock)(void) = nil;
	void (^failureBlock)(NSError *) = nil;
	BOOL shouldInvoke = NO;
	@synchronized (state) {
		if (!state->_terminated) {
			state->_terminated = YES;
			shouldInvoke = YES;
			resultBlock = state->_resultBlock; state->_resultBlock = nil;
			completionBlock = state->_completionBlock; state->_completionBlock = nil;
			failureBlock = state->_failureBlock; state->_failureBlock = nil;
		}
	}
	@try {
		if (shouldInvoke) {
			if (isFailure) {
				if (failureBlock) failureBlock(error);
			} else if (completionBlock) {
				completionBlock();
			}
		}
	} @finally {
		[resultBlock release];
		[completionBlock release];
		[failureBlock release];
		[state release];
	}
}

// GUESS: PROVENANCE.md says why.
@implementation EFObserver (Observers)
+ (id)observerWithResultBlock:(void (^)(id result))resultBlock
{
	return [self observerWithResultBlock:resultBlock completionBlock:nil failureBlock:nil];
}
+ (id)observerWithResultBlock:(void (^)(id result))resultBlock completionBlock:(void (^)(void))completionBlock failureBlock:(void (^)(NSError *error))failureBlock
{
	_EFBlockObserver *observer = [[_EFBlockObserver new] autorelease];
	DarlingEFBlockObserverState *state = [DarlingEFBlockObserverState new];
	state->_resultBlock = [resultBlock copy];
	state->_completionBlock = [completionBlock copy];
	state->_failureBlock = [failureBlock copy];
	objc_setAssociatedObject(observer, @selector(observerDidReceiveResult:), state, OBJC_ASSOCIATION_RETAIN);
	[state release];
	return observer;
}
- (void)observerDidReceiveResult:(id)result { (void)result; }
- (void)observerDidComplete {}
- (void)observerDidFailWithError:(NSError *)error { (void)error; }
@end

@implementation _EFBlockObserver (Observers)
- (void)observerDidReceiveResult:(id)result
{
	DarlingEFBlockObserverState *state = ef_block_observer_state_retain(self);
	if (!state) return;
	void (^block)(id) = nil;
	@synchronized (state) {
		if (!state->_terminated) block = [state->_resultBlock retain];
	}
	@try {
		if (block) block(result);
	} @finally {
		[block release];
		[state release];
	}
}
- (void)observerDidComplete
{
	ef_block_observer_terminate(self, NO, nil);
}
- (void)observerDidFailWithError:(NSError *)error
{
	ef_block_observer_terminate(self, YES, error);
}
@end

__attribute__((visibility("hidden"))) @interface DarlingEFSubscriptionBox : NSObject {
@public
	id _observer;
}
@end

@implementation DarlingEFSubscriptionBox
- (void)dealloc
{
	[_observer release];
	[super dealloc];
}
@end

__attribute__((visibility("hidden"))) @interface DarlingEFManualState : NSObject {
@public
	NSMutableArray *_boxes;
	int _terminalState; // 0 = open, 1 = completed, 2 = failed
	NSError *_failureError;
}
@end

@implementation DarlingEFManualState
- (instancetype)init
{
	if ((self = [super init])) _boxes = [NSMutableArray new];
	return self;
}
- (void)dealloc
{
	[_boxes release];
	[_failureError release];
	[super dealloc];
}
@end

__attribute__((visibility("hidden"))) @interface DarlingEFSubscriptionCanceler : NSObject {
@public
	DarlingEFManualState *_state;
	DarlingEFSubscriptionBox *_box;
}
@end

@implementation DarlingEFSubscriptionCanceler
- (void)cancel
{
	DarlingEFManualState *state = nil;
	DarlingEFSubscriptionBox *box = nil;
	@synchronized (self) {
		state = _state; _state = nil;
		box = _box; _box = nil;
	}
	if (state && box) {
		id droppedObserver = nil;
		@synchronized (state) {
			[state->_boxes removeObjectIdenticalTo:box];
			droppedObserver = box->_observer;
			box->_observer = nil;
		}
		[droppedObserver release];
	}
	[box release];
	[state release];
}
- (void)dealloc
{
	[_box release];
	[_state release];
	[super dealloc];
}
@end

static DarlingEFManualState *ef_manual_state_retain(id self, BOOL create)
{
	DarlingEFManualState *state = nil;
	@autoreleasepool {
		@synchronized (self) {
			state = [objc_getAssociatedObject(self, @selector(subscribe:)) retain];
			if (!state && create) {
				state = [DarlingEFManualState new];
				objc_setAssociatedObject(self, @selector(subscribe:), state, OBJC_ASSOCIATION_RETAIN);
			}
		}
	}
	return state;
}

static void ef_manual_terminate(id self, int terminalState, NSError *error)
{
	DarlingEFManualState *state = ef_manual_state_retain(self, YES);
	NSError *retainedError = [error retain];
	NSArray *snapshot = nil;
	@synchronized (state) {
		if (state->_terminalState != 0) {
			[retainedError release];
			[state release];
			return;
		}
		state->_terminalState = terminalState;
		if (terminalState == 2) state->_failureError = [retainedError retain];
		snapshot = [state->_boxes copy];
		[state->_boxes removeAllObjects];
	}
	@try {
		for (DarlingEFSubscriptionBox *box in snapshot) {
			id observer = nil;
			@synchronized (state) {
				observer = box->_observer;
				box->_observer = nil;
			}
			if (!observer) continue;
			@try {
				if (terminalState == 1) {
					if ([observer respondsToSelector:@selector(observerDidComplete)]) {
						[observer observerDidComplete];
					}
				} else if ([observer respondsToSelector:@selector(observerDidFailWithError:)]) {
					[observer observerDidFailWithError:retainedError];
				}
			} @finally {
				[observer release];
			}
		}
	} @finally {
		for (DarlingEFSubscriptionBox *box in snapshot) {
			id leftover = nil;
			@synchronized (state) {
				leftover = box->_observer;
				box->_observer = nil;
			}
			[leftover release];
		}
		[snapshot release];
		[retainedError release];
		[state release];
	}
}

// GUESS: PROVENANCE.md says why.
@implementation EFObservable (Observables)
+ (id)observableObserver { return [[_EFManualObservable new] autorelease]; }
- (EFCancelationToken *)subscribe:(id)observer
{
	(void)observer;
	return [[EFCancelationToken new] autorelease];
}
@end

@implementation _EFManualObservable (Observers)
- (EFCancelationToken *)subscribe:(id)observer
{
	EFCancelationToken *token = [[EFCancelationToken new] autorelease];
	if (!observer) return token;
	DarlingEFManualState *state = ef_manual_state_retain(self, YES);
	int terminalState = 0;
	NSError *failureError = nil;
	@synchronized (state) {
		terminalState = state->_terminalState;
		if (terminalState != 0) {
			failureError = [state->_failureError retain];
		} else {
			DarlingEFSubscriptionBox *box = [DarlingEFSubscriptionBox new];
			box->_observer = [observer retain];
			[state->_boxes addObject:box];
			DarlingEFSubscriptionCanceler *canceler = [DarlingEFSubscriptionCanceler new];
			canceler->_state = [state retain];
			canceler->_box = box;
			[token addCancelable:canceler];
			[canceler release];
		}
	}
	@try {
		if (terminalState == 1) {
			if ([observer respondsToSelector:@selector(observerDidComplete)]) {
				[observer observerDidComplete];
			}
		} else if (terminalState == 2) {
			if ([observer respondsToSelector:@selector(observerDidFailWithError:)]) {
				[observer observerDidFailWithError:failureError];
			}
		}
	} @finally {
		[failureError release];
		[state release];
	}
	return token;
}
- (void)observerDidReceiveResult:(id)result
{
	DarlingEFManualState *state = ef_manual_state_retain(self, NO);
	if (!state) return;
	id retainedResult = [result retain];
	NSArray *snapshot = nil;
	@synchronized (state) {
		if (state->_terminalState == 0 && state->_boxes.count > 0) {
			snapshot = [state->_boxes copy];
		}
	}
	@try {
		for (DarlingEFSubscriptionBox *box in snapshot) {
			id observer = nil;
			@synchronized (state) { observer = [box->_observer retain]; }
			if (!observer) continue;
			@try {
				if ([observer respondsToSelector:@selector(observerDidReceiveResult:)]) {
					[observer observerDidReceiveResult:retainedResult];
				}
			} @finally {
				[observer release];
			}
		}
	} @finally {
		[snapshot release];
		[retainedResult release];
		[state release];
	}
}
- (void)observerDidComplete
{
	ef_manual_terminate(self, 1, nil);
}
- (void)observerDidFailWithError:(NSError *)error
{
	ef_manual_terminate(self, 2, error);
}
@end

// The observed object, not retained. DarlingEFObservedEnd clears it.
__attribute__((visibility("hidden"))) @interface DarlingEFObserved : NSObject {
@public
	id _object;
}
@end

@implementation DarlingEFObserved
- (id)take
{
	@synchronized (self) {
		id object = _object;
		_object = nil;
		return object;
	}
}
@end

__attribute__((visibility("hidden"))) @interface DarlingEFObservation : EFCancelationToken {
@public
	DarlingEFObserved *_observed;
	NSString *_keyPath;
	BOOL _autoCancel;
	void (^_block)(NSDictionary *);
}
@end

// Associated with the observed object, so that it goes after the -dealloc of that object, in which a token may still be cancelled.
__attribute__((visibility("hidden"))) @interface DarlingEFObservedEnd : NSObject {
@public
	DarlingEFObserved *_observed;
	DarlingEFObservation *_token; // only one that does not cancel itself
}
@end

@implementation DarlingEFObservedEnd
- (void)dealloc
{
	[_observed take];
	[_observed release];
	[_token release];
	[super dealloc];
}
@end

@implementation DarlingEFObservation
- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	[self retain]; // the block may drop the last reference; not autoreleased, so that a later release still ends it
	@try { _block(change); } @finally { [self release]; }
}
- (void)cancel
{
	id object = [_observed take];
	[object removeObserver:self forKeyPath:_keyPath];
	[super cancel];
	if (object) objc_setAssociatedObject(object, self, nil, OBJC_ASSOCIATION_RETAIN); // may end self
}
- (void)dealloc
{
	if (_autoCancel) [self cancel];
	[_observed release];
	[_keyPath release];
	[_block release];
	[super dealloc];
}
@end

@implementation NSObject (EmailFoundationAdditions)
- (EFCancelationToken *)ef_observeKeyPath:(NSString *)keyPath options:(NSKeyValueObservingOptions)options autoCancelToken:(BOOL)autoCancel usingBlock:(void (^)(NSDictionary *change))block
{
	DarlingEFObservation *token = [[DarlingEFObservation new] autorelease];
	token->_observed = [DarlingEFObserved new];
	token->_keyPath = [keyPath copy];
	token->_autoCancel = autoCancel;
	token->_block = [block copy];
	[self addObserver:token forKeyPath:keyPath options:options context:NULL]; // may raise; the token knows no object until then
	token->_observed->_object = self;
	DarlingEFObservedEnd *end = [DarlingEFObservedEnd new];
	end->_observed = [token->_observed retain];
	end->_token = autoCancel ? nil : [token retain];
	objc_setAssociatedObject(self, token, end, OBJC_ASSOCIATION_RETAIN);
	[end release];
	return token;
}
@end

@implementation NSError (EmailFoundationAdditions)
- (BOOL (^)(NSString *, NSInteger))ef_match
{
	return [[^BOOL(NSString *domain, NSInteger code) { return self.code == code && [self.domain isEqual:domain]; } copy] autorelease];
}
@end

@implementation NSArray (EmailFoundationAdditions)
- (BOOL)ef_all:(BOOL (^)(id object))test
{
	for (id object in self) if (!test(object)) return NO;
	return YES;
}
- (BOOL)ef_any:(BOOL (^)(id object))test
{
	for (id object in self) if (test(object)) return YES;
	return NO;
}
- (id)ef_firstObjectPassingTest:(BOOL (^)(id object))test
{
	for (id object in self) if (test(object)) return object;
	return nil;
}
- (NSArray *)ef_filter:(BOOL (^)(id object))test
{
	NSMutableArray *result = [NSMutableArray array];
	for (id object in self) if (test(object)) [result addObject:object];
	return result;
}
- (NSArray *)ef_map:(id (^)(id object))map
{
	NSMutableArray *result = [NSMutableArray arrayWithCapacity:self.count];
	for (id object in self) {
		id mapped = map(object);
		[result addObject:mapped ? mapped : [NSNull null]];
	}
	return result;
}
- (NSArray *)ef_compactMap:(id (^)(id object))map
{
	NSMutableArray *result = [NSMutableArray array];
	for (id object in self) [result ef_addOptionalObject:map(object)];
	return result;
}
- (NSArray *)ef_arrayByAddingAbsentObjectsFromArray:(NSArray *)otherArray
{
	NSMutableArray *result = [NSMutableArray arrayWithArray:self];
	NSMutableSet *seen = [NSMutableSet setWithArray:self];
	for (id object in otherArray) {
		if (![seen containsObject:object]) {
			[seen addObject:object];
			[result addObject:object];
		}
	}
	return result;
}
- (NSString *)ef_shortDescriptionStringWithLimit:(NSUInteger)limit
{
	NSUInteger count = MIN(limit, self.count);
	NSString *shown = [[self subarrayWithRange:NSMakeRange(0, count)] componentsJoinedByString:@", "];
	return count == self.count ? [NSString stringWithFormat:@"[%@]", shown] : [NSString stringWithFormat:@"[%@; %lu in all]", shown, (unsigned long)self.count];
}
@end

@implementation NSMutableArray (EmailFoundationAdditions)
- (BOOL)ef_addObjectIfAbsent:(id)object
{
	if ([self containsObject:object]) return NO;
	[self addObject:object];
	return YES;
}
- (void)ef_addOptionalObject:(id)object
{
	if (object) [self addObject:object];
}
@end

@implementation NSMutableDictionary (EmailFoundationAdditions)
- (void)ef_setOptionalObject:(id)object forKey:(id<NSCopying>)key { if (object) [self setObject:object forKey:key]; }
@end

@implementation NSSet (EmailFoundationAdditions)
- (NSSet *)ef_filter:(BOOL (^)(id object))test
{
	NSMutableSet *result = [NSMutableSet set];
	for (id object in self) if (test(object)) [result addObject:object];
	return result;
}
@end

@implementation NSMutableSet (EmailFoundationAdditions)
- (void)ef_removeObjectsInArray:(NSArray *)array
{
	for (id object in array) [self removeObject:object];
}
@end

// GUESS: PROVENANCE.md says why. The block runs once, with the last result, when no newer one came for the interval.
@implementation EFDebouncer (Debounce)
static char debouncerInterval, debouncerScheduler, debouncerBlock, debouncerTurn;
// GUESS: the type of startAfter is not known. If it is a floating-point number and not a flag, the caller passes it in a
// floating-point register and the block one general register earlier (arm64 and x86_64): block is then read wrongly.
- (instancetype)initWithTimeInterval:(NSTimeInterval)interval scheduler:(id)scheduler startAfter:(BOOL)startAfter block:(void (^)(id result))block
{
	(void)startAfter;
	if ((self = [super init])) {
		objc_setAssociatedObject(self, &debouncerInterval, [NSNumber numberWithDouble:interval], OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(self, &debouncerScheduler, scheduler, OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(self, &debouncerBlock, block, OBJC_ASSOCIATION_COPY);
	}
	return self;
}
- (void)debounceResult:(id)result
{
	NSUInteger turn;
	@synchronized (self) {
		turn = [objc_getAssociatedObject(self, &debouncerTurn) unsignedIntegerValue] + 1;
		objc_setAssociatedObject(self, &debouncerTurn, [NSNumber numberWithUnsignedInteger:turn], OBJC_ASSOCIATION_RETAIN);
	}
	double seconds = [objc_getAssociatedObject(self, &debouncerInterval) doubleValue];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX(seconds, 0.0) * NSEC_PER_SEC)), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		@synchronized (self) {
			if (turn != [objc_getAssociatedObject(self, &debouncerTurn) unsignedIntegerValue]) return;
		}
		void (^block)(id) = objc_getAssociatedObject(self, &debouncerBlock);
		if (!block) return;
		id scheduler = objc_getAssociatedObject(self, &debouncerScheduler);
		dispatch_block_t run = ^{ block(result); };
		if ([scheduler respondsToSelector:@selector(performBlock:)]) [scheduler performBlock:run];
		else dispatch_async(dispatch_get_main_queue(), run);
	});
}
@end

@implementation _EFManualObservable (Replay)
- (id)replay:(NSUInteger)count
{
	(void)count;
	DARLING_NOT_IMPLEMENTED();
	return self; // nothing is replayed
}
@end
