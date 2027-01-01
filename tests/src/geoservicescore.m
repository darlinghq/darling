// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The functions of GeoServicesCore that Maps imports, as macOS 26.7.3 behaves.
// Build on a Mac: clang geoservicescore.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static void *framework;
static int failures;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

// The function with this name; the program ends if there is none.
static void *function(const char *name)
{
	void *address = dlsym(framework, name);
	if (address) return address;
	printf("FAIL: %s is missing\nFAILED\n", name);
	exit(1);
}

// Whether the block ends its process with a signal
static BOOL stops(dispatch_block_t block)
{
	int status = 0;
	pid_t child = fork();
	if (child == 0) {
		setrlimit(RLIMIT_CORE, &(struct rlimit){ 0, 0 });
		alarm(10);
		block();
		_exit(0);
	}
	return child > 0 && waitpid(child, &status, 0) == child && WIFSIGNALED(status) && WTERMSIG(status) != SIGALRM;
}

static void testIsolater(void)
{
	id (*create)(const char *) = function("geo_isolater_create");
	void (*sync)(id, dispatch_block_t) = function("geo_isolate_sync"), (*syncData)(id, dispatch_block_t) = function("geo_isolate_sync_data");
	void (*assertIsolated)(id) = function("geo_assert_isolated");
	char label[] = "test";
	id isolater = create(label), other = create(NULL);

	// The child processes come before any other thread exists.
	expect(stops(^{ assertIsolated(isolater); }), "an assertion from outside passes");
	expect(stops(^{ sync(isolater, ^{ sync(isolater, ^{}); }); }), "the same thread enters twice");

	label[0] = 'b';
	expect([[isolater description] isEqualToString:[NSString stringWithFormat:@"<geo_isolater %p: test>", isolater]], "description");
	expect([[other description] hasSuffix:@": (null)>"], "description without a label");
	id owned;
	@autoreleasepool {
		owned = [create("owned") retain];
	}
	expect([owned retainCount] == 2, "the caller does not own the isolater");
	[owned release];
	[owned release];

	__block int inside = 0, most = 0, runs = 0;
	sync(isolater, ^{ assertIsolated(isolater); sync(other, ^{ runs++; }); });
	syncData(isolater, ^{ assertIsolated(isolater); runs++; });
	expect(runs == 2, "blocks did not run at once");
	runs = 0;
	dispatch_apply(100, dispatch_get_global_queue(0, 0), ^(size_t i) {
		(i % 2 ? sync : syncData)(isolater, ^{
			if (++inside > most) most = inside;
			usleep(20);
			inside--;
			runs++;
		});
	});
	expect(runs == 100 && most == 1, "more than one block at a time");
	[isolater release];
	[other release];
}

static void signalSemaphore(void *semaphore)
{
	dispatch_semaphore_signal(semaphore);
}

// Whether the queue that the block makes is gone soon after the autorelease pool, when nobody releases it
static BOOL isAutoreleased(dispatch_queue_t (^make)(void))
{
	dispatch_semaphore_t gone = dispatch_semaphore_create(0);
	dispatch_queue_t queue;
	@autoreleasepool {
		queue = make();
		dispatch_set_context(queue, gone);
		dispatch_set_finalizer_f(queue, signalSemaphore);
	}
	if (!dispatch_semaphore_wait(gone, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC))) return YES;
	dispatch_release(queue);
	expect(!dispatch_semaphore_wait(gone, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)), "a queue has a second owner");
	return NO;
}

