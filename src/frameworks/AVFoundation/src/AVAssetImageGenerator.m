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

#import <AVFoundation/AVAssetImageGenerator.h>
#import <AVFoundation/AVURLAsset.h>
#import <AVFoundation/AVAssetTrack.h>
#import <AVFoundation/AVComposition.h>
#import <AVFoundation/AVCompositionTrack.h>
#import <AVFoundation/AVCompositionTrackSegment.h>
#import <AVFoundation/AVTime.h>
#import <CoreVideo/CoreVideo.h>
#import <VideoToolbox/VideoToolbox.h>
#import "AVPlaybackEngine.h"
#import "AVPlaybackPrivate.h"
#import <darling-stub-forwarding.h>
#include <math.h>
#include <libkern/OSAtomic.h>

// A still image is made from the packets of the media's first video track (the same demuxer packets AVAssetReader
// reads), decoded by a VideoToolbox session like AVAssetReaderTrackOutput's: from the keyframe at or before the
// requested time up to the chosen frame. The asset is a local file, or a composition whose first video track is one
// piece of a local file. AVAssetReader itself is not used because it reads from the start and has no seek.

static const NSInteger AVAIGErrorUnknown = -11800;
static const NSInteger AVAIGErrorNoImageAtTime = -11832;
static const NSInteger AVAIGErrorOperationNotSupported = -11838;

static NSError *makeError(NSInteger code, NSString *message)
{
	return [NSError errorWithDomain:@"AVFoundationErrorDomain" code:code userInfo:@{ NSLocalizedDescriptionKey: message }];
}

// The packets of one request, in decode order, from the keyframe at or before the requested time.
@interface AVAIGPacket : NSObject {
@public
	AVPEPacket packet;
}
@end

@implementation AVAIGPacket
- (void)dealloc
{
	free(packet.data);
	[super dealloc];
}
@end

// The frame of a decode that has the wanted presentation time.
typedef struct {
	CMTime wanted;
	CVPixelBufferRef found;
} AVAIGCapture;

static void captureFrame(void *refCon, void *sourceFrameRefCon, OSStatus status, VTDecodeInfoFlags flags,
                         CVImageBufferRef image, CMTime pts, CMTime duration)
{
	AVAIGCapture *capture = refCon;
	if (status == noErr && image != NULL && capture->found == NULL && CMTimeCompare(pts, capture->wanted) == 0)
		capture->found = (CVPixelBufferRef)CFRetain(image);
}

static BOOL withinTolerance(CMTime distance, CMTime tolerance)
{
	if (CMTIME_IS_POSITIVE_INFINITY(tolerance))
		return YES;
	return CMTIME_IS_VALID(tolerance) && CMTimeCompare(distance, tolerance) <= 0;
}

// The instance variables live in this object, reached through the one instance variable the class has on
// macOS: the 32-bit Objective-C ABI does not allow them in the @implementation, and an application's
// subclass expects the instance size of macOS.
@interface _AVAssetImageGeneratorState : NSObject {
@public
	AVAsset *_asset;
	BOOL _appliesPreferredTrackTransform;
	CGSize _maximumSize;
	AVAssetImageGeneratorApertureMode _apertureMode;
	CMTime _toleranceBefore, _toleranceAfter;
	volatile int32_t _generation; // cancelAllCGImageGeneration advances it
	dispatch_queue_t _queue;
}
@end
@implementation _AVAssetImageGeneratorState
@end

#define STATE(self_) ((_AVAssetImageGeneratorState *)(self_)->_priv)

@implementation AVAssetImageGenerator

