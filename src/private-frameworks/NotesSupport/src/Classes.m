/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>

#define IC_SHARED(name) \
	+(instancetype)name \
	{ \
		static id instance; \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ instance = [[self alloc] init]; }); \
		return instance; \
	}

@implementation ICAccountUtilities
IC_SHARED(sharedInstance)

+ (void)registerStateHandler
{
}

- (NSArray *)allICloudACAccounts
{
	return [NSArray array];
}

- (BOOL)primaryICloudAccountEnabled
{
	return NO;
}

- (BOOL)didChooseToMigratePrimaryICloudAccount
{
	return NO;
}

- (id)primaryICloudACAccount
{
	return nil;
}
@end

@implementation ICAppGroupDefaults
+ (NSUserDefaults *)sharedAppGroupDefaults
{
	return [NSUserDefaults standardUserDefaults];
}
@end

@implementation ICArchive
+ (NSString *)userDefaultsKey
{
	return @"userDefaultsKey";
}
+ (NSString *)universalTypeIdentifier
{
	return @"public.archive";
}
@end

@implementation ICAssert
+ (void)handleFailedAssertWithCondition:(const void *)condition
                           functionName:(const void *)functionName
                          simulateCrash:(BOOL)simulateCrash
                              showAlert:(BOOL)showAlert
                                 format:(NSString *)format, ...
{
	va_list arguments;
	va_start(arguments, format);
	NSString *message = format ? [[NSString alloc] initWithFormat:format arguments:arguments] : nil;
	va_end(arguments);
	NSLog(@"NotesSupport: assertion failed: %@", message);
	[message release];
}
@end

@implementation ICBaseSearchIndexerDataSource
@end

@implementation ICDateHeadersUtilities
static NSInteger defaultDateHeadersType;

+ (NSInteger)defaultDateHeadersType
{
	return __atomic_load_n(&defaultDateHeadersType, __ATOMIC_RELAXED);
}

+ (void)setDefaultDateHeadersType:(NSInteger)type
{
	__atomic_store_n(&defaultDateHeadersType, type, __ATOMIC_RELAXED);
}
@end

@implementation ICDeviceSupport
+ (BOOL)isRunningUnitTests
{
	return NO;
}
@end

@implementation ICFolderCustomNoteSortType
+ (NSArray *)sortTypeOrderValues
{
	return [NSArray array];
}

+ (NSInteger)tagForSortTypeDirection:(NSInteger)direction
{
	return direction;
}
@end

@implementation ICIndexerStateHandler
+ (void)registerStateHandler
{
}
@end

@implementation ICLaunchConfiguration
IC_SHARED(currentConfiguration)

- (NSUInteger)environment
{
	return 0;
}

- (NSString *)cloudAccountArchiveName
{
	return nil;
}

- (NSString *)localAccountArchiveName
{
	return nil;
}
@end

@implementation ICModelAvailabilityManager
IC_SHARED(sharedInstance)

- (void)fetchAndCacheAsyncAvailabilities:(id)argument
{
	(void)argument;
}

- (BOOL)supportsCallTranscription
{
	return NO;
}

- (BOOL)supportsPrivateCloudComputeSummary
{
	return NO;
}
@end

@implementation ICNoteListSortUtilities
+ (void)upgradeLegacySortTypeToNewSortTypeIfNecessary
{
}

+ (NSArray *)sortDescriptorsForCurrentTypeIncludingPinnedNotes:(BOOL)includingPinnedNotes
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"NotesSupport: sortDescriptorsForCurrentTypeIncludingPinnedNotes: is not implemented");
	});
	return [NSArray array];
}

+ (NSInteger)currentNoteListSortType
{
	return 0;
}

+ (NSInteger)tagForSortType:(NSInteger)sortType
{
	return sortType;
}
@end

@implementation ICNoteSnippetUtilities
@end

@implementation ICPaths
@end

@implementation ICPersistenceConfiguration {
	id _modernViewContext;
	id _legacyViewContext;
	id _makeModernBackgroundContext;
	id _makeLegacyBackgroundContext;
}

- (void)dealloc
{
	[_modernViewContext release];
	[_legacyViewContext release];
	[_makeModernBackgroundContext release];
	[_makeLegacyBackgroundContext release];
	[super dealloc];
}

- (id)modernViewContext
{
	return _modernViewContext;
}

- (void)setModernViewContext:(id)context
{
	id previous = _modernViewContext;
	_modernViewContext = [context retain];
	[previous release];
}

- (id)legacyViewContext
{
	return _legacyViewContext;
}

- (void)setLegacyViewContext:(id)context
{
	id previous = _legacyViewContext;
	_legacyViewContext = [context retain];
	[previous release];
}

- (id)makeModernBackgroundContext
{
	return _makeModernBackgroundContext;
}

- (void)setMakeModernBackgroundContext:(id)block
{
	id previous = _makeModernBackgroundContext;
	_makeModernBackgroundContext = [block copy];
	[previous release];
}

- (id)makeLegacyBackgroundContext
{
	return _makeLegacyBackgroundContext;
}

- (void)setMakeLegacyBackgroundContext:(id)block
{
	id previous = _makeLegacyBackgroundContext;
	_makeLegacyBackgroundContext = [block copy];
	[previous release];
}

