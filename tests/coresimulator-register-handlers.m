// Copyright (C) 2026 Darling Team
//
// Xcode registers handlers with the simulator device set and the disk image manager at launch (darlinghq/darling#3447).
// There are no simulator devices or disk images, so registering must return quietly without the "Stub called" log
// line, and the handler must never fire (nothing to report).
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
- (unsigned long long)registerDiskImagesUpdatedHandlerOnQueue:(dispatch_queue_t)queue handler:(id)handler;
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
		void (^handler)(id) = ^(id arg) { calls++; };

		char path[] = "/tmp/coresimulator-register-handlers.XXXXXX";
		int logFd = mkstemp(path);
		expect(logFd >= 0, "log capture file");
		unlink(path);
		fflush(stderr);
		int savedErr = dup(STDERR_FILENO);
		dup2(logFd, STDERR_FILENO);

		unsigned long long a = [set registerNotificationHandlerOnQueue:q handler:handler];
		unsigned long long b = [mgr registerDiskImagesUpdatedHandlerOnQueue:q handler:handler];

		fflush(stderr);
		dup2(savedErr, STDERR_FILENO);
		close(savedErr);
		char buf[4096] = {0};
		ssize_t n = pread(logFd, buf, sizeof(buf) - 1, 0);
		close(logFd);

		expect(n <= 0 || strstr(buf, "Stub called") == NULL, "no \"Stub called\" log line");
		expect(a == 0 && b == 0, "both register calls return 0 (no token)");
		usleep(200 * 1000);
		expect(calls == 0, "the handlers never fire");
		dispatch_release(q);
	}
	return fail;
}
