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

#import "AVAssetReaderPrivate.h"
#import <AVFoundation/AVAssetTrack.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreVideo/CoreVideo.h>
#include <pthread.h>
#include <stdlib.h>

@interface AVAssetReaderOutput (Reader)
- (AVAssetReader *)_reader;
@end

static void decoded(void *refCon, void *sourceFrameRefCon, OSStatus status, VTDecodeInfoFlags flags,
                    CVImageBufferRef image, CMTime pts, CMTime duration);

// The instance variables live in this object, reached through the one instance variable the class has on
// macOS: the 32-bit Objective-C ABI does not allow them in the @implementation, and an application's
// subclass expects the instance size of macOS.
@interface _AVAssetReaderTrackOutputState : NSObject {
@public
	AVAssetTrack *_track;
	NSDictionary *_settings;
	pthread_mutex_t _lock; // protects _ready
	NSMutableArray *_ready; // sample buffers waiting for the client
	CFTypeRef _description;
	VTDecompressionSessionRef _session;
	BOOL _ended;
	BOOL _reportedEnd;
	CMTimeRange _used; // the part of the file that is used, in the output's times (invalid: all of it)
}
@end
@implementation _AVAssetReaderTrackOutputState
@end

#define STATE(self_) ((_AVAssetReaderTrackOutputState *)(self_)->_trackOutputInternal)

@implementation AVAssetReaderTrackOutput

+ (instancetype)assetReaderTrackOutputWithTrack:(AVAssetTrack *)track outputSettings:(NSDictionary<NSString *, id> *)outputSettings
{
	return [[[self alloc] initWithTrack:track outputSettings:outputSettings] autorelease];
}

- (instancetype)initWithTrack:(AVAssetTrack *)track outputSettings:(NSDictionary<NSString *, id> *)outputSettings
{
	self = [super init];
	if (self == nil)
		return nil;
	_trackOutputInternal = [[_AVAssetReaderTrackOutputState alloc] init];
	STATE(self)->_track = [track retain];
	STATE(self)->_settings = [outputSettings copy];
	STATE(self)->_ready = [[NSMutableArray alloc] init];
	pthread_mutex_init(&STATE(self)->_lock, NULL);
	return self;
}

- (void)dealloc
{
	if (STATE(self)->_session != NULL) {
		VTDecompressionSessionInvalidate(STATE(self)->_session);
		CFRelease(STATE(self)->_session);
	}
	if (STATE(self)->_description != NULL)
		CFRelease(STATE(self)->_description);
	[STATE(self)->_track release];
	[STATE(self)->_settings release];
	[STATE(self)->_ready release];
	pthread_mutex_destroy(&STATE(self)->_lock);
	[_trackOutputInternal release];
	[super dealloc];
}

- (AVAssetTrack *)track { return STATE(self)->_track; }
- (NSDictionary *)outputSettings { return STATE(self)->_settings; }
- (AVMediaType)mediaType { return [STATE(self)->_track mediaType]; }
- (CMPersistentTrackID)_trackID { return [STATE(self)->_track trackID]; }

- (BOOL)_decodes
{
	return STATE(self)->_settings != nil && [[STATE(self)->_track mediaType] isEqualToString:AVMediaTypeVideo];
}

- (OSStatus)_createSession
{
	NSNumber *format = STATE(self)->_settings[(id)kCVPixelBufferPixelFormatTypeKey] ?: @(kCVPixelFormatType_32BGRA);
	NSDictionary *attributes = @{ (id)kCVPixelBufferPixelFormatTypeKey: format };
	VTDecompressionOutputCallbackRecord record = { decoded, self };
	return VTDecompressionSessionCreate(kCFAllocatorDefault, (CMVideoFormatDescriptionRef)STATE(self)->_description, NULL,
		(CFDictionaryRef)attributes, &record, &STATE(self)->_session);
}

- (CMSampleBufferRef)copyNextSampleBuffer
{
	AVAssetReader *reader = [self _reader];
	for (;;) {
		pthread_mutex_lock(&STATE(self)->_lock);
		CMSampleBufferRef ready = [STATE(self)->_ready count] > 0 ? (CMSampleBufferRef)CFRetain([STATE(self)->_ready objectAtIndex:0]) : NULL;
		if (ready != NULL)
			[STATE(self)->_ready removeObjectAtIndex:0];
		pthread_mutex_unlock(&STATE(self)->_lock);
		if (ready != NULL)
			return ready;
		if (STATE(self)->_ended && !STATE(self)->_reportedEnd) {
			STATE(self)->_reportedEnd = YES;
			[reader _outputDidFinish:self];
		}
		if (STATE(self)->_ended || reader == nil)
			return NULL;
		if (STATE(self)->_description == NULL) {
			STATE(self)->_description = [reader _copyFormatDescriptionForOutput:self];
			if (STATE(self)->_description == NULL) {
				[reader _failWithMessage:@"The track has no format that can be read"];
				return NULL;
			}
		}
		AVPEPacket packet;
		int result = [reader _readPacket:&packet forOutput:self];
		if (result < 0)
			return NULL;
		if (result == 0) {
			STATE(self)->_ended = YES;
			if (STATE(self)->_session != NULL)
				VTDecompressionSessionFinishDelayedFrames(STATE(self)->_session);
			continue;
		}
		[self _handle:&packet];
	}
}