- (BOOL)appliesPreferredTrackTransform { return STATE(self)->_appliesPreferredTrackTransform; }
- (void)setAppliesPreferredTrackTransform:(BOOL)applies { STATE(self)->_appliesPreferredTrackTransform = applies; }
- (CGSize)maximumSize { return STATE(self)->_maximumSize; }
- (void)setMaximumSize:(CGSize)size { STATE(self)->_maximumSize = size; }
- (AVAssetImageGeneratorApertureMode)apertureMode { return [[STATE(self)->_apertureMode retain] autorelease]; }
- (void)setApertureMode:(AVAssetImageGeneratorApertureMode)mode
{
	NSString *old = STATE(self)->_apertureMode;
	STATE(self)->_apertureMode = [mode copy];
	[old release];
}
- (CMTime)requestedTimeToleranceBefore { return STATE(self)->_toleranceBefore; }
- (void)setRequestedTimeToleranceBefore:(CMTime)tolerance { STATE(self)->_toleranceBefore = tolerance; }
- (CMTime)requestedTimeToleranceAfter { return STATE(self)->_toleranceAfter; }
- (void)setRequestedTimeToleranceAfter:(CMTime)tolerance { STATE(self)->_toleranceAfter = tolerance; }

+ (instancetype)assetImageGeneratorWithAsset:(AVAsset *)asset
{
	return [[[self alloc] initWithAsset:asset] autorelease];
}

- (instancetype)initWithAsset:(AVAsset *)asset
{
	self = [super init];
	if (self == nil)
		return nil;
	_priv = [[_AVAssetImageGeneratorState alloc] init];
	STATE(self)->_asset = [asset retain];
	STATE(self)->_toleranceBefore = STATE(self)->_toleranceAfter = kCMTimePositiveInfinity;
	STATE(self)->_queue = dispatch_queue_create("AVAssetImageGenerator", DISPATCH_QUEUE_SERIAL);
	return self;
}

- (void)dealloc
{
	dispatch_release(STATE(self)->_queue);
	[STATE(self)->_asset release];
	[STATE(self)->_apertureMode release];
	[_priv release];
	[super dealloc];
}

- (AVAsset *)asset { return STATE(self)->_asset; }

#pragma mark - One image

// Where the frames of the first video track come from in the file: the time added to the file's times to give the
// asset's times, and the part of the file the track shows (invalid: all of it, as for a file asset).
typedef struct {
	CMTime shift;
	CMTimeRange range;
} AVAIGSource;

static BOOL inSource(AVAIGSource source, CMTime pts)
{
	return !CMTIME_IS_VALID(source.range.start) ||
		(CMTimeCompare(pts, source.range.start) >= 0 && CMTimeCompare(pts, CMTimeRangeGetEnd(source.range)) < 0);
}

// What a request needs, read once so that a property that changes meanwhile does not mix.
typedef struct {
	BOOL transform;
	CGSize maximumSize;
	CMTime before, after;
} AVAIGSettings;

- (AVAIGSettings)_settings
{
	AVAIGSettings settings = { STATE(self)->_appliesPreferredTrackTransform, STATE(self)->_maximumSize, STATE(self)->_toleranceBefore, STATE(self)->_toleranceAfter };
	return settings;
}

// The sample buffer of a packet, or NULL. The sample takes the packet's data over (each packet is decoded once).
static CMSampleBufferRef createSample(AVPEPacket *packet, CMVideoFormatDescriptionRef description)
{
	CMSampleTimingInfo timing = {
		packet->duration > 0 ? CMTimeMake(packet->duration, packet->timeScale) : kCMTimeInvalid,
		CMTimeMake(packet->pts, packet->timeScale),
		CMTimeMake(packet->dts, packet->timeScale),
	};
	size_t size = packet->size;
	CMBlockBufferRef block = NULL;
	if (CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, packet->data, size, kCFAllocatorMalloc, NULL, 0, size, 0, &block) != noErr)
		return NULL;
	packet->data = NULL; // the block owns it now
	CMSampleBufferRef sample = NULL;
	OSStatus status = CMSampleBufferCreate(kCFAllocatorDefault, block, true, NULL, NULL, description, 1, 1, &timing, 1, &size, &sample);
	CFRelease(block);
	return status == noErr ? sample : NULL;
}

