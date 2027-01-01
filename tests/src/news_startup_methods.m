// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Startup methods of NewsCore (FCTaskScheduler, NSArray+FCAdditions, NSOperationQueue+FCAdditions,
// FCAppleAccount, FCAccountActionQueue, NSDate+FCAdditions, NSProcessInfo+FCAdditions, NSURLRequest+FCAdditions),
// NewsFoundation (NFUnfairLock, NFLazy) and NewsServicesInternal (NSSUserDefaultsDataDestructionItem, UIApplication -key_window).

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

@interface FCTaskScheduler : NSObject
+ (dispatch_queue_t)lowPriorityQueue;
+ (void)scheduleLowPriorityBlock:(dispatch_block_t)block;
+ (void)pushHighPriorityTaskInFlight;
+ (void)popHighPriorityTaskInFlight;
@end

@interface NSArray (FCAdditions)
- (NSArray *)fc_subarrayUpToCountInclusive:(NSUInteger)count;
- (BOOL)fc_containsObjectPassingTest:(BOOL (^)(id obj))test;
@end

@interface NSOperationQueue (FCAdditions)
+ (NSOperationQueue *)fc_sharedConcurrentQueue;
@end

@interface FCAppleAccount : NSObject
+ (instancetype)sharedAccount;
@end

@interface FCAccountActionQueue : NSObject
- (instancetype)initWithFileURL:(NSURL *)fileURL;
@end

@interface NSSUserDefaultsDataDestructionItem : NSObject
- (instancetype)initWithUserDefaults:(NSUserDefaults *)userDefaults domainName:(NSString *)domainName stickyKeys:(id)stickyKeys;
@end

@interface NSDate (FCAdditions)
- (BOOL)fc_isEarlierThan:(NSDate *)date;
@end

@interface NSProcessInfo (FCAdditions)
- (NSDate *)fc_processLaunchDate;
@end

@interface NSURLRequest (FCAdditions)
+ (void)setupFeldsparUserAgent;
@end

@interface NFUnfairLock : NSObject <NSLocking>
- (instancetype)initWithOptions:(NSInteger)options;
- (void)performWithLockSync:(void (^)(void))block;
@end

@interface NFLazy : NSObject
- (instancetype)initWithConstructor:(id (^)(void))constructor;
- (id)value;
@end

static int failures = 0;

static void expect(BOOL cond, const char *label)
{
	if (cond) return;
	printf("FAIL: %s\n", label);
	failures++;
}