- (void)_handle:(AVPEPacket *)packet
{
	AVAssetReader *reader = [self _reader];
	CMTime shift = [reader _timeShiftForOutput:self];
	CMTimeRange source = [reader _sourceRangeForOutput:self];
	CMTime pts = CMTimeMake(packet->pts, packet->timeScale);
	// Samples outside the part of the file that is used are still decoded (they are references) but not delivered.
	STATE(self)->_used = source;
	STATE(self)->_used.start = CMTimeAdd(source.start, shift);
	CMSampleTimingInfo timing = {
		packet->duration > 0 ? CMTimeMake(packet->duration, packet->timeScale) : kCMTimeInvalid,
		CMTimeAdd(pts, shift),
		CMTimeAdd(CMTimeMake(packet->dts, packet->timeScale), shift),
	};
	CMBlockBufferRef block = NULL;
	size_t size = packet->size;
	if (CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, packet->data, size, kCFAllocatorMalloc, NULL, 0, size, 0, &block) != noErr) {
		free(packet->data);
		[[self _reader] _failWithMessage:@"A sample could not be allocated"];
		return;
	}
	CMSampleBufferRef sample = NULL;
	OSStatus status = CMSampleBufferCreate(kCFAllocatorDefault, block, true, NULL, NULL, STATE(self)->_description, 1, 1, &timing, 1, &size, &sample);
	CFRelease(block);
	if (status != noErr) {
		[[self _reader] _failWithMessage:@"A sample could not be created"];
		return;
	}
	if ([self _decodes]) {
		if (STATE(self)->_session == NULL && [self _createSession] != noErr) {
			CFRelease(sample);
			[[self _reader] _failWithMessage:@"The video decoder could not be created"];
			return;
		}
		// Temporal processing: the frames come out in presentation order.
		VTDecompressionSessionDecodeFrame(STATE(self)->_session, sample, kVTDecodeFrame_EnableTemporalProcessing, NULL, NULL);
		CFRelease(sample);
		return;
	}
	if (!packet->keyFrame) {
		CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(sample, true);
		if (attachments != NULL && CFArrayGetCount(attachments) > 0)
			CFDictionarySetValue((CFMutableDictionaryRef)CFArrayGetValueAtIndex(attachments, 0), kCMSampleAttachmentKey_NotSync, kCFBooleanTrue);
	}
	[self _enqueue:sample];
	CFRelease(sample);
}

- (void)_enqueue:(CMSampleBufferRef)sample
{
	CMTimeRange range = [[self _reader] timeRange];
	CMTime pts = CMSampleBufferGetPresentationTimeStamp(sample);
	if (CMTIME_IS_VALID(STATE(self)->_used.start) && CMTIME_IS_VALID(STATE(self)->_used.duration) &&
	    (CMTimeCompare(pts, STATE(self)->_used.start) < 0 || CMTimeCompare(pts, CMTimeRangeGetEnd(STATE(self)->_used)) >= 0))
		return;
	if ((CMTIME_IS_VALID(range.start) && CMTIME_IS_VALID(range.duration)) && (CMTimeCompare(pts, range.start) < 0 || CMTimeCompare(pts, CMTimeRangeGetEnd(range)) >= 0))
		return;
	pthread_mutex_lock(&STATE(self)->_lock);
	[STATE(self)->_ready addObject:(id)sample];
	pthread_mutex_unlock(&STATE(self)->_lock);
}

// A decoded frame, in presentation order.
- (void)_decoded:(CVImageBufferRef)image pts:(CMTime)pts duration:(CMTime)duration
{
	CMVideoFormatDescriptionRef description = NULL;
	if (CMVideoFormatDescriptionCreateForImageBuffer(kCFAllocatorDefault, image, &description) != noErr)
		return;
	CMSampleTimingInfo timing = { duration, pts, kCMTimeInvalid };
	CMSampleBufferRef sample = NULL;
	if (CMSampleBufferCreateReadyWithImageBuffer(kCFAllocatorDefault, image, description, &timing, &sample) == noErr) {
		[self _enqueue:sample];
		CFRelease(sample);
	}
	CFRelease(description);
}

static void decoded(void *refCon, void *sourceFrameRefCon, OSStatus status, VTDecodeInfoFlags flags,
                    CVImageBufferRef image, CMTime pts, CMTime duration)
{
	if (status == noErr && image != NULL)
		[(AVAssetReaderTrackOutput *)refCon _decoded:image pts:pts duration:duration];
}

@end
