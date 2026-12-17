// Copyright (C) 2026 Darling Team
//
// Xcode registers and unregisters handlers with SimDeviceSet and SimDiskImageManager (darlinghq/darling#3447).
// Registration returns distinct non-zero incrementing tokens and retains copied handlers until unregistered;
// there are no simulator devices or disk images, so handlers never fire and no "Stub called:" lines are logged.
//   clang -fno-objc-arc -framework Foundation -o /tmp/coresimulator-register-handlers tests/coresimulator-register-handlers.m
//   (run inside Darling; any arch)
// Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>

// The framework's headers are private; declare only the selectors used here.
@interface NSObject (CoreSimulatorProbe)
+ (id)sharedManager;
- (unsigned long long)registerNotificationHandlerOnQueue:(dispatch_queue_t)queue handler:(id)handler;
- (BOOL)unregisterNotificationHandler:(unsigned long long)token error:(NSError **)error;
- (unsigned long long)registerDiskImagesUpdatedHandlerOnQueue:(dispatch_queue_t)queue handler:(id)handler;
- (BOOL)unregisterDiskImagesUpdatedHandler:(unsigned long long)token error:(NSError **)error;
@end

@interface CoreSimCanary : NSObject {
@private
	_Atomic int *_deallocCount;
}
- (instancetype)initWithCounter:(_Atomic int *)counter;
@end

@implementation CoreSimCanary

- (instancetype)initWithCounter:(_Atomic int *)counter
{
	self = [super init];
	if (self != nil) {
		_deallocCount = counter;
	}
	return self;
}

- (void)dealloc
{
	if (_deallocCount != NULL) {
		atomic_fetch_add(_deallocCount, 1);
	}
	[super dealloc];
}

@end

static int fail;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