- (id)modernBackgroundContext
{
	return nil;
}

- (id)legacyBackgroundContext
{
	return nil;
}
@end

@implementation ICReachability
IC_SHARED(sharedReachabilityForInternetConnection)

- (NSInteger)currentReachabilityStatus
{
	return 0;
}

- (BOOL)startNotifier
{
	return NO;
}
@end

@implementation ICSearchIndexer
IC_SHARED(sharedIndexer)

- (void)reindexIfNecessaryWithDelegate:(id)delegate
{
	(void)delegate;
}
@end

@implementation ICSettingsUtilities
+ (void)synchronizeSettingsWithUserDefaultsForKeys:(id)keys
{
}

+ (id)objectForKey:(NSString *)key
{
	return key != nil ? [[ICAppGroupDefaults sharedAppGroupDefaults] objectForKey:key] : nil;
}

+ (void)setObject:(id)object forKey:(NSString *)key
{
	if (key != nil)
		[[ICAppGroupDefaults sharedAppGroupDefaults] setObject:object forKey:key];
}

+ (void)setBool:(BOOL)value forKey:(NSString *)key
{
	if (key != nil)
		[[ICAppGroupDefaults sharedAppGroupDefaults] setBool:value forKey:key];
}
@end

@implementation ICStateHandler
+ (void)addStateHandlerWithName:(NSString *)name sysdiagnoseOnly:(BOOL)sysdiagnoseOnly stateBlock:(id)stateBlock
{
	(void)name;
	(void)sysdiagnoseOnly;
	(void)stateBlock;
}
@end

@implementation ICUtilities
@end

@implementation ICWidget {
	BOOL _reloadsTimelinesAutomatically;
}
IC_SHARED(sharedWidget)

- (void)setReloadsTimelinesAutomatically:(BOOL)reloads
{
	_reloadsTimelinesAutomatically = reloads;
}
@end

@implementation ICMutableBool
- (BOOL)value
{
	return _boolValue;
}

- (void)setValue:(BOOL)value
{
	_boolValue = value;
}
@end

@implementation ICSelectorDelayer {
	id _target;
	SEL _selector;
	NSTimeInterval _delay;
	BOOL _waitsForRequestsToStop;
	BOOL _callsOnMainThread;
	BOOL _pending;
	NSUInteger _requests;
}

- (instancetype)initWithTarget:(id)target selector:(SEL)selector delay:(NSTimeInterval)delay
{
	return [self initWithTarget:target
	                   selector:selector
	                      delay:delay
	waitToFireUntilRequestsStop:YES
	           callOnMainThread:YES];
}

- (instancetype)initWithTarget:(id)target
                      selector:(SEL)selector
                         delay:(NSTimeInterval)delay
   waitToFireUntilRequestsStop:(BOOL)waitToFireUntilRequestsStop
              callOnMainThread:(BOOL)callOnMainThread
{
	if ((self = [super init])) {
		/* Not retained: a delayer is usually owned by its target. */
		_target = target;
		_selector = selector;
		_delay = delay;
		_waitsForRequestsToStop = waitToFireUntilRequestsStop;
		_callsOnMainThread = callOnMainThread;
	}
	return self;
}

- (void)requestFire
{
	/* The block retains the target, so it cannot be called after it is gone, whichever threads ask. */
	id target = _target;
	NSUInteger request = __atomic_add_fetch(&_requests, 1, __ATOMIC_RELAXED);
	if (!_waitsForRequestsToStop && __atomic_exchange_n(&_pending, YES, __ATOMIC_ACQ_REL))
		return;
	dispatch_queue_t queue = _callsOnMainThread ? dispatch_get_main_queue() : dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(_delay * NSEC_PER_SEC)), queue, ^{
		if (!_waitsForRequestsToStop)
			__atomic_store_n(&_pending, NO, __ATOMIC_RELEASE);
		else if (request != __atomic_load_n(&_requests, __ATOMIC_RELAXED))
			return;
		[target performSelector:_selector withObject:self];
	});
}

@end

@implementation ICNoCopyDictionary {
	CFMutableDictionaryRef _storage;
}

- (instancetype)initWithCapacity:(NSUInteger)capacity
{
	if ((self = [super init])) {
		_storage = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	}
	return self;
}

- (instancetype)init
{
	return [self initWithCapacity:0];
}

- (void)dealloc
{
	if (_storage)
		CFRelease(_storage);
	[super dealloc];
}

- (NSUInteger)count
{
	return CFDictionaryGetCount(_storage);
}

- (id)objectForKey:(id)key
{
	return key ? (id)CFDictionaryGetValue(_storage, key) : nil;
}

- (NSEnumerator *)keyEnumerator
{
	return [[(NSDictionary *)_storage allKeys] objectEnumerator];
}

- (void)setObject:(id)object forKey:(id<NSCopying>)key
{
	if (object == nil || key == nil)
		[NSException raise:NSInvalidArgumentException format:@"ICNoCopyDictionary: nil key or object"];
	CFDictionarySetValue(_storage, key, object);
}

- (void)removeObjectForKey:(id)key
{
	if (key)
		CFDictionaryRemoveValue(_storage, key);
}

@end
