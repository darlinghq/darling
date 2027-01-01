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

#import "FSEventsImpl.h"
#import <Foundation/NSDictionary.h>
#import <Foundation/NSPathUtilities.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <limits.h>
#include <dirent.h>
#include <sys/stat.h>
#include <darling/emulation/linux_premigration/ext/sys/inotify.h>

static dispatch_queue_t g_fsEventsQueue = NULL;

// What a watch on a directory reports. IN_MOVE_SELF is for the watched root of a stream; for any other
// directory it is dropped, because the move is reported by the watch on the parent.
#define FSEVENTS_ENTRY_MASK (IN_ATTRIB | IN_CREATE | IN_DELETE | IN_DELETE_SELF | IN_MODIFY | IN_MOVE | IN_MOVE_SELF)

// A directory that a stream was asked to watch. Until it exists, wd is -1.
@interface FSEventsRoot : NSObject
{
@public
	NSString* path;
	// The path as the client gave it, which is what the client is told about it.
	NSString* reported;
	int wd;
	dev_t dev;
	ino_t ino;
	// The directory above this one that is watched for entries appearing, while this one does not exist.
	NSString* anchor;
}
@end

@implementation FSEventsRoot
-(void)dealloc
{
	[path release];
	[reported release];
	[anchor release];
	[super dealloc];
}
@end

// Creating a stream looks into this many directories at most. The rest of a larger tree, such as a whole
// volume, is walked while the stream runs, so that a stream that is soon stopped costs little. Until a
// directory is watched, a change to a file that is in it already (its contents or attributes) is missed;
// entries that are added, removed or renamed are not.
#define FSEVENTS_INITIAL_DIRECTORIES 10000
// Other streams get their events between two slices of a walk.
#define FSEVENTS_SLICE_DIRECTORIES 128
// What FSEventStreamSetExclusionPaths accepts, as documented.
#define FSEVENTS_MAX_EXCLUSIONS 8

// Neither the run loop source nor the dispatch source holds a reference
// to the stream; otherwise the stream would own a source that owns the
// stream, and it could never be freed.
static void rlPerform(void* info)
{
	FSEventsImpl* fse = (FSEventsImpl*) info;
	[fse _performFromRunLoop];
}

static void readHandler(void* context)
{
	@autoreleasepool
	{
		FSEventsImpl* fse = (FSEventsImpl*) context;
		[fse _readEvents];
	}
}

static void walkSlice(void* context)
{
	@autoreleasepool
	{
		[(FSEventsImpl*) context _walkSlice];
	}
}

static void closeFdHandler(void* context)
{
	close((int) (intptr_t) context);
}

static BOOL isStrictlyBelow(NSString* path, NSString* directory)
{
	NSString* prefix = [directory hasSuffix: @"/"] ? directory : [directory stringByAppendingString: @"/"];
	return [path length] > [prefix length] && [path hasPrefix: prefix];
}

// A file system path or name as a string. One that is not UTF-8 cannot be kept as it is in a string; it is
// read as MacRoman (a stray 0xA9 byte as U+FFFD), so that an event is still delivered.
static NSString* stringFromPath(const char* path)
{
	CFStringRef string = CFStringCreateWithCString(NULL, path, kCFStringEncodingUTF8);
	if (string == NULL)
		string = CFStringCreateWithCString(NULL, path, kCFStringEncodingMacRoman);
	return [(NSString*) string autorelease];
}

// Whether the string for a name or path gives its bytes back. If not, it may name another file, such as a
// valid neighbour, and must not be used to watch, unwatch or read one.
static BOOL roundTrips(const char* name)
{
	const unsigned char* byte = (const unsigned char*) name;
	while (*byte != 0 && *byte < 0x80)
		byte++;
	if (*byte == 0)
		return YES;

	// As in _pathInDirectory:, the slash keeps a byte order mark.
	char slashed[PATH_MAX + 1];
	snprintf(slashed, sizeof(slashed), "/%s", name);
	return strcmp([stringFromPath(slashed) UTF8String], slashed) == 0;
}

// An excluded path as it is compared with the paths of events: symbolic links resolved if it exists,
// otherwise only made absolute.
static NSString* exclusionPath(NSString* path)
{
	char resolved[PATH_MAX];

	// Not fileSystemRepresentation, which decomposes accented characters.
	if (realpath([path UTF8String], resolved) != NULL && roundTrips(resolved))
		return stringFromPath(resolved);
	if (![path isAbsolutePath] && getcwd(resolved, sizeof(resolved)) != NULL && roundTrips(resolved))
		path = [NSString stringWithFormat: @"%@/%@", stringFromPath(resolved), path];
	while ([path length] > 1 && [path hasSuffix: @"/"])
		path = [path substringToIndex: [path length] - 1];
	return path;
}

@implementation FSEventsImpl

