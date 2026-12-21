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

// Receives the configurator block's calls; not part of the declared interface.
@interface RBSDarlingProcessMonitorConfiguration : NSObject <RBSProcessMonitorConfiguring>
@property (nonatomic, copy) NSArray<RBSProcessPredicate *> *predicates;
@property (nonatomic, copy) RBSProcessStateDescriptor *stateDescriptor;
@property (nonatomic, copy) RBSProcessUpdateHandler updateHandler;
@end

@implementation RBSDarlingProcessMonitorConfiguration
@synthesize predicates = _predicates;
@synthesize stateDescriptor = _stateDescriptor;
@synthesize updateHandler = _updateHandler;

- (void)dealloc
{
	[_predicates release];
	[_stateDescriptor release];
	[_updateHandler release];
	[super dealloc];
}
@end

@implementation RBSProcessMonitor

+ (instancetype)monitorWithConfiguration:(RBSProcessMonitorConfigurator)block
{
	RBSDarlingProcessMonitorConfiguration *config = [[[RBSDarlingProcessMonitorConfiguration alloc] init] autorelease];
	if (block)
		block(config);

	RBSProcessMonitor *monitor = [[[self alloc] init] autorelease];
	monitor->_predicates = [config.predicates copy];
	monitor->_stateDescriptor = [config.stateDescriptor copy];
	monitor->_updateHandler = [config.updateHandler copy];
	monitor->_queue = dispatch_queue_create("RBSProcessMonitor", DISPATCH_QUEUE_SERIAL);

	// Only process exit is observable with public APIs (kqueue EVFILT_PROC via
	// dispatch); no initial update is delivered, state changes need the daemon.
	NSMutableArray *sources = [NSMutableArray array];
	for (RBSProcessPredicate *predicate in monitor->_predicates) {
		RBSProcessHandle *handle = predicate->_handle;
		dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, handle.pid,
		                                                  DISPATCH_PROC_EXIT, monitor->_queue);
		__block BOOL delivered = NO;
		void (^deliver)(void) = ^{
			RBSProcessUpdateHandler handler = monitor->_updateHandler;
			if (delivered || !handler)
				return;
			delivered = YES;
			handler(monitor, handle, [RBSProcessStateUpdate updateForProcess:handle state:[handle currentState]]);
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

- (void)invalidate
{
	NSArray *sources = _sources;
	dispatch_async(_queue, ^{
		for (dispatch_source_t source in sources)
			dispatch_source_cancel(source);
		[_updateHandler release];
		_updateHandler = nil;
	});
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (void)dealloc
{
	[_predicates release];
	[_stateDescriptor release];
	[_updateHandler release];
	[_sources release];
	dispatch_release(_queue);
	[super dealloc];
}
@end
