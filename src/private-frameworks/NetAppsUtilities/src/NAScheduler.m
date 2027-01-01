/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NetAppsUtilities/NetAppsUtilities.h>
#include <stdatomic.h>

/* What afterDelay:performBlock: returns. */
@interface DarlingScheduledBlock : NSObject {
@public
	atomic_bool canceled;
}
- (void)cancel;
@end

@implementation DarlingScheduledBlock
- (void)cancel
{
	atomic_store(&canceled, true);
}
@end

@interface DarlingScheduler : NSObject {
	dispatch_queue_t _queue;
}
@end

@implementation DarlingScheduler
/* Without a queue, blocks run at once on the calling thread. */
- (instancetype)initWithQueue:(dispatch_queue_t)queue
{
	if ((self = [super init])) _queue = queue;
	return self;
}

- (void)performBlock:(void (^)(void))block
{
	if (!_queue || (_queue == dispatch_get_main_queue() && [NSThread isMainThread])) block();
	else dispatch_async(_queue, block);
}

- (id)afterDelay:(NSTimeInterval)delay performBlock:(void (^)(void))block
{
	DarlingScheduledBlock *scheduled = [[[DarlingScheduledBlock alloc] init] autorelease];
	/* A year at most, because larger numbers do not fit into nanoseconds. */
	delay = delay > 0 ? MIN(delay, 366 * 24 * 60 * 60) : 0;
	if (!_queue) {
		/* On macOS it is too late to cancel this block when the method returns. */
		if (delay > 0) [NSThread sleepForTimeInterval:delay];
		block();
		return scheduled;
	}
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(delay * NSEC_PER_SEC)), _queue, ^{
		if (!atomic_load(&scheduled->canceled)) block();
	});
	return scheduled;
}
@end

@implementation NAScheduler
+ (id)globalAsyncScheduler
{
	static id scheduler;
	static dispatch_once_t once;
	/* GUESS: that it is this shared queue, and the priority. */
	dispatch_once(&once, ^{
		scheduler = [[DarlingScheduler alloc] initWithQueue:dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0)];
	});
	return scheduler;
}

+ (id)mainThreadScheduler
{
	static id scheduler;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ scheduler = [[DarlingScheduler alloc] initWithQueue:dispatch_get_main_queue()]; });
	return scheduler;
}

+ (id)immediateScheduler
{
	static id scheduler;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ scheduler = [[DarlingScheduler alloc] initWithQueue:NULL]; });
	return scheduler;
}
@end
