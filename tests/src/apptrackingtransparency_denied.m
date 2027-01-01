// Copyright (C) 2026 Lubos Dolezel
//
// ATTrackingManager: tracking is reported as denied, and a request is answered on the main queue with the same status.
#import <AppTrackingTransparency/AppTrackingTransparency.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
	@autoreleasepool {
		ATTrackingManagerAuthorizationStatus status = [ATTrackingManager trackingAuthorizationStatus];
		if (status != ATTrackingManagerAuthorizationStatusDenied) {
			printf("FAIL: status %lu\n", (unsigned long) status);
			return 1;
		}
		[ATTrackingManager requestTrackingAuthorizationWithCompletionHandler: nil];
		[ATTrackingManager requestTrackingAuthorizationWithCompletionHandler: ^(ATTrackingManagerAuthorizationStatus answer) {
			int ok = answer == ATTrackingManagerAuthorizationStatusDenied && pthread_main_np();
			printf(ok ? "PASS\n" : "FAIL: answer\n");
			exit(!ok);
		}];
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
			printf("FAIL: no answer\n");
			exit(1);
		});
		CFRunLoopRun();
		return 1;
	}
}
