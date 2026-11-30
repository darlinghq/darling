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
#include <pthread.h>

// The encoder holds frames back (look-ahead, frame threads) until it is flushed, so an input cannot wait for its
// pending count to fall to decide whether it is ready for more media data. Past this many frames the append
// flushes the encoder instead: the appending thread waits for the packets, which is the back pressure, and the
// frames after the flush start a new GOP.
#define MAX_PENDING_FRAMES 48
// ... and no more than this many bytes of them (a BGRA frame of 8K video is 118 MB).
#define MAX_PENDING_BYTES (768LL * 1000 * 1000)

static void encoded(void *refCon, void *sourceFrameRefCon, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sampleBuffer);

@implementation AVAssetWriterInput {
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
	int _maxPending;
	CVPixelBufferRef _held; // the first frame, kept until the second gives the frame rate
	CMTime _heldPTS, _heldDuration;
	double _frameRate;
}

+ (instancetype)assetWriterInputWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
{
	return [[[self alloc] initWithMediaType:mediaType outputSettings:outputSettings] autorelease];
}

- (instancetype)initWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
{
	self = [super init];
	if (self == nil)
		return nil;
	_mediaType = [mediaType copy];
	_outputSettings = [outputSettings copy];
	_transform = CGAffineTransformIdentity;
	_stream = -1;
	pthread_mutex_init(&_lock, NULL);
	if ([mediaType isEqualToString:AVMediaTypeVideo] && outputSettings != nil) {
		NSString *codec = outputSettings[AVVideoCodecKey];
		if ([codec isEqualToString:AVVideoCodecTypeHEVC])
			_codecType = kCMVideoCodecType_HEVC;
		else if ([codec isEqualToString:AVVideoCodecTypeH264])
			_codecType = kCMVideoCodecType_H264;
		_width = [outputSettings[AVVideoWidthKey] intValue];
		_height = [outputSettings[AVVideoHeightKey] intValue];
		long long frameBytes = MAX(1LL, (long long)_width * _height * 4);
		_maxPending = (int)MAX(3LL, MIN((long long)MAX_PENDING_FRAMES, MAX_PENDING_BYTES / frameBytes));
	}
	return self;
}

- (void)dealloc
{
	[self _shutDown];
	CVPixelBufferRelease(_held);
	[_mediaType release];
	[_outputSettings release];
	[_format release];
	pthread_mutex_destroy(&_lock);
	[super dealloc];
}

- (AVMediaType)mediaType { return _mediaType; }
- (NSDictionary *)outputSettings { return _outputSettings; }
- (BOOL)expectsMediaDataInRealTime { return _realTime; }
- (void)setExpectsMediaDataInRealTime:(BOOL)realTime { _realTime = realTime; }
- (CGAffineTransform)transform { return _transform; }
- (void)setTransform:(CGAffineTransform)transform { _transform = transform; }
- (CMTimeScale)mediaTimeScale { return _mediaTimeScale; }
- (void)setMediaTimeScale:(CMTimeScale)scale { _mediaTimeScale = scale; }

- (void)_setWriter:(AVAssetWriter *)writer { _writer = writer; }
- (int)_stream { return _stream; }
- (void)_setStream:(int)stream { _stream = stream; }
- (int)_outputWidth { return _width; }
- (int)_outputHeight { return _height; }

- (BOOL)_hasFormat
{
	pthread_mutex_lock(&_lock);
	BOOL has = _format != nil;
	pthread_mutex_unlock(&_lock);
	return has;
}

- (AVAWTrackFormat *)_format
{
	pthread_mutex_lock(&_lock);
	AVAWTrackFormat *format = [[_format retain] autorelease];
	pthread_mutex_unlock(&_lock);
	return format;
}

- (BOOL)_isFinished
{
	pthread_mutex_lock(&_lock);
	BOOL finished = _finished;
	pthread_mutex_unlock(&_lock);
	return finished;
}

- (BOOL)isReadyForMoreMediaData
{
	pthread_mutex_lock(&_lock);
	BOOL ready = !_finished && !_shutDown;
	pthread_mutex_unlock(&_lock);
	return ready && [_writer status] == AVAssetWriterStatusWriting;
}

#pragma mark - Media data requests

- (void)requestMediaDataWhenReadyOnQueue:(dispatch_queue_t)queue usingBlock:(void (^)(void))block
{
	pthread_mutex_lock(&_lock);
	if (_requestBlock != NULL) {
		pthread_mutex_unlock(&_lock);
		[NSException raise:NSInternalInconsistencyException format:@"-requestMediaDataWhenReadyOnQueue:usingBlock: can only be called once"];
	}
	_requestQueue = queue;
	dispatch_retain(queue);
	_requestBlock = Block_copy(block);
	pthread_mutex_unlock(&_lock);
	[self retain]; // the pump holds the input until the input is finished
	[self _pump];
}