// Decodes the packets from `first` on until the frame presented at `wanted` comes out; it is returned retained.
static CVPixelBufferRef decodeFrame(NSArray *packets, NSUInteger first, CMTime wanted, CMVideoFormatDescriptionRef description)
{
	AVAIGCapture capture = { wanted, NULL };
	VTDecompressionSessionRef session = NULL;
	NSDictionary *attributes = @{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) };
	VTDecompressionOutputCallbackRecord record = { captureFrame, &capture };
	if (VTDecompressionSessionCreate(kCFAllocatorDefault, description, NULL, (CFDictionaryRef)attributes, &record, &session) != noErr)
		return NULL;
	for (NSUInteger i = first; i < [packets count] && capture.found == NULL; i++) {
		CMSampleBufferRef sample = createSample(&((AVAIGPacket *)packets[i])->packet, description);
		if (sample == NULL)
			break;
		OSStatus status = VTDecompressionSessionDecodeFrame(session, sample, kVTDecodeFrame_EnableTemporalProcessing, NULL, NULL);
		CFRelease(sample);
		if (status != noErr)
			break;
	}
	if (capture.found == NULL)
		VTDecompressionSessionFinishDelayedFrames(session);
	VTDecompressionSessionInvalidate(session);
	CFRelease(session);
	return capture.found;
}

// The image of a decoded frame, turned and scaled as the settings ask; retained.
static CGImageRef createImage(CVPixelBufferRef frame, CGAffineTransform transform, CGSize maximumSize)
{
	CGImageRef image = AVPlaybackCreateImageFromPixelBuffer(frame);
	if (image == NULL)
		return NULL;
	CGFloat width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	CGRect turned = CGRectApplyAffineTransform(CGRectMake(0, 0, width, height), transform);
	CGFloat scale = 1;
	if (maximumSize.width > 0 && CGRectGetWidth(turned) > maximumSize.width)
		scale = maximumSize.width / CGRectGetWidth(turned);
	if (maximumSize.height > 0 && CGRectGetHeight(turned) > maximumSize.height)
		scale = MIN(scale, maximumSize.height / CGRectGetHeight(turned));
	if (scale == 1 && CGAffineTransformIsIdentity(transform))
		return image;
	size_t outWidth = MAX(1, (size_t)lround(CGRectGetWidth(turned) * scale));
	size_t outHeight = MAX(1, (size_t)lround(CGRectGetHeight(turned) * scale));
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, outWidth, outHeight, 8, 0, space, kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst);
	CGColorSpaceRelease(space);
	if (context == NULL) {
		CGImageRelease(image);
		return NULL;
	}
	CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
	// The preferred transform is in the space of the encoded image, with y down: work in that space and flip back
	// to draw the image, which Core Graphics draws upright in y-up space.
	CGContextTranslateCTM(context, 0, outHeight);
	CGContextScaleCTM(context, 1, -1);
	CGContextScaleCTM(context, scale, scale);
	CGContextTranslateCTM(context, -CGRectGetMinX(turned), -CGRectGetMinY(turned));
	CGContextConcatCTM(context, transform);
	CGContextTranslateCTM(context, 0, height);
	CGContextScaleCTM(context, 1, -1);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	CGImageRelease(image);
	CGImageRef result = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	return result;
}

// QUIRK: a composition shows black where its video track shows nothing (before and after the piece of the file, in a
// gap), and answers every time with an image. Not documented. Evidence: black-box observation on macOS 26.7.3 and
// 27.0.1 (tier 2), a composition of one piece of a file at times before the piece, in the gap and far past its end:
// an opaque black image of the track's size and no error. Test: the black-image cases of
// tests/src/avfoundation_asset_image_generator.m.
static CGImageRef createBlackImage(const AVPETrackInfo *info, AVAIGSettings settings, CGAffineTransform transform)
{
	CVPixelBufferRef black = NULL;
	NSDictionary *attributes = @{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) };
	if (CVPixelBufferCreate(kCFAllocatorDefault, MAX(1, info->width), MAX(1, info->height), kCVPixelFormatType_32BGRA,
		(CFDictionaryRef)attributes, &black) != kCVReturnSuccess)
		return NULL;
	CVPixelBufferLockBaseAddress(black, 0);
	uint8_t *base = CVPixelBufferGetBaseAddress(black);
	const size_t stride = CVPixelBufferGetBytesPerRow(black);
	for (size_t y = 0; y < CVPixelBufferGetHeight(black); y++)
		for (size_t x = 0; x < CVPixelBufferGetWidth(black); x++) {
			uint8_t *pixel = base + y * stride + x * 4;
			pixel[0] = pixel[1] = pixel[2] = 0;
			pixel[3] = 255;
		}
	CVPixelBufferUnlockBaseAddress(black, 0);
	CGImageRef image = createImage(black, settings.transform ? transform : CGAffineTransformIdentity, settings.maximumSize);
	CVPixelBufferRelease(black);
	return image;
}