-(instancetype)initWithPaths:(NSArray*)pathsToWatch
					device:(dev_t)device
					mountPath:(NSString*)mountPath
					sinceWhen:(FSEventStreamEventId)sinceWhen
					latency:(CFTimeInterval)latency
					flags:(FSEventStreamCreateFlags)flags
					context:(FSEventStreamContext*)context
					callback:(FSEventStreamCallback)callback
{
	if (device != 0)
	{
		// The paths of a stream on a device are relative to the volume's root: a leading slash is dropped,
		// and they are kept (and returned by FSEventStreamCopyPathsBeingWatched) without one.
		NSMutableArray* relative = [[NSMutableArray alloc] initWithCapacity: [pathsToWatch count]];
		for (NSString* path in pathsToWatch)
		{
			NSUInteger start = 0;
			while (start < [path length] && [path characterAtIndex: start] == '/')
				start++;
			[relative addObject: [path substringFromIndex: start]];
		}
		_pathsToWatch = relative;
	}
	else
		_pathsToWatch = [[NSArray alloc] initWithArray:pathsToWatch];
	_device = device;
	_mountPath = [mountPath copy];
	// kFSEventStreamCreateFlagIgnoreSelf and MarkSelf are not handled: inotify does not say which process
	// caused an event, so every event is delivered, unmarked.
	_flags = flags;
	_sinceWhen = sinceWhen;
	_lastEventID = sinceWhen;
	pthread_mutex_init(&_lastEventIDLock, NULL);
	_lastEventIDLockInitialized = true;
	_historyPending = (sinceWhen != kFSEventStreamEventIdSinceNow);
	_latency = latency;
	_callback = callback;
	_fd = inotify_init1(IN_NONBLOCK);

	if (_fd == -1)
	{
		[self release];
		return nil;
	}

	if (context)
	{
		_context = *context;
		if (_context.retain)
			_context.info = (void*) _context.retain(_context.info);
	}

	CFRunLoopSourceContext rlcontext = {0};
	rlcontext.info = self;
	rlcontext.perform = rlPerform;

	_rlSource = CFRunLoopSourceCreate(NULL, 0, &rlcontext);
	_wdMap = [[NSMutableDictionary alloc] init];
	_rootWds = [[NSMutableSet alloc] init];
	_chainWds = [[NSMutableSet alloc] init];
	_pathArray = [[NSMutableArray alloc] init];
	_roots = [[NSMutableArray alloc] initWithCapacity: [_pathsToWatch count]];
	_walkPending = [[NSMutableArray alloc] init];
	_walkBudget = FSEVENTS_INITIAL_DIRECTORIES;
	clock_gettime(CLOCK_REALTIME, &_createdAt);

	// A stream on a device that is not mounted (or not listed as mounted) watches nothing.
	for (NSString* path in (device != 0 && mountPath == nil) ? [NSArray array] : _pathsToWatch)
	{
		FSEventsRoot* root = [[FSEventsRoot alloc] init];
		root->reported = [path copy];
		NSString* actual = [self _pathUnderMount: path];
		while ([actual length] > 1 && [actual hasSuffix: @"/"])
			actual = [actual substringToIndex: [actual length] - 1];
		root->path = [actual retain];
		root->wd = -1;
		[_roots addObject: root];
		[root release];
	}

	// inotify watches are not recursive, but a stream covers the whole
	// hierarchy below each path.
	@autoreleasepool
	{
		[self _syncRoots: YES];
	}

	static dispatch_once_t once;
	dispatch_once(&once, ^{
		g_fsEventsQueue = dispatch_queue_create("FSEvents queue", DISPATCH_QUEUE_SERIAL);
	});

	_source = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, _fd, 0, g_fsEventsQueue);
	dispatch_set_context(_source, self);
	dispatch_source_set_event_handler_f(_source, readHandler);

	_runloops = CFBagCreateMutable(NULL, 0, &kCFTypeBagCallBacks);

	return self;
}

-(void) dealloc
{
	// A started stream and a stream with a dispatch queue hold a reference
	// to themselves, so here the stream is stopped (its dispatch source is
	// suspended and no read handler is running) and has no dispatch queue.
	// A pending run loop delivery also holds a reference.
	if (_rlSource)
	{
		CFRunLoopSourceInvalidate(_rlSource);
		CFRelease(_rlSource);
	}
	if (_runloops)
		CFRelease(_runloops);

	if (_source)
	{
		// The descriptor may only be closed once the source no longer
		// monitors it, which the cancellation handler signals.
		dispatch_set_context(_source, (void*) (intptr_t) _fd);
		dispatch_source_set_cancel_handler_f(_source, closeFdHandler);
		dispatch_source_cancel(_source);
		if (!_running)
			dispatch_resume(_source);
		dispatch_release(_source);
	}
	else if (_fd != -1)
	{
		close(_fd);
	}

	[_pathsToWatch release];
	[_pathArray release];
	[_wdMap release];
	[_rootWds release];
	[_chainWds release];
	[_roots release];
	[_exclusions release];
	[_walkPending release];
	[_mountPath release];
	free(_flagArray);
	free(_idArray);

	if (_context.release)
		_context.release(_context.info);

	if (_lastEventIDLockInitialized)
		pthread_mutex_destroy(&_lastEventIDLock);

	[super dealloc];
}

-(NSArray*)copyPathsToWatch
{
	return [_pathsToWatch retain];
}

-(dev_t)deviceBeingWatched
{
	return _device;
}

// A path relative to the root of the volume, as a path in the file system tree.
-(NSString*)_pathUnderMount:(NSString*)path
{
	if (_mountPath == nil)
		return path;

	NSUInteger start = 0;
	while (start < [path length] && [path characterAtIndex: start] == '/')
		start++;

	NSString* relative = [path substringFromIndex: start];
	if ([relative length] == 0)
		return _mountPath;
	if ([_mountPath hasSuffix: @"/"])
		return [_mountPath stringByAppendingString: relative];
	return [NSString stringWithFormat: @"%@/%@", _mountPath, relative];
}

// The inverse: the path of an event as the client is told it, relative to the root of the volume and
// without a leading slash, as macOS reports it (black-box observation, 10.14.4 and 26.7.3).
-(NSString*)_pathRelativeToMount:(NSString*)path
{
	if (_mountPath == nil)
		return path;
	if ([path isEqualToString: _mountPath])
		return @"/";

	NSString* prefix = [_mountPath hasSuffix: @"/"] ? _mountPath : [_mountPath stringByAppendingString: @"/"];
	if ([path hasPrefix: prefix])
		return [path substringFromIndex: [prefix length]];
	return path;
}

