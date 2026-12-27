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

#import "AVAssetWriterPrivate.h"
#import <AVFoundation/AVVideoSettings.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreVideo/CoreVideo.h>
#include <Block.h>
#include <math.h>
#include <pthread.h>

// The encoder holds frames back (look-ahead, frame threads) until it is flushed, so an input cannot wait for its
// pending count to fall to decide whether it is ready for more media data. Past this many frames the append
// flushes the encoder (a new GOP, and the encoder's rate control starts over), so the count is a guard against an
// encoder that never outputs. The memory of the source buffers is bounded by VTCompressionSessionEncodeFrame.
#define MAX_PENDING_FRAMES 48
// The duration of a frame when nothing says it: no duration was given and there is no second frame to take the step
// from (a movie of one frame, without endSessionAtSourceTime:). The settings have no frame rate to use instead.
#define DEFAULT_FRAME_RATE 30

static void encoded(void *refCon, void *sourceFrameRefCon, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sampleBuffer);

// The instance variables live in this object, reached through the one instance variable the class has on
// macOS: the 32-bit Objective-C ABI does not allow them in the @implementation, and an application's
// subclass expects the instance size of macOS.
@interface _AVAssetWriterInputState : NSObject {
@public
	AVMediaType _mediaType;
	NSDictionary *_outputSettings;
	AVAssetWriter *_writer; // the writer owns the inputs
	pthread_mutex_t _lock;
	BOOL _finished;
	BOOL _shutDown;
	int _pending; // frames inside the encoder
	int _stream;
	CMVideoCodecType _codecType;
	int _width, _height;
	VTCompressionSessionRef _session;
	AVAWTrackFormat *_format;
	dispatch_queue_t _requestQueue;
	void (^_requestBlock)(void);
	CGAffineTransform _transform;
	BOOL _realTime;
	CMTimeScale _mediaTimeScale;
	CVPixelBufferRef _held; // the first frame, kept until the second gives the frame rate
	CMTime _heldPTS, _heldDuration;
	double _frameRate;
	CMTime _lastPTS, _lastStep;
	CMFormatDescriptionRef _sourceFormatHint;
	NSString *_mediaDataLocation;
}
@end
@implementation _AVAssetWriterInputState
@end

#define STATE(self_) ((_AVAssetWriterInputState *)(self_)->_internal)

@implementation AVAssetWriterInput

+ (instancetype)assetWriterInputWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
{
	return [[[self alloc] initWithMediaType:mediaType outputSettings:outputSettings] autorelease];
}

+ (instancetype)assetWriterInputWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
	sourceFormatHint:(CMFormatDescriptionRef)sourceFormatHint
{
	return [[[self alloc] initWithMediaType:mediaType outputSettings:outputSettings sourceFormatHint:sourceFormatHint] autorelease];
}

- (instancetype)initWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
{
	return [self initWithMediaType:mediaType outputSettings:outputSettings sourceFormatHint:NULL];
}