// One image from an open media. `track` is the video track's index in the media. The packets of the request are
// autoreleased, so the request has a pool of its own: a batch must not keep them all until its end.
- (CGImageRef)_createImageAtTime:(CMTime)requested settings:(AVAIGSettings)settings media:(AVPEMedia *)media track:(int)track
	transform:(CGAffineTransform)transform source:(AVAIGSource)source actualTime:(CMTime *)actualTime error:(NSError **)outError
{
	NSError *error = nil;
	CGImageRef image;
	@autoreleasepool {
		image = [self _generateImageAtTime:requested settings:settings media:media track:track transform:transform
			source:source actualTime:actualTime error:&error];
		[error retain];
	}
	*outError = [error autorelease];
	return image;
}

- (CGImageRef)_blackImageForInfo:(const AVPETrackInfo *)info settings:(AVAIGSettings)settings transform:(CGAffineTransform)transform
	shown:(CMTime)shown actualTime:(CMTime *)actualTime error:(NSError **)outError
{
	CGImageRef image = createBlackImage(info, settings, transform);
	if (image == NULL) {
		*outError = makeError(AVAIGErrorUnknown, @"The image could not be made");
		return NULL;
	}
	*actualTime = shown;
	return image;
}

- (CGImageRef)_generateImageAtTime:(CMTime)requested settings:(AVAIGSettings)settings media:(AVPEMedia *)media track:(int)track
	transform:(CGAffineTransform)transform source:(AVAIGSource)source actualTime:(CMTime *)actualTime error:(NSError **)outError
{
	*actualTime = kCMTimeInvalid;
	if (!CMTIME_IS_NUMERIC(requested)) {
		*outError = makeError(AVAIGErrorNoImageAtTime, @"There is no image at the requested time");
		return NULL;
	}
	// QUIRK: a time before the start gets the first frame (actual time 0) and no error, whatever the tolerances.
	// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2), -0.5 s with zero and with infinite
	// tolerances. Test: the negative-time case of tests/src/avfoundation_asset_image_generator.m.
	if (CMTimeCompare(requested, kCMTimeZero) < 0)
		requested = kCMTimeZero;
	const AVPETrackInfo *info = AVPEMediaTrack(media, track);
	// A composition answers with the image of the requested time itself: the actual time is the requested one, the
	// tolerances do not pick another frame, and where the track shows nothing the image is black (see
	// createBlackImage). From here on the times are the file's.
	const BOOL composition = CMTIME_IS_VALID(source.range.start);
	const CMTime shown = requested;
	if (composition) {
		requested = CMTimeSubtract(requested, source.shift);
		settings.before = kCMTimeZero;
		settings.after = kCMTimeZero;
		if (CMTimeCompare(requested, source.range.start) < 0 || CMTimeCompare(requested, CMTimeRangeGetEnd(source.range)) > 0)
			return [self _blackImageForInfo:info settings:settings transform:transform shown:shown actualTime:actualTime error:outError];
	}
	double seconds = CMTimeGetSeconds(requested);
	if (seconds > 1e12) { // far past any media, and too large for microseconds
		*outError = makeError(AVAIGErrorNoImageAtTime, @"There is no image at the requested time");
		return NULL;
	}
	int64_t targetUs = (int64_t)(seconds * 1000000.0);
	if (!AVPEMediaSeek(media, track, targetUs)) {
		*outError = makeError(AVAIGErrorUnknown, @"The media could not be positioned");
		return NULL;
	}

	// The packets of the keyframe at or before the time (kb) up to the keyframe after it (ka) and the frames that
	// follow it in decode order but are presented before it; packets before kb are not needed.
	NSMutableArray *packets = [NSMutableArray array];
	NSInteger ka = -1; // index of the keyframe after the time
	CMTime kaTime = kCMTimeInvalid;
	AVPEPacket packet;
	while (AVPEMediaReadPacket(media, &packet)) {
		if (packet.streamIndex != info->streamIndex) {
			free(packet.data);
			continue;
		}
		CMTime pts = CMTimeMake(packet.pts, packet.timeScale);
		if (ka >= 0 && CMTimeCompare(pts, kaTime) >= 0) {
			free(packet.data);
			break;
		}
		BOOL before = CMTimeCompare(pts, requested) <= 0;
		if (packet.keyFrame && ka < 0) {
			if (before)
				[packets removeAllObjects]; // a later keyframe at or before the time
			else {
				ka = [packets count];
				kaTime = pts;
			}
		}
		if (ka < 0 && [packets count] == 0 && !packet.keyFrame) {
			free(packet.data); // before the first keyframe
			continue;
		}
		AVAIGPacket *held = [[[AVAIGPacket alloc] init] autorelease];
		held->packet = packet;
		[packets addObject:held];
	}
	if ([packets count] == 0) {
		if (composition)
			return [self _blackImageForInfo:info settings:settings transform:transform shown:shown actualTime:actualTime error:outError];
		*outError = makeError(AVAIGErrorNoImageAtTime, @"There is no image at the requested time");
		return NULL;
	}

	// The candidates: the keyframe before (index 0 when it is at or before the time), the keyframe after, and the
	// frame shown at the time, the latest one presented at or before it.
	CMTime beforeTime = ka != 0 ? CMTimeMake(((AVAIGPacket *)packets[0])->packet.pts, ((AVAIGPacket *)packets[0])->packet.timeScale) : kCMTimeInvalid;
	BOOL haveBefore = ka != 0 && inSource(source, beforeTime);
	BOOL haveExact = NO;
	CMTime exactTime = kCMTimeInvalid, lastEnd = kCMTimeInvalid;
	for (AVAIGPacket *held in packets) {
		CMTime pts = CMTimeMake(held->packet.pts, held->packet.timeScale);
		if (CMTimeCompare(pts, requested) <= 0 && inSource(source, pts) && (!haveExact || CMTimeCompare(pts, exactTime) > 0)) {
			haveExact = YES;
			exactTime = pts;
		}
		CMTime duration = held->packet.duration > 0 ? CMTimeMake(held->packet.duration, held->packet.timeScale)
			: (info->frameRate > 0 ? CMTimeMakeWithSeconds(1.0 / info->frameRate, 90000) : kCMTimeZero);
		CMTime end = CMTimeAdd(pts, duration);
		if (CMTIME_IS_VALID(source.range.start) && CMTimeCompare(end, CMTimeRangeGetEnd(source.range)) > 0)
			end = CMTimeRangeGetEnd(source.range);
		if (!CMTIME_IS_VALID(lastEnd) || CMTimeCompare(end, lastEnd) > 0)
			lastEnd = end;
	}
	// QUIRK: past the end of the last frame only a keyframe within the tolerance gives an image (with the default,
	// infinite tolerances the last keyframe); otherwise the request fails with -11832. A time at the end itself
	// gets the last frame. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2), a 2 s movie
	// at 2.0 s and 2.5 s with zero and with infinite tolerances. Test: the past-the-end cases of
	// tests/src/avfoundation_asset_image_generator.m.
	BOOL pastEnd = (ka < 0 || !inSource(source, kaTime)) && CMTimeCompare(requested, lastEnd) > 0;

	BOOL canBefore = haveBefore && withinTolerance(CMTimeSubtract(requested, beforeTime), settings.before);
	BOOL canAfter = ka >= 0 && inSource(source, kaTime) && withinTolerance(CMTimeSubtract(kaTime, requested), settings.after);
	CMTime target;
	NSUInteger first = 0;
	if (canBefore || canAfter) {
		// A keyframe within the tolerance is the cheapest frame to decode: the nearest one, the earlier on a tie.
		BOOL useAfter = canAfter && (!canBefore || CMTimeCompare(CMTimeSubtract(kaTime, requested), CMTimeSubtract(requested, beforeTime)) < 0);
		target = useAfter ? kaTime : beforeTime;
		first = useAfter ? (NSUInteger)ka : 0;
	} else if (haveExact && !pastEnd) {
		target = exactTime;
	} else {
		if (composition)
			return [self _blackImageForInfo:info settings:settings transform:transform shown:shown actualTime:actualTime error:outError];
		*outError = makeError(AVAIGErrorNoImageAtTime, @"There is no image at the requested time");
		return NULL;
	}

	CMVideoFormatDescriptionRef description = (CMVideoFormatDescriptionRef)AVPEMediaCopyFormatDescription(media, track);
	if (description == NULL) {
		*outError = makeError(AVAIGErrorOperationNotSupported, @"The track has no format that can be decoded");
		return NULL;
	}
	CVPixelBufferRef frame = decodeFrame(packets, first, target, description);
	CFRelease(description);
	if (frame == NULL) {
		*outError = makeError(AVAIGErrorUnknown, @"The frame could not be decoded");
		return NULL;
	}
	CGImageRef image = createImage(frame, settings.transform ? transform : CGAffineTransformIdentity, settings.maximumSize);
	CFRelease(frame);
	if (image == NULL) {
		*outError = makeError(AVAIGErrorUnknown, @"The image could not be made");
		return NULL;
	}
	*actualTime = composition ? shown : target;
	return image;
}

