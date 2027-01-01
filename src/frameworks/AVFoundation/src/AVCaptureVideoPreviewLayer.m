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

#import <AVFoundation/AVCaptureVideoPreviewLayer.h>
#import <AVFoundation/AVCaptureVideoDataOutput.h>
#import <AVFoundation/AVAnimation.h>
#import <CoreVideo/CoreVideo.h>
#import "DarlingVideoLayerImage.h"
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/CATransaction.h>
#import <objc/runtime.h>
#import "DarlingCaptureGraph.h"

@interface DarlingVideoPreviewLayerState : NSObject
{
@public
	AVCaptureSession *m_session;
	AVCaptureVideoDataOutput *m_output;
	dispatch_queue_t m_queue;
	NSString *m_videoGravity;
	BOOL m_connectAutomatically;
}
@end

@implementation DarlingVideoPreviewLayerState
@end

static char kDarlingVideoPreviewLayerStateKey;

static DarlingVideoPreviewLayerState *DarlingVideoPreviewLayerStateForLayer(AVCaptureVideoPreviewLayer *layer)
{
	DarlingVideoPreviewLayerState *state = objc_getAssociatedObject(layer, &kDarlingVideoPreviewLayerStateKey);
	if (!state)
	{
		state = [[DarlingVideoPreviewLayerState alloc] init];
		objc_setAssociatedObject(layer, &kDarlingVideoPreviewLayerStateKey, state,
			OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[state release];
	}
	return state;
}

@interface AVCaptureVideoPreviewLayer () <AVCaptureVideoDataOutputSampleBufferDelegate>
@end

@implementation AVCaptureVideoPreviewLayer

+ (instancetype)layerWithSession:(AVCaptureSession *)session
{
	return [[[self alloc] initWithSession: session] autorelease];
}

+ (instancetype)layerWithSessionWithNoConnection:(AVCaptureSession *)session
{
	return [[[self alloc] initWithSessionWithNoConnection: session] autorelease];
}

- (instancetype)initWithSession:(AVCaptureSession *)session
{
	if ((self = [self initWithSessionWithNoConnection: nil]))
		[self setSession: session];
	return self;
}

- (instancetype)initWithSessionWithNoConnection:(AVCaptureSession *)session
{
	self = [super init];
	if (self)
	{
		DarlingVideoPreviewLayerState *state = DarlingVideoPreviewLayerStateForLayer(self);
		state->m_videoGravity = [AVLayerVideoGravityResizeAspect copy];
		self.contentsGravity = kCAGravityResizeAspect;
		state->m_queue = dispatch_queue_create("org.darlinghq.avfoundation.preview", DISPATCH_QUEUE_SERIAL);
		[self setSessionWithNoConnection: session];
	}
	return self;
}

- (void)dealloc
{
	[self setSessionWithNoConnection: nil];
	DarlingVideoPreviewLayerState *state = objc_getAssociatedObject(self, &kDarlingVideoPreviewLayerStateKey);
	if (state)
	{
		[state->m_videoGravity release];
		if (state->m_queue)
			dispatch_release(state->m_queue);
	}
	objc_setAssociatedObject(self, &kDarlingVideoPreviewLayerStateKey, nil,
		OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[super dealloc];
}

- (AVCaptureSession *)session
{
	return DarlingVideoPreviewLayerStateForLayer(self)->m_session;
}

- (void)setSession:(AVCaptureSession *)session
{
	[self darling_setSession: session connectAutomatically: YES];
}

- (void)setSessionWithNoConnection:(AVCaptureSession *)session
{
	[self darling_setSession: session connectAutomatically: NO];
}

- (AVCaptureOutput *)darling_previewOutput
{
	DarlingVideoPreviewLayerState *state = DarlingVideoPreviewLayerStateForLayer(self);
	if (!state->m_output)
	{
		if (!state->m_queue)
			state->m_queue = dispatch_queue_create("org.darlinghq.avfoundation.preview", DISPATCH_QUEUE_SERIAL);
		state->m_output = [[AVCaptureVideoDataOutput alloc] init];
		[state->m_output darling_setPreviewLayer: self];
		[state->m_output setSampleBufferDelegate: self queue: state->m_queue];
	}
	return state->m_output;
}

- (void)darling_setSession:(AVCaptureSession *)session connectAutomatically:(BOOL)connectAutomatically
{
	DarlingVideoPreviewLayerState *state = DarlingVideoPreviewLayerStateForLayer(self);
	if (session == state->m_session && connectAutomatically && state->m_connectAutomatically)
		return;

	if (state->m_output)
	{
		if (state->m_connectAutomatically)
			[state->m_session removeOutput: state->m_output];
		else
			for (AVCaptureConnection *connection in [state->m_output connections])
				[state->m_session removeConnection: connection];
		[state->m_output setSampleBufferDelegate: nil queue: NULL];
		[state->m_output release];
		state->m_output = nil;
	}

	[state->m_session autorelease];
	state->m_session = [session retain];

	state->m_connectAutomatically = connectAutomatically;
	if (state->m_session && connectAutomatically)
	{
		AVCaptureOutput *output = [self darling_previewOutput];
		if ([state->m_session canAddOutput: output])
			[state->m_session addOutput: output];
	}
}

// The backing output owns the current connections of the layer.
- (AVCaptureConnection *)connection
{
	return [[DarlingVideoPreviewLayerStateForLayer(self)->m_output connections] firstObject];
}

- (NSString *)videoGravity
{
	return DarlingVideoPreviewLayerStateForLayer(self)->m_videoGravity ?: AVLayerVideoGravityResizeAspect;
}

- (void)setVideoGravity:(NSString *)videoGravity
{
	DarlingVideoPreviewLayerState *state = DarlingVideoPreviewLayerStateForLayer(self);
	if (!videoGravity || [videoGravity isEqualToString: state->m_videoGravity])
		return;
	[state->m_videoGravity release];
	state->m_videoGravity = [videoGravity copy];
	if ([state->m_videoGravity isEqualToString: AVLayerVideoGravityResize])
		self.contentsGravity = kCAGravityResize;
	else if ([state->m_videoGravity isEqualToString: AVLayerVideoGravityResizeAspectFill])
		self.contentsGravity = kCAGravityResizeAspectFill;
	else
		self.contentsGravity = kCAGravityResizeAspect;
}

- (BOOL)isPreviewing
{
	AVCaptureConnection *connection = [self connection];
	return [connection isActive] && [connection darling_deliveryEnabled];
}

// Without a video format there is no picture rectangle. The conversions then give zero, as macOS does for a layer
// without a session.
- (CGRect)darling_videoRect
{
	CGRect bounds = self.bounds;
	AVCaptureConnection *connection = [self connection];
	CMVideoDimensions dimensions = connection ? [connection darling_videoDimensions] : (CMVideoDimensions){0};
	if (dimensions.width <= 0 || dimensions.height <= 0 ||
		CGRectGetWidth(bounds) <= 0 || CGRectGetHeight(bounds) <= 0)
		return CGRectNull;

	NSString *gravity = [self videoGravity];
	if ([gravity isEqualToString: AVLayerVideoGravityResize])
		return bounds;
	CGFloat scaleX = CGRectGetWidth(bounds) / dimensions.width;
	CGFloat scaleY = CGRectGetHeight(bounds) / dimensions.height;
	CGFloat scale = [gravity isEqualToString: AVLayerVideoGravityResizeAspectFill]
		? MAX(scaleX, scaleY) : MIN(scaleX, scaleY);
	CGSize size = CGSizeMake(dimensions.width * scale, dimensions.height * scale);
	return CGRectMake(CGRectGetMidX(bounds) - size.width / 2,
		CGRectGetMidY(bounds) - size.height / 2, size.width, size.height);
}

- (CGPoint)captureDevicePointOfInterestForPoint:(CGPoint)pointInLayer
{
	CGRect image = [self darling_videoRect];
	if (CGRectIsNull(image))
		return CGPointZero;
	return CGPointMake((pointInLayer.x - image.origin.x) / image.size.width,
		(pointInLayer.y - image.origin.y) / image.size.height);
}

- (CGPoint)pointForCaptureDevicePointOfInterest:(CGPoint)captureDevicePointOfInterest
{
	CGRect image = [self darling_videoRect];
	if (CGRectIsNull(image))
		return CGPointZero;
	return CGPointMake(image.origin.x + captureDevicePointOfInterest.x * image.size.width,
		image.origin.y + captureDevicePointOfInterest.y * image.size.height);
}

- (CGRect)metadataOutputRectOfInterestForRect:(CGRect)rectInLayerCoordinates
{
	CGRect image = [self darling_videoRect];
	if (CGRectIsNull(image))
		return CGRectZero;
	return CGRectMake((rectInLayerCoordinates.origin.x - image.origin.x) / image.size.width,
		(rectInLayerCoordinates.origin.y - image.origin.y) / image.size.height,
		rectInLayerCoordinates.size.width / image.size.width,
		rectInLayerCoordinates.size.height / image.size.height);
}

- (CGRect)rectForMetadataOutputRectOfInterest:(CGRect)rectInMetadataOutputCoordinates
{
	CGRect image = [self darling_videoRect];
	if (CGRectIsNull(image))
		return CGRectZero;
	return CGRectMake(image.origin.x + rectInMetadataOutputCoordinates.origin.x * image.size.width,
		image.origin.y + rectInMetadataOutputCoordinates.origin.y * image.size.height,
		rectInMetadataOutputCoordinates.size.width * image.size.width,
		rectInMetadataOutputCoordinates.size.height * image.size.height);
}

- (AVMetadataObject *)transformedMetadataObjectForMetadataObject:(AVMetadataObject *)metadataObject
{
	// This preview has no metadata from its source to transform.
	return nil;
}

- (BOOL)isOrientationSupported
{
	return [[self connection] isVideoOrientationSupported];
}

- (BOOL)isMirroringSupported
{
	return [[self connection] isVideoMirroringSupported];
}

- (BOOL)automaticallyAdjustsMirroring
{
	AVCaptureConnection *connection = [self connection];
	return !connection || [connection automaticallyAdjustsVideoMirroring];
}

- (void)setAutomaticallyAdjustsMirroring:(BOOL)automaticallyAdjustsMirroring
{
	[[self connection] setAutomaticallyAdjustsVideoMirroring: automaticallyAdjustsMirroring];
}

- (BOOL)isMirrored
{
	return [[self connection] isVideoMirrored];
}

- (void)setMirrored:(BOOL)mirrored
{
	AVCaptureConnection *connection = [self connection];
	if (!connection && mirrored)
		[NSException raise: NSInvalidArgumentException format: @"Video mirroring is unavailable"];
	[connection setVideoMirrored: mirrored];
}

- (BOOL)isDeferredStartSupported { return NO; }
- (BOOL)isDeferredStartEnabled { return NO; }

- (void)setDeferredStartEnabled:(BOOL)deferredStartEnabled
{
	if (deferredStartEnabled)
		[NSException raise: NSInvalidArgumentException format: @"Deferred start is unavailable"];
}

- (void)captureOutput:(AVCaptureOutput *)captureOutput didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer fromConnection:(AVCaptureConnection *)connection
{
	(void) captureOutput; (void) connection;
	CVImageBufferRef imageBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
	if (!imageBuffer)
		return;
	CGImageRef image = DarlingCreateVideoLayerImage(imageBuffer);
	if (!image)
		return;
	AVCaptureVideoPreviewLayer *layer = [self retain];
	dispatch_async(dispatch_get_main_queue(), ^{
		[CATransaction begin];
		[CATransaction setDisableActions: YES];
		layer.contents = (id) image;
		[CATransaction commit];
		CGImageRelease(image);
		[layer release];
	});
}

@end
