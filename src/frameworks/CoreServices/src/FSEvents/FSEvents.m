/*
 This file is part of Darling.

 Copyright (C) 2019-2020 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <FSEvents/FSEvents.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <time.h>
#import "FSEventsImpl.h"

FSEventStreamRef FSEventStreamCreate(
		CFAllocatorRef allocator,
		FSEventStreamCallback callback,
		FSEventStreamContext *context,
		CFArrayRef pathsToWatch,
		FSEventStreamEventId sinceWhen,
		CFTimeInterval latency,
		FSEventStreamCreateFlags flags)
{
	return (FSEventStreamRef) [[FSEventsImpl alloc] initWithPaths: (NSArray*)pathsToWatch
									device: 0
									mountPath: nil
									sinceWhen: sinceWhen
									latency: latency
									flags: flags
									context: context
									callback: callback];
}

// The mount point of the file system on the device, or nil if there is none.
static NSString* mountPathForDevice(dev_t device)
{
	struct statfs* mounts = NULL;
	const int count = getmntinfo(&mounts, MNT_NOWAIT);

	for (int i = 0; i < count; i++)
	{
		struct stat st;
		if (stat(mounts[i].f_mntonname, &st) == 0 && st.st_dev == device)
			return [NSString stringWithUTF8String: mounts[i].f_mntonname];
	}
	return nil;
}

FSEventStreamRef FSEventStreamCreateRelativeToDevice(
		CFAllocatorRef allocator,
		FSEventStreamCallback callback,
		FSEventStreamContext *context,
		dev_t deviceToWatch,
		CFArrayRef pathsToWatchRelativeToDevice,
		FSEventStreamEventId sinceWhen,
		CFTimeInterval latency,
		FSEventStreamCreateFlags flags)
{
	// A device that is not listed as mounted still gets a stream, which reports nothing, as on macOS
	// (black-box observation, 10.14.4 and 26.7.3).
	NSString* mountPath = mountPathForDevice(deviceToWatch);

	return (FSEventStreamRef) [[FSEventsImpl alloc] initWithPaths: (NSArray*)pathsToWatchRelativeToDevice
									device: deviceToWatch
									mountPath: mountPath
									sinceWhen: sinceWhen
									latency: latency
									flags: flags
									context: context
									callback: callback];
}

dev_t FSEventStreamGetDeviceBeingWatched(ConstFSEventStreamRef streamRef)
{
	return [((FSEventsImpl*) streamRef) deviceBeingWatched];
}

CFArrayRef FSEventStreamCopyPathsBeingWatched(ConstFSEventStreamRef streamRef)
{
	FSEventsImpl* impl = (FSEventsImpl*) streamRef;
	return (CFArrayRef) [impl copyPathsToWatch];
}

FSEventStreamEventId FSEventStreamGetLatestEventId(ConstFSEventStreamRef streamRef)
{
	return [((FSEventsImpl*) streamRef) lastEventID];
}

// Delivers the events that are waiting for the latency to pass and returns the highest ID among
// them, or 0 if there were none. The callback then runs as for any other delivery: on the
// stream's dispatch queue, or from its run loop.
FSEventStreamEventId FSEventStreamFlushAsync(FSEventStreamRef streamRef)
{
	if (!streamRef)
		return 0;
	return [((FSEventsImpl*) streamRef) flushPendingEvents];
}

void FSEventStreamFlushSync(FSEventStreamRef streamRef)
{
	FSEventStreamFlushAsync(streamRef);
}

CFStringRef FSEventStreamCopyDescription(ConstFSEventStreamRef streamRef)
{
	if (!streamRef)
		return NULL;
	return (CFStringRef) [((FSEventsImpl*) streamRef) copyStreamDescription];
}

void FSEventStreamInvalidate(FSEventStreamRef streamRef)
{
	[((FSEventsImpl*) streamRef) invalidate];
}

void FSEventStreamRelease(FSEventStreamRef streamRef)
{
	[((FSEventsImpl*) streamRef) release];
}

void FSEventStreamRetain(FSEventStreamRef streamRef)
{
	[((FSEventsImpl*) streamRef) retain];
}

void FSEventStreamScheduleWithRunLoop(FSEventStreamRef streamRef, CFRunLoopRef runLoop, CFStringRef runLoopMode)
{
	[((FSEventsImpl*) streamRef) scheduleWithRunLoop: runLoop
												mode: runLoopMode];
}

void FSEventStreamSetDispatchQueue(FSEventStreamRef streamRef, dispatch_queue_t q)
{
	[((FSEventsImpl*) streamRef) setDispatchQueue: q];
}

Boolean FSEventStreamSetExclusionPaths(FSEventStreamRef streamRef, CFArrayRef pathsToExclude)
{
	if (!streamRef)
		return FALSE;
	return [((FSEventsImpl*) streamRef) setExclusionPaths: (NSArray*)pathsToExclude];
}

Boolean FSEventStreamStart(FSEventStreamRef streamRef)
{
	[((FSEventsImpl*) streamRef) start];
	return TRUE;
}

void FSEventStreamStop(FSEventStreamRef streamRef)
{
	[((FSEventsImpl*) streamRef) stop];
}

void FSEventStreamUnscheduleFromRunLoop(FSEventStreamRef streamRef, CFRunLoopRef runLoop, CFStringRef runLoopMode)
{
	[((FSEventsImpl*) streamRef) unscheduleWithRunLoop: runLoop
												mode: runLoopMode];
}

// Event IDs are drawn from one counter shared by every stream of the process,
// and increase monotonically. Seeding from the current wall-clock time in
// microseconds avoids colliding with literal low IDs (such as 0 or 1) and with
// event IDs persisted by earlier processes on a system with no persistent
// event log.
static uint64_t g_lastEventID __attribute__((aligned(8))) = 0;

static void _FSEventsInitEventID(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		struct timespec ts;
		uint64_t seed = 2;
		if (clock_gettime(CLOCK_REALTIME, &ts) == 0 && ts.tv_sec > 0 && ts.tv_nsec >= 0 &&
			(uint64_t) ts.tv_sec < (UINT64_MAX >> 1) / 1000000ULL)
		{
			uint64_t usec = (uint64_t) ts.tv_sec * 1000000ULL + (uint64_t) (ts.tv_nsec / 1000ULL);
			if (usec >= 2 && usec < (UINT64_MAX >> 1))
				seed = usec;
		}
		__atomic_store_n(&g_lastEventID, seed, __ATOMIC_RELEASE);
	});
}

__attribute__((visibility("hidden"))) uint64_t _FSEventsAllocateEventID(void)
{
	_FSEventsInitEventID();
	return __atomic_add_fetch(&g_lastEventID, 1, __ATOMIC_RELAXED);
}

FSEventStreamEventId FSEventsGetCurrentEventId(void)
{
	_FSEventsInitEventID();
	return __atomic_load_n(&g_lastEventID, __ATOMIC_RELAXED);
}

// The remaining device-level entry points need the persistent, system-wide event log of
// macOS. There is none here, so no volume has a UUID, nothing is remembered about the past,
// and nothing can be purged.

CFUUIDRef FSEventsCopyUUIDForDevice(dev_t dev)
{
	return NULL;
}

FSEventStreamEventId FSEventsGetLastEventIdForDeviceBeforeTime(dev_t dev, CFAbsoluteTime time)
{
	return 0;
}

Boolean FSEventsPurgeEventsForDeviceUpToEventId(dev_t dev, FSEventStreamEventId eventId)
{
	return FALSE;
}