static void testQueues(void)
{
	dispatch_queue_t (*create)(const char *) = function("geo_dispatch_queue_create");
	dispatch_queue_t (*createWithClass)(const char *, qos_class_t) = function("geo_dispatch_queue_create_with_qos");
	dispatch_queue_t (*shared)(qos_class_t) = function("geo_get_global_queue");
	void (*async)(qos_class_t, dispatch_block_t) = function("geo_dispatch_async_qos");
	static const qos_class_t classes[] = { 0, QOS_CLASS_BACKGROUND, QOS_CLASS_UTILITY, QOS_CLASS_DEFAULT, QOS_CLASS_USER_INITIATED,
		QOS_CLASS_USER_INTERACTIVE, 7 }; // 7 is no class

	dispatch_queue_t plain = create("plain");
	expect(!strcmp(dispatch_queue_get_label(plain), "plain") && !dispatch_queue_get_qos_class(plain, NULL), "plain queue");
	dispatch_release(plain);
	expect(!isAutoreleased(^{ return create("owned"); }), "the caller does not own the plain queue");
	// QUIRK in GeoServicesCore.m: the caller does not own this one.
	expect(isAutoreleased(^{ return createWithClass("not owned", QOS_CLASS_UTILITY); }), "the caller owns the queue with a class");

	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		static char label[64]; // static, because blocks cannot use an array of the function
		snprintf(label, sizeof(label), "com.apple.geo.global.queue..x%x", classes[i]);
		qos_class_t reported = classes[i] == 7 ? 0 : classes[i];
#if defined(DARLING) && defined(__arm64__)
		// The arm64 build of Darling's libdispatch does not report the highest class and uses the next one.
		if (reported == QOS_CLASS_USER_INTERACTIVE) reported = QOS_CLASS_USER_INITIATED;
#endif
		dispatch_queue_t own = createWithClass("own", classes[i]), queue = shared(classes[i]);
		expect(!strcmp(dispatch_queue_get_label(own), "own") && dispatch_queue_get_qos_class(own, NULL) == reported, "own queue");
		expect(!strcmp(dispatch_queue_get_label(queue), label) && dispatch_queue_get_qos_class(queue, NULL) == reported, label);
		expect(queue == shared(classes[i]), "a shared queue is made twice");

		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		__block BOOL right = NO;
		async(classes[i], ^{
			right = !strcmp(dispatch_queue_get_label(DISPATCH_CURRENT_QUEUE_LABEL), label);
			dispatch_semaphore_signal(done);
		});
		expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && right, "block on a shared queue");
	}

	dispatch_group_t group = dispatch_group_create();
	__block int inside = 0, most = 0;
	for (int i = 0; i < 8; i++)
		dispatch_group_async(group, shared(QOS_CLASS_DEFAULT), ^{
			int now = __sync_add_and_fetch(&inside, 1);
			if (now > most) most = now;
			usleep(5000);
			__sync_sub_and_fetch(&inside, 1);
		});
	dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
	expect(most == 1, "a shared queue runs blocks together");
}

static void testTimer(void)
{
	dispatch_source_t (*create)(dispatch_queue_t, dispatch_block_t, double, double) = function("geo_dispatch_timer_create_on_queue");
	dispatch_queue_t queue = dispatch_queue_create("timer", NULL);
	dispatch_semaphore_t fired = dispatch_semaphore_create(0);
	__block BOOL right = YES;
	dispatch_block_t block = ^{
		right = right && !strcmp(dispatch_queue_get_label(DISPATCH_CURRENT_QUEUE_LABEL), "timer");
		dispatch_semaphore_signal(fired);
	};
	dispatch_source_t timer = create(queue, block, 0.3, 0.1);

	expect(dispatch_semaphore_wait(fired, dispatch_time(DISPATCH_TIME_NOW, 600 * NSEC_PER_MSEC)) != 0, "a new timer runs");
	dispatch_source_cancel(timer);
	dispatch_resume(timer);

	uint64_t start = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
	timer = create(queue, block, 0.3, 0.1);
	dispatch_resume(timer);
	for (int i = 0; i < 4; i++)
		expect(!dispatch_semaphore_wait(fired, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)), "the timer does not repeat");
	// 0.3 s and three times 0.1 s; a busy machine may take longer
	expect(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - start >= 550 * NSEC_PER_MSEC, "the timer is too fast");
	expect(right, "the timer runs on another queue");
	dispatch_source_cancel(timer);
	dispatch_sync(queue, ^{});
	while (!dispatch_semaphore_wait(fired, DISPATCH_TIME_NOW)) {}

	// QUIRK in GeoServicesCore.m: a delay that is no time is no delay, and with such an interval the timer runs once.
	static const double odd[][2] = { { INFINITY, INFINITY }, { NAN, NAN }, { -1, -1 }, { 1e10, 1e10 } };
	for (int i = 0; i < 4; i++) {
		timer = create(queue, block, odd[i][0], odd[i][1]);
		dispatch_resume(timer);
		expect(!dispatch_semaphore_wait(fired, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)), "odd delay");
		expect(dispatch_semaphore_wait(fired, dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC)) != 0, "odd interval");
		dispatch_source_cancel(timer);
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	framework = dlopen("/System/Library/PrivateFrameworks/GeoServicesCore.framework/GeoServicesCore", RTLD_NOW);
	if (!framework) {
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}
	testIsolater();
	testQueues();
	testTimer();

	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
