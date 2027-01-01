/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#import <RunningBoardServices/RunningBoardServices.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSException.h>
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
		[NSException raise:NSInvalidArgumentException format:@"process handle must not be nil"];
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

// What the dispatch blocks capture instead of the monitor, so they never
// touch monitor memory after it is gone. The lock is recursive, so invalidate
// and the last release may happen inside the handler.
@interface RBSProcessMonitorBox : NSObject {
@public
	RBSProcessMonitor *monitor; // unretained, cleared by -invalidate
	RBSProcessUpdateHandler handler;
}
- (void)invalidate;
- (void)deliverForHandle:(RBSProcessHandle *)handle;
@end

@implementation RBSProcessMonitorBox
- (void)invalidate
{
	@synchronized (self) {
		monitor = nil;
		RBSProcessUpdateHandler old = handler;
		handler = nil;
		[old autorelease];
	}
}

- (void)deliverForHandle:(RBSProcessHandle *)handle
{
	@synchronized (self) {
		if (!monitor || !handler)
			return;
		RBSProcessUpdateHandler call = [handler retain];
		@try {
			call(monitor, handle, [RBSProcessStateUpdate updateForProcess:handle state:[handle currentState]]);
		} @finally {
			[call release];
		}
	}
}

- (void)dealloc
{
	[handler release];
	[super dealloc];
}
@end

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

	RBSProcessMonitorBox *box = [[RBSProcessMonitorBox alloc] init];
	box->monitor = monitor;
	box->handler = [monitor->_updateHandler copy];
	monitor->_box = box;

	// Only process exit is observable with public APIs (kqueue EVFILT_PROC via
	// dispatch); no initial update is delivered, state changes need the daemon.
	NSMutableArray *sources = [NSMutableArray array];
	for (RBSProcessPredicate *predicate in monitor->_predicates) {
		RBSProcessHandle *handle = predicate->_handle;
		dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, handle.pid,
		                                                  DISPATCH_PROC_EXIT, monitor->_queue);
		__block BOOL delivered = NO;
		void (^deliver)(void) = ^{
			if (delivered)
				return;
			delivered = YES;
			[box deliverForHandle:handle];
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

// Waits for an in-flight callback (and so does the last release); no callback runs after
// this returns. A handler that blocks on the invalidating thread deadlocks.
- (void)invalidate
{
	[(RBSProcessMonitorBox *)_box invalidate];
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
	[_box release];
	[_predicates release];
	[_stateDescriptor release];
	[_updateHandler release];
	[_sources release];
	if (_queue)
		dispatch_release(_queue);
	[super dealloc];
}
@end
