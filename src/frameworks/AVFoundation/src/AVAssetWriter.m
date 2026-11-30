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
#include <Block.h>
#include <pthread.h>
#include <unistd.h>

// The instance variables live in this object, reached through the one instance variable the class has on
// macOS: the 32-bit Objective-C ABI does not allow them in the @implementation, and an application's
// subclass expects the instance size of macOS.
@interface _AVAssetWriterState : NSObject {
@public
	NSURL *_url;
	AVFileType _fileType;
	pthread_mutex_t _lock;
	AVAssetWriterStatus _status;
	NSError *_error;
	NSMutableArray *_inputs;
	NSArray *_metadata;
	BOOL _optimize;
	CMTime _fragmentInterval;
	AVAWMux *_mux;
	BOOL _headerWritten;
	BOOL _finishing; // finishWriting was called: no input can deliver a first sample any more
	CMTime _start;
	BOOL _sessionStarted;
	NSMutableArray *_waiting; // packets that arrived before every track was known: { input, packet }
	CMTime _end; // endSessionAtSourceTime:, invalid when not called
	NSMutableArray *_tails; // the last packet of each video input, kept back until its duration is final: { input, packet, delay }
}
@end
@implementation _AVAssetWriterState
@end

#define STATE(self_) ((_AVAssetWriterState *)(self_)->_internal)

@implementation AVAssetWriter

+ (instancetype)assetWriterWithURL:(NSURL *)outputURL fileType:(AVFileType)outputFileType error:(NSError **)outError
{
	return [[[self alloc] initWithURL:outputURL fileType:outputFileType error:outError] autorelease];
}

- (instancetype)initWithURL:(NSURL *)outputURL fileType:(AVFileType)outputFileType error:(NSError **)outError
{
	self = [super init];
	if (self == nil)
		return nil;
	_internal = [[_AVAssetWriterState alloc] init];
	NSError *error = nil;
	if (![outputURL isFileURL])
		error = AVAWMakeError(AVAWErrorOperationNotSupported, @"The output URL must be a file URL");
	else if (![outputFileType isEqualToString:AVFileTypeMPEG4] && ![outputFileType isEqualToString:AVFileTypeQuickTimeMovie])
		error = AVAWMakeError(AVAWErrorOperationNotSupported, @"Only MPEG-4 and QuickTime movie files can be written");
	else if ([[NSFileManager defaultManager] fileExistsAtPath:[outputURL path]])
		error = AVAWMakeError(AVAWErrorFileAlreadyExists, @"Cannot Save: the file already exists");
	if (error != nil) {
		if (outError != NULL)
			*outError = error;
		[self release];
		return nil;
	}
	STATE(self)->_url = [outputURL copy];
	STATE(self)->_fileType = [outputFileType copy];
	STATE(self)->_inputs = [[NSMutableArray alloc] init];
	STATE(self)->_waiting = [[NSMutableArray alloc] init];
	STATE(self)->_tails = [[NSMutableArray alloc] init];
	STATE(self)->_fragmentInterval = kCMTimeInvalid;
	STATE(self)->_end = kCMTimeInvalid;
	pthread_mutex_init(&STATE(self)->_lock, NULL);
	return self;
}

- (void)dealloc
{
	for (AVAssetWriterInput *input in STATE(self)->_inputs)
		[input _setWriter:nil];
	if (STATE(self)->_mux != NULL)
		AVAWMuxAbort(STATE(self)->_mux);
	[STATE(self)->_url release];
	[STATE(self)->_fileType release];
	[STATE(self)->_error release];
	[STATE(self)->_inputs release];
	[STATE(self)->_waiting release];
	[STATE(self)->_tails release];
	[STATE(self)->_metadata release];
	pthread_mutex_destroy(&STATE(self)->_lock);
	[_internal release];
	[super dealloc];
}

- (NSURL *)outputURL { return STATE(self)->_url; }
- (AVFileType)outputFileType { return STATE(self)->_fileType; }
- (NSArray *)metadata { return STATE(self)->_metadata; }
- (void)setMetadata:(NSArray *)metadata { [STATE(self)->_metadata autorelease]; STATE(self)->_metadata = [metadata copy]; }
- (BOOL)shouldOptimizeForNetworkUse { return STATE(self)->_optimize; }
- (void)setShouldOptimizeForNetworkUse:(BOOL)optimize { STATE(self)->_optimize = optimize; }
- (CMTime)movieFragmentInterval { return STATE(self)->_fragmentInterval; }
- (void)setMovieFragmentInterval:(CMTime)interval { STATE(self)->_fragmentInterval = interval; }