// The local file that the first video track shows, its track in the file and where its frames show in the asset. A
// file asset shows all of its track. A composition shows one non-empty piece of one file, at the speed of the file.
// Returns NO with the error set for anything else.
- (BOOL)_resolveFile:(NSURL **)outURL fileTrackID:(CMPersistentTrackID *)outTrackID videoTrack:(AVAssetTrack *)videoTrack
	source:(AVAIGSource *)source error:(NSError **)outError
{
	AVAsset *asset = STATE(self)->_asset;
	*source = (AVAIGSource){ kCMTimeZero, kCMTimeRangeInvalid };
	if ([asset isKindOfClass:[AVURLAsset class]]) {
		*outURL = [(AVURLAsset *)asset URL];
		*outTrackID = [videoTrack trackID];
		return YES;
	}
	AVCompositionTrackSegment *piece = nil;
	for (AVCompositionTrackSegment *segment in [(AVCompositionTrack *)videoTrack segments]) {
		if ([segment isEmpty])
			continue;
		if (piece != nil) {
			*outError = makeError(AVAIGErrorOperationNotSupported, @"AVAssetImageGenerator reads one piece of a file from a composition only");
			return NO;
		}
		piece = segment;
	}
	if (piece == nil) {
		*outError = makeError(AVAIGErrorNoImageAtTime, @"The asset has no video");
		return NO;
	}
	CMTimeMapping mapping = [piece timeMapping];
	if (![[piece sourceURL] isFileURL] ||
		fabs(CMTimeGetSeconds(mapping.target.duration) - CMTimeGetSeconds(mapping.source.duration)) > 1e-3) {
		*outError = makeError(AVAIGErrorOperationNotSupported, @"AVAssetImageGenerator reads local files, at their own speed, only");
		return NO;
	}
	*outURL = [piece sourceURL];
	*outTrackID = [piece sourceTrackID];
	*source = (AVAIGSource){ CMTimeSubtract(mapping.target.start, mapping.source.start), mapping.source };
	return YES;
}