-(void)setDispatchQueue:(dispatch_queue_t)queue
{
	__block dispatch_queue_t oldQueue;

	if (queue)
		dispatch_retain(queue);

	// _dispatchEvents reads _queue on the FSEvents queue.
	dispatch_sync(g_fsEventsQueue, ^{
		oldQueue = _queue;
		_queue = queue;
	});

	if (oldQueue)
		dispatch_release(oldQueue);

	// QUIRK: a stream that has a dispatch queue is not freed by its last
	// FSEventStreamRelease() until FSEventStreamInvalidate() (or a NULL
	// queue) removes it from the queue. Not documented. Evidence: black-box
	// observation on macOS 27.0.1 (tier 2): after SetDispatchQueue, Start,
	// Stop and Release, the context release callback is not called.
	// Test: tests/src/fsevents_file_events.c, check_quirk_queue_keeps_stream
	if (queue && !oldQueue)
		[self retain];
	else if (!queue && oldQueue)
		[self release];
}

// Whether nothing at this path is reported: it is below an excluded directory.
-(BOOL)_isBelowExclusion:(NSString*)path
{
	for (NSString* excluded in _exclusions)
	{
		if (isStrictlyBelow(path, excluded))
			return YES;
	}
	return NO;
}

// Whether what is in this directory is not reported, so that it need not be watched.
-(BOOL)_isExcludedDirectory:(NSString*)path
{
	return [_exclusions containsObject: path] || [self _isBelowExclusion: path];
}

// QUIRK: every call replaces the list, also one that fails because it passes no path or more than 8, which
// leaves the stream without exclusions. A call on a started stream returns FALSE and changes nothing; after
// FSEventStreamStop it works again. The excluded directory itself is still reported (created, renamed,
// removed, its attributes); only what is below it is not. Paths are resolved (symbolic links, the current
// directory) when they are set; one that does not exist is compared as it is. Excluding a file does
// nothing. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: tests/src/fsevents_exclusion_paths.c
-(Boolean)setExclusionPaths:(NSArray*)paths
{
	if (_running)
		return FALSE;

	const NSUInteger count = [paths count];
	const BOOL accepted = count >= 1 && count <= FSEVENTS_MAX_EXCLUSIONS;
	NSMutableArray* excluded = [NSMutableArray array];

	for (NSUInteger i = 0; accepted && i < count; i++)
	{
		// With a stream on a device, like the watched paths, these are relative to the volume.
		NSString* path = exclusionPath([self _pathUnderMount: [paths objectAtIndex: i]]);
		[excluded addObject: path];

		// Events carry the watched path as it was given, which may lead through symbolic links.
		for (FSEventsRoot* root in _roots)
		{
			NSString* resolvedRoot = exclusionPath(root->path);
			if ([resolvedRoot isEqualToString: root->path])
				continue;
			if ([path isEqualToString: resolvedRoot])
				[excluded addObject: root->path];
			else if (isStrictlyBelow(path, resolvedRoot))
				[excluded addObject: [root->path stringByAppendingString: [path substringFromIndex: [resolvedRoot length]]]];
		}
	}

	dispatch_sync(g_fsEventsQueue, ^{
		@autoreleasepool
		{
			[self _replaceExclusions: excluded];
		}
	});
	return accepted;
}

-(void)_replaceExclusions:(NSArray*)excluded
{
	NSArray* previous = _exclusions;
	_exclusions = [excluded copy];

	// The watches the stream has taken already, so that an excluded tree costs none.
	for (NSString* directory in _exclusions)
		[self _removeWatchesUnder: directory];

	// What is no longer excluded has to be watched again.
	for (NSString* directory in previous)
	{
		for (FSEventsRoot* root in _roots)
		{
			if (root->wd < 0)
				continue;
			if ([root->path isEqualToString: directory] || isStrictlyBelow(root->path, directory))
				[self _startWalkOf: root->path];
			else if (isStrictlyBelow(directory, root->path) && [self _addSubdirectoryWatch: directory])
				[self _startWalkOf: directory];
		}
	}
	[previous release];
}

-(void)scheduleWithRunLoop:(CFRunLoopRef)rl
					mode:(CFStringRef)rlMode
{
	@synchronized(self)
	{
		CFBagAddValue(_runloops, rl);
	}
	CFRunLoopAddSource(rl, _rlSource, rlMode);
}

-(void)unscheduleWithRunLoop:(CFRunLoopRef)rl
					mode:(CFStringRef)rlMode
{
	@synchronized(self)
	{
		CFBagRemoveValue(_runloops, rl);
	}
	CFRunLoopRemoveSource(rl, _rlSource, rlMode);
}

-(void)invalidate
{
	// After this, no callback is made, including for events that were
	// already read.
	__atomic_store_n(&_invalidated, true, __ATOMIC_RELEASE);

	CFRunLoopSourceInvalidate(_rlSource);
	[self _dropRunLoopSignal];

	[self retain];
	[self setDispatchQueue: NULL];
	[self release];
}

// Gives up the reference _dispatchEvents took for a run loop delivery.
// Returns whether there was one.
-(BOOL)_dropRunLoopSignal
{
	if (__atomic_exchange_n(&_runLoopSignalled, 0, __ATOMIC_ACQ_REL))
	{
		[self release];
		return YES;
	}
	return NO;
}

-(void)start
{
	if (!_running)
	{
		// QUIRK: a started stream is not freed by its last
		// FSEventStreamRelease(), even after FSEventStreamInvalidate(), and
		// keeps delivering events until FSEventStreamStop(). Not documented.
		// Evidence: black-box observation on macOS 27.0.1 (tier 2): a
		// stream released while started keeps calling its callback and its
		// context release callback is not called.
		// Test: tests/src/fsevents_file_events.c, check_quirk_started_keeps_stream
		[self retain];
		_running = TRUE;
		if (__atomic_load_n(&_historyPending, __ATOMIC_ACQUIRE))
		{
			dispatch_sync(g_fsEventsQueue, ^{
				@autoreleasepool
				{
					if (__atomic_load_n(&_historyPending, __ATOMIC_ACQUIRE) &&
						!__atomic_load_n(&_invalidated, __ATOMIC_ACQUIRE))
					{
						__atomic_store_n(&_historyPending, false, __ATOMIC_RELEASE);
						[self _queueHistoryEvents];
						if ([_pathArray count] > 0 && !_deliveryArmed)
						{
							_deliveryArmed = true;
							[self _dispatchEvents];
						}
					}
				}
			});
		}
		if ([_walkPending count] > 0)
		{
			_walking = true;
			dispatch_async_f(g_fsEventsQueue, self, walkSlice);
		}
		dispatch_resume(_source);
	}
}

