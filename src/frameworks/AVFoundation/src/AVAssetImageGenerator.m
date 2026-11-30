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

#import <AVFoundation/AVAssetImageGenerator.h>
#import <AVFoundation/AVTime.h>
#import <AVFoundation/AVAssetReader.h>
#import <AVFoundation/AVAssetReaderTrackOutput.h>
#import <AVFoundation/AVAssetTrack.h>
#import <AVFoundation/AVAsset.h>
#import <AVFoundation/AVMediaFormat.h>
#import <CoreVideo/CoreVideo.h>
#include <Block.h>

static NSError *generatorError(NSString *description)
{
	return [NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11800 userInfo:@{ NSLocalizedDescriptionKey: description }];
}

// The BGRA image buffer as a CGImage no larger than maximumSize (when that is not zero), with the aspect ratio kept.
static CGImageRef copyImage(CVPixelBufferRef buffer, CGSize maximumSize)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	CGContextRef context = CGBitmapContextCreate(CVPixelBufferGetBaseAddress(buffer), CVPixelBufferGetWidth(buffer),
		CVPixelBufferGetHeight(buffer), 8, CVPixelBufferGetBytesPerRow(buffer), space,
		kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGImageRef image = context ? CGBitmapContextCreateImage(context) : NULL;
	CGContextRelease(context);
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	CGFloat w = CGImageGetWidth(image), h = CGImageGetHeight(image);
	if (image != NULL && maximumSize.width > 0 && maximumSize.height > 0 && (w > maximumSize.width || h > maximumSize.height)) {
		CGFloat scale = MIN(maximumSize.width / w, maximumSize.height / h);
		size_t sw = MAX(1, (size_t)(w * scale + 0.5)), sh = MAX(1, (size_t)(h * scale + 0.5));
		CGContextRef small = CGBitmapContextCreate(NULL, sw, sh, 8, 0, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
		CGContextSetInterpolationQuality(small, kCGInterpolationHigh);
		CGContextDrawImage(small, CGRectMake(0, 0, sw, sh), image);
		CGImageRelease(image);
		image = CGBitmapContextCreateImage(small);
		CGContextRelease(small);
	}
	CGColorSpaceRelease(space);
	return image;
}

@implementation AVAssetImageGenerator {
	AVAsset *_asset;
	CGSize _maximumSize;
	BOOL _appliesTransform;
	CMTime _before, _after;
	volatile BOOL _cancelled;
}

+ (instancetype)assetImageGeneratorWithAsset:(AVAsset *)asset
{
	return [[[self alloc] initWithAsset:asset] autorelease];
}

- (instancetype)initWithAsset:(AVAsset *)asset
{
	self = [super init];
	if (self != nil) {
		_asset = [asset retain];
		_before = _after = kCMTimePositiveInfinity;
	}
	return self;
}

- (void)dealloc
{
	[_asset release];
	[super dealloc];
}

- (AVAsset *)asset { return _asset; }
- (CGSize)maximumSize { return _maximumSize; }
- (void)setMaximumSize:(CGSize)size { _maximumSize = size; }
- (BOOL)appliesPreferredTrackTransform { return _appliesTransform; }
- (void)setAppliesPreferredTrackTransform:(BOOL)applies { _appliesTransform = applies; }
- (CMTime)requestedTimeToleranceBefore { return _before; }
- (void)setRequestedTimeToleranceBefore:(CMTime)tolerance { _before = tolerance; }
- (CMTime)requestedTimeToleranceAfter { return _after; }
- (void)setRequestedTimeToleranceAfter:(CMTime)tolerance { _after = tolerance; }

- (CGImageRef)copyCGImageAtTime:(CMTime)requestedTime actualTime:(CMTime *)actualTime error:(NSError **)outError
{
	NSString *failure = nil;
	CGImageRef result = NULL;
	AVAssetTrack *track = [[_asset tracksWithMediaType:AVMediaTypeVideo] firstObject];
	AVAssetReader *reader = track ? [AVAssetReader assetReaderWithAsset:_asset error:NULL] : nil;
	AVAssetReaderTrackOutput *output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track
		outputSettings:@{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
	if (reader == nil) {
		failure = @"The asset has no video track that can be read";
	} else {
		[reader addOutput:output];
		if (![reader startReading])
			failure = @"The asset cannot be read";
	}
	CVPixelBufferRef best = NULL;
	CMTime bestTime = kCMTimeInvalid;
	CMSampleBufferRef sample;
	while (failure == nil && !_cancelled && (sample = [output copyNextSampleBuffer]) != NULL) {
		CMTime pts = CMSampleBufferGetPresentationTimeStamp(sample);
		BOOL past = CMTimeCompare(pts, requestedTime) > 0;
		if (best == NULL || !past) {
			CVPixelBufferRelease(best);
			best = CVPixelBufferRetain(CMSampleBufferGetImageBuffer(sample));
			bestTime = pts;
		}
		CFRelease(sample);
		if (past)
			break;
	}
	[reader cancelReading];
	if (failure == nil && best == NULL)
		failure = _cancelled ? @"Cancelled" : @"The asset has no frames";
	if (best != NULL) {
		result = copyImage(best, _maximumSize);
		CVPixelBufferRelease(best);
		if (result == NULL)
			failure = @"The frame could not be converted to an image";
	}
	if (result != NULL && actualTime != NULL)
		*actualTime = bestTime;
	if (result == NULL && outError != NULL)
		*outError = generatorError(failure);
	return result;
}

- (void)generateCGImagesAsynchronouslyForTimes:(NSArray<NSValue *> *)requestedTimes completionHandler:(AVAssetImageGeneratorCompletionHandler)handler
{
	_cancelled = NO;
	NSArray *times = [requestedTimes copy];
	AVAssetImageGeneratorCompletionHandler done = [handler copy];
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		for (NSValue *value in times) {
			CMTime requested = [value CMTimeValue], actual = kCMTimeInvalid;
			if (_cancelled) {
				done(requested, NULL, kCMTimeInvalid, AVAssetImageGeneratorCancelled, nil);
				continue;
			}
			NSError *error = nil;
			CGImageRef image = [self copyCGImageAtTime:requested actualTime:&actual error:&error];
			done(requested, image, actual, image ? AVAssetImageGeneratorSucceeded : AVAssetImageGeneratorFailed, error);
			CGImageRelease(image);
		}
		[times release];
		Block_release(done);
	});
}

- (void)cancelAllCGImageGeneration
{
	_cancelled = YES;
}

@end