// Opens the media and finds the video track; returns NO with the error set.
- (BOOL)_open:(AVPEMedia **)outMedia track:(int *)outTrack transform:(CGAffineTransform *)transform source:(AVAIGSource *)source
	error:(NSError **)outError
{
	AVAsset *asset = STATE(self)->_asset;
	if (![asset isKindOfClass:[AVComposition class]] &&
		(![asset isKindOfClass:[AVURLAsset class]] || ![[(AVURLAsset *)asset URL] isFileURL])) {
		*outError = makeError(AVAIGErrorOperationNotSupported, @"AVAssetImageGenerator reads local files and compositions of them only");
		return NO;
	}
	AVAssetTrack *videoTrack = [[asset tracksWithMediaType:AVMediaTypeVideo] firstObject];
	NSURL *url = nil;
	CMPersistentTrackID fileTrackID = kCMPersistentTrackID_Invalid;
	if (videoTrack != nil && ![self _resolveFile:&url fileTrackID:&fileTrackID videoTrack:videoTrack source:source error:outError])
		return NO;
	AVPEMedia *media = videoTrack ? AVPEMediaOpen([[url path] fileSystemRepresentation]) : NULL;
	int index = -1;
	for (int i = 0; media != NULL && i < AVPEMediaTrackCount(media); i++)
		if (AVPEMediaTrack(media, i)->trackID == fileTrackID)
			index = i;
	if (index < 0 || !AVPEMediaTrack(media, index)->decodable) {
		if (media != NULL)
			AVPEMediaClose(media);
		*outError = makeError(videoTrack ? AVAIGErrorOperationNotSupported : AVAIGErrorNoImageAtTime,
			videoTrack ? @"The video track cannot be decoded" : @"The asset has no video track");
		return NO;
	}
	*outMedia = media;
	*outTrack = index;
	*transform = [videoTrack preferredTransform];
	return YES;
}

