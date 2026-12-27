// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Small helpers around libdispatch and a lock. What they do was found by calling them on macOS 26.7.3
// (PROVENANCE.md, tests/src/geoservicescore.m).

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <os/lock.h>
#include <stdlib.h>
#include <string.h>

#define GEO_EXPORT extern __attribute__((visibility("default")))

// The caller owns the queue.
GEO_EXPORT dispatch_queue_t geo_dispatch_queue_create(const char *label)
{
	return dispatch_queue_create(label, DISPATCH_QUEUE_SERIAL);
}

// A number that is no quality of service class gives a queue without one.
static dispatch_queue_t geo_new_queue(const char *label, qos_class_t qos)
{
	return dispatch_queue_create(label, dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, qos, 0));
}

// QUIRK: on macOS 26.7.3 the caller does not own this queue, although the name says "create"
// (black-box observation, tier 2: run 52038032470 in PROVENANCE.md, tests/src/geoservicescore.m).
GEO_EXPORT dispatch_queue_t geo_dispatch_queue_create_with_qos(const char *label, qos_class_t qos)
{
	return [geo_new_queue(label, qos) autorelease];
}

// One queue for each class. It runs one block at a time, also on macOS, where it is a workloop.
GEO_EXPORT dispatch_queue_t geo_get_global_queue(qos_class_t qos)
{
	static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
	static dispatch_queue_t queues[QOS_CLASS_USER_INTERACTIVE + 1];

	if (qos > QOS_CLASS_USER_INTERACTIVE) qos = QOS_CLASS_UNSPECIFIED;
	os_unfair_lock_lock(&lock);
	if (!queues[qos]) {
		char label[64];
		snprintf(label, sizeof(label), "com.apple.geo.global.queue..x%x", (unsigned)qos);
		queues[qos] = geo_new_queue(label, qos);
	}
	dispatch_queue_t queue = queues[qos];
	os_unfair_lock_unlock(&lock);
	return queue;
}

GEO_EXPORT void geo_dispatch_async_qos(qos_class_t qos, dispatch_block_t block)
{
	dispatch_async(geo_get_global_queue(qos), block);
}

// Whether the seconds fit into the nanoseconds of libdispatch
static BOOL geo_is_time(double seconds)
{
	return seconds >= 0 && seconds < (double)INT64_MAX / NSEC_PER_SEC;
}

// The times are in seconds, and the delay starts now. The caller starts the timer with dispatch_resume and owns it.
// QUIRK: on macOS 26.7.3 a delay that is too long, infinite or NaN is no delay, and with such an interval, or a negative one,
// the timer runs once (black-box observation, tier 2: run 52037526448 in PROVENANCE.md, tests/src/geoservicescore.m).
GEO_EXPORT dispatch_source_t geo_dispatch_timer_create_on_queue(dispatch_queue_t queue, dispatch_block_t block, double delay,
	double interval)
{
	dispatch_source_t timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, queue);
	dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, geo_is_time(delay) ? (int64_t)(delay * NSEC_PER_SEC) : 0),
		geo_is_time(interval) ? (uint64_t)(interval * NSEC_PER_SEC) : DISPATCH_TIME_FOREVER, 0);
	dispatch_source_set_event_handler(timer, block);
	return timer;
}

// A lock with a name, owned by the caller. A thread that takes it twice, or that asserts it without having it, stops the program, as on macOS.
@interface geo_isolater : NSObject {
@public
	os_unfair_lock _lock;
	char *_label;
}
@end

@implementation geo_isolater
- (void)dealloc
{
	free(_label);
	[super dealloc];
}
- (NSString *)description
{
	return [NSString stringWithFormat:@"<geo_isolater %p: %s>", self, _label ?: "(null)"];
}
@end

GEO_EXPORT geo_isolater *geo_isolater_create(const char *label)
{
	geo_isolater *isolater = [[geo_isolater alloc] init];
	isolater->_lock = OS_UNFAIR_LOCK_INIT;
	isolater->_label = label ? strdup(label) : NULL;
	return isolater;
}

GEO_EXPORT void geo_isolate_sync(geo_isolater *isolater, dispatch_block_t block)
{
	os_unfair_lock_lock(&isolater->_lock);
	block();
	os_unfair_lock_unlock(&isolater->_lock);
}

// How this differs from geo_isolate_sync on macOS is not known.
GEO_EXPORT void geo_isolate_sync_data(geo_isolater *isolater, dispatch_block_t block)
{
	geo_isolate_sync(isolater, block);
}

GEO_EXPORT void geo_assert_isolated(geo_isolater *isolater)
{
	os_unfair_lock_assert_owner(&isolater->_lock);
}
