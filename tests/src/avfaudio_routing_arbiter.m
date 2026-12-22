// CFLAGS: -framework Foundation -framework AVFAudio
// Copyright (C) 2026 Darling developers
//
// AVAudioRoutingArbiter, as described on its AVFAudio page
// (https://developer.apple.com/documentation/avfaudio/avaudioroutingarbiter): one shared arbiter, a completion
// handler called asynchronously, and leaveArbitration. That the handler reports no device change and an
// NSOSStatusErrorDomain error is Darling's answer, having no AirPods Automatic Switching; a Mac may well
// answer otherwise. Prints PASS, or the failures with a non-zero exit status.
#import <AVFAudio/AVFAudio.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void testArbitration(void)
{
	AVAudioRoutingArbiter* arbiter = AVAudioRoutingArbiter.sharedRoutingArbiter;
	CHECK(arbiter != nil);
	CHECK(arbiter == AVAudioRoutingArbiter.sharedRoutingArbiter);

	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	// Held by the caller while it calls, so a handler run on the caller's stack would see it set.
	__block volatile BOOL inCall = YES;
	__block BOOL ranInCall = NO;
	__block int calls = 0;
	__block BOOL changed = YES;
	__block NSString* domain = nil;
	NSThread* caller = [NSThread currentThread];
	[arbiter beginArbitrationWithCategory:AVAudioRoutingArbitrationCategoryPlayback
	                    completionHandler:^(BOOL defaultDeviceChanged, NSError* error) {
		ranInCall = inCall && [NSThread currentThread] == caller;
		changed = defaultDeviceChanged;
		domain = [error.domain copy];
		calls++;
		dispatch_semaphore_signal(done);
	}];
	inCall = NO;

	CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
	// Time for a second, unwanted call.
	usleep(200000);
	CHECK(calls == 1);
	CHECK(!ranInCall);
	CHECK(!changed);
	CHECK([domain isEqualToString:NSOSStatusErrorDomain]);

	[arbiter leaveArbitration];
	[domain release];
	dispatch_release(done);
}

int main(void)
{
	@autoreleasepool
	{
		testArbitration();
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
