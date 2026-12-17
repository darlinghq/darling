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
#include <fcntl.h>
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

static int fail;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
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
		__block int calls = 0;
		void (^handler)(id) = ^(id arg) { (void)arg; calls++; };

		char path[] = "/tmp/coresimulator-register-handlers.XXXXXX";
		int logFd = mkstemp(path);
		expect(logFd >= 0, "log capture file");
		unlink(path);
		fflush(stderr);
		int savedErr = dup(STDERR_FILENO);
		dup2(logFd, STDERR_FILENO);

		unsigned long long s1 = [set registerNotificationHandlerOnQueue:q handler:handler];
		unsigned long long s2 = [set registerNotificationHandlerOnQueue:q handler:handler];
		unsigned long long sNil = [set registerNotificationHandlerOnQueue:q handler:nil];
		NSError *setErr = [NSError errorWithDomain:@"CoreSimulatorTest" code:1 userInfo:nil];
		BOOL su1 = [set unregisterNotificationHandler:s1 error:&setErr];
		BOOL su1Repeat = [set unregisterNotificationHandler:s1 error:&setErr];
		BOOL su2Null = [set unregisterNotificationHandler:s2 error:NULL];
		BOOL suNil = [set unregisterNotificationHandler:sNil error:NULL];
		BOOL suZero = [set unregisterNotificationHandler:0 error:&setErr];

		unsigned long long d1 = [mgr registerDiskImagesUpdatedHandlerOnQueue:q handler:handler];
		unsigned long long d2 = [mgr registerDiskImagesUpdatedHandlerOnQueue:q handler:handler];
		unsigned long long dNil = [mgr registerDiskImagesUpdatedHandlerOnQueue:q handler:nil];
		NSError *mgrErr = [NSError errorWithDomain:@"CoreSimulatorTest" code:2 userInfo:nil];
		BOOL du1 = [mgr unregisterDiskImagesUpdatedHandler:d1 error:&mgrErr];
		BOOL du1Repeat = [mgr unregisterDiskImagesUpdatedHandler:d1 error:&mgrErr];
		BOOL du2Null = [mgr unregisterDiskImagesUpdatedHandler:d2 error:NULL];
		BOOL duNil = [mgr unregisterDiskImagesUpdatedHandler:dNil error:NULL];
		BOOL duZero = [mgr unregisterDiskImagesUpdatedHandler:0 error:&mgrErr];

		// Exercise dealloc cleanup with an active copied handler still registered.
		id tempSet = [[NSClassFromString(@"SimDeviceSet") alloc] init];
		unsigned long long ts1 = [tempSet registerNotificationHandlerOnQueue:q handler:handler];
		[tempSet release];

		fflush(stderr);
		dup2(savedErr, STDERR_FILENO);
		close(savedErr);
		char buf[4096] = {0};
		ssize_t n = pread(logFd, buf, sizeof(buf) - 1, 0);
		close(logFd);

		expect(n <= 0 || (strstr(buf, "Stub called:") == NULL && strstr(buf, "Stub called") == NULL),
		       "no \"Stub called:\" log line");
		expect(s1 == 1 && s2 == 2 && sNil == 3, "SimDeviceSet returns distinct incrementing non-zero tokens");
		expect(su1 && su1Repeat && su2Null && suNil && suZero && setErr == nil,
		       "SimDeviceSet unregister returns YES and clears error");
		expect(d1 == 1 && d2 == 2 && dNil == 3, "SimDiskImageManager returns distinct incrementing non-zero tokens");
		expect(du1 && du1Repeat && du2Null && duNil && duZero && mgrErr == nil,
		       "SimDiskImageManager unregister returns YES and clears error");
		expect(ts1 == 1, "independent SimDeviceSet instance starts token sequence at 1");
		usleep(200 * 1000);
		expect(calls == 0, "the handlers never fire");
		[set release];
		dispatch_release(q);
	}
	return fail;
}
