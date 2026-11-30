/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <AVFoundation/AVAssetWriterInputPixelBufferAdaptor.h>
#import "AVAssetWriterPrivate.h"
#import <CoreVideo/CoreVideo.h>

// The instance variables live in this object, reached through the one instance variable the class has on
// macOS: the 32-bit Objective-C ABI does not allow them in the @implementation, and an application's
// subclass expects the instance size of macOS.
@interface _AVAssetWriterInputPixelBufferAdaptorState : NSObject {
@public
	AVAssetWriterInput *_input;
	NSDictionary *_attributes;
	CVPixelBufferPoolRef _pool;
}
@end
@implementation _AVAssetWriterInputPixelBufferAdaptorState
@end

#define STATE(self_) ((_AVAssetWriterInputPixelBufferAdaptorState *)(self_)->_internal)

@implementation AVAssetWriterInputPixelBufferAdaptor

+ (instancetype)assetWriterInputPixelBufferAdaptorWithAssetWriterInput:(AVAssetWriterInput *)input
	sourcePixelBufferAttributes:(NSDictionary<NSString *, id> *)sourcePixelBufferAttributes
{
	return [[[self alloc] initWithAssetWriterInput:input sourcePixelBufferAttributes:sourcePixelBufferAttributes] autorelease];
}

- (instancetype)initWithAssetWriterInput:(AVAssetWriterInput *)input
	sourcePixelBufferAttributes:(NSDictionary<NSString *, id> *)sourcePixelBufferAttributes
{
	if (input == nil || ![[input mediaType] isEqualToString:AVMediaTypeVideo] || [input outputSettings] == nil) {
		[self release];
		[NSException raise:NSInvalidArgumentException
			format:@"The pixel buffer adaptor needs a video input with output settings"];
	}
	self = [super init];
	if (self == nil)
		return nil;
	_internal = [[_AVAssetWriterInputPixelBufferAdaptorState alloc] init];
	STATE(self)->_input = [input retain];
	STATE(self)->_attributes = [sourcePixelBufferAttributes copy];
	return self;
}

- (void)dealloc
{
	if (STATE(self)->_pool != NULL)
		CVPixelBufferPoolRelease(STATE(self)->_pool);
	[STATE(self)->_input release];
	[STATE(self)->_attributes release];
	[_internal release];
	[super dealloc];
}

- (AVAssetWriterInput *)assetWriterInput { return STATE(self)->_input; }
- (NSDictionary *)sourcePixelBufferAttributes { return STATE(self)->_attributes; }

- (CVPixelBufferPoolRef)pixelBufferPool
{
	@synchronized(self) {
		if (STATE(self)->_pool == NULL) {
			NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary:STATE(self)->_attributes];
			if (attributes[(id)kCVPixelBufferWidthKey] == nil)
				attributes[(id)kCVPixelBufferWidthKey] = @([STATE(self)->_input _outputWidth]);
			if (attributes[(id)kCVPixelBufferHeightKey] == nil)
				attributes[(id)kCVPixelBufferHeightKey] = @([STATE(self)->_input _outputHeight]);
			if (attributes[(id)kCVPixelBufferPixelFormatTypeKey] == nil)
				attributes[(id)kCVPixelBufferPixelFormatTypeKey] = @(kCVPixelFormatType_32BGRA);
			if (CVPixelBufferPoolCreate(NULL, NULL, (CFDictionaryRef)attributes, &STATE(self)->_pool) != kCVReturnSuccess)
				STATE(self)->_pool = NULL;
		}
		return STATE(self)->_pool;
	}
}

- (BOOL)appendPixelBuffer:(CVPixelBufferRef)pixelBuffer withPresentationTime:(CMTime)presentationTime
{
	return [STATE(self)->_input _appendPixelBuffer:pixelBuffer presentationTime:presentationTime duration:kCMTimeInvalid];
}

@end
