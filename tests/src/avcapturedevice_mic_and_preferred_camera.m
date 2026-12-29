// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// Verify AVCaptureDevice microphone-mode and preferred-camera class APIs
// (including activeMicrophoneMode used by Electron / Discord).
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

@interface TestCameraKVOObserver : NSObject {
	NSInteger _userChanges;
	NSInteger _systemChanges;
}
@property (readonly) NSInteger userChanges;
@property (readonly) NSInteger systemChanges;
@end

@implementation TestCameraKVOObserver
- (NSInteger)userChanges { return _userChanges; }
- (NSInteger)systemChanges { return _systemChanges; }
- (void)observeValueForKeyPath:(NSString *)keyPath
                      ofObject:(id)object
                        change:(NSDictionary *)change
                       context:(void *)context
{
	(void)object;
	(void)change;
	(void)context;
	if ([keyPath isEqualToString:@"userPreferredCamera"])
		_userChanges++;
	else if ([keyPath isEqualToString:@"systemPreferredCamera"])
		_systemChanges++;
}
@end

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	CHECK(AVCaptureMicrophoneModeStandard == 0);
	CHECK(AVCaptureMicrophoneModeWideSpectrum == 1);
	CHECK(AVCaptureMicrophoneModeVoiceIsolation == 2);
	CHECK(AVCaptureSystemUserInterfaceVideoEffects == 1);
	CHECK(AVCaptureSystemUserInterfaceMicrophoneModes == 2);

	CHECK([AVCaptureDevice respondsToSelector:@selector(preferredMicrophoneMode)]);
	CHECK([AVCaptureDevice respondsToSelector:@selector(activeMicrophoneMode)]);
	CHECK([AVCaptureDevice respondsToSelector:@selector(showSystemUserInterface:)]);
	CHECK([AVCaptureDevice respondsToSelector:@selector(systemPreferredCamera)]);
	CHECK([AVCaptureDevice respondsToSelector:@selector(userPreferredCamera)]);
	CHECK([AVCaptureDevice respondsToSelector:@selector(setUserPreferredCamera:)]);

	CHECK([AVCaptureDevice preferredMicrophoneMode] == AVCaptureMicrophoneModeStandard);
	CHECK([AVCaptureDevice activeMicrophoneMode] == AVCaptureMicrophoneModeStandard);

	[AVCaptureDevice showSystemUserInterface:AVCaptureSystemUserInterfaceMicrophoneModes];
	[AVCaptureDevice showSystemUserInterface:AVCaptureSystemUserInterfaceVideoEffects];

	CHECK([AVCaptureDevice userPreferredCamera] == nil);
	AVCaptureDevice *dummy1 = [[AVCaptureDevice alloc] init];
	AVCaptureDevice *dummy2 = [[AVCaptureDevice alloc] init];
	CHECK(dummy1 != nil && dummy2 != nil);

	TestCameraKVOObserver *observer = [[TestCameraKVOObserver alloc] init];
	[AVCaptureDevice addObserver:observer forKeyPath:@"userPreferredCamera" options:NSKeyValueObservingOptionNew context:NULL];
	[AVCaptureDevice addObserver:observer forKeyPath:@"systemPreferredCamera" options:NSKeyValueObservingOptionNew context:NULL];

	[AVCaptureDevice setUserPreferredCamera:dummy1];
	CHECK([AVCaptureDevice userPreferredCamera] == dummy1);
	CHECK([AVCaptureDevice systemPreferredCamera] == dummy1);
	CHECK(observer.userChanges == 1);
	CHECK(observer.systemChanges == 1);

	// Self-assignment and nil must both be no-ops.
	[AVCaptureDevice setUserPreferredCamera:dummy1];
	[AVCaptureDevice setUserPreferredCamera:nil];
	CHECK([AVCaptureDevice userPreferredCamera] == dummy1);
	CHECK([AVCaptureDevice systemPreferredCamera] == dummy1);
	CHECK(observer.userChanges == 1);
	CHECK(observer.systemChanges == 1);

	[AVCaptureDevice setUserPreferredCamera:dummy2];
	CHECK([AVCaptureDevice userPreferredCamera] == dummy2);
	CHECK([AVCaptureDevice systemPreferredCamera] == dummy2);
	CHECK(observer.userChanges == 2);
	CHECK(observer.systemChanges == 2);

	[AVCaptureDevice removeObserver:observer forKeyPath:@"userPreferredCamera"];
	[AVCaptureDevice removeObserver:observer forKeyPath:@"systemPreferredCamera"];

	[observer release];
	[dummy1 release];
	[dummy2 release];
	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