-(void)stop
{
	if (_running)
	{
		dispatch_suspend(_source);
		// Wait for a read handler that is already running.
		__block bool walking;
		dispatch_sync(g_fsEventsQueue, ^{
			walking = _walking;
			_walking = false;
		});
		// The next slice of the walk may be in the queue already; it only sees that it has to end.
		if (walking)
			dispatch_sync(g_fsEventsQueue, ^{});
		_running = FALSE;
		[self release];
	}
}

-(FSEventStreamEventId)lastEventID
{
	pthread_mutex_lock(&_lastEventIDLock);
	FSEventStreamEventId latest = _lastEventID;
	pthread_mutex_unlock(&_lastEventIDLock);
	return latest;
}

-(FSEventStreamEventId)flushPendingEvents
{
	__block FSEventStreamEventId highest = 0;

	// Pick up events the kernel has queued but the read handler has not run for yet.
	dispatch_sync(g_fsEventsQueue, ^{
		// So are changes in the part of the tree that is not watched yet.
		while (_walking && [_walkPending count] > 0 && !__atomic_load_n(&_invalidated, __ATOMIC_ACQUIRE))
		{
			@autoreleasepool
			{
				[self _walk: _walkPending directories: FSEVENTS_SLICE_DIRECTORIES reportContents: NO reportChanged: YES];
			}
		}
		[self _readEvents];
		const NSUInteger count = [_pathArray count];
		if (count > 0)
		{
			// A RootChanged event has the ID 0, so the last event is not necessarily the one with the highest ID.
			for (NSUInteger i = 0; i < count; i++)
				highest = MAX(highest, _idArray[i]);
			// _dispatchEvents reads _queue, which is only set on this queue.
			[self _dispatchEvents];
		}
	});

	return highest;
}

-(NSString*)copyStreamDescription
{
	return [[NSString alloc] initWithFormat: @"<FSEventStream %p: paths = %@, latency = %f s, flags = 0x%08x, latestEventId = %llu>",
			self, _pathsToWatch, _latency, (unsigned) _flags, (unsigned long long) [self lastEventID]];
}

-(void)_readEvents
{
	// One read() returns as many whole inotify_event records as fit in the
	// buffer, each followed by its own variable-length name.
	char buffer[16 * (sizeof(struct inotify_event) + NAME_MAX + 1)]
		__attribute__((aligned(__alignof__(struct inotify_event))));

	while (1)
	{
		ssize_t rd = read(_fd, buffer, sizeof(buffer));
		if (rd < 0)
		{
			if (errno == EINTR)
				continue;
			else if (errno == EAGAIN || errno == EWOULDBLOCK)
				break;
			else
			{
				// The descriptor is unusable; stop watching it for good.
				dispatch_source_cancel(_source);
				break;
			}
		}
		else if (rd == 0)
		{
			break;
		}

		size_t offset = 0;
		while (rd - offset >= sizeof(struct inotify_event))
		{
			struct inotify_event* evt = (struct inotify_event*) (buffer + offset);
			const size_t recordSize = sizeof(struct inotify_event) + evt->len;

			if (recordSize > rd - offset)
				break;

			[self _processSingleEvent: evt];
			offset += recordSize;
		}
	}

	if ([_pathArray count] > 0 && !_deliveryArmed)
		[self _scheduleDelivery];
}

// Events that arrive before the callback runs are delivered together with
// the ones already queued, so the client sees at most one callback per
// latency period.
-(void)_scheduleDelivery
{
	CFTimeInterval delay = _latency;

	// With NoDefer, the first event after a quiet period is delivered at
	// once; later events wait for the latency to pass.
	if ((_flags & kFSEventStreamCreateFlagNoDefer) && CFAbsoluteTimeGetCurrent() - _lastDelivery >= _latency)
		delay = 0;

	_deliveryArmed = true;

	if (delay <= 0)
	{
		[self _dispatchEvents];
	}
	else
	{
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t) (delay * NSEC_PER_SEC)), g_fsEventsQueue, ^{
			[self _dispatchEvents];
		});
	}
}

-(void)_queueHistoryEvents
{
	// A stream on an unmounted device reports nothing.
	if (_device != 0 && _mountPath == nil)
		return;

	// Darling keeps no persistent event log, so when the client asks for
	// history that predates (or does not match) the current event ID, ask it
	// to rescan each watched root before signalling HistoryDone.
	const FSEventStreamEventId currentID = FSEventsGetCurrentEventId();
	if (_sinceWhen != currentID)
	{
		for (FSEventsRoot* root in _roots)
		{
			[self _queueEventForPath: root->path
							flags: kFSEventStreamEventFlagMustScanSubDirs];
		}
	}

	FSEventStreamEventId doneID = FSEventsGetCurrentEventId();
	NSString* donePath = @"";
	if ([_roots count] > 0)
	{
		FSEventsRoot* firstRoot = [_roots objectAtIndex: 0];
		donePath = [self _pathRelativeToMount: firstRoot->path];
	}
	else if ([_pathsToWatch count] > 0)
	{
		donePath = [_pathsToWatch objectAtIndex: 0];
	}

	[self _queueEventForPath: donePath
					flags: kFSEventStreamEventFlagHistoryDone
					eventID: doneID];
}

