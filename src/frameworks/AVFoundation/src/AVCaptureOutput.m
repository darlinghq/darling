/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <AVFoundation/AVCaptureOutput.h>
#import "DarlingCaptureGraph.h"
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>

static char previewLayerKey;

@implementation AVCaptureOutput

- (void)darling_setPreviewLayer:(AVCaptureVideoPreviewLayer *)layer
{
	DarlingCaptureSetWeakLink(self, &previewLayerKey, layer);
}

- (AVCaptureVideoPreviewLayer *)darling_previewLayer
{
	return DarlingCaptureWeakLink(self, &previewLayerKey);
}

- (NSArray<AVCaptureConnection *> *)connections
{
	return objc_getAssociatedObject(self, &kDarlingCaptureConnectionsKey) ?: [NSArray array];
}

- (AVCaptureConnection *)connectionWithMediaType:(AVMediaType)mediaType
{
	for (AVCaptureConnection *connection in [self connections])
		for (AVCaptureInputPort *port in [connection inputPorts])
			if ([[port mediaType] isEqualToString: mediaType])
				return connection;
	return nil;
}

- (AVMetadataObject *)transformedMetadataObjectForMetadataObject:(AVMetadataObject *)metadataObject connection:(AVCaptureConnection *)connection
{
	// No capture output provides metadata geometry to transform.
	return nil;
}

// Without video geometry the result is empty, as macOS has it for an output without a connection.
- (CGRect)metadataOutputRectOfInterestForRect:(CGRect)rectInOutputCoordinates
{
	AVCaptureConnection *connection = [self connectionWithMediaType: AVMediaTypeVideo];
	CMVideoDimensions dimensions = connection ? [connection darling_videoDimensions] : (CMVideoDimensions){0};
	if (dimensions.width <= 0 || dimensions.height <= 0)
		return CGRectZero;
	return CGRectMake(rectInOutputCoordinates.origin.x / dimensions.width,
		rectInOutputCoordinates.origin.y / dimensions.height,
		rectInOutputCoordinates.size.width / dimensions.width,
		rectInOutputCoordinates.size.height / dimensions.height);
}

- (CGRect)rectForMetadataOutputRectOfInterest:(CGRect)rectInMetadataOutputCoordinates
{
	AVCaptureConnection *connection = [self connectionWithMediaType: AVMediaTypeVideo];
	CMVideoDimensions dimensions = connection ? [connection darling_videoDimensions] : (CMVideoDimensions){0};
	if (dimensions.width <= 0 || dimensions.height <= 0)
		return CGRectZero;
	return CGRectMake(rectInMetadataOutputCoordinates.origin.x * dimensions.width,
		rectInMetadataOutputCoordinates.origin.y * dimensions.height,
		rectInMetadataOutputCoordinates.size.width * dimensions.width,
		rectInMetadataOutputCoordinates.size.height * dimensions.height);
}

- (BOOL)isDeferredStartSupported { return NO; }
- (BOOL)isDeferredStartEnabled { return NO; }

- (void)setDeferredStartEnabled:(BOOL)deferredStartEnabled
{
	if (deferredStartEnabled)
		[NSException raise: NSInvalidArgumentException format: @"Deferred start is unavailable"];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
