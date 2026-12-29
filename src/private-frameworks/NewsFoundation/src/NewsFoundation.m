// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <os/lock.h>
#include <sys/sysctl.h>

#define EXPORT extern __attribute__((visibility("default")))

// Stubs: the methods of these classes are not known, so no promise is kept and no lazy value is made.
DARLING_STUB_CLASS(NFLazy)
DARLING_STUB_CLASS(NFPromise)

// GUESS from the name: an os_unfair_lock, and no methods other than those of NSLocking.
__attribute__((visibility("default")))
@interface NFUnfairLock : NSObject <NSLocking> {
	os_unfair_lock _lock;
}
@end

@implementation NFUnfairLock

- (instancetype)init
{
	if ((self = [super init])) _lock = OS_UNFAIR_LOCK_INIT;
	return self;
}

- (void)lock
{
	os_unfair_lock_lock(&_lock);
}

- (void)unlock
{
	os_unfair_lock_unlock(&_lock);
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