-(void)_queueEventForPath:(NSString*)path
					flags:(FSEventStreamEventFlags)flags
{
	path = [self _pathRelativeToMount: path];

	// "Something changed in this directory" says it all once; a repetition only needs the newest event ID.
	const NSUInteger count = [_pathArray count];
	if (!(_flags & kFSEventStreamCreateFlagFileEvents) && flags == kFSEventStreamEventFlagNone && count > 0
		&& _flagArray[count-1] == kFSEventStreamEventFlagNone && [[_pathArray lastObject] isEqualToString: path])
	{
		_idArray[count-1] = _FSEventsAllocateEventID();
		return;
	}

	[self _queueEventForPath: path
					flags: flags
					eventID: _FSEventsAllocateEventID()];
}

-(void)_queueEventForPath:(NSString*)path
					flags:(FSEventStreamEventFlags)flags
					eventID:(FSEventStreamEventId)eventID
{
	[_pathArray addObject: path];
	const int newCount = [_pathArray count];

	_flagArray = (FSEventStreamEventFlags*) realloc(_flagArray, sizeof(*_flagArray) * newCount);
	_flagArray[newCount-1] = flags;

	_idArray = (FSEventStreamEventId*) realloc(_idArray, sizeof(*_idArray) * newCount);
	_idArray[newCount-1] = eventID;
}

-(void)_processSingleEvent:(struct inotify_event*)evt
{
	if (evt->mask & IN_Q_OVERFLOW)
	{
		[self _processWatchedEvent: evt];
		// A directory that a stream waits for may have appeared in the events that were lost.
		[self _revalidateRoots];
		return;
	}

	NSNumber* wdKey = [NSNumber numberWithInt: evt->wd];
	const BOOL isChain = [_chainWds containsObject: wdKey];
	const BOOL isRoot = [_rootWds containsObject: wdKey];

	[self _processWatchedEvent: evt];

	// The path to a root changes when the root or a directory above it is moved or removed, and a root
	// that does not exist yet may now be there.
	if (isChain || (isRoot && (evt->mask & (IN_MOVE_SELF | IN_DELETE_SELF | IN_IGNORED))))
		[self _revalidateRoots];
}

-(void)_processWatchedEvent:(struct inotify_event*)evt
{
	FSEventStreamEventFlags flags = 0;
	NSString* fullPath;

	if (evt->mask & IN_Q_OVERFLOW)
	{
		// The kernel queue overflowed and events were lost (wd is -1 here).
		// Tell the client to rescan everything it watches.
		for (NSNumber* rootWd in _rootWds)
		{
			NSString* rootPath = [_wdMap objectForKey: rootWd];
			if (rootPath)
			{
				[self _queueEventForPath: rootPath
								flags: kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagKernelDropped];
			}
		}
		return;
	}

	NSNumber* wdKey = [NSNumber numberWithInt: evt->wd];
	NSString* watchPath = [_wdMap objectForKey: wdKey];
	if (!watchPath)
		return;

	if (evt->mask & IN_IGNORED)
	{
		// The watch is gone (the item was deleted or unmounted); the change
		// itself was reported by an earlier event.
		[_wdMap removeObjectForKey: wdKey];
		return;
	}

	// A change to a watched subdirectory itself (as opposed to its entries)
	// is also reported, with a name, by the watch on its parent.
	if (evt->len == 0 && ![_rootWds containsObject: wdKey])
		return;

	// A stream without kFSEventStreamCreateFlagFileEvents needs the name only to follow new and moved
	// directories, and to tell whether the item is excluded.
	const BOOL followsItem = (evt->mask & IN_ISDIR) && (evt->mask & (IN_CREATE | IN_MOVE));
	NSString* itemPath = watchPath;
	if (evt->len != 0 && (followsItem || (_flags & kFSEventStreamCreateFlagFileEvents) || [_exclusions count] > 0))
		itemPath = [self _pathInDirectory: watchPath name: evt->name];
	// Only an excluded directory that the stream watches itself has a watch.
	const BOOL excluded = [self _isBelowExclusion: itemPath];

	if (!(_flags & kFSEventStreamCreateFlagFileEvents))
	{
		fullPath = watchPath;
	}
	else
	{
		if (evt->mask & IN_ISDIR)
			flags |= kFSEventStreamEventFlagItemIsDir;
		else
			flags |= kFSEventStreamEventFlagItemIsFile; // TODO: symlinks
		
		if (evt->mask & (IN_DELETE|IN_DELETE_SELF))
			flags |= kFSEventStreamEventFlagItemRemoved;
		if (evt->mask & (IN_MOVE_SELF|IN_MOVED_FROM|IN_MOVED_TO))
			flags |= kFSEventStreamEventFlagItemRenamed;
		if (evt->mask & (IN_MODIFY))
			flags |= kFSEventStreamEventFlagItemModified;
		if (evt->mask & (IN_CREATE))
			flags |= kFSEventStreamEventFlagItemCreated;
		// IN_ATTRIB covers permissions, ownership, timestamps, link count and
		// extended attributes without saying which one changed.
		if (evt->mask & IN_ATTRIB)
			flags |= kFSEventStreamEventFlagItemInodeMetaMod;

		fullPath = itemPath;
	}

	if (!excluded)
	{
		[self _queueEventForPath: fullPath
						flags: flags];
	}

	if (evt->len != 0 && (evt->mask & IN_ISDIR) && roundTrips(evt->name))
	{
		if (evt->mask & IN_CREATE)
		{
			// Entries may have been created before the watch was added.
			if ([self _addSubdirectoryWatch: itemPath])
				[self _watchSubdirectoriesOf: itemPath reportContents: YES];
		}
		else if (evt->mask & IN_MOVED_TO)
		{
			if ([self _addSubdirectoryWatch: itemPath])
				[self _watchSubdirectoriesOf: itemPath reportContents: NO];
		}
		else if (evt->mask & IN_MOVED_FROM)
		{
			// The watches would otherwise keep reporting under the old path.
			// If the directory was moved within the hierarchy, IN_MOVED_TO
			// adds them again under the new one.
			[self _removeWatchesUnder: itemPath];
		}
	}
}

