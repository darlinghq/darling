// SPDX-License-Identifier: GPL-3.0-only
// The cost of the runtime's locks: retain/release on one object, and message sends, in nanoseconds per call. One source, built for our libobjc and
// for the host's (libobjc_run.sh with BENCH=1). retain and release take the side table's lock when the reference count has overflowed into it, so
// the loop also runs on an object whose count was pushed there (the "side" lines); a plain object stays inline. @synchronized takes
// the recursive lock the sync table uses on every call.
#include <objc/NSObject.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}
@interface B : NSObject
- (int)f;
@end
@implementation B
- (int)f { return 1; }
@end

#define LOOP(name, n, body) do { double t0 = now(); for (long i = 0; i < (n); i++) { body; } double t1 = now(); printf("%-28s %8.1f ns\n", name, (t1 - t0) / (n)); } while (0)

int main(void)
{
	long n = 2000000;
	B *o = [B new];
	id lock = [NSObject new];
	volatile int sink = 0;
	LOOP("msgsend [o f]", n, sink += [o f]);
	LOOP("retain+release", n, { [o retain]; [o release]; });
	B *big = [B new];
	for (int i = 0; i < 300; i++) [big retain]; // past the inline count: the side table holds the rest
	LOOP("retain+release (side table)", n, { [big retain]; [big release]; });
	LOOP("alloc+init+release", n / 4, { B *x = [[B alloc] init]; [x release]; });
	LOOP("autoreleasepool push/pop", n / 4, { @autoreleasepool { sink++; } });
	LOOP("@synchronized", n / 4, { @synchronized(lock) { sink++; } });
	return 0;
}