static void testTaskScheduler(void)
{
	Class cls = NSClassFromString(@"FCTaskScheduler");
	expect(cls != Nil, "FCTaskScheduler class present");
	if (!cls) return;

	dispatch_queue_t q1 = [cls lowPriorityQueue];
	dispatch_queue_t q2 = [cls lowPriorityQueue];
	expect(q1 != NULL, "lowPriorityQueue is non-null");
	expect(q1 == q2, "lowPriorityQueue returns a singleton queue");
	expect(q1 != dispatch_get_main_queue(), "lowPriorityQueue is not the main queue");

	if (q1 != NULL) {
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block BOOL ran = NO;
		dispatch_async(q1, ^{
			ran = YES;
			dispatch_semaphore_signal(sem);
		});
		long waited = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		if (waited == 0) dispatch_release(sem);
		expect(waited == 0 && ran, "dispatch_async onto lowPriorityQueue runs block");
	}

	[cls pushHighPriorityTaskInFlight];
	[cls pushHighPriorityTaskInFlight];
	[cls scheduleLowPriorityBlock:nil];

	dispatch_semaphore_t sem2 = dispatch_semaphore_create(0);
	__block BOOL scheduledRan = NO;
	[cls scheduleLowPriorityBlock:^{
		scheduledRan = YES;
		dispatch_semaphore_signal(sem2);
	}];
	long waited2 = dispatch_semaphore_wait(sem2, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
	if (waited2 == 0) dispatch_release(sem2);
	expect(waited2 == 0 && scheduledRan, "scheduleLowPriorityBlock runs while high-priority tasks are in flight");

	[cls popHighPriorityTaskInFlight];
	[cls popHighPriorityTaskInFlight];
	[cls popHighPriorityTaskInFlight];
	expect([cls performSelector:@selector(darlingUnknownTaskSchedulerSelector)] == nil,
		"FCTaskScheduler keeps stub forwarding for unknown selectors");
}

static void testArraySubarray(void)
{
	NSArray *empty = @[];
	expect([empty respondsToSelector:@selector(fc_subarrayUpToCountInclusive:)],
		"NSArray responds to fc_subarrayUpToCountInclusive:");
	if (![empty respondsToSelector:@selector(fc_subarrayUpToCountInclusive:)]) return;

	NSArray *emptyZero = [empty fc_subarrayUpToCountInclusive:0];
	NSArray *emptyFive = [empty fc_subarrayUpToCountInclusive:5];
	expect(emptyZero != nil && [emptyZero count] == 0, "empty array count 0");
	expect(emptyFive != nil && [emptyFive count] == 0, "empty array count 5");

	NSArray *items = @[ @"a", @"b", @"c" ];
	expect([[items fc_subarrayUpToCountInclusive:0] isEqualToArray:@[]], "prefix of 0 elements");
	expect([[items fc_subarrayUpToCountInclusive:2] isEqualToArray:(@[ @"a", @"b" ])], "prefix of 2 elements");
	expect([[items fc_subarrayUpToCountInclusive:3] isEqualToArray:items], "prefix equal to count");
	expect([[items fc_subarrayUpToCountInclusive:10] isEqualToArray:items], "prefix exceeding count");

	NSMutableArray *mut = [NSMutableArray arrayWithObjects:@"x", @"y", nil];
	NSArray *copy = [mut fc_subarrayUpToCountInclusive:5];
	[mut addObject:@"z"];
	expect([copy isEqualToArray:(@[ @"x", @"y" ])], "mutable receiver returns independent copy");
}

static void testUnfairLockOptions(void)
{
	Class cls = NSClassFromString(@"NFUnfairLock");
	expect(cls != Nil, "NFUnfairLock class present");
	if (!cls) return;

	expect([cls instancesRespondToSelector:@selector(initWithOptions:)],
		"NFUnfairLock responds to initWithOptions:");
	if (![cls instancesRespondToSelector:@selector(initWithOptions:)]) return;

	NFUnfairLock *plain = [[cls alloc] initWithOptions:0];
	expect(plain != nil, "initWithOptions:0 succeeds");
	if (plain) {
		__block long total = 0;
		dispatch_apply(8, dispatch_get_global_queue(0, 0), ^(size_t idx) {
			(void)idx;
			for (int k = 0; k < 1000; k++) {
				[plain lock];
				total++;
				[plain unlock];
			}
		});
		expect(total == 8000, "options 0 lock serializes 8 threads");
		[plain release];
	}

	NFUnfairLock *recursive = [[cls alloc] initWithOptions:1];
	expect(recursive != nil, "initWithOptions:1 succeeds");
	if (recursive) {
		[recursive lock];
		[recursive lock];
		[recursive unlock];
		[recursive unlock];

		__block long total = 0;
		dispatch_apply(8, dispatch_get_global_queue(0, 0), ^(size_t idx) {
			(void)idx;
			for (int k = 0; k < 1000; k++) {
				[recursive lock];
				[recursive lock];
				total++;
				[recursive unlock];
				[recursive unlock];
			}
		});
		expect(total == 8000, "options 1 lock supports recursion and serializes 8 threads");
		[recursive release];
	}
}

static void testLazy(void)
{
	Class cls = NSClassFromString(@"NFLazy");
	expect(cls != Nil, "NFLazy class present");
	if (!cls) return;

	__block _Atomic(int) calls = 0;
	NFLazy *lazy = [[cls alloc] initWithConstructor:^id {
		atomic_fetch_add(&calls, 1);
		return [NSString stringWithFormat:@"constructed-lazy-value-%d", 42];
	}];
	expect(lazy != nil, "NFLazy initWithConstructor: succeeds");
	expect(atomic_load(&calls) == 0, "constructor not invoked before value");

	__block _Atomic(int) matches = 0;
	dispatch_apply(8, dispatch_get_global_queue(0, 0), ^(size_t idx) {
		(void)idx;
		@autoreleasepool {
			id v = [lazy value];
			if ([v isEqualToString:@"constructed-lazy-value-42"]) atomic_fetch_add(&matches, 1);
		}
	});
	expect(atomic_load(&calls) == 1, "constructor invoked exactly once across 8 threads");
	expect(atomic_load(&matches) == 8, "all 8 threads received constructed value");
	expect([lazy value] == [lazy value], "value returns the same cached instance");
	expect([lazy performSelector:@selector(darlingUnknownLazySelector)] == nil,
		"NFLazy keeps stub forwarding for unknown selectors");
	[lazy release];

	__block int nilCalls = 0;
	NFLazy *nilLazy = [[cls alloc] initWithConstructor:^id {
		nilCalls++;
		return nil;
	}];
	expect([nilLazy value] == nil && [nilLazy value] == nil && nilCalls == 1,
		"nil constructor result is cached and constructor runs once");
	[nilLazy release];

	NFLazy *noCtor = [[cls alloc] initWithConstructor:nil];
	expect(noCtor != nil && [noCtor value] == nil, "nil constructor block handled safely");
	[noCtor release];
}

static void testArrayContainsObjectPassingTest(void)
{
	NSArray *empty = @[];
	expect([empty respondsToSelector:@selector(fc_containsObjectPassingTest:)],
		"NSArray responds to fc_containsObjectPassingTest:");
	if (![empty respondsToSelector:@selector(fc_containsObjectPassingTest:)]) return;

	expect(![empty fc_containsObjectPassingTest:^BOOL(id obj) { (void)obj; return YES; }],
		"empty array never contains matching object");
	expect(![@[ @"a", @"b" ] fc_containsObjectPassingTest:nil],
		"nil predicate returns NO");

	NSArray *items = @[ @"alpha", @"beta", @"gamma" ];
	__block int visited = 0;
	BOOL found = [items fc_containsObjectPassingTest:^BOOL(id obj) {
		visited++;
		return [obj isEqualToString:@"beta"];
	}];
	expect(found && visited == 2, "predicate short-circuits on matching element");

	visited = 0;
	BOOL missing = [items fc_containsObjectPassingTest:^BOOL(id obj) {
		visited++;
		return [obj isEqualToString:@"delta"];
	}];
	expect(!missing && visited == 3, "non-matching predicate visits all elements and returns NO");

	NSMutableArray *mut = [NSMutableArray arrayWithObjects:@1, @2, @3, nil];
	expect([mut fc_containsObjectPassingTest:^BOOL(id obj) { return [obj intValue] == 3; }],
		"mutable array finds last element");
}

static void testSharedConcurrentQueue(void)
{
	expect([NSOperationQueue respondsToSelector:@selector(fc_sharedConcurrentQueue)],
		"NSOperationQueue responds to fc_sharedConcurrentQueue");
	if (![NSOperationQueue respondsToSelector:@selector(fc_sharedConcurrentQueue)]) return;

	NSOperationQueue *q1 = [NSOperationQueue fc_sharedConcurrentQueue];
	NSOperationQueue *q2 = [NSOperationQueue fc_sharedConcurrentQueue];
	expect(q1 != nil, "fc_sharedConcurrentQueue is non-nil");
	expect(q1 == q2, "fc_sharedConcurrentQueue returns singleton");
	expect(q1 != [NSOperationQueue mainQueue], "fc_sharedConcurrentQueue is not mainQueue");
	expect([q1 maxConcurrentOperationCount] == NSOperationQueueDefaultMaxConcurrentOperationCount,
		"fc_sharedConcurrentQueue uses default concurrent max count");

	dispatch_semaphore_t semA = dispatch_semaphore_create(0);
	dispatch_semaphore_t semB = dispatch_semaphore_create(0);
	dispatch_group_t group = dispatch_group_create();
	__block _Atomic(int) rendezvousOK = 0;

	dispatch_group_enter(group);
	[q1 addOperationWithBlock:^{
		dispatch_semaphore_signal(semA);
		if (dispatch_semaphore_wait(semB, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0)
			atomic_fetch_add(&rendezvousOK, 1);
		dispatch_group_leave(group);
	}];

	dispatch_group_enter(group);
	[q1 addOperationWithBlock:^{
		dispatch_semaphore_signal(semB);
		if (dispatch_semaphore_wait(semA, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0)
			atomic_fetch_add(&rendezvousOK, 1);
		dispatch_group_leave(group);
	}];

	long groupWaited = dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 6 * NSEC_PER_SEC));
	if (groupWaited == 0) {
		dispatch_release(semA);
		dispatch_release(semB);
		dispatch_release(group);
	}
	expect(groupWaited == 0 && atomic_load(&rendezvousOK) == 2,
		"fc_sharedConcurrentQueue executes two operations concurrently");
}

static void testUnfairLockPerformWithLockSync(void)
{
	Class cls = NSClassFromString(@"NFUnfairLock");
	if (!cls) return;
	expect([cls instancesRespondToSelector:@selector(performWithLockSync:)],
		"NFUnfairLock responds to performWithLockSync:");
	if (![cls instancesRespondToSelector:@selector(performWithLockSync:)]) return;

	NFUnfairLock *plain = [[cls alloc] initWithOptions:0];
	[plain performWithLockSync:nil];
	__block long total = 0;
	dispatch_apply(8, dispatch_get_global_queue(0, 0), ^(size_t idx) {
		(void)idx;
		for (int k = 0; k < 1000; k++) {
			[plain performWithLockSync:^{ total++; }];
		}
	});
	expect(total == 8000, "performWithLockSync: serializes 8 threads on options 0 lock");

	BOOL caught = NO;
	@try {
		[plain performWithLockSync:^{
			[NSException raise:@"NFTestException" format:@"unlock on throw"];
		}];
	} @catch (NSException *ex) {
		caught = [[ex name] isEqualToString:@"NFTestException"];
	}
	__block BOOL ranAfterThrow = NO;
	[plain performWithLockSync:^{ ranAfterThrow = YES; }];
	expect(caught && ranAfterThrow, "performWithLockSync: unlocks when block throws");
	[plain release];

	NFUnfairLock *recursive = [[cls alloc] initWithOptions:1];
	__block int depth = 0;
	[recursive performWithLockSync:^{
		depth++;
		[recursive performWithLockSync:^{
			depth++;
		}];
	}];
	expect(depth == 2, "performWithLockSync: supports re-entrancy on options 1 lock");
	[recursive release];

	__block NFUnfairLock *ephemeral = [[cls alloc] initWithOptions:1];
	__block BOOL droppedSelf = NO;
	[ephemeral performWithLockSync:^{
		[ephemeral release];
		ephemeral = nil;
		droppedSelf = YES;
	}];
	expect(droppedSelf && ephemeral == nil, "performWithLockSync: retains self across block release");
}

static int trackersDeallocated;

// Stands for any argument, to see that an initializer keeps it and lets it go with its object.
@interface Tracker : NSObject <NSCopying>
@end

@implementation Tracker
- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}
- (void)dealloc
{
	trackersDeallocated++;
	[super dealloc];
}
@end