// Starts watching the roots that exist but are not watched yet, and the directories above the ones
// that matter for the path to a root. Repeats until nothing changes, because a directory can appear
// while the watch for it is being added.
-(void)_syncRoots:(BOOL)initial
{
	for (int round = 0; round < 8; round++)
	{
		BOOL dirty = NO;

		for (FSEventsRoot* root in _roots)
		{
			if (root->wd >= 0)
				continue;
			if ([self _armRoot: root initial: initial])
				dirty = YES;
			else if (![self _isString: [self _nearestExistingDirectoryAbove: root->path] equalTo: root->anchor])
				dirty = YES;
		}

		if (!dirty)
			break;
		[self _rebuildChainWatches];
	}
}

-(BOOL)_isString:(NSString*)a
		equalTo:(NSString*)b
{
	return a == b || [a isEqualToString: b];
}

// Watches the root if it exists as a directory. A root that appears later is reported as created, with
// what is in it already (unless this is the stream's own start).
-(BOOL)_armRoot:(FSEventsRoot*)root
		initial:(BOOL)initial
{
	const char* cpath = [root->path UTF8String];
	struct stat st;

	if (stat(cpath, &st) != 0)
		return NO;

	// Not watchable (for example, not readable): skipped, as a path that does not exist.
	int wd = inotify_add_watch(_fd, cpath, FSEVENTS_ENTRY_MASK);
	if (wd < 0)
		return NO;

	root->wd = wd;
	root->dev = st.st_dev;
	root->ino = st.st_ino;
	[root->anchor release];
	root->anchor = nil;
	[_wdMap setObject: root->path
			forKey: [NSNumber numberWithInt: wd]];
	[_rootWds addObject: [NSNumber numberWithInt: wd]];

	const BOOL report = !initial && ![self _isBelowExclusion: root->path];
	if (report)
	{
		// The path leads to the root again (or for the first time): with WatchRoot this is a change along
		// the path as well, reported before the creation, as macOS does (black-box observation, 10.14.4
		// and 26.7.3).
		if (_flags & kFSEventStreamCreateFlagWatchRoot)
		{
			[self _queueEventForPath: root->reported
							flags: kFSEventStreamEventFlagRootChanged
							eventID: 0];
		}
		[self _queueEventForPath: root->path
						flags: (_flags & kFSEventStreamCreateFlagFileEvents)
							? (kFSEventStreamEventFlagItemCreated
								| (S_ISDIR(st.st_mode) ? kFSEventStreamEventFlagItemIsDir : kFSEventStreamEventFlagItemIsFile)) : 0];
	}
	if (initial)
		[self _startWalkOf: root->path];
	else
		[self _watchSubdirectoriesOf: root->path reportContents: YES];
	return YES;
}

// The root is no longer where it was watched: drop the watches on it and below it. It stays a root,
// which is watched again once the path leads to a directory.
-(void)_disarmRoot:(FSEventsRoot*)root
{
	NSNumber* wdKey = [NSNumber numberWithInt: root->wd];
	BOOL shared = NO;

	for (FSEventsRoot* other in _roots)
	{
		if (other != root && other->wd == root->wd)
			shared = YES;
	}

	root->wd = -1;
	if (shared)
		return;

	[_rootWds removeObject: wdKey];
	// A directory that moved to another place inside a root that is watched too is watched there now,
	// under its new path (the same watch).
	NSString* mapped = [_wdMap objectForKey: wdKey];
	if (mapped != nil && ![mapped isEqualToString: root->path])
		return;

	[_wdMap removeObjectForKey: wdKey];
	inotify_rm_watch(_fd, [wdKey intValue]);
	[self _removeWatchesUnder: root->path];
}

-(void)_revalidateRoots
{
	for (FSEventsRoot* root in _roots)
	{
		if (root->wd < 0)
			continue;

		struct stat st;
		const BOOL same = [_wdMap objectForKey: [NSNumber numberWithInt: root->wd]] != nil
			&& stat([root->path UTF8String], &st) == 0
			&& st.st_dev == root->dev && st.st_ino == root->ino;

		if (same)
			continue;

		[self _disarmRoot: root];

		// Both a rename and a removal change what the path leads to. The event carries the path as it
		// was given and the ID 0; it asks the client to rescan the whole hierarchy.
		const BOOL watchRoot = (_flags & kFSEventStreamCreateFlagWatchRoot) != 0;
		if (watchRoot)
		{
			[self _queueEventForPath: root->reported
							flags: kFSEventStreamEventFlagRootChanged
							eventID: 0];
		}
	}

	[self _syncRoots: NO];
}

// The directory above `path` (that exists), or nil at the top.
-(NSString*)_parentDirectoryOf:(NSString*)path
{
	NSString* parent = [path stringByDeletingLastPathComponent];

	if ([parent length] == 0)
		return ([path hasPrefix: @"/"] || [path isEqualToString: @"."]) ? nil : @".";
	if ([parent isEqualToString: path])
		return nil;
	return parent;
}

-(NSString*)_nearestExistingDirectoryAbove:(NSString*)path
{
	struct stat st;

	for (NSString* dir = [self _parentDirectoryOf: path]; dir != nil; dir = [self _parentDirectoryOf: dir])
	{
		if (stat([dir UTF8String], &st) == 0 && S_ISDIR(st.st_mode))
			return dir;
	}
	return nil;
}

-(void)_addChainWatch:(NSString*)dir
				mask:(uint32_t)mask
{
	// IN_MASK_ADD: the directory may also be watched for its entries.
	int wd = inotify_add_watch(_fd, [dir UTF8String], mask | IN_ONLYDIR | IN_MASK_ADD);
	if (wd >= 0)
		[_chainWds addObject: [NSNumber numberWithInt: wd]];
}