// QUIRK: a hint of another media type raises NSInvalidArgumentException. The documentation of the method does not
// say so. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: avfoundation_asset_writer_input_hint (quirk_hint_of_another_media_type_raises)
- (instancetype)initWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
	sourceFormatHint:(CMFormatDescriptionRef)sourceFormatHint
{
	self = [super init];
	if (self == nil)
		return nil;
	_internal = [[_AVAssetWriterInputState alloc] init];
	STATE(self)->_mediaType = [mediaType copy];
	STATE(self)->_outputSettings = [outputSettings copy];
	STATE(self)->_transform = CGAffineTransformIdentity;
	STATE(self)->_mediaDataLocation = [AVAssetWriterInputMediaDataLocationInterleavedWithMainMediaData copy];
	if (sourceFormatHint != NULL)
		STATE(self)->_sourceFormatHint = (CMFormatDescriptionRef)CFRetain(sourceFormatHint);
	STATE(self)->_stream = -1;
	STATE(self)->_lastPTS = STATE(self)->_lastStep = kCMTimeInvalid;
	pthread_mutex_init(&STATE(self)->_lock, NULL);
	// A media type is the four-character code of the CMMediaType as a string.
	FourCharCode code = sourceFormatHint != NULL ? CFSwapInt32HostToBig(CMFormatDescriptionGetMediaType(sourceFormatHint)) : 0;
	if (sourceFormatHint != NULL && (mediaType.length != 4 || memcmp(mediaType.UTF8String, &code, 4) != 0)) {
		[self release];
		[NSException raise:NSInvalidArgumentException format:@"The media type of sourceFormatHint must match mediaType"];
	}
	if ([mediaType isEqualToString:AVMediaTypeVideo] && outputSettings != nil) {
		NSString *codec = outputSettings[AVVideoCodecKey];
		if ([codec isEqualToString:AVVideoCodecTypeHEVC])
			STATE(self)->_codecType = kCMVideoCodecType_HEVC;
		else if ([codec isEqualToString:AVVideoCodecTypeH264])
			STATE(self)->_codecType = kCMVideoCodecType_H264;
		STATE(self)->_width = [outputSettings[AVVideoWidthKey] intValue];
		STATE(self)->_height = [outputSettings[AVVideoHeightKey] intValue];
		// The hint does not complete a size of which only one side is given; such an input fails when frames are appended.
		if (sourceFormatHint != NULL && outputSettings[AVVideoWidthKey] == nil && outputSettings[AVVideoHeightKey] == nil) {
			CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(sourceFormatHint);
			STATE(self)->_width = size.width;
			STATE(self)->_height = size.height;
		}
	}
	return self;
}

- (void)dealloc
{
	[self _shutDown];
	CVPixelBufferRelease(STATE(self)->_held);
	[STATE(self)->_mediaType release];
	[STATE(self)->_outputSettings release];
	[STATE(self)->_format release];
	[STATE(self)->_mediaDataLocation release];
	if (STATE(self)->_sourceFormatHint != NULL)
		CFRelease(STATE(self)->_sourceFormatHint);
	pthread_mutex_destroy(&STATE(self)->_lock);
	[_internal release];
	[super dealloc];
}

- (AVMediaType)mediaType { return STATE(self)->_mediaType; }
- (NSDictionary *)outputSettings { return STATE(self)->_outputSettings; }
- (CMFormatDescriptionRef)sourceFormatHint { return STATE(self)->_sourceFormatHint; }
- (BOOL)expectsMediaDataInRealTime { return STATE(self)->_realTime; }
- (void)setExpectsMediaDataInRealTime:(BOOL)realTime { STATE(self)->_realTime = realTime; }
- (CGAffineTransform)transform { return STATE(self)->_transform; }
- (void)setTransform:(CGAffineTransform)transform { STATE(self)->_transform = transform; }
- (CMTimeScale)mediaTimeScale { return STATE(self)->_mediaTimeScale; }
- (void)setMediaTimeScale:(CMTimeScale)scale { STATE(self)->_mediaTimeScale = scale; }

- (AVAssetWriterInputMediaDataLocation)mediaDataLocation { return STATE(self)->_mediaDataLocation; }

- (void)setMediaDataLocation:(AVAssetWriterInputMediaDataLocation)location
{
	if ([STATE(self)->_writer status] != AVAssetWriterStatusUnknown)
		[NSException raise:NSInternalInconsistencyException format:@"The media data location cannot be set after writing has started"];
	[STATE(self)->_mediaDataLocation autorelease];
	STATE(self)->_mediaDataLocation = [location copy];
}

- (void)_setWriter:(AVAssetWriter *)writer { STATE(self)->_writer = writer; }
- (int)_stream { return STATE(self)->_stream; }
- (void)_setStream:(int)stream { STATE(self)->_stream = stream; }
- (int)_outputWidth { return STATE(self)->_width; }
- (int)_outputHeight { return STATE(self)->_height; }