// Calls the client's block on its queue while the input is ready, and polls for readiness otherwise.
- (void)_pump
{
	pthread_mutex_lock(&_lock);
	dispatch_queue_t queue = _requestQueue;
	pthread_mutex_unlock(&_lock);
	if (queue == NULL)
		return;
	dispatch_async(queue, ^{
		pthread_mutex_lock(&_lock);
		BOOL done = _finished || _shutDown;
		void (^block)(void) = done ? NULL : Block_copy(_requestBlock);
		pthread_mutex_unlock(&_lock);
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
	pthread_mutex_lock(&_lock);
	void (^block)(void) = _requestBlock;
	dispatch_queue_t queue = _requestQueue;
	_requestBlock = NULL;
	_requestQueue = NULL;
	pthread_mutex_unlock(&_lock);
	if (block != NULL) {
		Block_release(block);
		dispatch_release(queue);
		[self release];
	}
}

#pragma mark - Appending

- (BOOL)appendSampleBuffer:(CMSampleBufferRef)sampleBuffer
{
	if ([_writer status] != AVAssetWriterStatusWriting || [self _isFinished])
		return NO;
	if ([_mediaType isEqualToString:AVMediaTypeAudio])
		return [self _passThroughAudio:sampleBuffer];
	if (![_mediaType isEqualToString:AVMediaTypeVideo]) {
		[_writer _failWithError:AVAWMakeError(AVAWErrorOperationNotSupported, @"AVAssetWriter writes video and audio only")];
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
	if ([_writer status] != AVAssetWriterStatusWriting || [self _isFinished])
		return NO;
	if (_width <= 0 || _height <= 0 || _codecType == 0) {
		[_writer _failWithError:AVAWMakeError(AVAWErrorEncoderNotFound,
			@"The video input needs outputSettings with a supported codec (H.264 or HEVC) and a size to encode pixel buffers")];
		return NO;
	}
	// The encoder needs the frame rate for its rate control, which the settings do not give: the first frame waits for
	// the second, whose time says it.
	pthread_mutex_lock(&_lock);
	if (_session == NULL && _held == NULL) {
		_held = CVPixelBufferRetain(pixelBuffer);
		_heldPTS = pts;
		_heldDuration = duration;
		pthread_mutex_unlock(&_lock);
		return YES;
	}
	CVPixelBufferRef held = _held;
	CMTime heldPTS = _heldPTS, heldDuration = _heldDuration;
	_held = NULL;
	if (held != NULL) {
		CMTime step = CMTimeSubtract(pts, heldPTS);
		_frameRate = CMTIME_IS_NUMERIC(step) && step.value > 0 ? (double)step.timescale / (double)step.value : 0;
	}
	pthread_mutex_unlock(&_lock);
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
	pthread_mutex_lock(&_lock);
	if (_session == NULL) {
		OSStatus status = [self _createSessionLocked];
		if (status != noErr) {
			pthread_mutex_unlock(&_lock);
			[_writer _failWithError:AVAWMakeError(AVAWErrorEncoderNotFound,
				[NSString stringWithFormat:@"Cannot create the video encoder (%d)", (int)status])];
			return NO;
		}
	}
	VTCompressionSessionRef session = (VTCompressionSessionRef)CFRetain(_session);
	BOOL flush = ++_pending >= _maxPending;
	pthread_mutex_unlock(&_lock);
	OSStatus status = VTCompressionSessionEncodeFrame(session, pixelBuffer, pts, duration, NULL, NULL, NULL);
	if (status == noErr && flush)
		status = VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
	CFRelease(session);
	if (status != noErr) {
		pthread_mutex_lock(&_lock);
		_pending--;
		pthread_mutex_unlock(&_lock);
		[_writer _failWithError:AVAWMakeError(AVAWErrorUnknown, [NSString stringWithFormat:@"The video encoder failed (%d)", (int)status])];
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
	OSStatus status = VTCompressionSessionCreate(NULL, _width, _height, _codecType, NULL, NULL, NULL, encoded, self, &session);
	if (status != noErr)
		return status;
	NSDictionary *props = _outputSettings[AVVideoCompressionPropertiesKey];
	if ([props[AVVideoAverageBitRateKey] respondsToSelector:@selector(longLongValue)])
		setNumber(session, kVTCompressionPropertyKey_AverageBitRate, [props[AVVideoAverageBitRateKey] longLongValue]);
	if ([props[AVVideoMaxKeyFrameIntervalKey] respondsToSelector:@selector(longLongValue)])
		setNumber(session, kVTCompressionPropertyKey_MaxKeyFrameInterval, [props[AVVideoMaxKeyFrameIntervalKey] longLongValue]);
	if (props[AVVideoAllowFrameReorderingKey] != nil)
		VTSessionSetProperty(session, kVTCompressionPropertyKey_AllowFrameReordering,
			[props[AVVideoAllowFrameReorderingKey] boolValue] ? kCFBooleanTrue : kCFBooleanFalse);
	if (_frameRate > 0) {
		CFNumberRef rate = CFNumberCreate(NULL, kCFNumberDoubleType, &_frameRate);
		VTSessionSetProperty(session, kVTCompressionPropertyKey_ExpectedFrameRate, rate);
		CFRelease(rate);
	}
	VTCompressionSessionPrepareToEncodeFrames(session);
	_session = session;
	return noErr;
}

// Already compressed samples: the data and the format description go to the file as they are.
- (BOOL)_passThrough:(CMSampleBufferRef)sampleBuffer
{
	CMBlockBufferRef block = CMSampleBufferGetDataBuffer(sampleBuffer);
	CMFormatDescriptionRef description = CMSampleBufferGetFormatDescription(sampleBuffer);
	if (block == NULL || description == NULL || CMFormatDescriptionGetMediaType(description) != kCMMediaType_Video) {
		[_writer _failWithError:AVAWMakeError(AVAWErrorInvalidSourceMedia, @"The sample buffer has no compressed video data")];
		return NO;
	}
	CMVideoCodecType type = CMFormatDescriptionGetMediaSubType(description);
	if (type != kCMVideoCodecType_H264 && type != kCMVideoCodecType_HEVC) {
		[_writer _failWithError:AVAWMakeError(AVAWErrorOperationNotSupported, @"Only H.264 and HEVC samples can be written without encoding")];
		return NO;
	}
	[self _produce:sampleBuffer];
	return [_writer status] == AVAssetWriterStatusWriting;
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
	if (_outputSettings != nil || CMSampleBufferGetDataBuffer(sampleBuffer) == NULL || asbd == NULL ||
	    asbd->mFormatID != kAudioFormatMPEG4AAC || audioSpecificConfig(description) == nil) {
		[_writer _failWithError:AVAWMakeError(AVAWErrorOperationNotSupported,
			@"Audio inputs take compressed AAC samples without output settings; encoding audio is not implemented")];
		return NO;
	}
	[self _produce:sampleBuffer];
	return [_writer status] == AVAssetWriterStatusWriting;
}

// Converts a compressed sample buffer (from the encoder, or passed through) to a packet for the writer.
- (void)_produce:(CMSampleBufferRef)sampleBuffer
{
	CMFormatDescriptionRef description = CMSampleBufferGetFormatDescription(sampleBuffer);
	CMBlockBufferRef block = CMSampleBufferGetDataBuffer(sampleBuffer);
	size_t length = CMBlockBufferGetDataLength(block);
	NSMutableData *data = [NSMutableData dataWithLength:length];
	if (length == 0 || CMBlockBufferCopyDataBytes(block, 0, length, [data mutableBytes]) != noErr) {
		[_writer _failWithError:AVAWMakeError(AVAWErrorInvalidSourceMedia, @"The compressed sample has no data")];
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
	pthread_mutex_lock(&_lock);
	if (_format == nil) {
		format = [[[AVAWTrackFormat alloc] init] autorelease];
		if ([_mediaType isEqualToString:AVMediaTypeAudio]) {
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
				pthread_mutex_unlock(&_lock);
				[_writer _failWithError:AVAWMakeError(AVAWErrorInvalidSourceMedia, @"The video format has no avcC or hvcC record")];
				return;
			}
			format.codec = type == kCMVideoCodecType_HEVC ? AVAWMuxHEVC : AVAWMuxH264;
			format.width = size.width;
			format.height = size.height;
			format.timeScale = _mediaTimeScale > 0 ? _mediaTimeScale : MAX(packet.pts.timescale, 600);
			format.extradata = [NSData dataWithBytes:CFDataGetBytePtr(record) length:CFDataGetLength(record)];
		}
		_format = [format retain];
	} else {
		format = _format;
	}
	pthread_mutex_unlock(&_lock);
	[_writer _input:self didProduce:packet format:format];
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
			[_writer _failWithError:AVAWMakeError(AVAWErrorUnknown, [NSString stringWithFormat:@"The video encoder failed (%d)", (int)status])];
		pthread_mutex_lock(&_lock);
		_pending--;
		pthread_mutex_unlock(&_lock);
	}
}

#pragma mark - Finishing

- (void)markAsFinished
{
	pthread_mutex_lock(&_lock);
	_finished = YES;
	pthread_mutex_unlock(&_lock);
	[_writer _inputDidFinish:self];
}

- (void)_drainEncoder
{
	pthread_mutex_lock(&_lock);
	CVPixelBufferRef held = _held;
	_held = NULL;
	pthread_mutex_unlock(&_lock);
	if (held != NULL) { // a single frame: there is no frame rate to learn
		[self _encodePixelBuffer:held presentationTime:_heldPTS duration:_heldDuration];
		CVPixelBufferRelease(held);
	}
	pthread_mutex_lock(&_lock);
	VTCompressionSessionRef session = _session ? (VTCompressionSessionRef)CFRetain(_session) : NULL;
	pthread_mutex_unlock(&_lock);
	if (session != NULL) {
		VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
		CFRelease(session);
	}
	[self _shutDown];
}

- (void)_shutDown
{
	pthread_mutex_lock(&_lock);
	_shutDown = YES;
	VTCompressionSessionRef session = _session;
	_session = NULL;
	pthread_mutex_unlock(&_lock);
	if (session != NULL) {
		VTCompressionSessionInvalidate(session);
		CFRelease(session);
	}
}

@end
