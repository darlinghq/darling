/* Copyright (C) 2026 Lubos Dolezel
 *
 * AVAudioSession's record permission.  Darling asks no permission for audio
 * input, so it is granted and the handler is called; on macOS asking shows a
 * dialog, which makes this a test of Darling only. */
#import <AVFAudio/AVFAudio.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		AVAudioSession *session = [AVAudioSession sharedInstance];
		if (session.recordPermission != AVAudioSessionRecordPermissionGranted) {
			printf("FAIL: not granted\n");
			return 1;
		}
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		__block BOOL answer = NO;
		[session requestRecordPermission:^(BOOL granted) {
			answer = granted;
			dispatch_semaphore_signal(done);
		}];
		if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) != 0 || !answer) {
			printf("FAIL: the handler was not called with YES\n");
			return 1;
		}
	}
	puts("PASS");
	return 0;
}