- (AVAssetWriterStatus)status
{
	pthread_mutex_lock(&STATE(self)->_lock);
	AVAssetWriterStatus status = STATE(self)->_status;
	pthread_mutex_unlock(&STATE(self)->_lock);
	return status;
}

- (NSError *)error
{
	pthread_mutex_lock(&STATE(self)->_lock);
	NSError *error = [[STATE(self)->_error retain] autorelease];
	pthread_mutex_unlock(&STATE(self)->_lock);
	return error;
}

- (NSArray *)inputs
{
	pthread_mutex_lock(&STATE(self)->_lock);
	NSArray *inputs = [[STATE(self)->_inputs copy] autorelease];
	pthread_mutex_unlock(&STATE(self)->_lock);
	return inputs;
}

#pragma mark - Setup

- (BOOL)canAddInput:(AVAssetWriterInput *)input
{
	return [self status] == AVAssetWriterStatusUnknown &&
		([[input mediaType] isEqualToString:AVMediaTypeVideo] || [[input mediaType] isEqualToString:AVMediaTypeAudio]);
}

- (void)addInput:(AVAssetWriterInput *)input
{
	if (![self canAddInput:input])
		[NSException raise:NSInvalidArgumentException format:@"The %@ input cannot be added to this writer (status %ld)", [input mediaType], (long)[self status]];
	pthread_mutex_lock(&STATE(self)->_lock);
	[STATE(self)->_inputs addObject:input];
	pthread_mutex_unlock(&STATE(self)->_lock);
	[input _setWriter:self];
}

- (BOOL)startWriting
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status != AVAssetWriterStatusUnknown) {
		pthread_mutex_unlock(&STATE(self)->_lock);
		return NO;
	}
	char message[256] = "";
	STATE(self)->_mux = AVAWMuxCreate([[STATE(self)->_url path] fileSystemRepresentation],
		[STATE(self)->_fileType isEqualToString:AVFileTypeQuickTimeMovie] ? AVAWMuxMOV : AVAWMuxMP4, message, sizeof(message));
	if (STATE(self)->_mux == NULL) {
		STATE(self)->_status = AVAssetWriterStatusFailed;
		STATE(self)->_error = [AVAWMakeError(AVAWErrorUnknown, [NSString stringWithUTF8String:message]) retain];
		pthread_mutex_unlock(&STATE(self)->_lock);
		return NO;
	}
	STATE(self)->_status = AVAssetWriterStatusWriting;
	pthread_mutex_unlock(&STATE(self)->_lock);
	return YES;
}

- (void)startSessionAtSourceTime:(CMTime)startTime
{
	pthread_mutex_lock(&STATE(self)->_lock);
	STATE(self)->_start = startTime;
	STATE(self)->_sessionStarted = YES;
	pthread_mutex_unlock(&STATE(self)->_lock);
}

- (void)endSessionAtSourceTime:(CMTime)endTime
{
	// The end time only sets the duration of the last video sample in the file (it ends at the end time); the samples
	// written stay as appended.
	pthread_mutex_lock(&STATE(self)->_lock);
	STATE(self)->_end = endTime;
	pthread_mutex_unlock(&STATE(self)->_lock);
}

#pragma mark - Samples from the inputs

- (void)_failWithError:(NSError *)error
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status != AVAssetWriterStatusWriting) {
		pthread_mutex_unlock(&STATE(self)->_lock);
		return;
	}
	STATE(self)->_status = AVAssetWriterStatusFailed;
	STATE(self)->_error = [error retain];
	NSArray *inputs = [[STATE(self)->_inputs copy] autorelease];
	AVAWMux *mux = STATE(self)->_mux;
	STATE(self)->_mux = NULL;
	pthread_mutex_unlock(&STATE(self)->_lock);
	for (AVAssetWriterInput *input in inputs)
		[input _shutDown];
	if (mux != NULL) {
		AVAWMuxAbort(mux);
		unlink([[STATE(self)->_url path] fileSystemRepresentation]);
	}
}