// Watches what decides whether a root can be reached by its path (see _chainWds), again from scratch,
// so that the ones that no longer matter are dropped.
-(void)_rebuildChainWatches
{
	const BOOL watchRoot = (_flags & kFSEventStreamCreateFlagWatchRoot) != 0;

	for (NSNumber* wd in _chainWds)
	{
		if (![_wdMap objectForKey: wd])
			inotify_rm_watch(_fd, [wd intValue]);
	}
	[_chainWds removeAllObjects];

	for (FSEventsRoot* root in _roots)
	{
		NSString* dir = root->path;

		if (root->wd < 0)
		{
			[root->anchor release];
			root->anchor = [[self _nearestExistingDirectoryAbove: root->path] retain];
			if (root->anchor == nil)
				continue;
			// A directory that appears under the anchor may be on the way to the root.
			[self _addChainWatch: root->anchor
							mask: IN_CREATE | IN_MOVED_TO | IN_MOVE_SELF | IN_DELETE_SELF];
			dir = root->anchor;
		}

		if (!watchRoot)
			continue;

		for (dir = [self _parentDirectoryOf: dir]; dir != nil; dir = [self _parentDirectoryOf: dir])
			[self _addChainWatch: dir mask: IN_MOVE_SELF | IN_DELETE_SELF];
	}
}

-(BOOL)_addSubdirectoryWatch:(NSString*)path
{
	if ([self _isExcludedDirectory: path])
		return NO;
	int wd = inotify_add_watch(_fd, [path UTF8String], FSEVENTS_ENTRY_MASK | IN_ONLYDIR | IN_DONT_FOLLOW);
	if (wd < 0)
		return NO;
	[_wdMap setObject: path
			forKey: [NSNumber numberWithInt: wd]];
	return YES;
}

// Adds watches for all directories below `top` that are on the same file
// system. With reportContents, every entry found is also reported as
// created: it appeared after the event that created `top`.
-(void)_watchSubdirectoriesOf:(NSString*)top
			reportContents:(BOOL)reportContents
{
	// A watched path may lead through a symbolic link, also in its last component. Any other
	// directory given here has been watched with IN_DONT_FOLLOW.
	struct stat st;
	if (stat([top UTF8String], &st) != 0 || !S_ISDIR(st.st_mode))
		return;

	NSMutableArray* pending = [[NSMutableArray alloc] initWithObjects: top, nil];
	// In a tree that is walked while the stream runs, a directory may have been moved before it was watched.
	[self _walk: pending directories: NSUIntegerMax reportContents: reportContents
		reportChanged: !reportContents && _walkBudget == 0];
	[pending release];
}

// Watches the directories below `top` at the start of a stream. What is over the budget is left for
// _walkSlice.
-(void)_startWalkOf:(NSString*)top
{
	// A watched path may lead through a symbolic link, also in its last component. Any other
	// directory given here has been watched with IN_DONT_FOLLOW.
	struct stat st;
	if (stat([top UTF8String], &st) != 0 || !S_ISDIR(st.st_mode))
		return;

	[_walkPending addObject: top];
	_walkBudget = [self _walk: _walkPending directories: _walkBudget reportContents: NO reportChanged: NO];
}

-(void)_walkSlice
{
	if (!_walking || __atomic_load_n(&_invalidated, __ATOMIC_ACQUIRE))
		return;

	[self _walk: _walkPending directories: FSEVENTS_SLICE_DIRECTORIES reportContents: NO reportChanged: YES];

	if ([_pathArray count] > 0 && !_deliveryArmed)
		[self _scheduleDelivery];

	if ([_walkPending count] > 0)
		dispatch_async_f(g_fsEventsQueue, self, walkSlice);
	else
		_walking = false;
}

// Takes up to `budget` directories from `pending`, adds watches for the directories in them that are on
// the same file system, and puts those in `pending`. Returns what is left of the budget. With
// reportChanged, a directory that changed after the stream was created is reported.
-(NSUInteger)_walk:(NSMutableArray*)pending
		directories:(NSUInteger)budget
	reportContents:(BOOL)reportContents
	reportChanged:(BOOL)reportChanged
{
	struct stat st;
	const BOOL fileEvents = (_flags & kFSEventStreamCreateFlagFileEvents) != 0;

	for (; budget > 0 && [pending count] > 0; budget--)
	{
		NSString* dir = [[pending lastObject] retain];
		[pending removeLastObject];

		DIR* d = opendir([dir UTF8String]);
		if (d != NULL && fstat(dirfd(d), &st) == 0)
		{
			const dev_t dev = st.st_dev;
			BOOL reportedDir = NO;
			struct dirent* ent;

			// st_ctime, because programs that unpack or copy files set st_mtime back. It is the time of the
			// last clock tick, which is up to 10 ms old.
			const int64_t age = (int64_t) (st.st_ctimespec.tv_sec - _createdAt.tv_sec) * (int64_t) NSEC_PER_SEC
				+ st.st_ctimespec.tv_nsec - _createdAt.tv_nsec;
			if (reportChanged && age >= -10 * (int64_t) NSEC_PER_MSEC && ![self _isExcludedDirectory: dir])
			{
				// Which entry changed is not known.
				[self _queueEventForPath: dir
								flags: fileEvents ? kFSEventStreamEventFlagMustScanSubDirs : 0];
			}

			while ((ent = readdir(d)) != NULL)
			{
				if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
					continue;

				int type = ent->d_type;

				// Most entries are files, which need no path unless they are reported.
				if (!reportContents && type != DT_DIR && type != DT_UNKNOWN)
					continue;

				NSString* path = [self _pathInDirectory: dir name: ent->d_name];

				const BOOL exact = roundTrips(ent->d_name);

				if (type == DT_UNKNOWN && exact && lstat([path UTF8String], &st) == 0)
					type = S_ISDIR(st.st_mode) ? DT_DIR : (S_ISLNK(st.st_mode) ? DT_LNK : DT_REG);

				if (reportContents && ![self _isBelowExclusion: path])
				{
					if (fileEvents)
					{
						FSEventStreamEventFlags flags = kFSEventStreamEventFlagItemCreated;
						if (type == DT_DIR)
							flags |= kFSEventStreamEventFlagItemIsDir;
						else if (type == DT_LNK)
							flags |= kFSEventStreamEventFlagItemIsSymlink;
						else
							flags |= kFSEventStreamEventFlagItemIsFile;
						[self _queueEventForPath: path
										flags: flags];
					}
					else if (!reportedDir)
					{
						[self _queueEventForPath: dir
										flags: 0];
						reportedDir = YES;
					}
				}

				if (type == DT_DIR && exact && lstat([path UTF8String], &st) == 0 && st.st_dev == dev)
				{
					if ([self _addSubdirectoryWatch: path])
						[pending addObject: path];
				}
			}
		}
		if (d != NULL)
			closedir(d);
		[dir release];
	}

	return budget;
}

