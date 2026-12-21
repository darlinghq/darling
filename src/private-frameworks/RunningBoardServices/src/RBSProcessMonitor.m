/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#import <RunningBoardServices/RunningBoardServices.h>
#import <Foundation/NSArray.h>
#include <dispatch/dispatch.h>

@interface RBSProcessHandle (RBSProcessMonitorSupport)
- (BOOL)isLive;
@end

@interface RBSProcessStateUpdate (RBSProcessMonitorSupport)
+ (instancetype)updateForProcess:(RBSProcessHandle *)process state:(RBSProcessState *)state;
@end

@implementation RBSProcessPredicate
+ (RBSProcessPredicate *)predicateMatchingHandle:(RBSProcessHandle *)process
{
	if (!process)
		return nil;
	RBSProcessPredicate *predicate = [[[self alloc] init] autorelease];
	predicate->_handle = [process retain];
	return predicate;
}

- (RBSProcessPredicate *)processPredicate
{
	return self;
}

- (void)dealloc
{
	[_handle release];
	[super dealloc];
}
@end

@implementation RBSProcessStateDescriptor
@synthesize values = _values;
@synthesize endowmentNamespaces = _endowmentNamespaces;

+ (instancetype)descriptor
{
	return [[[self alloc] init] autorelease];
}

- (id)copyWithZone:(NSZone *)zone
{
	RBSProcessStateDescriptor *copy = [[[self class] allocWithZone:zone] init];
	copy->_values = _values;
	copy->_endowmentNamespaces = [_endowmentNamespaces copy];
	return copy;
}

- (void)dealloc
{
	[_endowmentNamespaces release];
	[super dealloc];
}
@end

static char monitorQueueKey;

@interface RBSProcessMonitor () <RBSProcessMonitorConfiguring>
@end

@implementation RBSProcessMonitor

- (void)setPredicates:(NSArray<RBSProcessPredicate *> *)predicates
{
	[_predicates autorelease];
	_predicates = [predicates copy];
}

- (void)setStateDescriptor:(RBSProcessStateDescriptor *)descriptor
{
	[_stateDescriptor autorelease];
	_stateDescriptor = [descriptor copy];
}

- (void)setUpdateHandler:(RBSProcessUpdateHandler)block
{
	[_updateHandler autorelease];
	_updateHandler = [block copy];
}

+ (instancetype)monitorWithConfiguration:(NS_NOESCAPE RBSProcessMonitorConfigurator)block
{
	RBSProcessMonitor *monitor = [[[self alloc] init] autorelease];
	if (block)
		block(monitor);
	monitor->_queue = dispatch_queue_create("RBSProcessMonitor", DISPATCH_QUEUE_SERIAL);
	dispatch_queue_set_specific(monitor->_queue, &monitorQueueKey, monitor, NULL);

	// Only process exit is observable with public APIs (kqueue EVFILT_PROC via
	// dispatch); no initial update is delivered, state changes need the daemon.
	// The blocks hold the monitor unretained (no cycle); -dealloc drains the
	// queue before the monitor goes away.
	__block RBSProcessMonitor *unretained = monitor;
	NSMutableArray *sources = [NSMutableArray array];
	for (RBSProcessPredicate *predicate in monitor->_predicates) {
		RBSProcessHandle *handle = predicate->_handle;
		dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, handle.pid,
		                                                  DISPATCH_PROC_EXIT, monitor->_queue);
		__block BOOL delivered = NO;
		void (^deliver)(void) = ^{
			RBSProcessMonitor *m = unretained;
			RBSProcessUpdateHandler handler = m->_updateHandler;
			if (delivered || !handler || __atomic_load_n(&m->_invalidated, __ATOMIC_ACQUIRE))
				return;
			delivered = YES;
			handler(m, handle, [RBSProcessStateUpdate updateForProcess:handle state:[handle currentState]]);
		};
		dispatch_source_set_event_handler(source, deliver);
		dispatch_resume(source);
		if (![handle isLive])
			dispatch_async(monitor->_queue, deliver);
		[sources addObject:source];
		dispatch_release(source);
	}
	monitor->_sources = [sources copy];
	return monitor;
}

// Sets the flag synchronously (safe from inside the handler); sources are
// cancelled on the queue. Callbacks already running are not interrupted.
- (void)invalidate
{
	__atomic_store_n(&_invalidated, 1, __ATOMIC_RELEASE);
	for (dispatch_source_t source in _sources)
		dispatch_source_cancel(source);
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (void)dealloc
{
	[self invalidate];
	if (_queue && dispatch_get_specific(&monitorQueueKey) != self)
		dispatch_sync(_queue, ^{});
	[_predicates release];
	[_stateDescriptor release];
	[_updateHandler release];
	[_sources release];
	if (_queue)
		dispatch_release(_queue);
	[super dealloc];
}
@end