- (BOOL)_hasFormat
{
	pthread_mutex_lock(&STATE(self)->_lock);
	BOOL has = STATE(self)->_format != nil;
	pthread_mutex_unlock(&STATE(self)->_lock);
	return has;
}

- (AVAWTrackFormat *)_format
{
	pthread_mutex_lock(&STATE(self)->_lock);
	AVAWTrackFormat *format = [[STATE(self)->_format retain] autorelease];
	pthread_mutex_unlock(&STATE(self)->_lock);
	return format;
}

- (BOOL)_isFinished
{
	pthread_mutex_lock(&STATE(self)->_lock);
	BOOL finished = STATE(self)->_finished;
	pthread_mutex_unlock(&STATE(self)->_lock);
	return finished;
}

- (BOOL)isReadyForMoreMediaData
{
	pthread_mutex_lock(&STATE(self)->_lock);
	BOOL ready = !STATE(self)->_finished && !STATE(self)->_shutDown;
	pthread_mutex_unlock(&STATE(self)->_lock);
	return ready && [STATE(self)->_writer status] == AVAssetWriterStatusWriting;
}

#pragma mark - Media data requests

- (void)requestMediaDataWhenReadyOnQueue:(dispatch_queue_t)queue usingBlock:(void (^)(void))block
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_requestBlock != NULL) {
		pthread_mutex_unlock(&STATE(self)->_lock);
		[NSException raise:NSInternalInconsistencyException format:@"-requestMediaDataWhenReadyOnQueue:usingBlock: can only be called once"];
	}
	STATE(self)->_requestQueue = queue;
	dispatch_retain(queue);
	STATE(self)->_requestBlock = Block_copy(block);
	pthread_mutex_unlock(&STATE(self)->_lock);
	[self retain]; // the pump holds the input until the input is finished
	[self _pump];
}

// Calls the client's block on its queue while the input is ready, and polls for readiness otherwise.
- (void)_pump
{
	pthread_mutex_lock(&STATE(self)->_lock);
	dispatch_queue_t queue = STATE(self)->_requestQueue;
	pthread_mutex_unlock(&STATE(self)->_lock);
	if (queue == NULL)
		return;
	dispatch_async(queue, ^{
		pthread_mutex_lock(&STATE(self)->_lock);
		BOOL done = STATE(self)->_finished || STATE(self)->_shutDown;
		void (^block)(void) = done ? NULL : Block_copy(STATE(self)->_requestBlock);
		pthread_mutex_unlock(&STATE(self)->_lock);
		if (done) {
			[self _releaseRequest];
			return;
		}
		if ([self isReadyForMoreMediaData])
			block();
		Block_release(block);
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_MSEC), queue, ^{ [self _pump]; });
	});
}

- (void)_releaseRequest
{
	pthread_mutex_lock(&STATE(self)->_lock);
	void (^block)(void) = STATE(self)->_requestBlock;
	dispatch_queue_t queue = STATE(self)->_requestQueue;
	STATE(self)->_requestBlock = NULL;
	STATE(self)->_requestQueue = NULL;
	pthread_mutex_unlock(&STATE(self)->_lock);
	if (block != NULL) {
		Block_release(block);
		dispatch_release(queue);
		[self release];
	}
}

#pragma mark - Appending

- (BOOL)appendSampleBuffer:(CMSampleBufferRef)sampleBuffer
{
	if ([STATE(self)->_writer status] != AVAssetWriterStatusWriting || [self _isFinished])
		return NO;
	if ([STATE(self)->_mediaType isEqualToString:AVMediaTypeAudio])
		return [self _passThroughAudio:sampleBuffer];
	if (![STATE(self)->_mediaType isEqualToString:AVMediaTypeVideo]) {
		[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorOperationNotSupported, @"AVAssetWriter writes video and audio only")];
		return NO;
	}
	CVImageBufferRef image = CMSampleBufferGetImageBuffer(sampleBuffer);
	if (image != NULL)
		return [self _appendPixelBuffer:image presentationTime:CMSampleBufferGetPresentationTimeStamp(sampleBuffer)
			duration:CMSampleBufferGetDuration(sampleBuffer)];
	return [self _passThrough:sampleBuffer];
}