-(void)_removeWatchesUnder:(NSString*)path
{
	NSString* prefix = [path stringByAppendingString: @"/"];

	for (NSNumber* wd in [_wdMap allKeys])
	{
		if ([_rootWds containsObject: wd])
			continue;

		NSString* watchPath = [_wdMap objectForKey: wd];
		if ([watchPath isEqualToString: path] || [watchPath hasPrefix: prefix])
		{
			inotify_rm_watch(_fd, [wd intValue]);
			[_wdMap removeObjectForKey: wd];
		}
	}

	for (NSUInteger i = [_walkPending count]; i-- > 0;)
	{
		NSString* dir = [_walkPending objectAtIndex: i];
		if ([dir isEqualToString: path] || [dir hasPrefix: prefix])
			[_walkPending removeObjectAtIndex: i];
	}
}

-(NSString*)_pathInDirectory:(NSString*)dir
						name:(const char*)name
{
	// The slash is decoded with the name, as a byte order mark at the start of a string would be dropped.
	char component[PATH_MAX + 1];
	snprintf(component, sizeof(component), "/%s", name);
	if ([dir hasSuffix: @"/"])
		dir = [dir substringToIndex: [dir length] - 1];
	// Not stringByAppendingString:, which makes UTF-16 even of ASCII; CFStringGetCStringPtr() then fails.
	return [NSString stringWithFormat: @"%@%@", dir, stringFromPath(component)];
}

-(void)_dispatchEvents
{
	if (__atomic_load_n(&_invalidated, __ATOMIC_ACQUIRE))
		return;

	if (_queue)
	{
		// The block keeps the stream alive until the callback has run.
		dispatch_async(_queue, ^{
			[self _doCallback];
		});
	}
	else
	{
		// Likewise, a reference for the run loop delivery. It is given up
		// when the source performs, or when the stream is invalidated (an
		// invalidated source never performs).
		if (__atomic_exchange_n(&_runLoopSignalled, 1, __ATOMIC_ACQ_REL) == 0)
			[self retain];
		CFRunLoopSourceSignal(_rlSource);

		@synchronized(self)
		{
			CFBagApplyFunction(_runloops, (CFBagApplierFunction) CFRunLoopWakeUp, NULL);
		}
	}
}

-(void)_performFromRunLoop
{
	[self retain];
	[self _dropRunLoopSignal];
	[self _doCallback];
	[self release];
}

-(void)_doCallback
{
	__block NSMutableArray* pathArray;
	__block FSEventStreamEventFlags* flagArray;
	__block FSEventStreamEventId* idArray;
	char** cpathArray = NULL;
	NSArray<NSDictionary*>* dicts = NULL;

	[self retain];

	// Take the queued events; the read handler queues new ones meanwhile.
	dispatch_sync(g_fsEventsQueue, ^{
		pathArray = _pathArray;
		flagArray = _flagArray;
		idArray = _idArray;
		_pathArray = [[NSMutableArray alloc] init];
		_flagArray = NULL;
		_idArray = NULL;
		_deliveryArmed = false;
		_lastDelivery = CFAbsoluteTimeGetCurrent();
	});

	const NSUInteger count = [pathArray count];
	void* ptrToPass = pathArray;

	if (count > 0 && !__atomic_load_n(&_invalidated, __ATOMIC_ACQUIRE))
	{
		FSEventStreamEventId batchMax = 0;
		for (NSUInteger i = 0; i < count; i++)
		{
			if (idArray[i] > batchMax)
				batchMax = idArray[i];
		}
		if (batchMax != 0)
		{
			pthread_mutex_lock(&_lastEventIDLock);
			_lastEventID = batchMax;
			pthread_mutex_unlock(&_lastEventIDLock);
		}

		if (!(_flags & kFSEventStreamCreateFlagUseCFTypes))
		{
			@autoreleasepool
			{
				cpathArray = (char**) malloc(sizeof(char*) * count);
				for (NSUInteger i = 0; i < count; i++)
					cpathArray[i] = strdup([[pathArray objectAtIndex: i] UTF8String]);
			}
			ptrToPass = cpathArray;
		}
		else if (_flags & kFSEventStreamCreateFlagUseExtendedData)
		{
			@autoreleasepool
			{
				NSDictionary** dd = (NSDictionary**) malloc(sizeof(NSDictionary*) * count);

				for (NSUInteger i = 0; i < count; i++)
				{
					dd[i] = @{
						((NSString*) kFSEventStreamEventExtendedDataPathKey) : [pathArray objectAtIndex: i]
					};
				}

				dicts = [[NSArray alloc] initWithObjects:dd
												count: count];
				free(dd);
			}
			ptrToPass = dicts;
		}

		_callback((ConstFSEventStreamRef) self, _context.info,
			count,
			ptrToPass,
			flagArray, idArray);
	}

	if (cpathArray != NULL)
	{
		for (NSUInteger i = 0; i < count; i++)
			free(cpathArray[i]);
		free(cpathArray);
	}

	if (dicts)
		[dicts release];

	free(flagArray);
	free(idArray);
	[pathArray release];
	[self release];
}

@end
