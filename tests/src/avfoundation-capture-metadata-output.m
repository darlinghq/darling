// CFLAGS: -framework Foundation -framework AVFoundation -framework CoreGraphics
// Copyright (C) 2026 Lubos Dolezel
//
// AVCaptureMetadataOutput as documented: the rectangle of interest is the unit square by default, a type that is
// not available raises an exception, and a delegate needs a callback queue. Darling recognizes no metadata, so no
// type is available. Prints PASS, or FAIL lines with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

@interface Delegate : NSObject <AVCaptureMetadataOutputObjectsDelegate>
@end
@implementation Delegate
@end

int main(void)
{
	@autoreleasepool {
		AVCaptureMetadataOutput *output = [[AVCaptureMetadataOutput new] autorelease];
		CHECK([output isKindOfClass: [AVCaptureOutput class]]);
		CHECK(CGRectEqualToRect(output.rectOfInterest, CGRectMake(0, 0, 1, 1)));
		CHECK(output.availableMetadataObjectTypes.count == 0);
		CHECK(output.metadataObjectTypes.count == 0);

		BOOL raised = NO;
		@try {
			output.metadataObjectTypes = @[ AVMetadataObjectTypeQRCode ];
		} @catch (NSException *exception) {
			raised = [exception.name isEqualToString: NSInvalidArgumentException];
		}
		CHECK(raised);
		output.metadataObjectTypes = nil;
		CHECK(output.metadataObjectTypes != nil && output.metadataObjectTypes.count == 0);

		Delegate *delegate = [[Delegate new] autorelease];
		raised = NO;
		@try {
			[output setMetadataObjectsDelegate: delegate queue: nil];
		} @catch (NSException *exception) {
			raised = [exception.name isEqualToString: NSInvalidArgumentException];
		}
		CHECK(raised);

		dispatch_queue_t queue = dispatch_queue_create("metadata", DISPATCH_QUEUE_SERIAL);
		[output setMetadataObjectsDelegate: delegate queue: queue];
		CHECK(output.metadataObjectsDelegate == delegate);
		CHECK(output.metadataObjectsCallbackQueue == queue);
		[output setMetadataObjectsDelegate: nil queue: queue];
		CHECK(output.metadataObjectsDelegate == nil);
		CHECK(output.metadataObjectsCallbackQueue == NULL);
		dispatch_release(queue);

		CHECK([AVMetadataMachineReadableCodeObject isSubclassOfClass: [AVMetadataObject class]]);
	}
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
