/*
 This file is part of Darling.

 Copyright (C) 2020 Lubos Dolezel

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

#import <Foundation/NSObject.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSString.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSSet.h>
#include <CoreFoundation/CFBag.h>
#include <FSEvents/FSEvents.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <time.h>

// Returns the next event ID of the counter shared by all streams.
extern uint64_t _FSEventsAllocateEventID(void) __attribute__((visibility("hidden")));

@interface FSEventsImpl : NSObject
{
	NSArray<NSString*>* _pathsToWatch;
	NSMutableArray* _roots;
	// Directories below which nothing is watched or reported (FSEventStreamSetExclusionPaths). While the
	// stream runs, it does not change.
	NSArray<NSString*>* _exclusions;
	NSMutableDictionary<NSNumber*, NSString*>* _wdMap;
	NSMutableSet<NSNumber*>* _rootWds;
	// Watches on directories above a root, kept for the events that change the path to it: for a root
	// that does not exist yet, the nearest existing directory above it; with
	// kFSEventStreamCreateFlagWatchRoot, every directory above it.
	NSMutableSet<NSNumber*>* _chainWds;
	dev_t _device;
	NSString* _mountPath;

	FSEventStreamCreateFlags _flags;
	FSEventStreamContext _context;
	FSEventStreamCallback _callback;
	dispatch_source_t _source;
	dispatch_queue_t _queue;
	CFMutableBagRef _runloops;
	CFRunLoopSourceRef _rlSource;
	int _fd;
	FSEventStreamEventId _sinceWhen;
	FSEventStreamEventId _lastEventID;
	pthread_mutex_t _lastEventIDLock;
	bool _lastEventIDLockInitialized;
	bool _historyPending;
	bool _running;
	CFTimeInterval _latency;
	bool _deliveryArmed;
	CFAbsoluteTime _lastDelivery;
	bool _invalidated;
	int _runLoopSignalled;
	// The directories that are watched but whose subdirectories are not yet. While the stream runs, only
	// used on the FSEvents queue.
	NSMutableArray* _walkPending;
	NSUInteger _walkBudget;
	bool _walking;
	struct timespec _createdAt;

	NSMutableArray* _pathArray;
	FSEventStreamEventFlags* _flagArray;
	FSEventStreamEventId* _idArray;
}

// With a device, pathsToWatch are relative to the root of the volume mounted at mountPath, and so are
// the paths of the events.
-(instancetype)initWithPaths:(NSArray*)pathsToWatch
					device:(dev_t)device
					mountPath:(NSString*)mountPath
					sinceWhen:(FSEventStreamEventId)sinceWhen
					latency:(CFTimeInterval)latency
						flags:(FSEventStreamCreateFlags)flags
					context:(FSEventStreamContext*)context
					callback:(FSEventStreamCallback)callback;
-(NSArray*)copyPathsToWatch;
-(dev_t)deviceBeingWatched;

-(void)setDispatchQueue:(dispatch_queue_t)queue;
-(void)scheduleWithRunLoop:(CFRunLoopRef)rl
					mode:(CFStringRef)rlMode;
-(void)unscheduleWithRunLoop:(CFRunLoopRef)rl
					mode:(CFStringRef)rlMode;
-(void)invalidate;
-(Boolean)setExclusionPaths:(NSArray*)paths;
-(void)start;
-(void)stop;
-(FSEventStreamEventId)lastEventID;
-(FSEventStreamEventId)flushPendingEvents;
-(NSString*)copyStreamDescription;
-(void)_readEvents;
-(void)_walkSlice;
-(void)_performFromRunLoop;

@end

