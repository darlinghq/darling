/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The system pressure constants, the multi-camera session, the body and salient metadata object
 * classes and the capture values of AVFoundation. The constants, the session defaults and the class
 * hierarchy are those of macOS 26.7.3 (Mac Catalyst). Opens no camera.
 */

#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

static int failures;

static void check(BOOL condition, const char *what)
{
	if (!condition)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool
	{
		check([AVCaptureSystemPressureLevelNominal isEqualToString: @"AVCaptureSystemPressureLevelNominal"], "nominal");
		check([AVCaptureSystemPressureLevelFair isEqualToString: @"AVCaptureSystemPressureLevelFair"], "fair");
		check([AVCaptureSystemPressureLevelSerious isEqualToString: @"AVCaptureSystemPressureLevelSerious"], "serious");
		check([AVCaptureSystemPressureLevelCritical isEqualToString: @"AVCaptureSystemPressureLevelCritical"], "critical");
		check([AVCaptureSystemPressureLevelShutdown isEqualToString: @"AVCaptureSystemPressureLevelShutdown"], "shutdown");

		// No host has several cameras that Darling can run at once.
		check(![AVCaptureMultiCamSession isMultiCamSupported], "multi-camera is not supported");
		AVCaptureMultiCamSession *session = [[AVCaptureMultiCamSession alloc] init];
		check([session isKindOfClass: [AVCaptureSession class]], "a multi-camera session is a session");
		check([session.sessionPreset isEqualToString: AVCaptureSessionPresetInputPriority], "preset is input priority");
		check(![session canSetSessionPreset: AVCaptureSessionPresetHigh], "no other preset");
		check([session canSetSessionPreset: AVCaptureSessionPresetInputPriority], "input priority can be set");
		BOOL raised = NO;
		@try { session.sessionPreset = AVCaptureSessionPresetHigh; }
		@catch (NSException *e) { raised = [e.name isEqualToString: NSInvalidArgumentException]; }
		check(raised, "setting another preset raises");
		check(!session.running && session.inputs.count == 0, "a new session is empty and stopped");
		check(session.hardwareCost == 0 && session.systemPressureCost == 0, "an empty session costs nothing");

		AVCapturePhotoOutput *photo = [[AVCapturePhotoOutput alloc] init];
		check([photo isKindOfClass: [AVCaptureOutput class]], "a photo output is a capture output");
		check([session canAddOutput: photo], "a photo output can be added");
		[session addOutput: photo];
		check([session.outputs containsObject: photo], "the photo output is added");
		NSArray *flash = [photo valueForKey: @"supportedFlashModes"];
		NSArray *formats = [photo valueForKey: @"availablePhotoPixelFormatTypes"];
		NSArray *raw = [photo valueForKey: @"availableRawPhotoPixelFormatTypes"];
		check(flash != nil && flash.count == 0, "no flash mode without a video source");
		check(formats != nil && formats.count == 0 && raw != nil && raw.count == 0, "no pixel format without a video source");

		Class body = [AVMetadataBodyObject class];
		check([body superclass] == [AVMetadataObject class], "a body object is a metadata object");
		check([AVMetadataSalientObject superclass] == [AVMetadataObject class], "a salient object is a metadata object");
		for (NSString *name in @[ @"AVMetadataHumanBodyObject", @"AVMetadataHumanFullBodyObject",
				@"AVMetadataCatBodyObject", @"AVMetadataDogBodyObject" ])
			check([NSClassFromString(name) superclass] == body, name.UTF8String);
		check([body instancesRespondToSelector: @selector(bodyID)], "bodyID");
		check([AVMetadataSalientObject instancesRespondToSelector: @selector(objectID)], "objectID");
		check([AVMetadataObject instancesRespondToSelector: @selector(time)]
			&& [AVMetadataObject instancesRespondToSelector: @selector(duration)]
			&& [AVMetadataObject instancesRespondToSelector: @selector(bounds)]
			&& [AVMetadataObject instancesRespondToSelector: @selector(type)], "metadata object properties");
		check([body conformsToProtocol: @protocol(NSCopying)], "metadata objects can be copied");
	}
	printf("%s\n", failures == 0 ? "PASS" : "FAILED");
	return failures != 0;
}
