// CFLAGS: -framework DeviceCheck -framework Foundation
//
// DCDevice reports the DeviceCheck service as unavailable: +currentDevice is a
// shared instance, -isSupported is NO, and token generation calls the handler
// with no token and DCErrorFeatureUnsupported in DCErrorDomain. That the handler
// runs off the calling thread is Darling's choice; Apple documents no queue.
#import <DeviceCheck/DeviceCheck.h>
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); g_failures++; } } while (0)

int main(void) {
	@autoreleasepool {
		DCDevice *device = [DCDevice currentDevice];
		CHECK(device != nil);
		CHECK(device == DCDevice.currentDevice);
		CHECK([device isSupported] == NO);
		CHECK(device.supported == NO);

		__block NSData *token = nil;
		__block NSError *failure = nil;
		__block BOOL sameThread = NO;
		pthread_t caller = pthread_self();
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		[device generateTokenWithCompletionHandler:^(NSData *data, NSError *error) {
			token = [data retain];
			failure = [error retain];
			sameThread = pthread_equal(pthread_self(), caller) != 0;
			dispatch_semaphore_signal(sem);
		}];
		long timedOut = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
		CHECK(timedOut == 0);
		CHECK(token == nil);
		CHECK([[failure domain] isEqualToString:DCErrorDomain]);
		CHECK([failure code] == DCErrorFeatureUnsupported);
		CHECK(!sameThread);
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