- (BOOL)_appendPixelBuffer:(CVPixelBufferRef)pixelBuffer presentationTime:(CMTime)pts duration:(CMTime)duration
{
	if ([STATE(self)->_writer status] != AVAssetWriterStatusWriting || [self _isFinished])
		return NO;
	if (STATE(self)->_width <= 0 || STATE(self)->_height <= 0 || STATE(self)->_codecType == 0) {
		[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorEncoderNotFound,
			@"The video input needs outputSettings with a supported codec (H.264 or HEVC) and a size to encode pixel buffers")];
		return NO;
	}
	// The encoder needs the frame rate for its rate control, which the settings do not give: the first frame waits for
	// the second, whose time says it.
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_session == NULL && STATE(self)->_held == NULL) {
		STATE(self)->_held = CVPixelBufferRetain(pixelBuffer);
		STATE(self)->_heldPTS = pts;
		STATE(self)->_heldDuration = duration;
		pthread_mutex_unlock(&STATE(self)->_lock);
		return YES;
	}
	CVPixelBufferRef held = STATE(self)->_held;
	CMTime heldPTS = STATE(self)->_heldPTS, heldDuration = STATE(self)->_heldDuration;
	STATE(self)->_held = NULL;
	if (held != NULL) {
		CMTime step = CMTimeSubtract(pts, heldPTS);
		STATE(self)->_frameRate = CMTIME_IS_NUMERIC(step) && step.value > 0 ? (double)step.timescale / (double)step.value : 0;
	}
	pthread_mutex_unlock(&STATE(self)->_lock);
	if (held != NULL) {
		BOOL ok = [self _encodePixelBuffer:held presentationTime:heldPTS duration:heldDuration];
		CVPixelBufferRelease(held);
		if (!ok)
			return NO;
	}
	return [self _encodePixelBuffer:pixelBuffer presentationTime:pts duration:duration];
}

- (BOOL)_encodePixelBuffer:(CVPixelBufferRef)pixelBuffer presentationTime:(CMTime)pts duration:(CMTime)duration
{
	pthread_mutex_lock(&STATE(self)->_lock);
	// Clients such as the pixel buffer adaptor give no duration. Without one the file's last sample has none, and a
	// player trims it (the track ends at its start time): a frame is as long as the step from the one before, or the
	// default when there is none (the first frame, which is the last one in a movie of one frame). The writer replaces
	// the last frame's duration when endSessionAtSourceTime: was called.
	if (!CMTIME_IS_NUMERIC(duration) || duration.value <= 0) {
		CMTime step = CMTIME_IS_VALID(STATE(self)->_lastPTS) ? CMTimeSubtract(pts, STATE(self)->_lastPTS) : kCMTimeInvalid;
		if (CMTIME_IS_NUMERIC(step) && step.value > 0)
			STATE(self)->_lastStep = step;
		duration = STATE(self)->_lastStep;
		if (!CMTIME_IS_NUMERIC(duration))
			duration = CMTimeMake(1, DEFAULT_FRAME_RATE);
	}
	STATE(self)->_lastPTS = pts;
	if (STATE(self)->_session == NULL) {
		OSStatus status = [self _createSessionLocked];
		if (status != noErr) {
			pthread_mutex_unlock(&STATE(self)->_lock);
			[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorEncoderNotFound,
				[NSString stringWithFormat:@"Cannot create the video encoder (%d)", (int)status])];
			return NO;
		}
	}
	VTCompressionSessionRef session = (VTCompressionSessionRef)CFRetain(STATE(self)->_session);
	BOOL flush = ++STATE(self)->_pending >= MAX_PENDING_FRAMES;
	pthread_mutex_unlock(&STATE(self)->_lock);
	OSStatus status = VTCompressionSessionEncodeFrame(session, pixelBuffer, pts, duration, NULL, NULL, NULL);
	if (status == noErr && flush)
		status = VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
	CFRelease(session);
	if (status != noErr) {
		pthread_mutex_lock(&STATE(self)->_lock);
		STATE(self)->_pending--;
		pthread_mutex_unlock(&STATE(self)->_lock);
		[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorUnknown, [NSString stringWithFormat:@"The video encoder failed (%d)", (int)status])];
		return NO;
	}
	return YES;
}