static unsigned long long registerWithCanary(id target, BOOL isDeviceSet, dispatch_queue_t queue,
                                             _Atomic int *deallocCount, _Atomic int *calls)
{
	@autoreleasepool {
		CoreSimCanary *canary = [[[CoreSimCanary alloc] initWithCounter:deallocCount] autorelease];
		void (^capturedBlock)(id) = ^(id arg) {
			(void)arg;
			(void)[canary self];
			if (calls != NULL) {
				atomic_fetch_add(calls, 1);
			}
		};
		if (isDeviceSet) {
			return [target registerNotificationHandlerOnQueue:queue handler:capturedBlock];
		}
		return [target registerDiskImagesUpdatedHandlerOnQueue:queue handler:capturedBlock];
	}
}

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/Library/Developer/PrivateFrameworks/CoreSimulator.framework/CoreSimulator", RTLD_NOW);
		expect(h != NULL, "CoreSimulator loads");
		if (!h)
			return 1;
		id set = [[NSClassFromString(@"SimDeviceSet") alloc] init];
		id mgr = [NSClassFromString(@"SimDiskImageManager") sharedManager];
		expect(set != nil && mgr != nil, "the device set and the disk image manager exist");

		dispatch_queue_t q = dispatch_queue_create("coresimulator-register-queue", DISPATCH_QUEUE_SERIAL);
		_Atomic int calls = 0;
		_Atomic int *callsPtr = &calls;
		_Atomic int setCanaryDeallocs = 0;
		_Atomic int mgrCanaryDeallocs = 0;
		_Atomic int tempSetCanaryDeallocs = 0;

		char path[] = "/tmp/coresimulator-register-handlers.XXXXXX";
		int logFd = mkstemp(path);
		expect(logFd >= 0, "log capture file");
		if (logFd >= 0) {
			unlink(path);
		}
		fflush(stderr);
		int savedErr = (logFd >= 0) ? dup(STDERR_FILENO) : -1;
		expect(savedErr >= 0, "dup stderr");
		BOOL redirected = (logFd >= 0 && savedErr >= 0 && dup2(logFd, STDERR_FILENO) >= 0);
		expect(redirected, "redirect stderr");

		unsigned long long s1 = 0, s2 = 0, sNil = 0, sNullQueue = 0;
		BOOL su1 = NO, su1Repeat = NO, su2Null = NO, suNil = NO, suNullQueue = NO, suZero = NO;
		BOOL setRetainedBeforeUnreg = NO, setReleasedAfterUnreg = NO;
		NSError *setErr = nil;

		unsigned long long d1 = 0, d2 = 0, dNil = 0, dNullQueue = 0;
		BOOL du1 = NO, du1Repeat = NO, du2Null = NO, duNil = NO, duNullQueue = NO, duZero = NO;
		BOOL mgrRetainedBeforeUnreg = NO, mgrReleasedAfterUnreg = NO;
		NSError *mgrErr = nil;

		unsigned long long ts1 = 0;
		BOOL tempRetainedBeforeDealloc = NO, tempReleasedOnDealloc = NO;

		@autoreleasepool {
			s1 = registerWithCanary(set, YES, q, &setCanaryDeallocs, callsPtr);
			setRetainedBeforeUnreg = (atomic_load(&setCanaryDeallocs) == 0);
			s2 = [set registerNotificationHandlerOnQueue:q handler:^(id arg) {
				(void)arg;
				atomic_fetch_add(callsPtr, 1);
			}];
			sNil = [set registerNotificationHandlerOnQueue:q handler:nil];
			sNullQueue = [set registerNotificationHandlerOnQueue:nil handler:^(id arg) {
				(void)arg;
				atomic_fetch_add(callsPtr, 1);
			}];

			setErr = [NSError errorWithDomain:@"CoreSimulatorTest" code:1 userInfo:nil];
			su1 = [set unregisterNotificationHandler:s1 error:&setErr];
			setReleasedAfterUnreg = (atomic_load(&setCanaryDeallocs) == 1);
			su1Repeat = [set unregisterNotificationHandler:s1 error:&setErr];
			su2Null = [set unregisterNotificationHandler:s2 error:NULL];
			suNil = [set unregisterNotificationHandler:sNil error:NULL];
			suNullQueue = [set unregisterNotificationHandler:sNullQueue error:NULL];
			suZero = [set unregisterNotificationHandler:0 error:&setErr];

			d1 = registerWithCanary(mgr, NO, q, &mgrCanaryDeallocs, callsPtr);
			mgrRetainedBeforeUnreg = (atomic_load(&mgrCanaryDeallocs) == 0);
			d2 = [mgr registerDiskImagesUpdatedHandlerOnQueue:q handler:^(id arg) {
				(void)arg;
				atomic_fetch_add(callsPtr, 1);
			}];
			dNil = [mgr registerDiskImagesUpdatedHandlerOnQueue:q handler:nil];
			dNullQueue = [mgr registerDiskImagesUpdatedHandlerOnQueue:nil handler:^(id arg) {
				(void)arg;
				atomic_fetch_add(callsPtr, 1);
			}];

			mgrErr = [NSError errorWithDomain:@"CoreSimulatorTest" code:2 userInfo:nil];
			du1 = [mgr unregisterDiskImagesUpdatedHandler:d1 error:&mgrErr];
			mgrReleasedAfterUnreg = (atomic_load(&mgrCanaryDeallocs) == 1);
			du1Repeat = [mgr unregisterDiskImagesUpdatedHandler:d1 error:&mgrErr];
			du2Null = [mgr unregisterDiskImagesUpdatedHandler:d2 error:NULL];
			duNil = [mgr unregisterDiskImagesUpdatedHandler:dNil error:NULL];
			duNullQueue = [mgr unregisterDiskImagesUpdatedHandler:dNullQueue error:NULL];
			duZero = [mgr unregisterDiskImagesUpdatedHandler:0 error:&mgrErr];

			id tempSet = [[NSClassFromString(@"SimDeviceSet") alloc] init];
			ts1 = registerWithCanary(tempSet, YES, q, &tempSetCanaryDeallocs, callsPtr);
			tempRetainedBeforeDealloc = (atomic_load(&tempSetCanaryDeallocs) == 0);
			[tempSet release];
			tempReleasedOnDealloc = (atomic_load(&tempSetCanaryDeallocs) == 1);

			[setErr retain];
			[mgrErr retain];
		}

		fflush(stderr);
		if (redirected) {
			dup2(savedErr, STDERR_FILENO);
		}
		if (savedErr >= 0) {
			close(savedErr);
		}

		BOOL readOk = (logFd >= 0);
		BOOL sawStub = NO;
		if (logFd >= 0) {
			char buf[4096];
			const size_t needleLen = sizeof("Stub called:") - 1;
			const size_t overlap = needleLen - 1;
			size_t carry = 0;
			off_t offset = 0;
			for (;;) {
				ssize_t n = pread(logFd, buf + carry, sizeof(buf) - carry, offset);
				if (n < 0) {
					if (errno == EINTR) {
						continue;
					}
					readOk = NO;
					break;
				}
				if (n == 0) {
					break;
				}
				offset += n;
				size_t total = carry + (size_t)n;
				for (size_t i = 0; i + needleLen <= total; i++) {
					if (memcmp(buf + i, "Stub called:", needleLen) == 0) {
						sawStub = YES;
						break;
					}
				}
				if (sawStub) {
					break;
				}
				carry = total > overlap ? overlap : total;
				memmove(buf, buf + total - carry, carry);
			}
			close(logFd);
		}

		expect(readOk && !sawStub, "no \"Stub called:\" log line");
		expect(s1 == 1 && s2 == 2 && sNil == 3 && sNullQueue == 4,
		       "SimDeviceSet returns distinct incrementing non-zero tokens (including nil queue)");
		expect(setRetainedBeforeUnreg && setReleasedAfterUnreg,
		       "SimDeviceSet retains copied block canary until unregister");
		expect(su1 && su1Repeat && su2Null && suNil && suNullQueue && suZero && setErr == nil,
		       "SimDeviceSet unregister returns YES and clears error");
		expect(d1 == 1 && d2 == 2 && dNil == 3 && dNullQueue == 4,
		       "SimDiskImageManager returns distinct incrementing non-zero tokens (including nil queue)");
		expect(mgrRetainedBeforeUnreg && mgrReleasedAfterUnreg,
		       "SimDiskImageManager retains copied block canary until unregister");
		expect(du1 && du1Repeat && du2Null && duNil && duNullQueue && duZero && mgrErr == nil,
		       "SimDiskImageManager unregister returns YES and clears error");
		expect(ts1 == 1 && tempRetainedBeforeDealloc && tempReleasedOnDealloc,
		       "SimDeviceSet dealloc releases active copied block canary");
		usleep(200 * 1000);
		expect(atomic_load(&calls) == 0, "the handlers never fire");
		[setErr release];
		[mgrErr release];
		[set release];
		dispatch_release(q);
	}
	return fail;
}
