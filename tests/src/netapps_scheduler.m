// NAScheduler of NetAppsUtilities: where and when its three schedulers run a block.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <unistd.h>

#ifndef LIBRARY
#define LIBRARY "/System/Library/PrivateFrameworks/NetAppsUtilities.framework/NetAppsUtilities"
#endif

@interface NSObject (Scheduler)
+ (id)globalAsyncScheduler;
+ (id)mainThreadScheduler;
+ (id)immediateScheduler;
- (void)performBlock:(void (^)(void))block;
- (id)afterDelay:(NSTimeInterval)delay performBlock:(void (^)(void))block;
- (void)cancel;
@end

static int failed;
#define CHECK(x) do { if (!(x)) { failed = 1; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static BOOL waitFor(BOOL *flag, NSTimeInterval seconds)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (!*(volatile BOOL *)flag && [end timeIntervalSinceNow] > 0)
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]];
	return *flag;
}

static void test(id scheduler, BOOL onMain, BOOL immediate)
{
	__block BOOL ran = NO, main = NO;
	void (^block)(void) = ^{ main = [NSThread isMainThread]; ran = YES; };

	if (immediate || onMain) {
		[scheduler performBlock:block];
		CHECK(ran);
	} else {
		// The block cannot end before the method returns, because it waits for that.
		dispatch_semaphore_t returned = dispatch_semaphore_create(0);
		[scheduler performBlock:^{
			CHECK(dispatch_semaphore_wait(returned, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
			block();
		}];
		dispatch_semaphore_signal(returned);
		CHECK(waitFor(&ran, 10));
	}
	CHECK(main == onMain);

	ran = NO;
	NSDate *start = [NSDate date];
	__block NSTimeInterval waited = 0;
	id scheduled = [scheduler afterDelay:1 performBlock:^{ waited = -[start timeIntervalSinceNow]; block(); }];
	CHECK([scheduled respondsToSelector:@selector(cancel)]);
	CHECK(ran == immediate);
	CHECK(waitFor(&ran, 10));
	CHECK(waited >= 0.99);
	CHECK(main == onMain);

	ran = NO;
	[[scheduler afterDelay:1 performBlock:block] cancel];
	CHECK(waitFor(&ran, 2) == immediate);
}

// Waits at most 5 seconds.
static BOOL signaled(dispatch_semaphore_t semaphore)
{
	return dispatch_semaphore_wait(semaphore, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0;
}

static void testOtherThread(Class class)
{
	__block BOOL done = NO, ran = NO;
	dispatch_semaphore_t returned = dispatch_semaphore_create(0);
	[NSThread detachNewThreadWithBlock:^{
		NSThread *thread = [NSThread currentThread];
		__block BOOL same = NO;
		[[class immediateScheduler] performBlock:^{ same = [NSThread currentThread] == thread; }];
		CHECK(same);
		same = NO;
		[[class immediateScheduler] afterDelay:0.01 performBlock:^{ same = [NSThread currentThread] == thread; }];
		CHECK(same);

		// The main thread's block only ends after the method has returned here.
		[[class mainThreadScheduler] performBlock:^{
			CHECK([NSThread isMainThread]);
			CHECK(signaled(returned));
			ran = YES;
		}];
		dispatch_semaphore_signal(returned);

		// The first block ends after the second one has started, so they run at the same time.
		dispatch_semaphore_t started = dispatch_semaphore_create(0), ended = dispatch_semaphore_create(0);
		[[class globalAsyncScheduler] performBlock:^{
			CHECK(signaled(started));
			dispatch_semaphore_signal(ended);
		}];
		[[class globalAsyncScheduler] performBlock:^{ dispatch_semaphore_signal(started); }];
		CHECK(dispatch_semaphore_wait(ended, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
		done = YES;
	}];
	CHECK(waitFor(&done, 20));
	CHECK(waitFor(&ran, 10));
}

int main(void)
{
	@autoreleasepool {
		setvbuf(stdout, NULL, _IOLBF, 0);
		alarm(50);
		CHECK(dlopen(LIBRARY, RTLD_NOW));
		Class class = NSClassFromString(@"NAScheduler");
		CHECK([class respondsToSelector:@selector(globalAsyncScheduler)]);
		if (failed) return 1;
		CHECK([class globalAsyncScheduler] == [class globalAsyncScheduler]);
		CHECK(![[class globalAsyncScheduler] isKindOfClass:class]);
		CHECK([class mainThreadScheduler] == [class mainThreadScheduler]);
		CHECK([class immediateScheduler] == [class immediateScheduler]);
		test([class globalAsyncScheduler], NO, NO);
		test([class mainThreadScheduler], YES, NO);
		test([class immediateScheduler], YES, YES);
		testOtherThread(class);
		puts(failed ? "FAIL" : "PASS");
	}
	return failed;
}
