// Copyright (C) 2026 Darling Team
//
// The CoreSimulator disk image manager has no simulator disk images, and a caller that asks for the list must still
// get its completion handler called (a caller that waits for the answer otherwise waits forever): the handler runs on
// the queue that was passed (a global queue when nil), exactly once, with no images and no error. The developer
// directory reads back what was set.
//   clang -fno-objc-arc -framework Foundation -o /tmp/coresimulator-disk-image-manager tests/coresimulator-disk-image-manager.m
//   (run inside Darling; any arch)
// Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>

// The framework's headers are private; declare only the selectors used here.
@interface NSObject (CoreSimulatorProbe)
+ (id)sharedManager;
- (NSString *)developerDirectory;
- (void)setDeveloperDirectory:(NSString *)directory;
- (void)listDiskImagesOnCompletionQueue:(dispatch_queue_t)queue completionHandler:(id)handler;
@end

static int fail;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

static const char kQueueKey;

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/Library/Developer/PrivateFrameworks/CoreSimulator.framework/CoreSimulator", RTLD_NOW);
		expect(h != NULL, "CoreSimulator loads");
		if (!h)
			return 1;
		id mgr = [NSClassFromString(@"SimDiskImageManager") sharedManager];
		expect(mgr != nil, "the disk image manager exists");

		expect([mgr developerDirectory] == nil, "no developer directory until one is set");
		[mgr setDeveloperDirectory:@"/example/Developer"];
		expect([[mgr developerDirectory] isEqualToString:@"/example/Developer"], "the developer directory reads back what was set");

		dispatch_queue_t q = dispatch_queue_create("coresimulator-test-queue", DISPATCH_QUEUE_SERIAL);
		dispatch_queue_set_specific(q, &kQueueKey, (void *)&kQueueKey, NULL);
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		__block int calls = 0;
		__block BOOL onQueue = NO;
		__block id firstArg = (id)1, secondArg = (id)1;
		void (^handler)(id, id) = ^(id images, id error) {
			calls++;
			onQueue = dispatch_get_specific(&kQueueKey) == &kQueueKey;
			firstArg = images;
			secondArg = error;
			dispatch_semaphore_signal(done);
		};
		[mgr listDiskImagesOnCompletionQueue:q completionHandler:handler];
		expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0, "the completion handler is called");
		expect(calls == 1 && dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 5)) != 0, "the handler is called once");
		expect(onQueue, "the handler runs on the queue that was passed");
		expect(firstArg == nil && secondArg == nil, "no images and no error");

		calls = 0;
		[mgr listDiskImagesOnCompletionQueue:NULL completionHandler:handler];
		expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0 && calls == 1, "a nil queue still runs the handler once");

		[mgr listDiskImagesOnCompletionQueue:q completionHandler:nil];
		expect(YES, "a nil handler is a no-op");
		dispatch_release(done);
		dispatch_release(q);
	}
	return fail;
}
