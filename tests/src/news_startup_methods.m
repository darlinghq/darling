// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Startup methods of NewsCore (FCTaskScheduler, NSArray+FCAdditions) and NewsFoundation (NFUnfairLock, NFLazy).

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
@end

@interface NFUnfairLock : NSObject <NSLocking>
- (instancetype)initWithOptions:(NSInteger)options;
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

int main(void)
{
	@autoreleasepool {
		void *nc = dlopen("/System/Library/PrivateFrameworks/NewsCore.framework/NewsCore", RTLD_NOW);
		void *nf = dlopen("/System/Library/PrivateFrameworks/NewsFoundation.framework/NewsFoundation", RTLD_NOW);
		expect(nc != NULL, "dlopen NewsCore");
		expect(nf != NULL, "dlopen NewsFoundation");
		if (nc && nf) {
			testTaskScheduler();
			testArraySubarray();
			testUnfairLockOptions();
			testLazy();
		}
	}
	puts(failures ? "FAIL news startup methods" : "PASS news startup methods");
	return failures != 0;
}