static void setNumber(VTCompressionSessionRef session, CFStringRef key, int64_t value)
{
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt64Type, &value);
	VTSessionSetProperty(session, key, number);
	CFRelease(number);
}

- (OSStatus)_createSessionLocked
{
	VTCompressionSessionRef session = NULL;
	OSStatus status = VTCompressionSessionCreate(NULL, STATE(self)->_width, STATE(self)->_height, STATE(self)->_codecType, NULL, NULL, NULL, encoded, self, &session);
	if (status != noErr)
		return status;
	NSDictionary *props = STATE(self)->_outputSettings[AVVideoCompressionPropertiesKey];
	if ([props[AVVideoAverageBitRateKey] respondsToSelector:@selector(longLongValue)])
		setNumber(session, kVTCompressionPropertyKey_AverageBitRate, [props[AVVideoAverageBitRateKey] longLongValue]);
	if ([props[AVVideoMaxKeyFrameIntervalKey] respondsToSelector:@selector(longLongValue)])
		setNumber(session, kVTCompressionPropertyKey_MaxKeyFrameInterval, [props[AVVideoMaxKeyFrameIntervalKey] longLongValue]);
	if (props[AVVideoAllowFrameReorderingKey] != nil)
		VTSessionSetProperty(session, kVTCompressionPropertyKey_AllowFrameReordering,
			[props[AVVideoAllowFrameReorderingKey] boolValue] ? kCFBooleanTrue : kCFBooleanFalse);
	id rateSetting = props[AVVideoExpectedSourceFrameRateKey];
	double expectedRate = [rateSetting isKindOfClass:[NSNumber class]] ? [rateSetting doubleValue] : 0;
	if (!isfinite(expectedRate) || expectedRate <= 0)
		expectedRate = STATE(self)->_frameRate;
	if (expectedRate > 0) {
		CFNumberRef rate = CFNumberCreate(NULL, kCFNumberDoubleType, &expectedRate);
		VTSessionSetProperty(session, kVTCompressionPropertyKey_ExpectedFrameRate, rate);
		CFRelease(rate);
	}
	VTCompressionSessionPrepareToEncodeFrames(session);
	STATE(self)->_session = session;
	return noErr;
}

// Already compressed samples: the data and the format description go to the file as they are.
- (BOOL)_passThrough:(CMSampleBufferRef)sampleBuffer
{
	CMBlockBufferRef block = CMSampleBufferGetDataBuffer(sampleBuffer);
	CMFormatDescriptionRef description = CMSampleBufferGetFormatDescription(sampleBuffer);
	if (block == NULL || description == NULL || CMFormatDescriptionGetMediaType(description) != kCMMediaType_Video) {
		[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorInvalidSourceMedia, @"The sample buffer has no compressed video data")];
		return NO;
	}
	CMVideoCodecType type = CMFormatDescriptionGetMediaSubType(description);
	if (type != kCMVideoCodecType_H264 && type != kCMVideoCodecType_HEVC) {
		[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorOperationNotSupported, @"Only H.264 and HEVC samples can be written without encoding")];
		return NO;
	}
	[self _produce:sampleBuffer];
	return [STATE(self)->_writer status] == AVAssetWriterStatusWriting;
}

