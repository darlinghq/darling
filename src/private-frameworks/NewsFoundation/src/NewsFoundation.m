// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <Block.h>
#include <objc/runtime.h>
#include <os/lock.h>
#include <pthread.h>
#include <sys/sysctl.h>

#define EXPORT extern __attribute__((visibility("default")))

// Stubs: unknown methods on these classes log and return nil.
DARLING_STUB_CLASS(NFLazy)
DARLING_STUB_CLASS(NFPromise)

static BOOL initRecursiveMutex(pthread_mutex_t *mutex)
{
	pthread_mutexattr_t attr;
	if (pthread_mutexattr_init(&attr) != 0) return NO;
	int rc = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	if (rc == 0) rc = pthread_mutex_init(mutex, &attr);
	pthread_mutexattr_destroy(&attr);
	return rc == 0;
}

@interface _NFLazyState : NSObject {
	pthread_mutex_t _lock;
	BOOL _lockInitialized;
	id (^_constructor)(void);
	id _value;
	BOOL _evaluated;
}
- (instancetype)initWithConstructor:(id (^)(void))constructor;
- (id)evaluate;
@end

@implementation _NFLazyState

- (instancetype)initWithConstructor:(id (^)(void))constructor
{
	if ((self = [super init])) {
		if (!initRecursiveMutex(&_lock)) {
			[self release];
			return nil;
		}
		_lockInitialized = YES;
		_constructor = constructor ? Block_copy(constructor) : NULL;
	}
	return self;
}

- (id)evaluate
{
	id out = nil;
	pthread_mutex_lock(&_lock);
	@try {
		if (!_evaluated) {
			id (^ctor)(void) = _constructor;
			_constructor = NULL;
			_evaluated = YES;
			if (ctor) {
				@try {
					_value = [ctor() retain];
				} @finally {
					Block_release(ctor);
				}
			}
		}
		out = [[_value retain] autorelease];
	} @finally {
		pthread_mutex_unlock(&_lock);
	}
	return out;
}

- (void)dealloc
{
	if (_constructor) Block_release(_constructor);
	[_value release];
	if (_lockInitialized) pthread_mutex_destroy(&_lock);
	[super dealloc];
}

@end

static const char kNFLazyStateKey = 0;

@interface NFLazy (Methods)
- (instancetype)initWithConstructor:(id (^)(void))constructor;
- (id)value;
@end

@implementation NFLazy (Methods)

// GUESS from the name: evaluates constructor at most once on first -value access and caches the result.
- (instancetype)initWithConstructor:(id (^)(void))constructor
{
	if ((self = [super init])) {
		_NFLazyState *state = [[_NFLazyState alloc] initWithConstructor:constructor];
		if (!state) {
			[self release];
			return nil;
		}
		objc_setAssociatedObject(self, &kNFLazyStateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[state release];
	}
	return self;
}

- (id)value
{
	_NFLazyState *state = objc_getAssociatedObject(self, &kNFLazyStateKey);
	return state ? [state evaluate] : nil;
}

@end

// GUESS from the name: os_unfair_lock for options == 0; non-zero options use a recursive pthread mutex.
__attribute__((visibility("default")))
@interface NFUnfairLock : NSObject <NSLocking> {
	os_unfair_lock _lock;
	pthread_mutex_t _recursiveLock;
	BOOL _recursive;
}
- (instancetype)initWithOptions:(NSInteger)options;
- (void)performWithLockSync:(void (^)(void))block;
@end

@implementation NFUnfairLock

- (instancetype)init
{
	return [self initWithOptions:0];
}

- (instancetype)initWithOptions:(NSInteger)options
{
	if ((self = [super init])) {
		_lock = OS_UNFAIR_LOCK_INIT;
		if (options != 0) {
			if (!initRecursiveMutex(&_recursiveLock)) {
				[self release];
				return nil;
			}
			_recursive = YES;
		}
	}
	return self;
}

- (void)dealloc
{
	if (_recursive) pthread_mutex_destroy(&_recursiveLock);
	[super dealloc];
}

- (void)lock
{
	if (_recursive)
		pthread_mutex_lock(&_recursiveLock);
	else
		os_unfair_lock_lock(&_lock);
}

- (void)unlock
{
	if (_recursive)
		pthread_mutex_unlock(&_recursiveLock);
	else
		os_unfair_lock_unlock(&_lock);
}

// GUESS from the name: runs block synchronously while holding the lock, unlocking even on exception.
- (void)performWithLockSync:(void (^)(void))block
{
	if (!block) return;
	[self retain];
	[self lock];
	@try {
		block();
	} @finally {
		[self unlock];
		[self release];
	}
}

@end

EXPORT BOOL NFInternalBuild(void)
{
	return NO;
}

// Stub: the displays are not asked, so this is wrong for a display with a wide gamut.
EXPORT BOOL NFDeviceHasExtendedColorDisplay(void)
{
	return NO;
}

EXPORT NSString *NFDevicePlatform(void)
{
	static NSString *platform;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		char machine[64] = "";
		size_t size = sizeof(machine) - 1;
		sysctlbyname("hw.machine", machine, &size, NULL, 0);
		platform = [[NSString alloc] initWithUTF8String:machine];
	});
	return platform;
}

// One serial queue for all callers. GUESS: nothing else is special about it.
EXPORT dispatch_queue_t zalgo(void)
{
	static dispatch_queue_t queue;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ queue = dispatch_queue_create("org.darlinghq.NewsFoundation.zalgo", DISPATCH_QUEUE_SERIAL); });
	return queue;
}