static void testStartupItems(void)
{
	Class account = NSClassFromString(@"FCAppleAccount");
	Class queue = NSClassFromString(@"FCAccountActionQueue");
	Class item = NSClassFromString(@"NSSUserDefaultsDataDestructionItem");
	expect(account && queue && item, "startup item classes present");
	if (!account || !queue || !item) return;

	id shared = [account sharedAccount];
	expect([shared isKindOfClass:account] && shared == [account sharedAccount], "sharedAccount returns one account");
	expect([shared performSelector:@selector(darlingUnknownAccountSelector)] == nil,
		"FCAppleAccount keeps stub forwarding for unknown selectors");

	id actions = [[queue alloc] initWithFileURL:[NSURL fileURLWithPath:@"/nonexistent/actionQueue"]];
	id destruction = [[item alloc] initWithUserDefaults:[NSUserDefaults standardUserDefaults]
		domainName:@"org.darlinghq.test" stickyKeys:@[ @"key" ]];
	NSMutableArray *items = [NSMutableArray array];
	@try {
		[items addObject:shared];
		[items addObject:actions];
		[items addObject:destruction];
	} @catch (NSException *exception) {
		printf("FAIL: %s\n", [[exception reason] UTF8String]);
		failures++;
	}
	expect([items count] == 3 && actions && destruction, "an array takes the account, the action queue and the destruction item");
	[actions release];
	[destruction release];

	id emptyQueue = [[queue alloc] initWithFileURL:nil];
	expect(emptyQueue != nil, "initWithFileURL:nil returns an object");
	[emptyQueue release];
	id emptyItem = [[item alloc] initWithUserDefaults:nil domainName:nil stickyKeys:nil];
	expect(emptyItem != nil, "destruction item with nil arguments returns an object");
	[emptyItem release];

	trackersDeallocated = 0;
	Tracker *url = [[Tracker alloc] init];
	id keeper = [[queue alloc] initWithFileURL:(NSURL *)url];
	[url release];
	expect(keeper && trackersDeallocated == 0, "initWithFileURL: keeps the URL");
	[keeper release];
	expect(trackersDeallocated == 1, "the action queue releases the URL");

	trackersDeallocated = 0;
	Tracker *defaults = [[Tracker alloc] init], *domain = [[Tracker alloc] init], *keys = [[Tracker alloc] init];
	keeper = [[item alloc] initWithUserDefaults:(NSUserDefaults *)defaults domainName:(NSString *)domain stickyKeys:keys];
	[defaults release];
	[domain release];
	[keys release];
	expect(keeper && trackersDeallocated == 0, "the destruction item keeps its three arguments");
	[keeper release];
	expect(trackersDeallocated == 3, "the destruction item releases its three arguments");
}

