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

@implementation AVAssetWriterInputPixelBufferAdaptor {
	AVAssetWriterInput *_input;
	NSDictionary *_attributes;
	CVPixelBufferPoolRef _pool;
}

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
	_input = [input retain];
	_attributes = [sourcePixelBufferAttributes copy];
	return self;
}

- (void)dealloc
{
	if (_pool != NULL)
		CVPixelBufferPoolRelease(_pool);
	[_input release];
	[_attributes release];
	[super dealloc];
}

- (AVAssetWriterInput *)assetWriterInput { return _input; }
- (NSDictionary *)sourcePixelBufferAttributes { return _attributes; }

- (CVPixelBufferPoolRef)pixelBufferPool
{
	@synchronized(self) {
		if (_pool == NULL) {
			NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary:_attributes];
			if (attributes[(id)kCVPixelBufferWidthKey] == nil)
				attributes[(id)kCVPixelBufferWidthKey] = @([_input _outputWidth]);
			if (attributes[(id)kCVPixelBufferHeightKey] == nil)
				attributes[(id)kCVPixelBufferHeightKey] = @([_input _outputHeight]);
			if (attributes[(id)kCVPixelBufferPixelFormatTypeKey] == nil)
				attributes[(id)kCVPixelBufferPixelFormatTypeKey] = @(kCVPixelFormatType_32BGRA);
			if (CVPixelBufferPoolCreate(NULL, NULL, (CFDictionaryRef)attributes, &_pool) != kCVReturnSuccess)
				_pool = NULL;
		}
		return _pool;
	}
}

- (BOOL)appendPixelBuffer:(CVPixelBufferRef)pixelBuffer withPresentationTime:(CMTime)presentationTime
{
	return [_input _appendPixelBuffer:pixelBuffer presentationTime:presentationTime duration:kCMTimeInvalid];
}

@end