- (CGImageRef)copyCGImageAtTime:(CMTime)requestedTime actualTime:(CMTime *)actualTime error:(NSError **)outError
{
	CMTime unused;
	NSError *unusedError;
	if (actualTime == NULL)
		actualTime = &unused;
	if (outError == NULL)
		outError = &unusedError;
	*outError = nil;
	*actualTime = kCMTimeInvalid;
	AVPEMedia *media = NULL;
	int track = 0;
	CGAffineTransform transform;
	AVAIGSource source;
	if (![self _open:&media track:&track transform:&transform source:&source error:outError])
		return NULL;
	CGImageRef image = [self _createImageAtTime:requestedTime settings:[self _settings] media:media track:track
		transform:transform source:source actualTime:actualTime error:outError];
	AVPEMediaClose(media);
	return image;
}

#pragma mark - Many images

- (void)generateCGImagesAsynchronouslyForTimes:(NSArray<NSValue *> *)requestedTimes completionHandler:(AVAssetImageGeneratorCompletionHandler)handler
{
	NSArray *times = [requestedTimes copy];
	handler = [handler copy];
	int32_t generation = OSAtomicAdd32Barrier(0, &STATE(self)->_generation);
	dispatch_async(STATE(self)->_queue, ^{
		AVPEMedia *media = NULL;
		int track = 0;
		CGAffineTransform transform = CGAffineTransformIdentity;
		AVAIGSource source;
		NSError *openError = nil;
		BOOL opened = [self _open:&media track:&track transform:&transform source:&source error:&openError];
		for (NSValue *value in times) {
			CMTime requested = [value CMTimeValue];
			if (OSAtomicAdd32Barrier(0, &STATE(self)->_generation) != generation) {
				handler(requested, NULL, kCMTimeInvalid, AVAssetImageGeneratorCancelled, nil);
				continue;
			}
			CMTime actual = kCMTimeInvalid;
			NSError *error = openError;
			CGImageRef image = opened ? [self _createImageAtTime:requested settings:[self _settings] media:media track:track
				transform:transform source:source actualTime:&actual error:&error] : NULL;
			handler(requested, image, actual, image ? AVAssetImageGeneratorSucceeded : AVAssetImageGeneratorFailed, image ? nil : error);
			CGImageRelease(image);
		}
		if (media != NULL)
			AVPEMediaClose(media);
		[times release];
		[handler release];
	});
}

- (void)cancelAllCGImageGeneration
{
	OSAtomicIncrement32Barrier(&STATE(self)->_generation);
}

// Everything of the API that is not implemented above still answers like a stub.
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