- (void)_input:(AVAssetWriterInput *)input didProduce:(AVAWPacket *)packet format:(AVAWTrackFormat *)format
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status == AVAssetWriterStatusWriting) {
		[STATE(self)->_waiting addObject:@[ input, packet ]];
		[self _writeLocked];
	}
	pthread_mutex_unlock(&STATE(self)->_lock);
}

- (void)_inputDidFinish:(AVAssetWriterInput *)input
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status == AVAssetWriterStatusWriting)
		[self _writeLocked];
	pthread_mutex_unlock(&STATE(self)->_lock);
}

// Writes the header once every input that will produce data has its format, then the waiting packets.
- (void)_writeLocked
{
	if (!STATE(self)->_headerWritten) {
		BOOL any = NO;
		for (AVAssetWriterInput *input in STATE(self)->_inputs) {
			if ([input _hasFormat])
				any = YES;
			else if (![input _isFinished] && !STATE(self)->_finishing)
				return; // this input may still deliver its first sample
		}
		if (!any)
			return;
		for (AVAssetWriterInput *input in STATE(self)->_inputs) {
			AVAWTrackFormat *format = [input _format];
			if (format == nil)
				continue;
			[input _setStream:format.audio
				? AVAWMuxAddAudio(STATE(self)->_mux, format.codec, format.sampleRate, format.channels, [format.extradata bytes], [format.extradata length])
				: AVAWMuxAddVideo(STATE(self)->_mux, format.codec, format.width, format.height, format.timeScale,
					[format.extradata bytes], [format.extradata length])];
			if ([input _stream] < 0) {
				[self _failLockedWithMessage:@"The file could not declare a track"];
				return;
			}
		}
		if (!AVAWMuxStart(STATE(self)->_mux)) {
			[self _failLockedWithMessage:@"The file header could not be written"];
			return;
		}
		STATE(self)->_headerWritten = YES;
	}
	NSArray *waiting = [STATE(self)->_waiting copy];
	[STATE(self)->_waiting removeAllObjects];
	for (NSArray *entry in waiting) {
		AVAssetWriterInput *input = entry[0];
		if ([input _format].audio) {
			if (![self _writePacketLocked:entry])
				break;
			continue;
		}
		// A video packet waits for the next one: the last packet's duration is set at the end of the session. The
		// delay, presentation time minus decode time of the first packet (frame reordering), travels with the tail.
		AVAWPacket *packet = entry[1];
		NSArray *previous = nil;
		for (NSArray *tail in STATE(self)->_tails)
			if (tail[0] == input)
				previous = [[tail retain] autorelease];
		CMTime delay = CMTimeSubtract(packet.pts, packet.dts);
		if (previous != nil) {
			[STATE(self)->_tails removeObject:previous];
			[previous[2] getBytes:&delay length:sizeof(delay)];
		}
		[STATE(self)->_tails addObject:@[ input, packet, [NSData dataWithBytes:&delay length:sizeof(delay)] ]];
		if (previous != nil && ![self _writePacketLocked:previous])
			break;
	}
	[waiting release];
}

// _lock is held. Writes { input, packet }; fails the writer and returns NO when the file refuses it.
- (BOOL)_writePacketLocked:(NSArray *)entry
{
	AVAssetWriterInput *input = entry[0];
	AVAWPacket *packet = entry[1];
	AVAWTrackFormat *format = [input _format];
	CMTime start = STATE(self)->_sessionStarted ? STATE(self)->_start : kCMTimeZero;
	int64_t pts = CMTimeConvertScale(CMTimeSubtract(packet.pts, start), format.timeScale, kCMTimeRoundingMethod_Default).value;
	int64_t dts = CMTimeConvertScale(CMTimeSubtract(packet.dts, start), format.timeScale, kCMTimeRoundingMethod_Default).value;
	int64_t duration = CMTIME_IS_VALID(packet.duration)
		? CMTimeConvertScale(packet.duration, format.timeScale, kCMTimeRoundingMethod_Default).value : 0;
	if (!AVAWMuxWrite(STATE(self)->_mux, [input _stream], [packet.data bytes], [packet.data length], pts, dts, duration, packet.keyFrame)) {
		[self _failLockedWithMessage:@"A sample could not be written to the file"];
		return NO;
	}
	return YES;
}

