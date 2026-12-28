/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <VisionKitCore/VisionKitCore.h>
#import "VKCForwarding.h"

// QUIRK: an image without a subject gives no image and no error, later and not on the main thread.
// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/visionkitcore_analyzer.m.
static void later(dispatch_block_t block)
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), block);
}

void vk_cgImageRemoveBackground(CGImageRef image, BOOL cropToFit, void (^completion)(CGImageRef, CGRect, NSError *))
{
	if (completion)
		later(^{ completion(NULL, CGRectZero, nil); });
}

void vk_cgImageRemoveBackgroundWithDownsizing(CGImageRef image, BOOL canDownsize, BOOL cropToFit, void (^completion)(CGImageRef, NSError *))
{
	if (completion)
		later(^{ completion(NULL, nil); });
}

@implementation VKCRemoveBackgroundRequest

- (instancetype)initWithCGImage:(CGImageRef)image
{
	if ((self = [super init]))
		_image = CGImageRetain(image);
	return self;
}

- (void)dealloc
{
	CGImageRelease(_image);
	[super dealloc];
}

- (CGImageRef)CGImage
{
	return _image;
}

VKC_FWD_METHODS

@end

@implementation VKCRemoveBackgroundRequestHandler

- (void)performRequest:(VKCRemoveBackgroundRequest *)request completion:(void (^)(VKCRemoveBackgroundResult *, NSError *))completion
{
	if (completion)
		later(^{ completion(nil, nil); });
}

VKC_FWD_METHODS

@end