// The AudioSpecificConfig inside the ES descriptor that is the magic cookie of AAC audio.
static NSData *audioSpecificConfig(CMAudioFormatDescriptionRef description)
{
	size_t size = 0;
	const uint8_t *cookie = CMAudioFormatDescriptionGetMagicCookie(description, &size);
	size_t i = 0;
	while (cookie != NULL && i < size) {
		uint8_t tag = cookie[i++];
		size_t length = 0;
		uint8_t byte;
		int count = 0;
		do {
			if (i >= size)
				return nil;
			byte = cookie[i++];
			length = (length << 7) | (byte & 0x7f);
		} while ((byte & 0x80) && ++count < 4);
		if (tag == 0x05)
			return [NSData dataWithBytes:cookie + i length:MIN(length, size - i)];
		// The ES descriptor and the decoder configuration descriptor contain the next one after a fixed part.
		i += tag == 0x03 ? 3 : tag == 0x04 ? 13 : length;
	}
	return nil;
}

// Compressed AAC: the samples go to the file as they are.
- (BOOL)_passThroughAudio:(CMSampleBufferRef)sampleBuffer
{
	CMAudioFormatDescriptionRef description = (CMAudioFormatDescriptionRef)CMSampleBufferGetFormatDescription(sampleBuffer);
	const AudioStreamBasicDescription *asbd = description ? CMAudioFormatDescriptionGetStreamBasicDescription(description) : NULL;
	if (STATE(self)->_outputSettings != nil || CMSampleBufferGetDataBuffer(sampleBuffer) == NULL || asbd == NULL ||
	    asbd->mFormatID != kAudioFormatMPEG4AAC || audioSpecificConfig(description) == nil) {
		[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorOperationNotSupported,
			@"Audio inputs take compressed AAC samples without output settings; encoding audio is not implemented")];
		return NO;
	}
	[self _produce:sampleBuffer];
	return [STATE(self)->_writer status] == AVAssetWriterStatusWriting;
}

// Converts a compressed sample buffer (from the encoder, or passed through) to a packet for the writer.
- (void)_produce:(CMSampleBufferRef)sampleBuffer
{
	CMFormatDescriptionRef description = CMSampleBufferGetFormatDescription(sampleBuffer);
	CMBlockBufferRef block = CMSampleBufferGetDataBuffer(sampleBuffer);
	size_t length = CMBlockBufferGetDataLength(block);
	NSMutableData *data = [NSMutableData dataWithLength:length];
	if (length == 0 || CMBlockBufferCopyDataBytes(block, 0, length, [data mutableBytes]) != noErr) {
		[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorInvalidSourceMedia, @"The compressed sample has no data")];
		return;
	}
	AVAWPacket *packet = [[[AVAWPacket alloc] init] autorelease];
	packet.data = data;
	packet.pts = CMSampleBufferGetPresentationTimeStamp(sampleBuffer);
	packet.dts = CMSampleBufferGetDecodeTimeStamp(sampleBuffer);
	if (CMTIME_IS_INVALID(packet.dts))
		packet.dts = packet.pts;
	packet.duration = CMSampleBufferGetDuration(sampleBuffer);
	BOOL key = YES;
	CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(sampleBuffer, false);
	if (attachments != NULL && CFArrayGetCount(attachments) > 0) {
		CFDictionaryRef first = CFArrayGetValueAtIndex(attachments, 0);
		CFTypeRef notSync = CFDictionaryGetValue(first, kCMSampleAttachmentKey_NotSync);
		key = !(notSync != NULL && CFGetTypeID(notSync) == CFBooleanGetTypeID() && CFBooleanGetValue(notSync));
	}
	packet.keyFrame = key;

	AVAWTrackFormat *format = nil;
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_format == nil) {
		format = [[[AVAWTrackFormat alloc] init] autorelease];
		if ([STATE(self)->_mediaType isEqualToString:AVMediaTypeAudio]) {
			const AudioStreamBasicDescription *asbd = CMAudioFormatDescriptionGetStreamBasicDescription((CMAudioFormatDescriptionRef)description);
			format.audio = YES;
			format.codec = AVAWMuxAAC;
			format.sampleRate = (int)asbd->mSampleRate;
			format.channels = (int)asbd->mChannelsPerFrame;
			format.timeScale = format.sampleRate;
			format.extradata = audioSpecificConfig((CMAudioFormatDescriptionRef)description);
		} else {
			CMVideoCodecType type = CMFormatDescriptionGetMediaSubType(description);
			CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(description);
			CFDictionaryRef atoms = CMFormatDescriptionGetExtension(description, kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms);
			CFDataRef record = atoms ? CFDictionaryGetValue(atoms, type == kCMVideoCodecType_HEVC ? CFSTR("hvcC") : CFSTR("avcC")) : NULL;
			if (record == NULL) {
				pthread_mutex_unlock(&STATE(self)->_lock);
				[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorInvalidSourceMedia, @"The video format has no avcC or hvcC record")];
				return;
			}
			format.codec = type == kCMVideoCodecType_HEVC ? AVAWMuxHEVC : AVAWMuxH264;
			format.width = size.width;
			format.height = size.height;
			format.timeScale = STATE(self)->_mediaTimeScale > 0 ? STATE(self)->_mediaTimeScale : MAX(packet.pts.timescale, 600);
			format.extradata = [NSData dataWithBytes:CFDataGetBytePtr(record) length:CFDataGetLength(record)];
		}
		STATE(self)->_format = [format retain];
	} else {
		format = STATE(self)->_format;
	}
	pthread_mutex_unlock(&STATE(self)->_lock);
	[STATE(self)->_writer _input:self didProduce:packet format:format];
}

