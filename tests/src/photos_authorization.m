/* Copyright (C) 2026 Lubos Dolezel
 *
 * Darling has no photo library: access is restricted and every handler is
 * called.  A test of Darling only. */
#import <Photos/Photos.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int wait_for(dispatch_semaphore_t s)
{
	return dispatch_semaphore_wait(s, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0;
}

int main(void)
{
	@autoreleasepool {
		CHECK([PHPhotoLibrary authorizationStatusForAccessLevel:PHAccessLevelReadWrite] == PHAuthorizationStatusRestricted);
		CHECK([PHPhotoLibrary authorizationStatus] == PHAuthorizationStatusRestricted);

		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		__block PHAuthorizationStatus status = PHAuthorizationStatusNotDetermined;
		[PHPhotoLibrary requestAuthorizationForAccessLevel:PHAccessLevelAddOnly handler:^(PHAuthorizationStatus s) {
			status = s;
			dispatch_semaphore_signal(done);
		}];
		CHECK(wait_for(done) && status == PHAuthorizationStatusRestricted);

		PHPhotoLibrary *library = [PHPhotoLibrary sharedPhotoLibrary];
		CHECK(library != nil && library == [PHPhotoLibrary sharedPhotoLibrary]);
		CHECK([library.unavailabilityReason.domain isEqualToString:PHPhotosErrorDomain]);

		__block BOOL ran = NO, succeeded = YES;
		__block NSInteger code = 0;
		[library performChanges:^{ ran = YES; } completionHandler:^(BOOL success, NSError *error) {
			succeeded = success;
			code = error.code;
			dispatch_semaphore_signal(done);
		}];
		CHECK(wait_for(done) && !succeeded && !ran && code == PHPhotosErrorAccessRestricted);
		NSError *error = nil;
		CHECK(![library performChangesAndWait:^{} error:&error] && error.code == PHPhotosErrorAccessRestricted);
	}
	puts("PASS");
	return 0;
}