static void testDates(void)
{
	NSDate *earlier = [NSDate dateWithTimeIntervalSinceReferenceDate:100];
	NSDate *later = [NSDate dateWithTimeIntervalSinceReferenceDate:200];
	expect([NSDate instancesRespondToSelector:@selector(fc_isEarlierThan:)], "NSDate responds to fc_isEarlierThan:");
	if ([NSDate instancesRespondToSelector:@selector(fc_isEarlierThan:)]) {
		expect([earlier fc_isEarlierThan:later], "earlier date is earlier");
		expect(![later fc_isEarlierThan:earlier], "later date is not earlier");
		expect(![earlier fc_isEarlierThan:[NSDate dateWithTimeIntervalSinceReferenceDate:100]], "equal date is not earlier");
		expect(![earlier fc_isEarlierThan:nil], "no date is earlier than nil");
	}

	NSProcessInfo *process = [NSProcessInfo processInfo];
	expect([process respondsToSelector:@selector(fc_processLaunchDate)], "NSProcessInfo responds to fc_processLaunchDate");
	if ([process respondsToSelector:@selector(fc_processLaunchDate)]) {
		// nil on purpose: News compares file dates with it, so no date may count as earlier than the launch.
		NSDate *launch = [process fc_processLaunchDate];
		expect(launch == nil && [process fc_processLaunchDate] == nil, "fc_processLaunchDate is nil");
		expect(![[NSDate distantPast] fc_isEarlierThan:launch], "no date is earlier than the launch date");
	}

	expect([NSURLRequest respondsToSelector:@selector(setupFeldsparUserAgent)], "NSURLRequest responds to setupFeldsparUserAgent");
	if ([NSURLRequest respondsToSelector:@selector(setupFeldsparUserAgent)])
		[NSURLRequest setupFeldsparUserAgent];
}