// _lock is held. Writes the packets kept back, the last of each video input. With an end time
// (endSessionAtSourceTime:) the sample lasts until it, so that the file's video ends there: the file counts from the
// decode time of the first sample, which the delay puts before its presentation time. The end time wins only when
// it is after the sample's decode time.
- (void)_writeTailsLocked
{
	NSArray *tails = [[STATE(self)->_tails copy] autorelease];
	[STATE(self)->_tails removeAllObjects];
	for (NSArray *entry in tails) {
		AVAWPacket *packet = entry[1];
		CMTime delay;
		[entry[2] getBytes:&delay length:sizeof(delay)];
		CMTime until = CMTimeSubtract(STATE(self)->_end, delay);
		if (CMTIME_IS_NUMERIC(until) && CMTimeCompare(until, packet.dts) > 0)
			packet.duration = CMTimeSubtract(until, packet.dts);
		if (![self _writePacketLocked:entry])
			return;
	}
}

// _lock is held.
- (void)_failLockedWithMessage:(NSString *)message
{
	STATE(self)->_status = AVAssetWriterStatusFailed;
	STATE(self)->_error = [AVAWMakeError(AVAWErrorUnknown, message) retain];
	AVAWMuxAbort(STATE(self)->_mux);
	STATE(self)->_mux = NULL;
	unlink([[STATE(self)->_url path] fileSystemRepresentation]);
}

#pragma mark - Finishing

- (void)finishWritingWithCompletionHandler:(void (^)(void))handler
{
	void (^done)(void) = [handler copy];
	pthread_mutex_lock(&STATE(self)->_lock);
	BOOL writing = STATE(self)->_status == AVAssetWriterStatusWriting;
	NSArray *inputs = [[STATE(self)->_inputs copy] autorelease];
	pthread_mutex_unlock(&STATE(self)->_lock);
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		if (writing) {
			for (AVAssetWriterInput *input in inputs)
				[input _drainEncoder];
			pthread_mutex_lock(&STATE(self)->_lock);
			if (STATE(self)->_status == AVAssetWriterStatusWriting) {
				STATE(self)->_finishing = YES;
				[self _writeLocked];
				if (STATE(self)->_status == AVAssetWriterStatusWriting) {
					if (!STATE(self)->_headerWritten) {
						[self _failLockedWithMessage:@"No samples were appended"];
					} else {
						[self _writeTailsLocked];
						if (STATE(self)->_status == AVAssetWriterStatusWriting) {
							AVAWMux *mux = STATE(self)->_mux;
							STATE(self)->_mux = NULL;
							if (AVAWMuxFinish(mux)) {
								STATE(self)->_status = AVAssetWriterStatusCompleted;
							} else {
								STATE(self)->_status = AVAssetWriterStatusFailed;
								STATE(self)->_error = [AVAWMakeError(AVAWErrorUnknown, @"The file could not be finished") retain];
								unlink([[STATE(self)->_url path] fileSystemRepresentation]);
							}
						}
					}
				}
			}
			pthread_mutex_unlock(&STATE(self)->_lock);
		}
		if (done != NULL) {
			done();
			Block_release(done);
		}
	});
}

- (BOOL)finishWriting
{
	dispatch_semaphore_t finished = dispatch_semaphore_create(0);
	[self finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(finished); }];
	dispatch_semaphore_wait(finished, DISPATCH_TIME_FOREVER);
	dispatch_release(finished);
	return [self status] == AVAssetWriterStatusCompleted;
}

- (void)cancelWriting
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status != AVAssetWriterStatusWriting) {
		pthread_mutex_unlock(&STATE(self)->_lock);
		return;
	}
	STATE(self)->_status = AVAssetWriterStatusCancelled;
	NSArray *inputs = [[STATE(self)->_inputs copy] autorelease];
	AVAWMux *mux = STATE(self)->_mux;
	STATE(self)->_mux = NULL;
	pthread_mutex_unlock(&STATE(self)->_lock);
	for (AVAssetWriterInput *input in inputs)
		[input _shutDown];
	if (mux != NULL) {
		AVAWMuxAbort(mux);
		unlink([[STATE(self)->_url path] fileSystemRepresentation]);
	}
}

@end