static void encoded(void *refCon, void *sourceFrameRefCon, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sampleBuffer)
{
	[(AVAssetWriterInput *)refCon _encoded:sampleBuffer status:status];
}

- (void)_encoded:(CMSampleBufferRef)sampleBuffer status:(OSStatus)status
{
	@autoreleasepool {
		if (status == noErr && sampleBuffer != NULL)
			[self _produce:sampleBuffer];
		else if (status != noErr)
			[STATE(self)->_writer _failWithError:AVAWMakeError(AVAWErrorUnknown, [NSString stringWithFormat:@"The video encoder failed (%d)", (int)status])];
		pthread_mutex_lock(&STATE(self)->_lock);
		STATE(self)->_pending--;
		pthread_mutex_unlock(&STATE(self)->_lock);
	}
}

#pragma mark - Finishing

- (void)markAsFinished
{
	pthread_mutex_lock(&STATE(self)->_lock);
	STATE(self)->_finished = YES;
	pthread_mutex_unlock(&STATE(self)->_lock);
	[STATE(self)->_writer _inputDidFinish:self];
}

- (void)_drainEncoder
{
	pthread_mutex_lock(&STATE(self)->_lock);
	CVPixelBufferRef held = STATE(self)->_held;
	STATE(self)->_held = NULL;
	pthread_mutex_unlock(&STATE(self)->_lock);
	if (held != NULL) { // a single frame: there is no frame rate to learn
		[self _encodePixelBuffer:held presentationTime:STATE(self)->_heldPTS duration:STATE(self)->_heldDuration];
		CVPixelBufferRelease(held);
	}
	pthread_mutex_lock(&STATE(self)->_lock);
	VTCompressionSessionRef session = STATE(self)->_session ? (VTCompressionSessionRef)CFRetain(STATE(self)->_session) : NULL;
	pthread_mutex_unlock(&STATE(self)->_lock);
	if (session != NULL) {
		VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
		CFRelease(session);
	}
	[self _shutDown];
}

- (void)_shutDown
{
	pthread_mutex_lock(&STATE(self)->_lock);
	STATE(self)->_shutDown = YES;
	VTCompressionSessionRef session = STATE(self)->_session;
	STATE(self)->_session = NULL;
	pthread_mutex_unlock(&STATE(self)->_lock);
	if (session != NULL) {
		VTCompressionSessionInvalidate(session);
		CFRelease(session);
	}
}

@end