// Stands for the application object: only -keyWindow is asked of it.
@interface KeyWindowOwner : NSObject
@property (nonatomic, assign) id keyWindow;
@end

@implementation KeyWindowOwner
@synthesize keyWindow = _keyWindow;
@end

static void testKeyWindow(void)
{
	Class application = NSClassFromString(@"UIApplication");
	SEL selector = NSSelectorFromString(@"key_window");
	expect([application instancesRespondToSelector:selector], "UIApplication responds to key_window");
	if (![application instancesRespondToSelector:selector]) return;

	id (*keyWindow)(id, SEL) = (id (*)(id, SEL))class_getMethodImplementation(application, selector);
	KeyWindowOwner *owner = [[KeyWindowOwner alloc] init];
	expect(keyWindow(owner, selector) == nil, "key_window is nil without a key window");
	owner.keyWindow = @"window";
	expect(keyWindow(owner, selector) == owner.keyWindow, "key_window is the key window");
	[owner release];
}

int main(void)
{
	@autoreleasepool {
		void *nc = dlopen("/System/Library/PrivateFrameworks/NewsCore.framework/NewsCore", RTLD_NOW);
		void *nf = dlopen("/System/Library/PrivateFrameworks/NewsFoundation.framework/NewsFoundation", RTLD_NOW);
		void *ns = dlopen("/System/iOSSupport/System/Library/PrivateFrameworks/NewsServicesInternal.framework/NewsServicesInternal", RTLD_NOW);
		expect(nc != NULL, "dlopen NewsCore");
		expect(ns != NULL, "dlopen NewsServicesInternal");
		expect(nf != NULL, "dlopen NewsFoundation");
		if (nc && nf) {
			testTaskScheduler();
			testArraySubarray();
			testArrayContainsObjectPassingTest();
			testSharedConcurrentQueue();
			testUnfairLockOptions();
			testUnfairLockPerformWithLockSync();
			testLazy();
			testDates();
		}
		if (nc && ns) testStartupItems();
		if (ns) testKeyWindow();
	}
	puts(failures ? "FAIL news startup methods" : "PASS news startup methods");
	return failures != 0;
}
